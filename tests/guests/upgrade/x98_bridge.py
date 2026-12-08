"""Stage the standalone xHCI98 rig and collect its gate evidence."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
GUESTS = HERE.parent / "guests" if (HERE.parent / "guests").is_dir() else HERE.parent
sys.path[:0] = [str(HERE), str(GUESTS)]
import qemuguest as q
from legs_x98 import (expand, me_bot_control_error, premise_error, read_checks,
                      rig_health_error, standalone_failed)
from package_input import Package, archive_matches, file_sha

BLOCKED = "x98leg.ps1 must support RDCU_X98_SITE and RDCU_X98_WORK for gated runs."


def load(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def artifact(site, stage, key):
    settings = site.get("x98")
    value = settings.get(key) if isinstance(settings, dict) else None
    if not isinstance(value, str) or not value.strip():
        raise ValueError(f"site.json requires x98.{key}")
    path = (stage / value).resolve()
    if not path.is_dir():
        raise ValueError(f"site.json x98.{key} directory is missing: {path}")
    return path


def stage_rig(stage, standalone, archive):
    guests = standalone / "rig" / "tests" / "guests"
    shutil.copytree(stage / "guests", guests)
    shutil.copytree(HERE, guests / "upgrade", ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
    wrapper = standalone / "x98leg.ps1"
    shutil.copyfile(HERE / "x98" / wrapper.name, wrapper)

    (standalone / "pkg").mkdir()
    with Package(archive) as package:
        package.extract(standalone / "pkg" / "candidate")
    return wrapper


def stage_assets(site, stage, standalone, guest):
    for key, directory in (("source", "x98"), ("tools", "tool"), ("fixtures", "fixtures")):
        shutil.copytree(artifact(site, stage, key), standalone / directory)
    if guest in ("98se", "me"):
        shutil.copyfile(standalone / "tool" / "E0CM.EXE", standalone / "E0CM.EXE")
    seeds = artifact(site, stage, "seeds")
    (standalone / "seeds").mkdir()
    for extension in ("qcow2", "json"):
        name = f"{guest}.{extension}"
        shutil.copyfile(seeds / name, standalone / "seeds" / name)


def collect(standalone, run):
    wrapper_log = standalone / "logs" / (run.name + ".log")
    if wrapper_log.is_file():
        shutil.copyfile(wrapper_log, run / "x98-wrapper.log")
    source = standalone / "results" / run.name
    if not source.is_dir():
        return None
    for path in source.iterdir():
        if path.is_dir():
            shutil.copytree(path, run / path.name)
        elif path.name == "result.json":
            shutil.copyfile(path, run / "x98-result.json")
        else:
            shutil.copyfile(path, run / path.name)
    receipt = run / "x98-result.json"
    return load(receipt) if receipt.is_file() else None


def run_bridge(name, run, shell):
    stage = HERE.parent
    result = dict(leg=f"x98-{name}", schema=1, checks={}, flakes=[], steps={},
                  rig_error=None, candidate_sha256=None, previous_sha256=None)
    error = None
    original = None
    try:
        leg = next((leg for leg in expand(HERE / "x98" / "legs.json", True)
                    if leg["id"] == result["leg"]), None)
        if not leg:
            raise ValueError("unknown xHCI98 leg")
        result["checks"] = dict.fromkeys(leg["required_checks"])
        inputs = stage / "inputs"
        candidate = load(inputs / "inputs.json")["candidate"]
        result["candidate_sha256"] = candidate["zip_sha256"]
        archive = inputs / "candidate.zip"
        if not archive_matches(archive, candidate["sha256"]) or file_sha(archive) != candidate["zip_sha256"]:
            raise ValueError("staged candidate archive differs from inputs.json")
        site_path = stage / "site.json"
        site = load(site_path)
        placement = (site.get("placement") if leg["id"] in site.get("placement_overrides", [])
                     else leg["machine"])
        if (site.get("placement") != placement or not site.get("queue_machine")
                or os.environ.get("GUESTQ_MACHINE") != site["queue_machine"]):
            raise ValueError("xHCI98 leg requires its guest queue placement")
        q.placement_accel(placement, leg["os"], leg["id"], site)
        work = site.get("run_root")
        if not isinstance(work, str) or not work.strip():
            raise ValueError("site.json requires run_root")
        work = (stage / work).resolve()
        if work.is_relative_to(run.parent.resolve()):
            raise ValueError("site.json run_root must be outside the stage runs directory")
        work.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="x98-", dir=work) as temp:
            standalone = Path(temp)
            wrapper = stage_rig(stage, standalone, archive)
            source = wrapper.read_text(encoding="utf-8-sig")
            compatible = all(f"$env:{key}" in source for key in ("RDCU_X98_SITE", "RDCU_X98_WORK"))
            try:
                stage_assets(site, stage, standalone, leg["os"])
            except (OSError, ValueError) as exc:
                if compatible:
                    raise
                result["steps"]["asset_error"] = str(exc)
            if not compatible:
                raise ValueError(BLOCKED)
            env = dict(os.environ, RDCU_X98_SITE=str(site_path),
                       RDCU_X98_WORK=str(standalone / "work"))
            # A gate leg always starts from the base on a fresh overlay (a rerun after a power-off
            # stall relies on it): a snapshot resume is for a standalone run only.
            for variable in ("RDCU_X98_RESUME_STORE", "RDCU_X98_RESUME_TAG"):
                env.pop(variable, None)
            completed = subprocess.run([shell, "-NoProfile", "-ExecutionPolicy", "Bypass",
                                        "-File", str(wrapper), name, "candidate"], env=env)
            result["steps"]["standalone_exit"] = completed.returncode
            original = collect(standalone, run)
            if not isinstance(original, dict) or original.get("leg") != name:
                original = None
                log = run / "x98-wrapper.log"
                if completed.returncode == 4 and log.is_file():
                    with log.open(encoding="ascii") as lines:
                        for line in lines:
                            if line.startswith("Blocked: "):
                                raise ValueError(line.rstrip())
                raise ValueError(f"x98leg.ps1 exit {completed.returncode} produced no matching result.json")
            # A check the leg does not require, left unread, decides nothing; a failed one
            # still fails, except on issue 0089's legs, which the runner and the offline
            # replay judge by their required checks alone.
            definition = json.loads((HERE / "x98" / "legs.json").read_text(encoding="ascii"))[name]
            own = definition.get("streams_off") or definition.get("force_rollback_fail")
            result["checks"].update({check: value for check, value in
                                     read_checks(original["checks"]).items()
                                     if check in leg["required_checks"]
                                     or (value is not None and not own)})
            if not original.get("uas_fixture_error"):
                error = premise_error(leg, result["checks"])
            result["flakes"] = original.get("flakes", [])
            result["rig_error"] = rig_health_error(original)
            if not result["rig_error"] and leg["os"] == "me":
                result["rig_error"] = me_bot_control_error(run)
            if completed.returncode == 1:
                result["rig_error"] = result["rig_error"] or "x98leg.ps1 exit 1"
    except (OSError, ValueError, KeyError, TypeError, AttributeError, zipfile.BadZipFile) as exc:
        result["rig_error"] = str(exc)
    if standalone_failed(result["steps"].get("standalone_exit"), original):
        result["checks"]["standalone-exit"] = False
    if result["rig_error"]:
        print(f'RIG {result["rig_error"]}', flush=True)
    (run / "result.json").write_text(json.dumps(result, indent=2) + "\n", encoding="ascii")
    values = result["checks"].values()
    if original and original.get("uas_fixture_error"):
        return 4
    if False in values:
        return 1
    if error or result["rig_error"] or result["flakes"] or None in values:
        return 4
    return 0


if __name__ == "__main__":
    sys.exit(run_bridge(sys.argv[1], Path(sys.argv[2]), sys.argv[3]))
