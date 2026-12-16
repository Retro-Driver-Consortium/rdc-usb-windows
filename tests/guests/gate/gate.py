"""Plan, submit and judge the guest release gates."""
import argparse
from contextlib import contextmanager
import hashlib
import importlib.util
import json
import math
from pathlib import Path, PureWindowsPath
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

GUESTS = Path(__file__).resolve().parents[1]
if str(GUESTS) not in sys.path:
    sys.path.insert(0, str(GUESTS))
from rigcore import rerun

EXIT = {"PASS": 0, "FAIL": 1, "INCOMPLETE": 2}
ACTIVE = ("inbox", "deferred", "running")
FINISHED = ("done", "failed")
HEX = re.compile(r"[a-fA-F0-9]{64}")
QUEUE_NAME = re.compile(r"[a-zA-Z0-9][a-zA-Z0-9_-]{0,39}")


class GateError(ValueError):
    pass


class Parser(argparse.ArgumentParser):
    def error(self, message):
        self.exit(3, f"{self.prog}: error: {message}\n")


def require(condition, message):
    if not condition:
        raise GateError(message)


def read_json(path):
    with path.open(encoding="utf-8-sig") as stream:
        return json.load(stream)


def write_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(
        mode="w", encoding="ascii", dir=path.parent, delete=False
    ) as stream:
        temp = Path(stream.name)
        try:
            json.dump(value, stream, indent=2, allow_nan=False)
            stream.write("\n")
            stream.close()
            temp.replace(path)
        finally:
            temp.unlink(missing_ok=True)


def suite_module(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    # Judges may import siblings, including helpers next to an included judge.
    original_path = sys.path[:]
    sys.path[:0] = [str(path.parent), str(path.parent.parent)]
    sys.modules[name] = module
    try:
        spec.loader.exec_module(module)
    except Exception:
        del sys.modules[name]
        raise
    finally:
        sys.path[:] = original_path
    return module


q = suite_module(Path(__file__).resolve().parents[1] / "qemuguest.py", "_gate_qemuguest")
PLACEMENTS = tuple(q.placement_policy()["accelerators"])


def strings(value):
    return isinstance(value, list) and all(isinstance(item, str) for item in value)


def relative(root, value):
    require(isinstance(value, str) and value, "expected a relative path")
    path = PureWindowsPath(value)
    require(not path.anchor and ".." not in path.parts and path.parts,
            f"invalid relative path: {value}")
    target = root.joinpath(*path.parts)
    require(target.resolve().is_relative_to(root.resolve()), f"path escapes {root}: {value}")
    return target


def validate_placement(leg, placement, site=None):
    require(placement in PLACEMENTS, f'{leg["id"]}: invalid placement {placement}')
    if placement == "box2":
        require(leg["kind"] == "windows", f'{leg["id"]}: box2 requires a Windows guest')
    q.placement_accel(placement, leg["os"], leg["id"], site)


def load_suite(suite_dir):
    hook = suite_dir / "suite_load.py"
    suite = (suite_module(hook, "_gate_suite_loader").load_suite(suite_dir)
             if hook.is_file() else read_json(suite_dir / "suite.json"))
    require(isinstance(suite, dict) and type(suite.get("schema")) is int
            and suite["schema"] == 1 and suite.get("suite") in ("stress", "upgrade", "install"),
            "suite must name stress, upgrade or install and use schema 1")
    flakes = suite.get("flakes")
    require(isinstance(flakes, dict) and all(isinstance(v, str) for v in flakes.values()),
            "flakes must map names to descriptions")
    shared = suite.get("shared", [])
    require(strings(shared), "shared must be a list of paths")
    for entry in shared:
        require(relative(suite_dir.parent, entry).exists(), f"missing shared path: {entry}")
    legs = suite.get("legs")
    require(isinstance(legs, list) and legs, "suite must have legs")
    ids = set()
    for leg in legs:
        require(isinstance(leg, dict), "each leg must be an object")
        lid = leg.get("id")
        require(isinstance(lid, str) and re.fullmatch(r"[a-z0-9-]+", lid),
                f"invalid leg id: {lid}")
        require(lid not in ids, f"duplicate leg id: {lid}")
        ids.add(lid)
        require(type(leg.get("required")) is bool, f"{lid}: required must be boolean")
        checks = leg.get("required_checks", [])
        require(strings(checks) and all(checks)
                and (checks or not leg["required"] or leg.get("placeholder") is True),
                f"{lid}: required_checks must name checks for a required runnable leg")
        allowed = leg.get("allowed_flakes", [])
        require(strings(allowed) and all(flake in flakes for flake in allowed),
                f"{lid}: unknown allowed flake")
        needs = leg.get("needs", ["candidate"])
        require(strings(needs) and set(needs) in ({"candidate"}, {"candidate", "previous"}),
                f"{lid}: invalid needs")
        require(type(leg.get("explicit_only", False)) is bool, f"{lid}: invalid explicit_only")
        require(type(leg.get("when_previous", False)) is bool
                and (not leg.get("when_previous") or "previous" in needs),
                f"{lid}: when_previous requires a previous input")
        require(type(leg.get("placeholder", False)) is bool, f"{lid}: invalid placeholder")
        if leg.get("placeholder"):
            require(isinstance(leg.get("reason"), str) and leg["reason"].strip(),
                    f"{lid}: a placeholder needs a reason")
            continue
        for field in ("os", "controller", "note"):
            require(isinstance(leg.get(field), str), f"{lid}: missing or invalid {field}")
        require(leg.get("kind") in ("windows", "dos"), f"{lid}: invalid kind")
        validate_placement(leg, leg.get("machine"))
        minutes = leg.get("max_minutes")
        require(type(minutes) in (int, float) and 0 < minutes <= 1440,
                f"{lid}: invalid max_minutes")
        for field in ("args", "bases"):
            require(strings(leg.get(field)), f"{lid}: {field} must be a list of strings")
        require(relative(suite_dir, leg.get("wrapper")).is_file(), f"{lid}: missing wrapper")
        relative(suite_dir, leg.get("judge", "judge.py"))
    by_id = {leg["id"]: leg for leg in legs}
    for leg in legs:
        if "placement_from" in leg:
            source = leg["placement_from"]
            require(isinstance(source, str) and source in by_id, f'{leg["id"]}: unknown placement source')
            base = by_id[source]
            require(not base.get("placeholder") and "placement_from" not in base
                    and all(leg.get(key) == base.get(key) for key in ("os", "kind", "machine")),
                    f'{leg["id"]}: incompatible placement source {source}')
    return suite


def hash_stream(stream):
    digest = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        digest.update(block)
    return digest.hexdigest()


def hash_file(path):
    with path.open("rb") as stream:
        return hash_stream(stream)


def folder_files(root):
    return sorted((path.relative_to(root).as_posix(), path)
                  for path in root.rglob("*") if path.is_file())


def listing_hash(entries, payload=False):
    digest = hashlib.sha256()
    for name, sha256 in sorted(entries):
        line = f"{sha256}  {name}\r\n" if payload else f"{name}\0{sha256}\n"
        digest.update(line.encode("utf-8"))
    return digest.hexdigest()


def zip_listing(path):
    with zipfile.ZipFile(path) as archive:
        for member in archive.infolist():
            if not member.is_dir():
                with archive.open(member) as stream:
                    yield member.filename, hash_stream(stream)


def input_record(value, folder_allowed=False):
    path = Path(value).resolve()
    if folder_allowed and path.is_dir():
        digest = listing_hash((name, hash_file(file)) for name, file in folder_files(path))
    else:
        require(path.is_file() and zipfile.is_zipfile(path), f"expected a ZIP file: {path}")
        digest = hash_file(path)
    return {"path": str(path), "sha256": digest, **({"folder": True} if path.is_dir() else {})}


def inputs(args, legs):
    require(args.candidate, "--candidate is required")
    require(args.previous or not any("previous" in leg.get("needs", []) for leg in legs),
            "--previous is required for the selected legs")
    candidate_path = Path(args.candidate).resolve()
    payload = args.unsigned_payload
    if args.mode in ("submit", "run"):
        require(args.candidate_commit, "--candidate-commit is required")
        require(payload or candidate_path.is_dir(),
                "--unsigned-payload is required for a candidate ZIP")
        payload = payload or candidate_path
    require(not candidate_path.is_dir() or not args.out.is_relative_to(candidate_path),
            "--out must be outside the candidate folder")
    candidate = input_record(candidate_path, folder_allowed=True)
    previous = input_record(args.previous) if args.previous else None
    if args.candidate_commit:
        require(re.fullmatch(r"[a-fA-F0-9]{40}", args.candidate_commit),
                "--candidate-commit must be a 40-hex Windows commit")
        candidate["commit"] = args.candidate_commit.lower()
    if payload:
        path = Path(payload)
        if path.is_dir():
            entries = ((name, hash_file(file)) for name, file in folder_files(path))
        else:
            entries = zip_listing(path)
        candidate["payload_sha256"] = listing_hash(
            ((name, digest) for name, digest in entries if name.upper() != "SHA256.TXT"),
            payload=True)
    return {"candidate": candidate, "previous": previous}


def selected_legs(suite, arg, previous=None):
    if arg is None:
        return [leg for leg in suite["legs"] if not leg.get("explicit_only")
                and (previous or not leg.get("when_previous"))]
    ids = arg.split(",")
    known = {leg["id"] for leg in suite["legs"]}
    require(len(set(ids)) == len(ids) and set(ids) <= known,
            "--legs must list distinct, known leg ids")
    return [leg for leg in suite["legs"] if leg["id"] in ids]


def parse_placements(value):
    overrides = {}
    for pair in value.split(","):
        leg, separator, placement = pair.partition("=")
        if not separator or not leg or placement not in PLACEMENTS:
            raise argparse.ArgumentTypeError(f"expected LEG=PLACEMENT ({', '.join(PLACEMENTS)}): {pair}")
        if leg in overrides:
            raise argparse.ArgumentTypeError(f"duplicate placement override for {leg}")
        overrides[leg] = placement
    return overrides


def stage_tool(value):
    key, separator, path = value.partition("=")
    if not separator or not QUEUE_NAME.fullmatch(key) or not Path(path).is_file():
        raise argparse.ArgumentTypeError("expected TOOL=PATH to an existing file")
    return key, str(Path(path).resolve())


def site_configs(path):
    site = read_json(path)
    require(isinstance(site, dict), "site must be a JSON object")
    configs = site.get("machines", site)
    require(isinstance(configs, dict), "site machines must be an object")
    return configs


def make_plan(suite, args, configs=None):
    legs = selected_legs(suite, args.legs, args.previous)
    selected = {leg["id"]: leg for leg in legs}
    sources = {leg.get("placement_from") for leg in legs}
    for lid in args.place:
        require(lid in selected or lid in sources, f"--place: {lid} is not a selected leg or placement source")
        require(not selected.get(lid, {}).get("placeholder"), f"--place: {lid} is a placeholder")
    fallback = (configs is not None and configs.get("remote-tcg") is None
                and isinstance(configs.get("box2"), dict))
    tcg_only = q.placement_policy()["tcg_only_guests"]
    for i, leg in enumerate(legs):
        if leg.get("placeholder"):
            continue
        lid = leg["id"]
        override = args.place.get(lid, args.place.get(leg.get("placement_from")))
        placement = override or leg["machine"]
        if (fallback and override is None and placement == "remote-tcg"
                and leg["kind"] == "windows" and leg["os"] in tcg_only):
            placement = "box2"
        config = configs.get(placement) if configs is not None else None
        validate_placement(leg, placement, config if isinstance(config, dict) else None)
        if placement != leg["machine"]:
            legs[i] = dict(leg, machine=placement)
    plan = {"schema": 1, "suite": suite["suite"], "round": getattr(args, "round", None),
            **inputs(args, legs), "legs": legs}
    write_json(args.out / "plan.json", plan)
    for leg in legs:
        target = leg["reason"] if leg.get("placeholder") else leg["machine"]
        print(f'{leg["id"]} {"required" if leg["required"] else "optional"} {target}')
    return plan


def queue_command(queue, *args):
    return [sys.executable, "-B", str(queue / "submit.py"), *args]


def queue_ready(queue):
    require((queue / "submit.py").is_file(), f"queue not reachable: {queue}")


def checked(command):
    result = subprocess.run(command, capture_output=True, text=True, errors="replace")
    require(result.returncode == 0,
            (result.stdout + result.stderr).strip() or f"command exited {result.returncode}")
    return result.stdout


def unused_round(queue, name):
    summary = checked(queue_command(queue, "--show-round", name))
    require(re.search(rf"^0 jobs in round {re.escape(name)}\s*$", summary, re.MULTILINE),
            f"queue already knows round {name} or returned no round summary")


def transfer(template, source, destination):
    if isinstance(template, str):
        # Split before substitution to preserve spaces in path arguments.
        lexer = shlex.shlex(template, posix=True)
        lexer.whitespace_split = True
        lexer.escape = lexer.commenters = ""
        template = list(lexer)
    require(strings(template) and template, "transfer command must be a command line or argv list")
    require(all(any(token in arg for arg in template) for token in ("{src}", "{dst}")),
            "transfer command must include {src} and {dst}")
    checked([arg.replace("{src}", str(source)).replace("{dst}", str(destination))
             for arg in template])


def copy_source(source, destination):
    if source.is_dir():
        shutil.copytree(source, destination, ignore=shutil.ignore_patterns("__pycache__", "*.pyc", ".git"))
    else:
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)


def stage_suite_sources(suite_dir, suite, stage):
    copy_source(suite_dir, stage / "suite")
    (stage / "guests").mkdir()
    for entry in suite.get("shared", []):
        source = relative(suite_dir.parent, entry)
        copy_source(source, relative(stage / "guests", entry))


def stage_inputs(stage, plan):
    folder = stage / "inputs"
    folder.mkdir()
    staged = {"schema": 1}
    for name in ("candidate", "previous"):
        record = plan[name]
        staged[name] = None
        if record is None:
            continue
        source = Path(record["path"])
        destination = folder / (name + ".zip")
        if source.is_dir():
            with zipfile.ZipFile(destination, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                for rel, path in folder_files(source):
                    with path.open("rb") as src, archive.open(rel, "w", force_zip64=True) as dst:
                        shutil.copyfileobj(src, dst)
            require(listing_hash(zip_listing(destination)) == record["sha256"],
                    f"{name} folder hash changed while staging")
        else:
            shutil.copy2(source, destination)
            require(hash_file(destination) == record["sha256"],
                    f"{name} ZIP hash changed while staging")
        zip_sha = hash_file(destination) if source.is_dir() else record["sha256"]
        staged[name] = {**record, "zip_sha256": zip_sha, "file": destination.name}
    for name in ("candidate", "previous"):
        staged[name + "_sha256"] = staged[name]["zip_sha256"] if staged[name] else None
    write_json(folder / "inputs.json", staged)
    return staged["candidate_sha256"]


def stage_machine(suite_dir, suite, args, plan, machine, config):
    require(isinstance(config, dict), f"site has no settings for {machine}")
    for field in ("stage_root", "python", "qemu", "bases"):
        require(isinstance(config.get(field), str) and config[field],
                f"{machine}: site needs {field}")
    queue_machine = config.get("queue_machine")
    require(isinstance(queue_machine, str) and QUEUE_NAME.fullmatch(queue_machine),
            f"{machine}: site needs a valid queue_machine")
    if machine == "local":
        stage = Path(config["stage_root"]).resolve() / args.round
        stage_path = stage.as_posix()
    else:
        require(config.get("stage_command") and config.get("fetch_command"),
                f"{machine} needs stage_command and fetch_command")
        stage = args.out / f"stage-{machine}" / args.round
        stage_path = (PureWindowsPath(config["stage_root"]) / args.round).as_posix()
    require(not stage.is_relative_to(suite_dir), "stage must be outside the suite folder")
    candidate = Path(plan["candidate"]["path"])
    require(not candidate.is_dir() or not stage.is_relative_to(candidate),
            "stage must be outside the candidate folder")
    try:
        stage.mkdir(parents=True)
    except FileExistsError as exc:
        raise GateError(f"stage already exists: {stage}. Use a new round name.") from exc
    stage_suite_sources(suite_dir, suite, stage)
    zip_sha = stage_inputs(stage, plan)
    (stage / "runs").mkdir()
    site = {key: value for key, value in config.items()
            if key not in ("stage_command", "fetch_command", "stage_tools", "placement_overrides")}
    site["placement"] = machine
    defaults = {leg["id"]: leg.get("machine") for leg in suite["legs"]}
    overrides = [leg["id"] for leg in plan["legs"] if leg.get("machine") == machine
                 and (leg["id"] in args.place or defaults[leg["id"]] != machine)]
    if overrides:
        site["placement_overrides"] = overrides
    stage_tools = {**config.get("stage_tools", {}), **dict(args.stage_tool)}
    for key, value in stage_tools.items():
        source = Path(value).resolve(strict=True)
        destination = relative(stage, f"tools/{key}/{source.name}")
        copy_source(source, destination)
        site.setdefault("tools", {})[key] = f"{stage_path}/{destination.relative_to(stage).as_posix()}"
    write_json(stage / "site.json", site)
    if machine != "local":
        transfer(config["stage_command"], stage, stage_path)
    return {"path": stage_path, "local_path": str(stage), "candidate_zip_sha256": zip_sha,
            "fetch_command": config.get("fetch_command"), "queue_machine": queue_machine}


@contextmanager
def submission_lock(path):
    try:
        path.mkdir()
    except FileExistsError as exc:
        raise GateError(f"submission lock already exists: {path}. "
                        "Use a fresh output directory and round name.") from exc
    try:
        yield
    finally:
        path.rmdir()


def reserve_round(suite_dir, config, args, plan):
    require(isinstance(config, dict), "site has no settings for local")
    stage_root = config.get("stage_root")
    require(isinstance(stage_root, str) and stage_root, "local: site needs stage_root")
    marker = Path(stage_root).resolve() / f"{args.round}.lock"
    require(not marker.is_relative_to(suite_dir), "stage must be outside the suite folder")
    candidate = Path(plan["candidate"]["path"])
    require(not candidate.is_dir() or not marker.is_relative_to(candidate),
            "stage must be outside the candidate folder")
    marker.parent.mkdir(parents=True, exist_ok=True)
    try:
        with marker.open("x", encoding="utf-8") as stream:
            stream.write(str(args.out))
    except FileExistsError as exc:
        raise GateError(f"round marker already exists: {marker}. Use a new round name.") from exc


def submit(suite_dir, suite, args, guard=None):
    queue_ready(args.queue)
    require(QUEUE_NAME.fullmatch(args.round), "invalid round name")
    require(QUEUE_NAME.fullmatch(args.owner), "invalid owner name")
    args.out.mkdir(parents=True, exist_ok=True)
    receipt_path = args.out / "submitted.json"
    with submission_lock(args.out / ".submit.lock"):
        require(not receipt_path.exists(), f"{receipt_path} already exists")
        unused_round(args.queue, args.round)
        configs = site_configs(args.site)
        plan = make_plan(suite, args, configs)
        runnable = [leg for leg in plan["legs"] if not leg.get("placeholder")]
        for leg in runnable:
            path = relative(suite_dir, leg.get("judge", "judge.py"))
            require(path.is_file(), f'{leg["id"]}: missing judge: {path}')
        reserve_round(suite_dir, configs.get("local"), args, plan)
        stages = {machine: stage_machine(suite_dir, suite, args, plan, machine,
                                         configs.get(machine))
                  for machine in sorted({leg["machine"] for leg in runnable})}
        zip_hashes = {stage["candidate_zip_sha256"] for stage in stages.values()}
        require(len(zip_hashes) <= 1, "staged candidate ZIP hashes differ across machines")
        if zip_hashes and Path(plan["candidate"]["path"]).is_dir():
            plan["candidate"]["zip_sha256"] = zip_hashes.pop()
        if guard is not None:
            guard(plan)
        jobs = []
        submitted = {}
        for leg in runnable:
            lid, machine = leg["id"], leg["machine"]
            stage = stages[machine]
            # guestq's round API adds the owner component, and retains bases.
            jid = f"{args.round}.{args.owner}.{lid}"
            jobs.append({**{key: leg[key] for key in ("kind", "max_minutes",
                                                      "bases", "note", "args")},
                         "id": jid, "machine": stage["queue_machine"], "owner": args.owner, "guests": 1, "priority": args.priority,
                         "release_blocking": args.release_blocking,
                         "command": f'{stage["path"]}/suite/{leg["wrapper"].replace(chr(92), "/")}'})
            submitted[lid] = {"id": jid, "machine": machine, "stage": stage}
        if jobs:
            batch = args.out / "GUESTJOBS.txt"
            batch.write_text("".join(f"GUESTQ {json.dumps(job)}\n" for job in jobs), encoding="ascii")
            command = queue_command(args.queue, "--round", args.round, "--from", str(batch))
            print(checked([*command, "--dry-run"]).strip())
        unused_round(args.queue, args.round)
        receipt = {**plan, "jobs": submitted}
        # Keep the receipt if the queue stops after writing only part of the batch.
        write_json(receipt_path, receipt)
        if jobs:
            print(checked(command).strip())
        return receipt


def job_state(queue, jid):
    # A dispatcher move can occur while reading the active folders.
    for folder in (*FINISHED, *ACTIVE, *FINISHED):
        try:
            record = read_json(queue / folder / (jid + ".json"))
        except FileNotFoundError:
            continue
        result = record.get("result", {})
        return result.get("state", folder), result.get("exit")
    return "missing", None


def fetch_evidence(job, destination, exit_code):
    stage, jid = job["stage"], job["id"]
    root = f'{stage["path"]}/runs/{jid}'
    destination.parent.mkdir(parents=True, exist_ok=True)
    log_name = jid + ".log"
    with tempfile.TemporaryDirectory(dir=destination.parent) as temporary:
        work = Path(temporary)
        if not destination.is_dir():
            evidence = work / "evidence"
            if job["machine"] == "local":
                shutil.copytree(root, evidence)
            else:
                transfer(stage["fetch_command"], root, evidence)
            evidence.rename(destination)
        log = destination / log_name
        if not log.is_file():
            staged_log = work / log_name
            if job["machine"] == "local":
                shutil.copy2(root + ".log", staged_log)
            else:
                transfer(stage["fetch_command"], root + ".log", staged_log)
            staged_log.rename(log)
    with log.open("rb") as stream:
        stream.seek(max(0, log.stat().st_size - 65536))
        tail = stream.read()
    endings = re.findall(rb"^exit (-?\d+); end \d{2}:\d{2}:\d{2}; seconds \d+\r?$",
                        tail, re.MULTILINE)
    require(endings, "wrapper log has no end line")
    require(int(endings[-1]) == exit_code, "wrapper log exit differs from queue exit")


def incomplete(reason):
    return {"verdict": "INCOMPLETE", "checks": {}, "flakes": [], "reason": reason}


def queue_problem(queued):
    if not queued:
        return None
    state, exit_code = queued["queue_state"], queued["exit"]
    if state not in FINISHED or exit_code not in (0, 1) or (state == "failed" and exit_code == 0):
        return f"queue state {state} / exit {exit_code}"
    return None


def judge_leg(suite_dir, leg, directory, metadata, queued, judges):
    if leg.get("placeholder"):
        return incomplete(leg["reason"])
    if queued:
        state = queued["queue_state"]
        if state in ACTIVE:
            return incomplete("still queued/running")
        if state == "missing":
            return incomplete(f"queue state: {state}")
    problem = queue_problem(queued)
    fetch_error = queued.get("fetch_error")
    if not (directory / "result.json").is_file():
        return incomplete(problem or fetch_error or "missing result.json")
    previous = metadata["previous"] if "previous" in leg.get("needs", []) else None
    candidate = metadata["candidate"]
    if candidate.get("folder") or Path(candidate["path"]).is_dir():
        staged_hash = candidate.get("zip_sha256")
        if not isinstance(staged_hash, str) or not HEX.fullmatch(staged_hash):
            return incomplete("folder candidate has no staged ZIP hash")
    try:
        path = relative(suite_dir, leg.get("judge", "judge.py"))
        if path not in judges:
            judges[path] = suite_module(path, f"_gate_judge_{len(judges)}").judge_leg
        result = judges[path](leg, str(directory), candidate.get("zip_sha256", candidate["sha256"]),
                              previous["sha256"] if previous else None)
        require(isinstance(result, dict) and result.get("verdict") in (*EXIT, "FLAKE-PASS")
                and isinstance(result.get("checks"), dict) and strings(result.get("flakes"))
                and isinstance(result.get("reason"), str), "invalid judge output")
    except (Exception, SystemExit) as exc:
        return incomplete(f"judge error: {type(exc).__name__}: {exc}")
    checks = result["checks"]
    if result["verdict"] != "FAIL":
        for name, value in checks.items():
            if value is False:
                return {**result, "verdict": "FAIL", "reason": f"check failed: {name}"}
    if result["verdict"] in ("PASS", "FLAKE-PASS"):
        for name in leg.get("required_checks", []):
            if checks.get(name) is not True:
                return {**result, "verdict": "INCOMPLETE", "reason": f"check not true: {name}"}
        for flake in result["flakes"]:
            if flake.partition(" ")[0] not in leg.get("allowed_flakes", []):
                return {**result, "verdict": "INCOMPLETE", "reason": f"flake not allowed: {flake}"}
        if result["flakes"]:
            result = {**result, "verdict": "FLAKE-PASS"}
        elif result["verdict"] == "FLAKE-PASS":
            return {**result, "verdict": "INCOMPLETE", "reason": "FLAKE-PASS has no flakes"}
        if queued and queued["exit"] == 1 and not problem:
            problem = "exit contradicts evidence"
        problem = problem or fetch_error
        if problem:
            return {**result, "verdict": "INCOMPLETE", "reason": problem}
    return result


def suite_verdict(legs):
    required = [leg["verdict"] for leg in legs if leg["required"]]
    if "FAIL" in required:
        return "FAIL"
    if not required or any(verdict not in ("PASS", "FLAKE-PASS") for verdict in required):
        return "INCOMPLETE"
    return "PASS"


def write_verdict(suite_dir, suite, out, evidence, metadata):
    require(metadata.get("suite") == suite["suite"] and metadata.get("schema") == 1,
            "input metadata is for a different suite or schema")
    for name in ("candidate", "previous"):
        record = metadata.get(name)
        if name == "previous" and record is None:
            continue
        require(isinstance(record, dict) and isinstance(record.get("path"), str)
                and isinstance(record.get("sha256"), str) and HEX.fullmatch(record["sha256"]),
                f"invalid {name} input metadata")
    legs, judges = [], {}
    selected = {leg["id"]: leg for leg in metadata["legs"]}
    for leg in suite["legs"]:
        lid = leg["id"]
        directory = evidence / lid
        queue_info = metadata.get("queue_states", {}).get(lid, {})
        if lid in selected:
            effective = selected[lid].get("machine")
            if effective is not None and effective != leg.get("machine"):
                leg = dict(leg, machine=effective)
            result = judge_leg(suite_dir, leg, directory, metadata, queue_info, judges)
        else:
            result = incomplete("leg was not selected")
        required = leg["required"] and (metadata["previous"] is not None or not leg.get("when_previous"))
        legs.append({**result, "id": lid, "required": required, "os": leg.get("os"),
                     "controller": leg.get("controller"), "evidence": str(directory),
                     "queue_state": queue_info.get("queue_state"), "exit": queue_info.get("exit")})
    report = {key: metadata[key] for key in ("schema", "suite", "candidate", "previous", "round")}
    return emit_verdict(suite, out, report, legs)


def emit_verdict(suite, out, report, legs, extra=None):
    verdict = suite_verdict(legs)
    counts = {key: sum(leg["verdict"] == value for leg in legs) for key, value in
              (("pass", "PASS"), ("fail", "FAIL"), ("incomplete", "INCOMPLETE"),
               ("flakes", "FLAKE-PASS"))}
    write_json(out / "verdict.json", {**report, "verdict": verdict, "legs": legs, "counts": counts,
                                      **(extra or {})})
    lines = [f'{leg["id"]} {leg["verdict"]} {" ".join(leg["reason"].split())}'.rstrip()
             for leg in legs]
    lines.append(f'{suite["suite"]} {verdict}')
    summary = "\n".join(lines) + "\n"
    (out / "verdict.txt").write_text(summary, encoding="utf-8")
    print(summary, end="")
    return EXIT[verdict]


def collect(suite_dir, suite, args, receipt=None):
    """Collect the round; when it was followed by a rerun round, collect that too and merge."""
    code = collect_round(suite_dir, suite, args, receipt)
    if (args.out / "rerun" / "submitted.json").is_file():
        return merge_rerun(suite_dir, suite, args)
    return code


def collect_round(suite_dir, suite, args, receipt=None):
    queue_ready(args.queue)
    receipt = receipt if receipt is not None else read_json(args.out / "submitted.json")
    require(receipt["suite"] == suite["suite"], "submitted round is for a different suite")
    evidence = args.out / "evidence"
    states = {}
    for lid, job in receipt["jobs"].items():
        directory = relative(evidence, lid)
        state, exit_code = job_state(args.queue, job["id"])
        states[lid] = {"queue_state": state, "exit": exit_code}
        if state not in (*ACTIVE, "missing"):
            try:
                fetch_evidence(job, directory, exit_code)
            except (OSError, ValueError) as exc:
                states[lid]["fetch_error"] = f"evidence unavailable: {exc}"
    metadata = {key: receipt[key] for key in ("schema", "suite", "candidate", "previous", "round", "legs")}
    metadata["jobs"] = {lid: {"stage": {"local_path": job["stage"]["local_path"]}}
                        for lid, job in receipt["jobs"].items() if "local_path" in job["stage"]}
    metadata["queue_states"] = states
    write_json(evidence / "gate-inputs.json", metadata)
    return write_verdict(suite_dir, suite, args.out, evidence, metadata)


def offline_metadata(suite, args):
    sources = (args.evidence / "gate-inputs.json", args.out / "submitted.json",
               args.out / "plan.json")
    for source in sources:
        if source.is_file():
            require(not any((args.candidate, args.previous, args.unsigned_payload,
                             args.candidate_commit)),
                    f"input metadata already exists at {source}")
            metadata = read_json(source)
            candidate = metadata["candidate"]
            if source == args.out / "plan.json" and not Path(candidate["path"]).is_file():
                # Old plans have no input type. A vanished input cannot prove it was a ZIP.
                candidate["folder"] = True
            return metadata
    legs = suite["legs"] if args.previous else selected_legs(suite, None)
    return {"schema": 1, "suite": suite["suite"], "round": None, "legs": legs,
            **inputs(args, legs)}


IDENTITY = ("sha256", "zip_sha256", "commit", "payload_sha256")
RESULT_KEYS = ("schema", "suite", "candidate", "previous", "round")


def same_inputs(first, second, keys=IDENTITY):
    """True when two receipts name the same candidate and previous archives."""
    for name in ("candidate", "previous"):
        one, two = first.get(name), second.get(name)
        if (one is None) != (two is None):
            return False
        if one is not None and any(one.get(key) != two.get(key) for key in keys):
            return False
    return True


def rerun_stalled(suite_dir, suite, args, receipt):
    """Run each leg whose only failure is an ME power-off stall (issue 0074) once more.

    The rerun is a second round, "<round>-r2", of only those legs: new queue jobs, so fresh
    stages and overlays, on the same placements and the same inputs. Both runs stay in the
    leg's record (attempts) and a second stall fails the leg (rigcore.rerun, roadmap task
    11.59). Returns the exit code of the final verdict, or None when no leg qualified."""
    first = read_json(args.out / "verdict.json")
    definitions = {leg["id"]: leg for leg in suite["legs"]}
    stalled = [leg["id"] for leg in first["legs"]
               if leg["id"] in receipt["jobs"] and leg["id"] in definitions
               and rerun.is_stall_only(definitions[leg["id"]], leg, leg["evidence"])]
    if not stalled:
        return None
    second = argparse.Namespace(**vars(args))
    second.out = args.out / "rerun"
    second.round = f"{args.round}-r2"
    second.legs = ",".join(stalled)
    placed = {leg["id"]: leg["machine"] for leg in receipt["legs"] if leg["id"] in stalled}
    second.place = placed
    print(f"gate: power-off stall (issue {rerun.ISSUE}) in {', '.join(stalled)}; rerun round {second.round}")
    try:
        # Before anything is queued: a candidate or previous archive changed since the first
        # round would let the rerun pass for bytes the first round never read.
        planned = inputs(second, [definitions[lid] for lid in stalled])
        require(same_inputs(receipt, planned, ("sha256", "commit", "payload_sha256")),
                "the candidate or previous archive changed since the first round")
        # Checked again on the staged inputs, before the batch is queued.
        receipt2 = submit(suite_dir, suite, second, lambda plan: require(
            same_inputs(receipt, plan), "the rerun round staged other inputs than the first"))
        wait_for_jobs(second, receipt2)
    except (GateError, OSError, ValueError, KeyError) as exc:
        note = " ".join(f"rerun not made: {exc}".split())
        print(f"gate: {note}", file=sys.stderr)
        # A receipt left by a failed submit must not be merged by a later collect.
        left = second.out / "submitted.json"
        if left.is_file():
            left.replace(second.out / "submitted.failed.json")
        legs = [{**leg, "reason": f'{leg["reason"]} ({note})'} if leg["id"] in stalled else leg
                for leg in first["legs"]]
        return emit_verdict(suite, args.out, {key: first[key] for key in RESULT_KEYS}, legs)
    return merge_rerun(suite_dir, suite, args)


def merge_rerun(suite_dir, suite, args):
    """Collect the rerun round kept under <out>/rerun and merge it into the first verdict.

    The first round's verdict is the one collect just wrote from the first receipt; the
    merged verdict replaces it, so collecting again gives the same merged verdict."""
    receipt = read_json(args.out / "submitted.json")
    first = read_json(args.out / "verdict.json")
    second = argparse.Namespace(**vars(args))
    second.out = args.out / "rerun"
    receipt2 = read_json(second.out / "submitted.json")
    definitions = {leg["id"]: leg for leg in suite["legs"]}
    if (receipt2.get("round") != f"{receipt.get('round')}-r2" or receipt2.get("suite") != receipt["suite"]
            or not set(receipt2["jobs"]) <= set(receipt["jobs"])):
        raise GateError("the rerun receipt does not belong to this round")
    if not same_inputs(receipt, receipt2):
        note = "rerun not used: it staged other inputs than the first round"
        print(f"gate: {note}", file=sys.stderr)
        legs = [{**leg, "reason": f'{leg["reason"]} ({note})'} if leg["id"] in receipt2["jobs"] else leg
                for leg in first["legs"]]
        return emit_verdict(suite, args.out, {key: first[key] for key in RESULT_KEYS}, legs)
    collect_round(suite_dir, suite, second, receipt2)
    again = {leg["id"]: leg for leg in read_json(second.out / "verdict.json")["legs"]}
    legs = []
    for leg in first["legs"]:
        # The first run is judged again from its evidence: it must still be a stall and nothing else.
        if leg["id"] in receipt2["jobs"] and rerun.is_stall_only(
                definitions[leg["id"]], leg, leg["evidence"]):
            result = again[leg["id"]]
            stall = rerun.is_stall_only(definitions[leg["id"]], result, result["evidence"])
            merged = rerun.merge(leg, result, True, stall)
            leg = {**leg, **merged, "id": leg["id"], "required": leg["required"],
                   "first_evidence": leg["evidence"]}
        legs.append(leg)
    print("gate: final verdict after the rerun")
    return emit_verdict(suite, args.out, {key: first[key] for key in RESULT_KEYS}, legs,
                        {"reruns": {lid: receipt2["round"] for lid in receipt2["jobs"]}})


def wait_for_jobs(args, receipt):
    deadline = time.monotonic() + args.max_hours * 3600
    while any(job_state(args.queue, job["id"])[0] in (*ACTIVE, "missing")
              for job in receipt["jobs"].values()):
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        time.sleep(min(60, remaining))


def parser():
    command = Parser()
    modes = command.add_subparsers(dest="mode", required=True)
    for mode in ("plan", "submit", "collect", "judge", "run"):
        options = modes.add_parser(mode)
        options.add_argument("--out", type=lambda value: Path(value).resolve(), required=True)
        if mode != "collect":
            options.add_argument("--candidate", required=mode != "judge")
            options.add_argument("--previous")
            options.add_argument("--candidate-commit")
            options.add_argument("--unsigned-payload")
        if mode in ("plan", "submit", "run"):
            options.add_argument("--legs")
            options.add_argument("--place", type=parse_placements, default={},
                                 metavar="LEG=PLACEMENT[,LEG=PLACEMENT]")
        if mode == "plan":
            options.add_argument("--site", type=Path)
        if mode in ("submit", "collect", "run"):
            options.add_argument("--queue", type=lambda value: Path(value).resolve(), required=True)
        if mode in ("submit", "run"):
            options.add_argument("--stage-tool", type=stage_tool, action="append", default=[],
                                 metavar="TOOL=PATH", help="Stage a local tool on each selected machine")
            options.add_argument("--site", type=Path, required=True)
            options.add_argument("--round", required=True)
            options.add_argument("--owner", default="relgates")
            options.add_argument("--priority", type=int, default=5)
            options.add_argument("--release-blocking", action="store_true")
        if mode == "run":
            options.add_argument("--max-hours", type=float, default=12)
            options.add_argument("--no-rerun", dest="rerun", action="store_false",
                                 help="do not rerun a leg once after an ME power-off stall (issue 0074)")
        if mode == "judge":
            options.add_argument("--evidence", type=lambda value: Path(value).resolve(), required=True)
    return command


def main(suite_dir, argv):
    """Suite entry points pass their directory and sys.argv[1:]."""
    try:
        try:
            args = parser().parse_args(argv)
        except SystemExit as exc:
            return exc.code
        suite_dir = Path(suite_dir).resolve()
        suite = load_suite(suite_dir)
        if args.mode == "plan":
            make_plan(suite, args, site_configs(args.site) if args.site is not None else None)
        elif args.mode == "judge":
            metadata = offline_metadata(suite, args)
            return write_verdict(suite_dir, suite, args.out, args.evidence, metadata)
        elif args.mode == "collect":
            return collect(suite_dir, suite, args)
        else:
            if args.mode == "run":
                require(math.isfinite(args.max_hours) and args.max_hours >= 0,
                        "--max-hours must be finite and non-negative")
            receipt = submit(suite_dir, suite, args)
            if args.mode == "run":
                wait_for_jobs(args, receipt)
                code = collect(suite_dir, suite, args, receipt)
                if args.rerun:
                    final = rerun_stalled(suite_dir, suite, args, receipt)
                    return code if final is None else final
                return code
    except BaseException as exc:
        message = " ".join(str(exc).split())
        print(f"gate: {type(exc).__name__}: {message}".rstrip(), file=sys.stderr)
        return 3
    return 0


if __name__ == "__main__":
    entry = Parser()
    entry.add_argument("suite", choices=("stress", "upgrade", "install"))
    entry.add_argument("arguments", nargs=argparse.REMAINDER)
    parsed = entry.parse_args()
    sys.exit(main(Path(__file__).resolve().parents[1] / parsed.suite, parsed.arguments))
