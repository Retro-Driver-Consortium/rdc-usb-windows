"""Non-signing stages of release-cut.ps1."""

import argparse
from contextlib import contextmanager
from datetime import date
from functools import partial
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
BUILD = runpy.run_path(str(HERE / "build-release.py"))
PACK = runpy.run_path(str(HERE / "repack-release.py"))
PS = BUILD["powershell"]
RUN = BUILD["run_logged"]
HEX40 = re.compile(r"[0-9a-fA-F]{40}")
HEX64 = re.compile(r"[0-9a-fA-F]{64}")
PIN_FILES = {"core": "core", "ehci": "ehci/core", "function": "class"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def git(root, *args, env=None):
    return subprocess.check_output(["git", "-C", root, *args], env=env).decode("utf-8").strip()


def resolve_candidate(root, tag, commit, dry_run, signing):
    require(not (dry_run and signing == "Release"), "Release signing is refused with -DryRun")
    require(bool(tag) != bool(commit), "Specify exactly one of -Tag and -Commit")
    require(not commit or dry_run, "-Commit requires -DryRun")
    if tag:
        require(not tag.startswith("-"), "Invalid tag name")
        ref = f"refs/tags/{tag}"
        git(root, "check-ref-format", ref)
        return git(root, "rev-parse", "--verify", ref + "^{commit}")
    require(HEX40.fullmatch(commit), "-Commit requires 40 hexadecimal digits")
    result = git(root, "rev-parse", "--verify", commit + "^{commit}")
    require(result == commit.lower(), "-Commit must name a commit object")
    return result


def assert_checkout(target, expected, detached=True):
    require(git(target, "rev-parse", "HEAD") == expected, f"{target}: wrong commit")
    require(not git(target, "status", "--porcelain=v1", "--untracked-files=all"), f"{target}: dirty checkout")
    if detached:
        require(git(target, "rev-parse", "--abbrev-ref", "HEAD") == "HEAD", f"{target}: checkout is attached")


def assert_no_ignored_sources(root):
    ignored = git(root, "ls-files", "--others", "--ignored", "--exclude-standard", "-z", "--", "src/")
    if ignored:
        names = ", ".join(repr(name) for name in ignored.split("\0") if name)
        raise ValueError(f"{root}: ignored files under src/: {names}")


def checkout(source, target, commit):
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        git(source, "-c", "protocol.file.allow=always", "clone", "--quiet", "--shared",
            "--no-checkout", "--", str(source), str(target))
        git(target, "checkout", "--quiet", "--detach", commit)
    assert_checkout(target, commit)
    return target


def read_pin(root, name):
    path = root / f"src/wdm/{PIN_FILES[name]}.commit"
    rows = [line.strip() for line in path.read_text(encoding="ascii").splitlines()
            if line.strip() and not line.lstrip().startswith("#")]
    require(len(rows) == 1 and HEX40.fullmatch(rows[0]), f"{path}: expected one full pin")
    return rows[0].lower()


def version_at(root):
    text = (root / "src/include/rdcu_version.h").read_text(encoding="ascii")
    values = []
    for component in ("MAJOR", "MINOR", "PATCH", "BUILD"):
        rows = re.findall(rf"^#define RDCU_VERSION_{component} ([0-9]+)[ \t]*$", text, re.M)
        require(len(rows) == 1 and int(rows[0]) <= 255, f"Invalid version component {component}")
        values.append(str(int(rows[0])))
    return ".".join(values)


def directory(value):
    return Path(value).resolve()


def release_day(value):
    day = date.fromisoformat(value)
    require(value == day.isoformat() and 1980 <= day.year <= 2049,
            "Release date must be yyyy-MM-dd in the ZIP and CTL date range (1980 through 2049)")
    return day


def report(out, name, success, seconds, log):
    with (out / "CUT-REPORT.txt").open("a", encoding="ascii", errors="backslashreplace", newline="") as stream:
        state = success if isinstance(success, str) else "PASS" if success else "FAIL"
        stream.write(f"{name} {state} {seconds:.1f}s {log}\r\n")


def step(out, name, action, *, keep_going=False):
    log = out / "logs" / f"{name}.log"
    started = time.monotonic()
    log.touch(exist_ok=False)
    try:
        result = action(log)
    except Exception as error:
        with log.open("a", encoding="utf-8") as stream:
            stream.write(f"\n{error}\n")
        report(out, name, False, time.monotonic() - started, log)
        if not keep_going:
            raise
        return None
    state = ("WARN (UNDECIDED)" if result == "GATES UNDECIDED" else
             "WARN (WAIVED)" if result == "GATES WAIVED" else True)
    report(out, name, state, time.monotonic() - started, log)
    return result


def command(args, cwd, log, env=None):
    rc = RUN(args, cwd, log, env)
    require(rc == 0, f"Child exited {rc}, see {log}")


@contextmanager
def host_lock(cache, name):
    import msvcrt
    cache.mkdir(parents=True, exist_ok=True)
    with (cache / (name + ".lock")).open("a+b") as lock:
        lock.seek(0, os.SEEK_END)
        if lock.tell() == 0:
            lock.write(b"\0")
            lock.flush()
        while True:
            lock.seek(0)
            try:
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                time.sleep(1)
        try:
            yield
        finally:
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)


def gate_verdict(code, verdict, suite, commit, payload=None):
    if code == 1:
        return "FAIL"
    candidate = verdict.get("candidate") if isinstance(verdict, dict) else None
    if isinstance(candidate, dict):
        evidence_commit = str(candidate.get("commit", ""))
        evidence_payload = str(candidate.get("payload_sha256", ""))
        if evidence_commit.lower() != commit.lower() or (
                payload and evidence_payload and evidence_payload.lower() != payload.lower()):
            return "UNDECIDED"
    if code == 0 and isinstance(candidate, dict) and HEX64.fullmatch(evidence_payload):
        if verdict.get("schema") == 1 and verdict.get("suite") == suite and verdict.get("verdict") == "PASS":
            return "PASS"
    return "UNDECIDED"


def judge(root, out, evidence, commit, dry, log, payload=None, waiver=""):
    results = []
    if payload:
        log.write_text(f"Cut unsigned payload SHA-256 {payload}\n", encoding="ascii")
    for suite in ("stress", "upgrade"):
        script = root / "tests/guests" / suite / "gate.py"
        target = out / "gates" / suite
        target.mkdir(parents=True)
        suite_log = target / "judge.log"
        verdict = None
        code = None
        if script.is_file() and evidence and (evidence / suite).is_dir():
            code = RUN([sys.executable, "-I", script, "judge", "--out", target,
                        "--evidence", evidence / suite], root, suite_log)
            verdict_path = target / "verdict.json"
            if verdict_path.is_file():
                try:
                    verdict = json.loads(verdict_path.read_text(encoding="utf-8-sig"))
                except (UnicodeError, ValueError) as error:
                    with suite_log.open("a", encoding="utf-8") as stream:
                        stream.write(f"\nCould not read verdict: {error}\n")
        else:
            suite_log.write_text("Gate script or evidence directory is absent.\n", encoding="ascii")
        result = gate_verdict(code, verdict, suite, commit, payload)
        results.append(result)
        with log.open("a", encoding="utf-8") as stream:
            stream.write(f"{suite}: {result} (exit {code}), {suite_log}\n")
            candidate = verdict.get("candidate") if isinstance(verdict, dict) else None
            if isinstance(candidate, dict):
                actual = str(candidate.get("payload_sha256", ""))
                stream.write(f"Evidence unsigned payload SHA-256 {actual}\n")
                if payload and actual and payload.lower() != actual.lower():
                    stream.write(f"Payload SHA-256 mismatch: cut {payload}, evidence {actual}\n")
    require("FAIL" not in results, f"GATES FAIL, see {log}")
    if "UNDECIDED" in results:
        with log.open("a", encoding="ascii") as stream:
            stream.write("WARNING: GATES UNDECIDED\n")
        if waiver:
            # The maintainer's recorded waiver: undecided gates only, never a failing one.
            with log.open("a", encoding="ascii", errors="backslashreplace") as stream:
                stream.write(f"GATES WAIVED by the maintainers: {waiver}\n")
            return "GATES WAIVED"
        require(dry, f"GATES UNDECIDED, see {log}")
        return "GATES UNDECIDED"
    return "GATES PASS"


def readme_for(args, root, version, previous):
    if args.readme:
        source = args.readme
    else:
        source = root / "releases" / version / "readme.txt"
        if not source.is_file() and args.dry_run and previous and previous.name == version:
            source = previous / "readme.txt"
    require(source.is_file(), f"{source}: supply the approved release readme with -Readme")
    content = source.read_bytes()
    require(content.isascii(), f"{source}: release readme must be ASCII")
    retired = f"rdc-usb-windows-{version}-external.zip".encode("ascii")
    require(retired not in content.lower(), f"{source}: release readme names {retired.decode('ascii')}")
    if args.dry_run and not args.readme:
        # The dry-run fixture can reuse the published wording for the same
        # candidate version, stamping only the cut-date field.
        content, changed = re.subn(rb"(?m)^Released \d{4}-\d{2}-\d{2}\.(?=\r?$)",
                                  f"Released {args.date.isoformat()}.".encode("ascii"), content)
        require(changed == 1, f"{source}: expected one Released field")
    target = args.out / "readme.txt"
    target.write_bytes(content)
    return target


def previous_snapshot(args, root, version):
    previous = args.previous
    if previous is None:
        names = [path for path in (root / "releases").iterdir()
                 if path.is_dir() and re.fullmatch(r"\d+(?:\.\d+){3}", path.name)
                 and (path / "SHA256.TXT").is_file()]
        order = lambda name: tuple(map(int, name.split(".")))
        options = [path for path in names if order(path.name) < order(version)]
        if options:
            previous = max(options, key=lambda path: order(path.name))
        elif args.dry_run:
            previous = next((path for path in names if path.name == version), None)
    if previous is not None:
        require((previous / "SHA256.TXT").is_file(), f"{previous}: missing previous release SHA256.TXT")
    return previous


def prepare(args):
    out = args.out
    root = checkout(args.launcher, out / "src/windows",
                    resolve_candidate(args.launcher, args.tag, args.commit, args.dry_run, args.sign))
    assert_no_ignored_sources(root)
    commit = git(root, "rev-parse", "HEAD")
    tooling = root / "scripts"
    if not (tooling / "release-cut.py").is_file():
        require(args.dry_run, "The tag must contain the release-cut tooling")
        tooling = HERE
    if not args.dry_run:
        for leaf in ("release-cut.ps1", "release-cut.py", "release-signing.ps1",
                     "build-release.py", "repack-release.py", "verify-downloads.py"):
            require((tooling / leaf).read_bytes() == (HERE / leaf).read_bytes(),
                    f"Run the cut from the tagged tooling ({leaf} differs)")
    version = version_at(root)
    require(not args.version or args.version == version, f"-Version must agree with the source header ({version})")
    previous = previous_snapshot(args, root, version)
    require(args.dry_run or not (root / "releases" / version / "SHA256.TXT").is_file(),
            f"Version {version} already has a published snapshot")
    readme = step(out, "release-readme", lambda log: readme_for(args, root, version, previous),
                  keep_going=args.dry_run)
    pins = {name: read_pin(root, name) for name in PIN_FILES}
    sources = {"core": args.core, "ehci": args.core, "function": args.function}
    copies = {}
    for name, pin in pins.items():
        path = out / "src" / name
        if name == "ehci" and pin == pins["core"]:
            path = copies["core"]
        copies[name] = checkout(sources[name], path, pin)

    meta = {"root": str(root), "tooling": str(tooling), "version": version, "commit": commit,
            "previous": str(previous) if previous else "", "readme": str(readme or out / "readme.txt"),
            "date": args.date.isoformat(), "scope": args.scope, "pins": pins, "sign": args.sign,
            "dry_run": args.dry_run, **{name: str(path) for name, path in copies.items()}}
    return meta


def paths(meta):
    return (Path(meta[key]) for key in ("root", "tooling", "core", "ehci", "function"))


def check_shard_groups(script):
    text = script.read_text(encoding="ascii")
    if "function Write-CheckCaseInventory {" not in text:
        return set()
    return {int(group) for group in re.findall(r"if \(Select-CheckGroup (\d+)\)", text)}


def check_case_inventory(output, groups):
    cases = re.findall(r"(?m)^CASE (\d+)\.(\d+)\.(\d+)\r?$", output)
    expected = {tuple(map(int, case)) for case in cases}
    require(expected and len(cases) == len(expected) and {case[0] for case in expected} == groups,
            "Invalid self-test case inventory")
    return expected


def verify_check_shards(outputs, expected):
    seen = set()
    for index, output in enumerate(outputs):
        cases = re.findall(r"(?m)^CASE (\d+)\.(\d+)\.(\d+): (.+)$", output)
        totals = re.findall(r"(?m)^All (\d+) cases passed\s*$", output)
        require(cases and totals == [str(len(cases))], f"Shard {index + 1}: missing or failed cases")
        for group, line, ordinal, _ in cases:
            case = int(group), int(line), int(ordinal)
            require(case[0] % len(outputs) == index, f"Shard {index + 1}: unexpected group {group}")
            require(case not in seen, f"Shard {index + 1}: duplicate case {group}.{line}.{ordinal}")
            seen.add(case)
    require(seen == expected,
            f"Self-test case inventory mismatch: missing {sorted(expected - seen)}, extra {sorted(seen - expected)}")
    return len(seen)


def run_check_shards(root, script, work, log, env, jobs):
    groups = check_shard_groups(script)
    require(groups, "The check self-tests have no shard groups")
    count = min(jobs, len(groups))
    work.mkdir()
    inventory = work / "case-inventory.txt"
    command(PS(script, "-CaseInventory"), root, inventory, env)
    expected = check_case_inventory(BUILD["log_text"](inventory), groups)
    outputs = [work / f"shard-{index + 1}.log" for index in range(count)]

    def run(index):
        command(PS(script, "-WorkDir", work / f"fixtures-{index + 1}", "-Shard",
                   f"{index + 1}/{count}"), root, outputs[index], env)

    try:
        BUILD["run_batch"](range(count), run, count, lambda *_: None, keep_going=True)
    finally:
        with log.open("w", encoding="utf-8") as stream:
            for path in outputs:
                if path.is_file():
                    stream.write(f"\n--- {path} ---\n{BUILD['log_text'](path)}\n")
    total = verify_check_shards([BUILD["log_text"](path) for path in outputs], expected)
    with log.open("a", encoding="ascii") as stream:
        stream.write(f"All {total} cases passed across {count} shards.\n")


def prepare_cut(args):
    out = args.out
    step(out, "checkout", lambda log: checkout_step(args, log))
    meta = load_meta(out)
    root, scripts, core, ehci, fd = paths(meta)
    env = dict(os.environ, RDCU_CORE_ROOT=str(core), RDCU_CORE=str(core),
               RDCU_FUNCTION_DIR=str(fd),
               RDCU_RELEASE_BUILD="1", RDCU_DRIVERVER_DATE=args.date.strftime("%m/%d/%Y"),
               GIT_TERMINAL_PROMPT="0", PYTHONDONTWRITEBYTECODE="1", PYTHONUNBUFFERED="1")
    env.pop("RDCU_REBUILD", None)
    env.pop("RDCU_CORE_DIR", None)
    env.pop("RDCU_TESTSIGN_PFX", None)
    env.pop("RDCU_TESTSIGN_PASSWORD_FILE", None)
    tmp = out / "tmp"
    tmp.mkdir()
    env.update(TEMP=str(tmp), TMP=str(tmp), TMPDIR=str(tmp))
    if env.get("RDCU_WATCOM"):
        env["WATCOM"] = env["RDCU_WATCOM"]
    env["PATH"] = BUILD["clean_path"](str(Path(sys.executable).parent) + os.pathsep + env["PATH"])

    run = partial(step, out, keep_going=args.dry_run)
    run("worker-environment", lambda log: report_worker_environment(out, log, env))

    def record_kit_defaults(log):
        defaults = list(BUILD["kit_defaults"](root, env))
        with (out / "CUT-REPORT.txt").open("a", encoding="ascii", newline="") as stream:
            for row in defaults:
                stream.write(BUILD["default_report"](row) + "\r\n")
        log.write_text(f"Verified {len(defaults)} exact kit defaults.\n", encoding="ascii")

    run("kit-defaults", record_kit_defaults)
    other_jobs = 4 if ehci != core else 3
    build_jobs = max(1, args.jobs // 3)
    shard_jobs = max(1, args.jobs - build_jobs - other_jobs)
    build = [sys.executable, "-I", "-B", scripts / "build-release.py", "--root", root, "--core", core,
             "--ehci", ehci, "--function", fd, "--scope", args.scope,
             "--cache", args.cache, "--jobs", str(build_jobs), "--logs", out / "logs/build"]
    if args.dry_run:
        build += ["--dry-run"]
    if args.boot_inputs:
        build += ["--boot-inputs", args.boot_inputs]
    source = PS(scripts / "build.ps1", "-SourceChecksOnly", "-Root", root, "-CoreDir", core,
                "-ReleaseScope", args.scope)
    jobs = [("shipped-build", build, root), ("source-checks", source, root),
            ("check-self-tests", None, root), ("windows-host", None, root),
            ("core-host", None, core)]
    if ehci != core:
        jobs.append(("ehci-core-host", None, ehci))

    def run_job(job):
        name, argv, repo = job
        log = out / "logs" / f"{name}.log"
        if argv is not None:
            command(argv, repo, log, env)
            return
        if name == "check-self-tests":
            # The fixtures exercise developer entry points and use stand-in tools.
            check_env = dict(env)
            check_env.pop("RDCU_RELEASE_BUILD")
            candidate = root / "tests/test-checks.ps1"
            if not getattr(args, "whole_check_suite", False) and check_shard_groups(candidate):
                run_check_shards(root, candidate, out / "check-fixtures", log, check_env, shard_jobs)
            else:
                # Pre-tooling candidates keep their own cases and run as a whole.
                command(PS(candidate, "-WorkDir", out / "check-fixtures"), root, log, check_env)
            return
        windows = name == "windows-host"
        host_cache = args.cache / "host"
        if windows:
            key = "windows-source"
        else:
            tree = git(repo, "rev-parse", "HEAD^{tree}")
            toolchain = BUILD["stamp"]([BUILD["effective_environment"](env),
                                        BUILD["tool_inputs"](repo, {k.upper(): v for k, v in env.items()})])
            key = f"core-{tree}-{toolchain}"
        with host_lock(host_cache, key):
            if windows:
                host = repo
                argv = PS(scripts.parent / "tests/run-host-tests.ps1", "-Root", host,
                          "-CoreDir", core, "-ClassDir", fd, "-CacheDir", host_cache / key)
                evidence = (host_cache / key / "testcache",)
            else:
                host = host_cache / key
                pin = git(host if host.exists() else repo, "rev-parse", "HEAD")
                host = checkout(repo, host, pin)
                require(git(host, "rev-parse", "HEAD^{tree}") == tree, "Core host cache tree differs")
                argv = PS(host / "scripts/test-usb.ps1")
                evidence = (host / "out", host / "obj/testcache")
            rc = RUN(argv, host, log, env)
            with log.open("a", encoding="utf-8") as stream:
                for directory in evidence:
                    for sidecar in BUILD["tree_files"](directory):
                        if sidecar.suffix.lower() in BUILD["LOG_TYPES"]:
                            stream.write(f"\n--- {sidecar} ---\n{BUILD['log_text'](sidecar)}\n")
            require(rc == 0, f"Host suites exited {rc}, see {log}")

    def job_report(job, error, seconds):
        log = out / "logs" / f"{job[0]}.log"
        if error:
            with log.open("a", encoding="utf-8") as stream:
                stream.write(f"\n{error}\n")
        report(out, job[0], not error, seconds, log)

    try:
        BUILD["run_batch"](jobs, run_job, min(args.jobs, len(jobs)), job_report,
                           keep_going=args.dry_run)
    except ValueError:
        if not args.dry_run:
            raise

    baseline = root / "out/dl"
    staged = baseline / "base/release"
    check_outputs(out, meta, env, staged, baseline)

    def gates(log):
        return judge(root, out, args.gate_evidence, meta["commit"], args.dry_run, log,
                     meta.get("unsigned_payload_sha256"), args.gates_waived)
    def unsigned(log):
        files = checked_payload(staged, expected_unsigned(baseline))
        inventory = {name: PACK["zip_digest"](file) for name, file in files.items()}
        require({name.lower(): digest for name, digest in inventory.items()} == expected_unsigned(baseline),
                "Unsigned package bytes differ from the manifest")
        meta["unsigned"] = inventory
        meta["unsigned_payload_sha256"] = sha256(PACK["manifest"](meta["unsigned"])).hexdigest()
        log.write_text(f"{meta['unsigned_payload_sha256']}\n", encoding="ascii")
    run("unsigned-inventory", unsigned)
    meta["gates"] = run("gates", gates) or "GATES FAIL"
    if meta["gates"] == "GATES WAIVED":
        meta["gates_waiver"] = args.gates_waived
    def stage(log):
        require(meta.get("unsigned"), "Unsigned package inventory was not verified")
        checked_payload(staged, meta["unsigned"])
        shutil.copytree(staged, out / "signed-base")
        log.write_text("Copied the unsigned payload into signing staging.\n", encoding="ascii")
    run("signing-stage", stage)
    save_meta(out, meta)


def report_worker_environment(out, log, env):
    # These are worker controls and kit paths. Credential variables and
    # unrecognized environment entries must never be copied into a report.
    settings = ("RDCU_BOOT_INPUTS", "RDCU_CORE", "RDCU_CORE_ROOT", "RDCU_DDK98",
                "RDCU_DRIVERVER_DATE", "RDCU_FUNCTION_DIR",
                "RDCU_MSVC6", "RDCU_NASM", "RDCU_NT4DDK", "RDCU_PYTHON",
                "RDCU_RELEASE_BUILD", "RDCU_VXD_TOOLS", "RDCU_W2KDDK",
                "RDCU_W95DDK", "RDCU_W98DDK", "RDCU_WATCOM", "RDCU_WDK71")
    lines = [f"{key}={env[key]}" for key in settings if env.get(key)]
    dosbox = shutil.which("dosbox-x", path=env["PATH"])
    lines.append(f"dosbox-x on worker PATH: {dosbox or 'missing'}")
    with (out / "CUT-REPORT.txt").open("a", encoding="ascii", errors="backslashreplace") as stream:
        stream.writelines(f"ENV {line}\n" for line in lines)
    log.write_text("\n".join(lines) + "\n", encoding="utf-8")


def require_files(*paths):
    for path in paths:
        require(path.is_file() and path.stat().st_size, f"Missing or empty input: {path}")


def checked_payload(root, expected=None):
    actual = PACK["tree"](root)
    require(actual, f"Missing or empty payload: {root}")
    expected = {name.lower(): digest for name, digest in expected.items()} if expected is not None else None
    if expected is not None:
        require(expected and {name.lower() for name in actual} == expected.keys(),
                f"{root}: payload inventory differs from its manifest")
    require_files(*actual.values())
    return actual


def manifest_at(path):
    require_files(path)
    return PACK["VERIFY"]["sums"](path.read_bytes())


def expected_unsigned(baseline):
    require_files(baseline / "rdcu-release.zip")
    names = manifest_at(baseline / "base/release/SHA256.TXT")
    verify = PACK["VERIFY"]
    missing = (verify["REQUIRED"] | verify["TREE_REQUIRED"]) - names.keys()
    require(not missing, f"Unsigned package inventory is missing {sorted(missing)}")
    return names


def check_outputs(out, meta, env, staged, baseline):
    root, scripts, core, _, fd = paths(meta)
    run = partial(step, out, keep_going=meta["dry_run"])

    def run_output_check(name, command_flags, log, *, package=False):
        if package or not meta["dry_run"]:
            checked_payload(staged, expected_unsigned(baseline))
        command(PS(scripts / (name + ".ps1"), *command_flags), root, log, env)

    for name, command_flags in (
            ("check-imports", ["-Flavour", "release", "-ReleaseScope", meta["scope"]]),
            ("check-names", ["-ReleaseOnly"]), ("check-paths", ["-CoreDir", core]),
            ("check-keys", []), ("check-driverver", ["-Release"])):
        run(name, lambda log: run_output_check(name, ["-Root", root, *command_flags], log))
    run("check-98me", lambda log: run_output_check("check-98me", ["-Root", staged, "-RequireOffers"], log,
                                                   package=True))

    def verify_unsigned(log):
        checked_payload(staged, expected_unsigned(baseline))
        command([sys.executable, "-I", scripts / "verify-downloads.py", baseline,
                 out / "verified-unsigned", "--release-scope", meta["scope"]], root, log, env)

    run("verify-unsigned-downloads", verify_unsigned)
    check_version(out, meta, staged, Path(meta["readme"]), env, "unsigned-version")
    run("audit-unsigned-payload", lambda log: command(audit_args(meta, staged) +
         ["--unsigned-zip", baseline / "rdcu-release.zip"], root, log, env))

    def warnings(log):
        defaults = list(BUILD["kit_defaults"](root, env))
        locals_for_build = argparse.Namespace(
            root=root, core=core, ehci=Path(meta["ehci"]), function=fd, scope=meta["scope"])
        required = {out / "logs/build" / (job[0] + ".log")
                    for job in BUILD["build_targets"](locals_for_build)}
        required.add(out / "logs/build/package-base.log")
        required |= {out / "logs" / (name + ".log")
                     for name in ("shipped-build", "source-checks", "check-self-tests", "windows-host", "core-host")}
        audit_cut_warnings(audit_logs(out / "logs"), log, required=required, defaults=defaults)

    run("warning-audit", warnings)


def audit_logs(directory):
    return {child for child in BUILD["tree_files"](directory)
            if child.suffix.lower() in BUILD["LOG_TYPES"]}


def audit_cut_warnings(files, log, *, required=(), defaults=()):
    files = sorted(set(files) - {log})
    require(files, "No check or build logs to audit")
    require_files(*required)
    count = 0
    with log.open("w", encoding="utf-8") as stream:
        for child in files:
            if not child.stat().st_size:
                continue
            kit = BUILD["target_kit_defaults"](child.stem, defaults) if child.parent.name == "build" else ()
            reports = defaults if child.name == "shipped-build.log" else ()
            warnings = BUILD["warning_lines"](child, kit, kit_report=reports)
            count += len(warnings)
            stream.write(f"{len(warnings)} warning(s) {child}\n")
            for diagnostic in warnings:
                stream.write(f"  {diagnostic}\n")
    require(log.stat().st_size, "No non-empty log inputs to audit")
    require(count == 0, f"{count} warning occurrence(s), see {log}")


def audit_args(meta, base):
    root, scripts, core, _, fd = paths(meta)
    return [sys.executable, "-I", scripts / "audit-release.py", "--base", base, "--root", root,
            "--core", core, "--function", fd, "--date", meta["date"], "--version", meta["version"]]


def check_version(out, meta, base, readme, env, name):
    root, scripts, _, _, _ = paths(meta)
    def check(log):
        checked_payload(base, manifest_at(base / "SHA256.TXT"))
        require_files(readme)
        command(PS(scripts / "check-version.ps1", "-ReleaseFiles", "-Root", root, "-DownloadReadme", readme,
                   "-DownloadRoot", base, "-ReleaseDate", meta["date"]), root, log, env)
    step(out, name, check, keep_going=meta["dry_run"])


def verify_sign_changes(base, meta, plan_path):
    original = meta.get("unsigned")
    require(original, "Unsigned package inventory was not verified")
    signed = {name: PACK["zip_digest"](file) for name, file in checked_payload(base).items()}
    if meta["sign"] == "None":
        require(original == signed, "Unsigned payload changed")
        return
    plan = json.loads(plan_path.read_text(encoding="ascii"))
    images = set(plan["Images"])
    additions = {row["Path"] for row in plan["Catalogs"]} | {"nt-x64/rdcutest.cer"}
    require(images and plan["Catalogs"] and images <= original.keys() and
            all(path.startswith("nt-x64/") for path in images | additions),
            "Unexpected Windows signing plan")
    require(not original.keys() & additions and signed.keys() == original.keys() | additions,
            "Signing changed the release inventory")
    require({name for name in original if original[name] != signed[name]} == images,
            "Signing changed bytes outside its driver list or left a driver unchanged")
    audit = runpy.run_path(str(Path(meta["tooling"]) / "audit-release.py"))
    for name in images:
        unsigned = Path(meta["root"]) / "out/dl/base/release" / name
        read = audit["coff_timestamp"]
        require(read(unsigned.read_bytes()) == read((base / name).read_bytes()) is not None,
                f"{name}: signing changed the COFF timestamp")


def finish_cut(out):
    meta = load_meta(out)
    root, scripts, _, _, _ = paths(meta)
    base = out / "signed-base"
    plan = out / "signing-plan.json"
    dest = out / "downloads"
    day = release_day(meta["date"])
    log_dir = out / "logs"
    before = audit_logs(log_dir) - {log_dir / "sign.log"}
    run = partial(step, out, keep_going=meta["dry_run"])
    if not meta["dry_run"]:
        run("signing-warning-audit", lambda log: audit_cut_warnings({log_dir / "sign.log"}, log))

    def repack(log):
        verify_sign_changes(base, meta, plan)
        files = PACK["input_files"](base, Path(meta["readme"]), root)
        PACK["repack"](dest, meta["version"], day, files)
        log.write_text("Repacked the release ZIP.\n", encoding="ascii")

    run("check-signing-changes", lambda log: verify_sign_changes(base, meta, plan))
    run("repack", repack)

    final = out / "verified-final"
    def verify_final(log):
        require_files(*(dest / name for name in PACK["downloads"](meta["version"])))
        command([sys.executable, "-I", scripts / "verify-downloads.py", dest, final, "--version",
                 meta["version"], "--release-scope", meta["scope"]], root, log)
    run("verify-final-downloads", verify_final)
    check_version(out, meta, final / "base", final / "base/readme.txt", None, "final-version")

    def final_payload():
        payload = final / "base"
        checked_payload(payload, manifest_at(payload / "SHA256.TXT"))
        return payload

    def check_final(log, signing=False):
        payload = final_payload()
        extra = []
        if meta["sign"] != "None":
            require_files(plan)
            extra = ["--signing-plan", plan]
        args = (PS(scripts / "verify-release-signing.ps1", "-Base", payload, "-Plan", plan)
                if signing else audit_args(meta, payload) + extra)
        command(args, root, log)

    run("final-base-catalogs", check_final)
    if meta["sign"] != "None":
        run("final-base-authenticode", lambda log: check_final(log, signing=True))

    def final_keys(log):
        payload = final_payload()
        command(PS(scripts / "check-keys.ps1", "-Root", root, "-Path", payload), root, log)

    run("final-key-check", final_keys)
    before.add(log_dir / "signing-warning-audit.log")
    before.add(log_dir / "gates.log")

    def final_warnings(log):
        final_payload()
        expected = ["sign", "repack", "verify-final-downloads", "final-version", "final-key-check"]
        expected.append("final-base-catalogs")
        if meta["sign"] != "None":
            expected.append("final-base-authenticode")
        audit_cut_warnings(audit_logs(log_dir) - before, log,
                           required=[log_dir / (name + ".log") for name in expected])

    run("final-warning-audit", final_warnings)

    def record(log):
        require_files(*(dest / name for name in PACK["downloads"](meta["version"])))
        record_cut(out, meta, final_payload(), dest, log)

    run("record", record)


def record_cut(out, meta, snapshot, downloads, log):
    root = Path(meta["root"])
    record = out / "record"
    version = meta["version"]
    release = record / "releases" / version
    shutil.copytree(snapshot, release)
    readme = record / "releases/README.md"
    lines = [f"## Release {version}", "",
             f"[releases/{version}/]({version}/) holds the exact files from the base download.", "",
             f"- Release source (rdc-usb-windows) is commit `{meta['commit']}`.",
             f"- Release scope is `{meta['scope']}`."]
    for name, label in (("core", "rdc-usb-core (xHCI)"), ("ehci", "rdc-usb-core (EHCI)"),
                        ("function", "rdc-usb-function-drivers")):
        lines.append(f"- {label} is pinned at `{meta['pins'][name]}`.")
    if meta["gates"] != "GATES PASS":
        lines += ["", meta["gates"] + "."]
        if meta.get("gates_waiver"):
            lines += ["", f"Gates waived by the maintainers: {meta['gates_waiver']}"]
    if meta["dry_run"]:
        lines += ["", "Dry-run record."]
    if meta["sign"] != "None":
        plan = json.loads((out / "signing-plan.json").read_text(encoding="ascii"))
        lines += ["", f"Windows x64 signing certificate thumbprint `{plan['Thumbprint']}`."]
    lines += ["", "| Download | Bytes | SHA-256 |", "|---|---:|---|"]
    for name in PACK["downloads"](version):
        file = downloads / name
        lines.append(f"| `{name}` | {file.stat().st_size} | `{PACK['zip_digest'](file)}` |")
    if meta["previous"]:
        previous = Path(meta["previous"])
        old = PACK["VERIFY"]["sums"]((previous / "SHA256.TXT").read_bytes())
        new = PACK["VERIFY"]["sums"]((release / "SHA256.TXT").read_bytes())
        unchanged = sum(value == old.get(name) for name, value in new.items())
        lines += ["", f"Compared with snapshot {previous.name}: {unchanged} unchanged, "
                  f"{len(new.keys() - old.keys())} added, {len(old.keys() - new.keys())} removed, "
                  f"{len(old.keys() & new.keys()) - unchanged} changed."]
    lines += ["", "| Path | Bytes | SHA-256 |", "|---|---:|---|"]
    for name, path in sorted((p.relative_to(release).as_posix(), p) for p in release.rglob("*") if p.is_file()):
        lines.append(f"| `{name}` | {path.stat().st_size} | `{PACK['zip_digest'](path)}` |")
    old = (root / "releases/README.md").read_bytes().rstrip(b"\r\n")
    section = ("\r\n".join(lines) + "\r\n").encode("ascii")
    (record / "release-section.md").write_bytes(section)
    readme.write_bytes(old + b"\r\n\r\n" + section)

    # Use an alternate index and the detached clone's object store. The
    # checked-out candidate and its index stay clean.
    env = dict(os.environ, GIT_INDEX_FILE=str(record / "patch.index"))
    gl = ["git", "--git-dir", str(root / ".git"), "--work-tree", str(record)]
    subprocess.run(gl + ["read-tree", "HEAD"], cwd=record, env=env, check=True)
    selected = ["releases/README.md", f"releases/{version}"]
    subprocess.run(gl + ["add", "-A", "--", *selected], cwd=record, env=env, check=True)
    with (record / "release-record.patch").open("wb") as stream:
        subprocess.run(gl + ["diff", "--cached", "--binary", "--", *selected],
                       cwd=record, env=env, stdout=stream, check=True)
    (record / "patch.index").unlink()
    git(root, "apply", "--check", str(record / "release-record.patch"))
    assert_checkout(root, meta["commit"])
    assert_no_ignored_sources(root)
    log.write_text("Release snapshot, README section and applicable patch written.\n", encoding="ascii")


def save_meta(out, meta):
    (out / "cut.json").write_text(json.dumps(meta, sort_keys=True, indent=2), encoding="ascii")


def load_meta(out):
    return json.loads((out / "cut.json").read_text(encoding="ascii"))


def checkout_step(args, log):
    meta = prepare(args)
    save_meta(args.out, meta)
    log.write_text(f"{meta['commit']} Windows {meta['version']}, pins {meta['pins']}\n", encoding="ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="mode", required=True)
    start = sub.add_parser("prepare")
    for name in ("out", "launcher", "core", "function", "cache"):
        start.add_argument(f"--{name}", required=True, type=directory)
    for name in ("gate-evidence", "previous", "readme", "boot-inputs"):
        start.add_argument(f"--{name}", type=directory)
    for name in ("tag", "commit", "version", "gates-waived"):
        start.add_argument(f"--{name}", default="")
    start.add_argument("--dry-run", action="store_true")
    start.add_argument("--whole-check-suite", action="store_true")
    start.add_argument("--sign", required=True, choices=("Release", "Test", "None"))
    start.add_argument("--date", type=release_day, required=True)
    start.add_argument("--scope", choices=("98-up", "full"), required=True)
    start.add_argument("--jobs", type=int, required=True)
    end = sub.add_parser("finish")
    end.add_argument("--out", required=True, type=directory)
    args = parser.parse_args()
    if args.mode == "prepare":
        prepare_cut(args)
    else:
        finish_cut(args.out)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
