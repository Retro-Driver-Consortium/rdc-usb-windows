"""Re-read xHCI98 evidence through the installer upgrade evaluator."""
import importlib.util
import json
from pathlib import Path
import re
import sys
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from judge import check_reported_failures, exit_for, read_text, verdict
from legs_x98 import (PRE_RDC_BOOTS, cold_stop_reason, is_cold_stop, me_bot_control_error,
                      premise_error, read_checks, rig_health_error, standalone_failed,
                      valid_challenge)
from package_input import Package, archive_matches, digest, file_sha
import single_run

LOG_NAME = re.compile(r"[A-Z0-9]{1,8}\.[A-Z0-9]{1,3}")
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
PNG_END = b"\x00\x00\x00\x00IEND\xaeB`\x82"


def evaluator():
    source = HERE.parent / "installer" / "upg_eval.py"
    spec = importlib.util.spec_from_file_location("_upgrade_x98_evaluator", source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def candidate_archive(root, sha256, leg_id):
    retained = root / "candidate.zip"
    if retained.is_file() and archive_matches(retained, sha256):
        return retained
    metadata = json.loads((root.parent / "gate-inputs.json").read_text(encoding="utf-8-sig"))
    original = Path(metadata["candidate"]["path"])
    stage = metadata.get("jobs", {}).get(leg_id, {}).get("stage", {}).get("local_path")
    paths = [original]
    if stage:
        paths.append(Path(stage) / "inputs" / "candidate.zip")
    for path in paths:
        if path.is_file() and archive_matches(path, sha256):
            return path
    raise ValueError("cannot verify xHCI98 candidate archive against the gate input")


def reading(root, definition, engine, evidence=None):
    def text(name):
        path = root / "logs" / name
        return read_text(path) if path.is_file() else ""

    def markers(tag):
        timed = root / "logs" / f"helper-{tag}.timed.tsv"
        if timed.is_file():
            # The rig records framed 9x debugcon and COM1 in this stream.
            lines = [line.partition("\t")[2] for line in read_text(timed).splitlines()]
            begin = re.compile(r"X98 begin [0-9a-f]+-" + re.escape(tag))
            start = next((i for i, line in enumerate(lines) if begin.fullmatch(line)), len(lines))
            return lines[start:]
        path = root / f"serial-{tag}.log"
        return read_text(path).splitlines() if path.is_file() else []

    host = root / "host.log"
    host_lines = read_text(host).splitlines() if host.is_file() else []
    rec = {k: definition[k] for k in ("guest", "mode", "uas_before", "uas_after")}
    for tag, name, key in (("setup", "SETUP.TXT", "setup_exit"),
                           ("final", "REMOVE.TXT", "uninstall_exit"),
                           ("remove-retry", "REMOVE2.TXT", "uninstall_retry_exit"),
                           ("remove-retry2", "REMOVE3.TXT", "uninstall_retry2_exit")):
        lines = [line.replace("X98 ", "UPG ", 1) for line in markers(tag) if line.startswith("X98 ")]
        rec[key] = exit_for(lines, name, allow_999=rec["guest"] == "xp" and tag == "setup")
    if rec["guest"] == "xp" and engine.gate_xp_signing_wait(
            rec["setup_exit"], text("SETUP.TXT"), text("SETUP.LOG")):
        rec["setup_exit"] = None
    giveup = definition.get("giveup", False)
    if giveup:
        rec["giveup"] = True
        path = root / "screens" / "uninstalled-unanswered-wizard.png"
        image = path.read_bytes() if path.is_file() else b""
        lines = markers("uninstalled")
        sessions = [match[1] for line in lines
                    if (match := re.fullmatch(r"X98 begin ([0-9a-f]+-uninstalled)", line))]
        rec["giveup_wizard"] = (
            image.startswith(PNG_SIGNATURE) and image.endswith(PNG_END)
            and "uninstalled: unanswered wizard screenshot retained" in host_lines
            and len(sessions) == 1 and f"X98 giveup-read {sessions[0]}" in lines)
    u0_boot = "uninstalled2" if giveup else "uninstalled" if rec["uninstall_exit"] == 4 else None
    rec["tree_reads"] = []
    tags = {file.stem.removeprefix("serial-") for file in root.glob("serial-*.log")}
    tags.update(file.name.removeprefix("helper-").removesuffix(".timed.tsv")
                for file in (root / "logs").glob("helper-*.timed.tsv"))
    for tag in sorted(tags):
        for line in markers(tag):
            match = re.fullmatch(r"X98 exit ([A-Z0-9]{1,4}TREE\.TXT) 0", line)
            if not match:
                continue
            name = match[1]
            if name == "U0TREE.TXT" and u0_boot and tag != u0_boot:
                continue
            rec["tree_reads"].append(name)
    if definition.get("uas_fixture"):
        rec["uas_fixture"] = definition["uas_fixture"]
    # Issue 0089's legs: judged for their own outcomes, as the runner judges them.
    for key in ("streams_off", "force_rollback_fail", "force_uas_fail"):
        if definition.get(key):
            rec[key] = True
    rec["boots"] = {tag: {"actions": [name for name in ("attach", "replug")
                                       if f"{tag}: QMP {name} completed" in host_lines]}
                    for tag in ("final", "late-pnp")}
    rec["tree_eject_reading"] = True
    rec["tree_screenshots"] = []
    final_markers = markers("final")
    for role in ("disk", "device"):
        path = root / "screens" / f"final-tree-{role}.png"
        if (f"X98 tree-{role}" in final_markers and f"final: tree-{role} screenshot retained" in host_lines
                and path.is_file()):
            image = path.read_bytes()
            if image.startswith(PNG_SIGNATURE) and image.endswith(PNG_END):
                rec["tree_screenshots"].append(role)
    rec["finish"] = {}
    for index in range(1, 6):
        tag = f"F{index}"
        if not any(re.fullmatch(r"X98 done [0-9a-f]+-" + tag, line) for line in markers(tag)):
            break
        rec["finish"] = {"boot": tag, "trigger": engine.gate_trigger(text(tag + "REG.TXT"))}
    trace = root / "logs" / "final-uas.log"
    if trace.is_file():
        rec["uas_trace"] = next((line for line in read_text(trace).splitlines()
                                 if "usb_uas_command " in line), None)
    challenge = root / "challenge.bin"
    rec["random_sha256"] = file_sha(challenge) if valid_challenge(challenge) else None
    # Offline gate judging needs the challenge and both independent readbacks.
    rec["disk_sha256"] = {}
    rec["readback_sha256"] = {}
    for name in ("P0U.BIN", "P0B.BIN", "A1U.BIN", "A1B.BIN"):
        path = root / "logs" / name
        if path.is_file():
            rec["readback_sha256"][name] = file_sha(path)
        physical = root / (name + ".disk")
        if physical.is_file():
            rec["disk_sha256"][name] = file_sha(physical)

    def log(name):
        return text(name) if LOG_NAME.fullmatch(name) else ""

    checks = engine.gate_checks(rec, log)
    if evidence is not None:
        evidence.update(checks)
    return read_checks(checks)


def shutdown_evidence_error(root, receipt):
    def nonempty(path):
        return path.is_file() and path.stat().st_size > 0

    for tag, boot in (receipt.get("boots") or {}).items():
        if "shutdown_failure" not in boot:
            continue
        if is_cold_stop(tag, boot):
            # Before any RDC file is installed: recorded, not a failure of this package.
            continue
        failure = boot["shutdown_failure"]
        reason = f"{tag}: Windows did not shut down cleanly"
        if not re.fullmatch(r"[A-Za-z0-9-]+", tag) or not isinstance(failure, dict):
            return f"{reason} (invalid shutdown receipt)"
        tails = failure.get("tails", {})
        channels = ("serial", "debugcon")
        if not isinstance(tails, dict) or tails.keys() - set(channels):
            return f"{reason} (invalid shutdown tails receipt)"
        for channel in channels:
            name = f"{tag}-shutdown-{channel}-tail.log"
            if channel in tails or nonempty(root / f"{channel}-{tag}.log"):
                if tails.get(channel) != name or not nonempty(root / "logs" / name):
                    return f"{reason} (missing or invalid shutdown artifact logs/{name})"
        if not tails:
            return f"{reason} (missing shutdown tails)"
        if failure.get("qemu_exit") is None or "screen" in failure:
            name = f"{tag}-shutdown-failed.png"
            path = root / "screens" / name
            image = path.read_bytes() if failure.get("screen") == name and path.is_file() else b""
            if not image.startswith(PNG_SIGNATURE) or not image.endswith(PNG_END):
                return f"{reason} (missing or invalid shutdown artifact screens/{name})"


def single_run_check(original, root):
    """The single-run uninstall's claim (single_run.py): True, False or None (not read)."""
    def text(name):
        path = root / "logs" / name
        return read_text(path) if path.is_file() else ""

    status, _ = single_run.check(original.get("single"), original, text,
                                 lambda name: (root / "screens" / name).is_file())
    return status


def judge_leg(leg, evidence_dir, candidate_sha256, previous_sha256):
    root = Path(evidence_dir)
    checks = dict.fromkeys(leg["required_checks"])
    try:
        result = json.loads((root / "result.json").read_text(encoding="utf-8-sig"))
        name = leg["id"].removeprefix("x98-")
        if result.get("leg") == leg["id"] and result.get("schema") == 1:
            if result.get("candidate_sha256") != candidate_sha256:
                raise ValueError("xHCI98 result names a different candidate")
            code = result.get("steps", {}).get("standalone_exit")
            if result["checks"].get("standalone-exit") is False:
                checks["standalone-exit"] = False
            receipt = root / "x98-result.json"
            if result.get("rig_error") and not receipt.is_file():
                if standalone_failed(code, None):
                    checks["standalone-exit"] = False
                return verdict(leg, checks, [], result["rig_error"])
            original = json.loads(receipt.read_text(encoding="utf-8-sig"))
        elif result.get("leg") == name:
            # Standalone readings can also be replayed against their package.
            original = result
            code = {"FAIL": 2, "INCOMPLETE": 4, "RIG": 1}.get(original.get("verdict"))
            result = dict(original, checks=read_checks(original["checks"]))
            if result.get("candidate_sha256", candidate_sha256) != candidate_sha256:
                raise ValueError("xHCI98 result names a different candidate")
        else:
            raise ValueError("xHCI98 evidence belongs to a different leg")
        definition = json.loads((HERE / "x98" / "legs.json").read_text(encoding="ascii"))[name]
        if original.get("leg") != name:
            raise ValueError("standalone xHCI98 evidence belongs to a different leg")
        if standalone_failed(code, original):
            checks["standalone-exit"] = False
        with Package(candidate_archive(root, candidate_sha256, leg["id"])) as package:
            if (digest(package.manifest) != original.get("package_manifest_sha256") or
                    digest(package.read("setup.exe")) != original.get("setup_exe_sha256")):
                raise ValueError("xHCI98 run used a different package manifest or Setup")
        fixture_error = original.get("uas_fixture_error")
        engine = evaluator()
        if not hasattr(engine, "gate_checks"):
            raise ValueError("installer evaluator lacks the xHCI98 gate checks")
        evidence = {}
        checks.update(reading(root, definition, engine, evidence))
        if definition.get("force_rollback_fail") or definition.get("streams_off"):
            # Issue 0089's legs are decided by their own checks only (FORCE_RB_CHECKS,
            # STREAMS_OFF_UNJUDGED in legs_x98.py), as the runner decides them.
            checks = {name: checks.get(name) for name in leg["required_checks"]}
        if definition.get("single"):
            checks["single-run"] = single_run_check(original, root)
        reported = read_checks(original["checks"])
        if fixture_error:
            for key, value in reported.items():
                if checks.get(key) is None:
                    checks[key] = value
            detail = evidence.get("uninstall", {}).get("evidence", "")
            if not detail or "\n" not in detail:
                detail = original["checks"].get("uninstall", {}).get("evidence") or detail
            # A failed fixture invalidates product failures derived from this run.
            # Retain those readings without having the gate count them as failures.
            admissible = {name: None if value is False else value for name, value in checks.items()}
            outcome = verdict(leg, admissible, [], fixture_error)
            outcome["observed_checks"] = checks
            if detail:
                outcome["reason"] += "\n" + detail
            return outcome
        error = premise_error(leg, checks)
        check_reported_failures(result, checks)
        # A failed replay still takes precedence over an unread runner check.
        if checks.get("tree-eject") is True and reported.get("tree-eject") is None:
            checks["tree-eject"] = None
        flakes = result.get("flakes", [])
        if flakes:
            raise ValueError("xHCI98 evaluator does not record shutdown flake evidence")
        rig_error = (shutdown_evidence_error(root, original) or result.get("rig_error")
                     or rig_health_error(original))
        if not rig_error and definition["guest"] == "me":
            rig_error = me_bot_control_error(root)
        if code == 1:
            rig_error = rig_error or "x98leg.ps1 exit 1"
        outcome = verdict(leg, checks, [], rig_error or error)
        if checks.get("uninstall") is False and "uninstall" in evidence:
            outcome["reason"] += "\n" + evidence["uninstall"]["evidence"]
        return outcome
    except (OSError, KeyError, ValueError, TypeError, AttributeError, zipfile.BadZipFile) as exc:
        return verdict(leg, checks, [], str(exc).splitlines()[0])
