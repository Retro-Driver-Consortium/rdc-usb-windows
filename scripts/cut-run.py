"""Run the Windows release rehearsal against frozen local commits."""

import argparse
from contextlib import contextmanager
from datetime import date
from hashlib import sha256
import os
from pathlib import Path
import re
import runpy
import shutil
import stat
import subprocess
import sys
from tempfile import TemporaryDirectory
import threading
from time import monotonic, sleep
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
CUT = runpy.run_path(str(HERE / "release-cut.py"))
PACK = CUT["PACK"]
git, require, checkout, read_pin = (CUT[name] for name in ("git", "require", "checkout", "read_pin"))
PS = CUT["PS"]
PIN_PATHS = {key: f"src/wdm/{value}.commit" for key, value in CUT["PIN_FILES"].items()}
INVENTORY = "scripts/class-release-files.sha256"
INSTALLER_SOURCE = "src/installer/rdcu_inst_eng.c"
INSTALLER_ARRIVAL = "src/installer/ARRIVAL.tsv"
INSTALLER_CLASS_TRUST = {
    "FN_TRUST_CERT_SHA256": "usbdrv/rdc-usb-function-drivers.cer",
    "FN_TRUST_UAS_CAT_SHA256": "nt-x64/rdcuas.cat",
    "FN_TRUST_MIDI_CAT_SHA256": "usbdrv/midi/nt-x64/rdcumidi.cat",
    "FN_TRUST_AUDIO_CAT_SHA256": "usbdrv/audio/nt-x64/rdcuaud.cat",
}
SERIAL_PORT_SOURCE = "serial/98-me/rdcusrpd.vxd"
SERIAL_PORT_DEST = f"USBDRV/{SERIAL_PORT_SOURCE}"
SERIAL_X64_SOURCES = tuple(f"serial/nt-x64/{name}"
                           for name in ("rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat"))
OPTIONAL_RELEASE_MAPPINGS = {
    SERIAL_PORT_SOURCE: SERIAL_PORT_DEST,
    "serial/nt-x86/rdcuserc.inf": "USBDRV/serial/nt-x86/rdcuserc.inf",
    **{source: f"USBDRV/{source}" for source in SERIAL_X64_SOURCES},
}
# Set from its zero placeholder once the pinned release has the 64-bit serial set.
OPTIONAL_INSTALLER_CLASS_TRUST = {
    "FN_TRUST_SERIAL_CAT_SHA256": "usbdrv/serial/nt-x64/rdcuser.cat",
}
SERIAL_INF_DEST = "USBDRV/serial/98-me/rdcuser9.inf"
# The game pad driver is rdc-winhid's: the pin's files of it are not carried (design record 0288).
FD_OMITTED = "gamepad/"
FD_DOCS = {"README.TXT", "LICENSE", "LICENSE-docs.md", "README.md", "release-notes.md"}
XHCI_INPUTS = (
    ":(glob)src/wdm/*.[ch]", ":(glob)src/wdm/rdcuxhc*.*",
    "src/wdm/core.commit", "src/wdm/makefile", "src/wdm/sources",
    ":(glob)src/wdm/hlpr/*.[ch]", ":(glob)src/wdm/hlpr/*.rc",
    "src/wdm/hlpr/makefile", "src/wdm/hlpr/sources",
    ":(glob)src/include/*.h", "scripts/build-wdm.ps1",
)
HEAVY_WAIT_SECONDS = 30 * 60


def write_line(path, line):
    with path.open("a", encoding="ascii", errors="backslashreplace", newline="") as stream:
        stream.write(line + "\r\n")


class Run:
    def __init__(self, out):
        if out.exists():
            require(out.is_dir() and not any(out.iterdir()), "-Out must be absent or empty")
        self.logs = out / "logs"
        self.logs.mkdir(parents=True)
        self.report = out / "CUT-RUN-REPORT.txt"
        self.failed = False
        self.lock = threading.Lock()    # steps that run side by side record themselves one at a time
        write_line(self.report, "Step | Seconds | Exit | Log")

    def step(self, name, action, *, informational=False):
        log = self.logs / (name + ".log")
        log.touch(exist_ok=False)
        started = monotonic()
        try:
            code = action(log) or 0
            if informational:
                write_line(log, f"Comparison exit {code}")
                code = "INFO"
        except Exception as error:
            code = 1
            write_line(log, str(error))
        elapsed = monotonic() - started
        with self.lock:
            write_line(self.report, f"{name} | {elapsed:.3f} | {code} | {log}")
            print(f"{name}: {elapsed:.3f}s, exit {code}, {log}", flush=True)
            self.failed |= code not in (0, "INFO")
        return code

    def skip(self, name, reason):
        with self.lock:
            write_line(self.report, f"{name} | 0.000 | SKIP | {reason}")


def ancestors(repo, pin, head):
    return subprocess.run(["git", "-C", repo, "merge-base", "--is-ancestor", pin, head],
                          check=False, capture_output=True).returncode


def pin_problem(repo, pin, head):
    relation = ancestors(repo, pin, head)
    if relation == 1:
        left, right = git(repo, "rev-list", "--left-right", "--count", f"{pin}...{head}").split()
        return f"pin {pin} is not an ancestor of head {head} ({left} pin-only, {right} head-only commits)"
    require(relation == 0, f"Could not compare pin {pin} to head {head} in {repo}")
    if pin != head:
        behind = git(repo, "rev-list", "--count", f"{pin}..{head}")
        return f"pin {pin} is {behind} commit(s) behind head {head}"
    return ""


def blob(repo, pin, path):
    return subprocess.check_output(["git", "-C", repo, "show", f"{pin}:{path}"])


def inventory_at(root, fd, pin, refresh=False):
    path = root / INVENTORY
    text = path.read_text(encoding="ascii")
    header = re.search(r"(?m)^# Pin ([a-f0-9]{40}), releases/MANIFEST\.md\.$", text)
    require(header, f"{path}: missing pin header")
    manifest = blob(fd, pin, "releases/MANIFEST.md").decode("ascii")
    rows = re.findall(r"(?m)^\| `([^`]+)` \| (\d+) \| `([a-f0-9]{64})` \|", manifest)
    hashes = {source: (int(size), digest) for source, size, digest in rows
              if source not in FD_DOCS and not source.startswith(FD_OMITTED)}
    missing = [source for source in SERIAL_X64_SOURCES if source not in hashes]
    require(len(missing) in (0, len(SERIAL_X64_SOURCES)),
            f"releases/MANIFEST.md: serial/nt-x64: incomplete, missing {missing}")
    protected = {}
    recorded = set()

    def row(digest, dest, source):
        require(source in hashes and dest.lower() not in protected,
                f"{path}: missing or duplicate mapping for {source} -> {dest}")
        recorded.add(source)
        size, expected = hashes[source]
        data = blob(fd, pin, f"releases/{source}")
        require(len(data) == size and sha256(data).hexdigest() == expected,
                f"releases/MANIFEST.md: {source} does not match the pinned blob")
        require(refresh or digest == expected, f"{path}: {source} differs from the pinned manifest")
        protected[dest.lower()] = expected
        return f"{expected}  {dest}  {source}"

    updated = re.sub(r"(?m)^([a-f0-9]{64})  (\S+)  (\S+)$",
                     lambda match: row(*match.groups()), text)
    # Add new serial companions when the pinned release first supplies them.
    if refresh:
        for source, dest in OPTIONAL_RELEASE_MAPPINGS.items():
            if source in hashes and source not in recorded:
                updated = updated.rstrip("\n") + "\n" + row(hashes[source][1], dest, source) + "\n"
    require(hashes and len(rows) == len({source for source, _, _ in rows})
            and recorded == hashes.keys(), f"{path}: unmapped release files {sorted(hashes.keys() - recorded)}")
    require(sum(not line.startswith("#") for line in updated.splitlines()) == len(protected),
            f"{path}: malformed inventory rows")
    if not refresh:
        require(header[1] == pin, f"{path}: inventory pin {header[1]} differs from {pin}")
        return protected

    release = re.search(r"(?m)^## Release .+ \(([0-9.]+)\), (\d{4}-\d\d-\d\d)\s*$", manifest)
    require(release, "releases/MANIFEST.md: missing release version or date")
    version, day = release.groups()
    driver_date = date.fromisoformat(day).strftime("%m/%d/%Y")
    updated, count = re.subn(r"(?m)^# Function-driver release .+\.$",
                             f"# Function-driver release {version}, DriverVer={driver_date},{version}.", updated)
    require(count == 1, f"{path}: missing release header")
    return updated.replace(header[1], pin, 1), driver_date, protected


def replace_once(text, pattern, replacement):
    updated, count = re.subn(pattern, replacement, text, flags=re.M)
    require(count == 1, f"Expected one match for {pattern}, found {count}")
    return updated


def ascii_crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("ascii")


def installer_trust_edits(root, hashes):
    source = root / INSTALLER_SOURCE
    original = text = source.read_text(encoding="ascii")
    for macro, destination in INSTALLER_CLASS_TRUST.items():
        require(destination in hashes, f"{INVENTORY}: missing installer trust input {destination}")
        text = replace_once(text, rf'^(#define {macro} ")[a-f0-9]{{64}}("$)',
                            lambda match: match[1] + hashes[destination] + match[2])
    for macro, destination in OPTIONAL_INSTALLER_CLASS_TRUST.items():
        if destination in hashes:
            text = replace_once(text, rf'^(#define {macro} ")[a-f0-9]{{64}}("$)',
                                lambda match: match[1] + hashes[destination] + match[2])
    for stem, destination in (("FN_SERIAL_PORT", SERIAL_PORT_DEST),
                              ("FN_SERIAL_INF", SERIAL_INF_DEST)):
        digest = hashes.get(destination.lower())
        if digest is None:
            continue
        current = re.search(rf'^#define {stem}_SHA256 "([a-f0-9]{{64}})"$', text, re.M)
        require(current, f"{source}: missing {destination} digest")
        if current[1] != digest and current[1] != "0" * 64:
            text = replace_once(text, rf'^(#define {stem}_PREVIOUS_SHA256 ")[a-f0-9]{{64}}("$)',
                                lambda match: match[1] + current[1] + match[2])
        text = replace_once(text, rf'^(#define {stem}_SHA256 ")[a-f0-9]{{64}}("$)',
                            lambda match: match[1] + digest + match[2])
    if text == original:
        return {}
    manifest = root / INSTALLER_ARRIVAL
    rows = manifest.read_text(encoding="ascii").splitlines()
    hash_column = rows[0].split("\t").index("sha256_here")
    matches = [index for index, row in enumerate(rows)
               if row.startswith(INSTALLER_SOURCE + "\t")]
    require(len(matches) == 1, f"{manifest}: expected one row for {INSTALLER_SOURCE}")
    index, = matches
    columns = rows[index].split("\t")
    require(columns[hash_column] == sha256(ascii_crlf(original)).hexdigest(),
            f"{manifest}: stale SHA-256 for {INSTALLER_SOURCE}")
    columns[hash_column] = sha256(ascii_crlf(text)).hexdigest()
    rows[index] = "\t".join(columns)
    return {source: text, manifest: "\n".join(rows) + "\n"}


def bump(root, fd, pins, args):
    edits = {}
    for key in pins:
        switch = args.bump_class_pin if key == "function" else args.bump_core_pins
        if switch:
            path = root / PIN_PATHS[key]
            edits[path] = replace_once(path.read_text(encoding="ascii"),
                                       r"^[a-f0-9]{40}$", pins[key])
    if args.bump_class_pin:
        inventory, day, hashes = inventory_at(root, fd, pins["function"], refresh=True)
        edits.update(installer_trust_edits(root, hashes))
        edits[root / INVENTORY] = inventory
        path = root / "scripts/driverver.ps1"
        edits[path] = replace_once(path.read_text(encoding="ascii"),
                                  r'^\$script:ClassReleaseDate = "[^"]+"$',
                                  lambda _: f'$script:ClassReleaseDate = "{day}"')
    for path, text in edits.items():
        path.write_bytes(ascii_crlf(text))


@contextmanager
def heavy_slot(args, log):
    take = PS(args.heavy_lock, "take", args.lane, "Windows unsigned cut")
    deadline = monotonic() + HEAVY_WAIT_SECONDS
    timeout = "Timed out waiting for a LOCALHEAVY slot"
    while True:
        remaining = deadline - monotonic()
        require(remaining > 0, timeout)
        try:
            result = subprocess.run(take, check=False, capture_output=True, text=True, timeout=remaining)
        except subprocess.TimeoutExpired as error:
            raise ValueError(timeout) from error
        if result.returncode == 0:
            break
        require(result.returncode == 1 and result.stdout.strip() == "no slot free" and not result.stderr,
                result.stdout + result.stderr or f"LOCALHEAVY take exited {result.returncode}")
        sleep(max(0, min(10, deadline - monotonic())))
    body_failed = False
    try:
        write_line(log, result.stdout.strip())
        yield
    except BaseException:
        body_failed = True
        raise
    finally:
        try:
            result = subprocess.run(PS(args.heavy_lock, "release", args.lane),
                                    check=False, capture_output=True, text=True, timeout=30)
            write_line(log, (result.stdout + result.stderr).strip())
            require(result.returncode == 0, "Could not release LOCALHEAVY slot")
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            if not body_failed:
                raise
            write_line(log, f"LOCALHEAVY release failed: {error}")


def record_cut_steps(run, cut, first, *, final=False):
    report = cut / "CUT-REPORT.txt"
    if not report.is_file():
        return first
    rows = report.read_text(encoding="ascii").splitlines(keepends=True)
    if not final and rows and not rows[-1].endswith("\n"):
        rows.pop()
    with run.lock:      # the background host steps record themselves meanwhile
        return record_rows(run, report, rows, first)


def record_rows(run, report, rows, first):
    for number, line in enumerate(rows[first:], first + 1):
        if line.startswith(("ENV ", "KIT DEFAULT ")):
            continue
        line = line.rstrip("\n")
        total = re.fullmatch(r"TOTAL (PASS|FAIL) \d+(?:[.,]\d+)?s .+ FAIL \d+ WARN \d+", line)
        if total:
            run.failed |= total[1] == "FAIL"
            continue
        match = re.fullmatch(r"([a-z][a-z0-9-]*) (PASS|FAIL|WARN \(UNDECIDED\)) (\d+(?:[.,]\d+)?)s (.+)", line)
        if not match:
            run.failed = True
            write_line(run.report, f"cut/report-line-{number} | 0.000 | 1 | Unparsable row in {report}")
            continue
        name, status, seconds, log = match.groups()
        run.failed |= status != "PASS"
        code = {"PASS": "0", "FAIL": "1", "WARN (UNDECIDED)": "WARN"}[status]
        if status == "FAIL" and Path(log).is_file():
            result = re.search(r"(?m)^(?:Child|Host suites) exited ([1-9]\d*)",
                               Path(log).read_text(encoding="utf-8", errors="replace"))
            if result:
                code = result[1]
        write_line(run.report, f"cut/{name} | {seconds} | {code} | {log}")
    return len(rows)


def command(argv, cwd, log, env):
    with log.open("ab") as stream:
        return subprocess.run(argv, cwd=cwd, env=env, stdout=stream,
                              stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, check=False).returncode


def freeze(args, log):
    repos = {"windows": args.windows, "core": args.core, "function": args.function}
    heads = {key: git(repo, "rev-parse", "--verify", f"refs/heads/{args.branch}^{{commit}}")
             for key, repo in repos.items()}
    for key, head in heads.items():
        write_line(log, f"{key} {head} {repos[key]}")
    candidate = CUT["resolve_candidate"](args.windows, "", args.commit or heads["windows"], True, "None")
    require(not args.dry_run or candidate == heads["windows"], "-DryRun uses the current Windows head")
    require(ancestors(args.windows, candidate, heads["windows"]) == 0,
            f"Candidate {candidate} is outside {args.branch} at {heads['windows']}")
    for key, repo in repos.items():
        CUT["assert_checkout"](repo, heads[key], detached=False)
    write_line(log, f"candidate {candidate}")
    return heads, candidate


def check_pins(root, args, heads, pins, log):
    failed = False
    for key, path in PIN_PATHS.items():
        try:
            pin = pins[key] = read_pin(root, key)
        except (OSError, ValueError) as error:
            write_line(log, str(error))
            failed = True
            continue
        repo = args.function if key == "function" else args.core
        head = heads["function" if key == "function" else "core"]
        try:
            issue = pin_problem(repo, pin, head)
        except (ValueError, subprocess.CalledProcessError) as error:
            issue = str(error)
        write_line(log, f"{path}: {issue or pin + ' matches head'}")
        failed |= bool(issue)
    if pins.get("core") != pins.get("ehci"):
        write_line(log, f"{PIN_PATHS['core']} {pins.get('core')} differs from {PIN_PATHS['ehci']} {pins.get('ehci')}")
        failed = True
    return int(failed)


def xhci_host(root, core, candidate, log, env):
    previous = CUT["previous_snapshot"](argparse.Namespace(previous=None, dry_run=True), root,
                                        CUT["version_at"](root))
    baseline = None
    if previous:
        ref = f"refs/tags/v{previous.name}"
        resolved = subprocess.run(["git", "-C", root, "rev-parse", "--verify", "--quiet", ref + "^{commit}"],
                                  check=False, capture_output=True, text=True)
        if resolved.returncode == 0 and ancestors(root, resolved.stdout.strip(), candidate) == 0:
            baseline = resolved.stdout.strip()
    if baseline:
        paths = git(root, "diff", "--name-only", "--no-renames", baseline, "--", *XHCI_INPUTS)
        if not paths:
            write_line(log, f"No xHCI inputs changed since release {previous.name} ({baseline})")
            return 0
        write_line(log, f"xHCI inputs changed since release {previous.name} ({baseline}):\n{paths}")
    else:
        write_line(log, "No published release commit in the candidate ancestry; running xHCI host tests")
    require(core, "Core checkout failed")
    host_env = dict(env, RDCU_HOST_AMD64_REQUIRED="1")
    for legacy, setting in (("MSVC6", "RDCU_MSVC6"), ("WDK71", "RDCU_WDK71")):
        if env.get(setting):
            host_env[legacy] = env[setting]
    return command([env.get("COMSPEC") or "cmd.exe", "/d", "/c", r".\run-host-tests.cmd"],
                   core / "tests/xhci98", log, host_env)


def keep_candidate(cut, base_zip, images, heads, candidate, pins, cut_seconds, log):
    child_report = cut / "CUT-REPORT.txt"
    timing = None
    if child_report.is_file():
        timing = re.search(r"(?m)^shipped-build (?:PASS|FAIL) (\d+(?:[.,]\d+)?)s ",
                           child_report.read_text(encoding="ascii", errors="replace"))
    seconds = timing[1].replace(",", ".") if timing else f"{cut_seconds:.3f}"
    timing_source = "shipped-build" if timing else "release-cut elapsed"

    saved = cut.parent / "candidate"
    with TemporaryDirectory(prefix=".candidate-", dir=saved.parent) as scratch:
        staged = Path(scratch) / saved.name
        staged.mkdir()
        archive = staged / base_zip.name
        shutil.copyfile(base_zip, archive)
        digest = PACK["zip_digest"](archive)
        with ZipFile(archive) as payload:
            (staged / "SHA256.TXT").write_bytes(payload.read("SHA256.TXT"))
        write_line(staged / (archive.name + ".sha256"), f"{digest}  {archive.name}")
        for key, value in (
            ("Windows commit", candidate),
            ("Core head", heads["core"]),
            ("FD head", heads["function"]),
            ("class.commit", pins["function"]),
            ("core.commit", pins["core"]),
            ("ZIP SHA-256", digest),
            ("ZIP size bytes", archive.stat().st_size),
            ("Build seconds", seconds),
            ("Build timing source", timing_source),
        ):
            write_line(staged / "CANDIDATE.txt", f"{key}: {value}")
        for image in images:
            sidecar = PACK["F6"]["hash_path"](image)
            for path in (image, sidecar):
                shutil.copyfile(path, staged / path.name)
            saved_image = staged / image.name
            image_digest = PACK["zip_digest"](saved_image)
            require((staged / sidecar.name).read_bytes() == PACK["manifest"]({image.name: image_digest}),
                    f"{sidecar}: SHA-256 differs for {image.name}")
            write_line(staged / "CANDIDATE.txt",
                       f"{image_digest}  {saved_image.stat().st_size} bytes  {image.name}")
        staged.rename(saved)
    write_line(log, f"Saved unsigned candidate to {saved}")


def cut_run(args, run, work, heads, candidate):
    root = checkout(args.windows, work / "windows", candidate)
    pins = {}
    bump_mode = args.bump_class_pin or args.bump_core_pins
    run.step("pins", lambda log: check_pins(root, args, heads, pins, log), informational=bump_mode)
    if args.bump_class_pin:
        run.skip("class-inventory", "checked against the edited pin in bump-inventory")
    elif "function" in pins:
        run.step("class-inventory", lambda log: check_inventory(root, args.function, pins["function"], log))
    else:
        run.skip("class-inventory", "no valid function-driver pin")
    if bump_mode:
        def update(log):
            proposed = dict(pins)
            if args.bump_class_pin:
                proposed["function"] = heads["function"]
            if args.bump_core_pins:
                proposed["core"] = proposed["ehci"] = heads["core"]
            target = root if args.dry_run else HERE.parent
            if not args.dry_run:
                CUT["assert_checkout"](target, git(target, "rev-parse", "HEAD"), detached=False)
                require({key: read_pin(target, key) for key in PIN_PATHS} == pins,
                        "The launcher's pins differ from the frozen candidate")
            bump(target, args.function, proposed, args)
            require({key: read_pin(target, key) for key in PIN_PATHS} == proposed,
                    f"{target}: written pins differ from the proposal")
            if target != root:
                bump(root, args.function, proposed, args)
            write_line(log, f"Updated {target} for validation: {proposed}")
        run.step("bump-pins", update)
        pins.clear()
        run.step("verify-edited-pins", lambda log: check_pins(root, args, heads, pins, log))

    env = dict(os.environ, GIT_OPTIONAL_LOCKS="0", PYTHONDONTWRITEBYTECODE="1",
               PYTHONUNBUFFERED="1", RDCU_PYTHON=sys.executable, GIT_TERMINAL_PROMPT="0")
    tmp = work / "tmp"
    tmp.mkdir()
    env.update(TEMP=str(tmp), TMP=str(tmp), TMPDIR=str(tmp))
    if env.get("RDCU_WATCOM"):
        env["WATCOM"] = env["RDCU_WATCOM"]
    env.pop("RDCU_CORE_DIR", None)

    dependencies = {}
    for key, repo in (("core", args.core), ("function", args.function)):
        if key not in pins:
            run.skip(f"checkout-{key}", "no valid pin")
            continue
        def detach(log):
            dependencies[key] = checkout(repo, work / key, pins[key])
            write_line(log, f"{key} {pins[key]} -> {dependencies[key]}")
        run.step(f"checkout-{key}", detach)
    core, fd = dependencies.get("core"), dependencies.get("function")
    if core:
        env.update(RDCU_CORE_ROOT=str(core), RDCU_CORE=str(core))
    if fd:
        env["RDCU_FUNCTION_DIR"] = str(fd)

    def ps(name, file, *flags):
        return run.step(name, lambda log: command(PS(root / file, *flags), root, log, env))

    # The two host suites (the installer's and the core's xHCI one) are independent of each other, of the
    # checks below and of the package build, and take most of the rehearsal's time: they run in the
    # background from here, each recording its own step when it ends, and are waited for before the
    # rehearsal ends (join_background, also on the way out of a failed step).
    threads = []

    def background(name, action):
        def target():
            try:
                run.step(name, action)
            except BaseException as error:      # even a failure of the recording itself fails the rehearsal
                with run.lock:
                    run.failed = True
                    write_line(run.report, f"{name} | 0.000 | 1 | background step stopped: {error}")
        thread = threading.Thread(target=target, name=name)
        thread.start()
        threads.append(thread)

    def join_background():
        for thread in threads:
            thread.join()

    def py(name, file, *flags):
        return run.step(name, lambda log: command([sys.executable, "-I", "-B", root / file, *flags],
                                                  root, log, env))

    ps("version-source", "scripts/check-version.ps1")
    if re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", args.branch):
        run.step("version-release-branch", lambda log: command(
            PS(HERE / "check-version.ps1", "-Root", root, "-ExpectedVersion", args.branch), root, log, env))
    ps("version-release-files", "scripts/check-version.ps1", "-ReleaseFiles")
    if args.readme:
        # Use the launcher's check so older candidates get the same readme preflight.
        run.step("version-release-readme", lambda log: command(
            PS(HERE / "check-version.ps1", "-Root", root, "-ReleaseFiles", "-ReadmeOnly",
               "-DownloadReadme", args.readme, "-ReleaseDate", args.date.isoformat()), root, log, env))
    if core and fd:
        def installer(log):
            cache = args.cache / "host"
            with CUT["host_lock"](cache, "windows-source"):
                return command(PS(root / "tests/run-host-tests.ps1", "-CoreDir", core, "-ClassDir", fd,
                                  "-CacheDir", cache / "windows-source"), root, log, env)
        background("installer-host", installer)
    else:
        run.skip("installer-host", "dependency checkout failed")

    background("xhci-host-if-changed", lambda log: xhci_host(root, core, candidate, log, env))
    ps("arrival-sha", "scripts/check-arrival-sha.ps1")
    py("arrival-evidence", "scripts/check-arrival-evidence.py")
    py("arrival-guard", "scripts/arrival-installer/check-guard.py")
    ps("check-text", "scripts/check-text.ps1")
    ps("check-lists", "scripts/check-lists.ps1", "-Check")
    ps("check-otherpkgs", "scripts/check-otherpkgs.ps1")
    if core:
        ps("check-settings", "scripts/check-settings.ps1", "-CoreDir", core)
    else:
        run.skip("check-settings", "core checkout failed")
    ps("check-version", "scripts/check-version.ps1")
    if bump_mode:
        ps("bump-driverver", "scripts/check-driverver.ps1", "-Source")
        run.step("bump-inventory", lambda log: check_inventory(root, args.function, pins["function"], log))
        run.skip("release-cut", "pin edits require a committed candidate")
        join_background()
        return

    cut = args.out / "cut"
    flags = ["-DryRun", "-Commit", candidate, "-Sign", "None", "-WholeCheckSuite",
             "-ReleaseDate", args.date.isoformat(), "-Out", cut, "-CacheDir", args.cache,
             "-CoreDir", args.core, "-ClassDir", args.function]
    scope = CUT["expected_scope"](CUT["version_at"](root))
    if scope is not None:
        flags += ["-ReleaseScope", scope]
    if args.readme:
        flags += ["-Readme", args.readme]

    cut_seconds = 0.0

    def build(log):
        nonlocal cut_seconds
        started = None
        try:
            with heavy_slot(args, log), log.open("ab") as stream:
                started = monotonic()
                with subprocess.Popen(PS(HERE / "release-cut.ps1", *flags), cwd=root, env=env,
                                      stdout=stream, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL) as child:
                    first = 0
                    while child.poll() is None:
                        first = record_cut_steps(run, cut, first)
                        sleep(1)
                    cut_seconds = monotonic() - started
                    record_cut_steps(run, cut, first, final=True)
                    if child.returncode:
                        raise subprocess.CalledProcessError(child.returncode, child.args)
        except subprocess.CalledProcessError as error:
            return error.returncode
        finally:
            if started is not None and not cut_seconds:
                cut_seconds = monotonic() - started

    def download_details(log):
        for path in paths:
            if path.is_file():
                write_line(log, f"{PACK['zip_digest'](path)}  {path.stat().st_size} bytes  {path}")

    base_zip = cut / "src/windows/out/dl/rdcu-release.zip"
    downloads_dir = cut / "downloads"
    try:
        run.step("release-cut", build)
        paths = []
        images = []
        has_base = base_zip.is_file()
        if has_base or downloads_dir.is_dir():
            version = CUT["cut_version"](CUT["load_meta"](cut))
            _, *image_names = PACK["downloads"](version)
            images = [base_zip.parent / "f6/release" / name for name in image_names]
            paths = [downloads_dir / name for name in PACK["download_files"](version)]
            for artifact in (base_zip, *images):
                paths.extend((artifact, PACK["F6"]["hash_path"](artifact)))
        if args.keep_candidate:
            if has_base:
                run.step("keep-candidate", lambda log: keep_candidate(
                    cut, base_zip, images, heads, candidate, pins, cut_seconds, log))
            else:
                run.skip("keep-candidate", "no unsigned base ZIP was produced")
        if any(path.is_file() for path in paths):
            run.step("zip-sha256", download_details)
        else:
            run.skip("zip-sha256", "no download artifacts were produced")
        if args.fill_sign_win:
            run.step("fill-sign-win", lambda log: command(
                [sys.executable, "-I", "-B", HERE / "fill-sign-win.py", args.fill_sign_win, cut], root, log, env))
    finally:
        join_background()
        if args.dry_run and (cut / "src").is_dir():
            def cleanup(log):
                source = (cut / "src").resolve()
                require(source == cut / "src" and args.out in source.parents,
                        f"Unexpected temporary source path {source}")
                remove_cut_source(source)
                write_line(log, f"Removed {source}")
            run.step("cut-cleanup", cleanup)


def remove_cut_source(source):
    def retry_readonly(unlink, name, exc_info):
        error = exc_info[1]
        if unlink is not os.unlink or getattr(error, "winerror", None) != 5:
            raise error
        relative = Path(name).relative_to(source)
        if not relative.parts or ".." in relative.parts:
            raise error

        # Check each component before inspecting the next one through it.
        current = source.parent
        for part in (source.name, *relative.parts):
            current /= part
            info = current.lstat()
            if info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                raise error
        if (not stat.S_ISREG(info.st_mode) or info.st_nlink != 1
                or not info.st_file_attributes & stat.FILE_ATTRIBUTE_READONLY):
            raise error

        # Windows Python before 3.13 needs the lstat checks above for chmod.
        options = {"follow_symlinks": False} if os.chmod in os.supports_follow_symlinks else {}
        os.chmod(current, info.st_mode | stat.S_IWRITE, **options)
        unlink(current)

    shutil.rmtree(source, onerror=retry_readonly)


def check_inventory(root, fd, pin, log):
    inventory = inventory_at(root, fd, pin)
    write_line(log, f"{INVENTORY}: {len(inventory)} files agree with {pin}:releases/MANIFEST.md")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "core", "function", "out", "cache", "worktree-parent", "heavy-lock"):
        parser.add_argument("--" + name, type=CUT["directory"], required=True)
    for name in ("readme", "fill-sign-win"):
        parser.add_argument("--" + name, type=CUT["directory"])
    for name in ("dry-run", "keep-candidate", "bump-class-pin", "bump-core-pins"):
        parser.add_argument("--" + name, action="store_true")
    for name in ("branch", "lane"):
        parser.add_argument("--" + name, required=True)
    parser.add_argument("--commit")
    parser.add_argument("--date", required=True, type=CUT["release_day"])
    args = parser.parse_args()
    if args.fill_sign_win and args.dry_run:
        parser.error("-FillSignWin requires retaining the source tree. Omit -DryRun.")
    os.environ["GIT_OPTIONAL_LOCKS"] = "0"
    for path in filter(None, (args.out, args.cache, args.worktree_parent, args.fill_sign_win)):
        require(all(path != repo and repo not in path.parents for repo in (args.windows, args.core, args.function)),
                f"{path}: must be outside the three shared checkouts")
    run = Run(args.out)

    def start(log):
        nonlocal frozen
        frozen = freeze(args, log)

    frozen = None
    if not run.step("freeze", start):
        def rehearsal(log):
            with TemporaryDirectory(prefix="cut-", dir=args.worktree_parent) as work:
                write_line(log, f"Detached worktrees under {work}")
                cut_run(args, run, Path(work), *frozen)
        run.step("rehearsal", rehearsal)
    write_line(run.report, f"Result | exit {int(run.failed)}")
    return int(run.failed)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
