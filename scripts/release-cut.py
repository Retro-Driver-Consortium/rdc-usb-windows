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

SCOPE_DENY_FILES = {"98-up": "release-scope-deny.txt", "noboot": "release-scope-deny-noboot.txt"}
# The scope each release is cut with, from the version named on up (maintainers):
# 0.1.5.0 carries the 95 and nt3-4 folders but no USB boot. A later release
# adds its row (full, when USB boot lands). Earlier releases are not bound.
EXPECTED_SCOPE = (((0, 1, 5, 0), "noboot"),)
WORD = r"[\w.<>-]"
FOLDER_TOKEN = re.compile(rf"(?<!{WORD})({WORD}+(?:[\\/]{WORD}+)*[\\/]?)")
SHIPPED_SOURCE_READMES = ("src/installer/README.TXT", "src/tree/README.TXT", "src/wdm/mark/README.TXT")
SOURCE_RELEASE_NOTES = ("docs/using/release-notes.md", "docs/using/release-notes-{version}.md")
# Keep the shared source patterns in step with md2txt.py.
# Its LICENSE-docs.md allowance applies only to the generated reference.
# The download file has no allowance in md2txt.py.
SOURCE_POINTER = re.compile(r"(?<![\w.-])(?:docs|src)[\\/](?:[\w.-]+[\\/])*[\w.-]*|"
                            r"[\w.-]+\.md(?![\w-]|\.\w)|\bdesign(?:[ \t]+|[ \t]*\n[ \t]*)records?\b|\broadmap\b",
                            re.IGNORECASE)
# What a package text may say of a family of systems; the folders that carry
# each family are asked of the deny list itself (probe path), never listed here.
FAMILY_CLAIMS = (
    ("Windows 95", "95/x", re.compile(r"\bWin(?:dows )?95\b", re.I)),
    ("Windows NT 3.1 to 4.0", "nt3-4/x", re.compile(r"\bNT 3\.\d+|\bNT 4(?:\.0)?\b", re.I)),
    # USB and boot in one clause, within two words of each other, in either order
    # ("USB boot", "To boot Windows from USB"); Secure Boot and BOOT.INI are no claim.
    ("USB boot", "boot/x", re.compile(
        r"\bUSB\b(?:\W+[\w-]+){0,2}?\W+(?<!secure )boot(?:s|ing|ed)?\b(?!\.ini)|"
        r"(?<!secure )\bboot(?:s|ing|ed)?\b(?!\.ini)(?:\W+[\w-]+){0,2}?\W+USB\b", re.I)),
)
# A sentence with one of these phrases defers or denies what it names and is no claim.
# A sentence that mixes a deferral with a claim ("USB boot is for release 2, but this
# release supports Windows 95.") passes: a known limit of this tripwire.
DEFERRED = re.compile(r"outside this release|release 2|later release|next release|will be available|"
                      r"not (?:supported|included|carried|offered|part|available|shipped|in)\b|"
                      r"no longer|retired|dropped|not for", re.I)


def scope_deny(scripts, scope):
    """The compiled deny list of a scope, read from the file the packaging reads; None for full."""
    if scope == "full":
        return None
    return re.compile((Path(scripts) / SCOPE_DENY_FILES[scope]).read_text(encoding="ascii").strip(),
                      re.IGNORECASE)


def readme_scope_problems(name, text, deny):
    """Folders and system claims in a package text that the scope's deny list strips."""
    problems = []
    if deny is None:
        return problems
    seen = set()
    for token in FOLDER_TOKEN.findall(text):
        token = token.rstrip(".,;:-")
        if "\\" not in token and "/" not in token:
            continue
        # A path on Windows media (<media>\boot\bcd, efi\...) is no package folder.
        if token.startswith("<") or token.lower().startswith(("efi\\", "efi/")):
            continue
        path = re.sub(r"<[^>]*>", "x", token).replace("\\", "/")
        if path not in seen and deny.search(path):
            seen.add(path)
            problems.append(f"{name}: names {token}, which this scope strips")
    lines = [re.sub(r"(?i)^\s*(?:rem|::)\s+", "", line) for line in text.replace("\r\n", "\n").split("\n")]
    sentences = [part for block in re.split(r"\n\s*\n|\n\s*-\s", "\n".join(lines))
                 for part in re.split(r"(?<=[.;])\s+", " ".join(block.split()))]
    for family, probe, claim in FAMILY_CLAIMS:
        if deny.search(probe):
            hit = next((sentence for sentence in sentences
                        if claim.search(sentence) and not DEFERRED.search(sentence)), None)
            if hit:
                problems.append(f"{name}: claims {family}, whose folders this scope strips: {hit[:100]}")
    return problems


def draft_marker_problems(name, text):
    """Report each inline wording status at the line where it starts."""
    text = text.replace("\r\n", "\n").replace("\r", "\n")
    # Bold DRAFT. (closed or not), plain DRAFT. at a line start (with optional
    # Markdown prefixes) or after a sentence, (draft, and draft wording.
    # Consume "wording" after "(draft" so the overlapping phrase is reported once.
    markdown_prefix = (r"(?:(?:#{1,6}|[0-9]+[.)])[ \t]+|"
                       r"[-*+][ \t]+(?:\[[ xX]\][ \t]+)?|>[ \t]*)")
    markers = re.finditer(
        r"(\*\*DRAFT\.(?:\*\*)?|__DRAFT\.(?:__)?)|"
        rf"(?:^[ \t]*{markdown_prefix}*|(?<=[.!?] )[ \t]*)(DRAFT\.)|"
        r"(?i:(\(draft\b)(?:\s+wording\b)?|(\bdraft\s+wording\b))",
        text, re.MULTILINE)
    problems = []
    for match in markers:
        line = text.count("\n", 0, match.start()) + 1
        marker = " ".join(match[match.lastindex].split())
        problems.append(f"{name}:{line}: draft marker {marker}")
    return problems


def check_draft_markers(texts, log, *, dry_run):
    problems = [problem for name, text in texts for problem in draft_marker_problems(name, text)]
    require(dry_run or not problems, "draft wording must be approved before a release cut\n" + "\n".join(problems))
    if problems:
        with log.open("a", encoding="utf-8") as stream:
            stream.writelines(f"warning: {problem}\n" for problem in problems)


def package_texts(tree):
    """(name, text) of every text file of a package tree, USBDRV included."""
    tree = Path(tree)
    return [(path.relative_to(tree).as_posix(), path.read_text(encoding="ascii", errors="replace"))
            for path in sorted(tree.rglob("*"))
            if path.is_file() and path.suffix.lower() in (".txt", ".bat", ".cmd", ".md")]


def source_pointer_problems(name, text):
    """Name source-only references in a shipped text, with their line numbers."""
    text = "\n".join(text.splitlines())
    problems = []
    for match in SOURCE_POINTER.finditer(text):
        if match[0] != "LICENSE-docs.md":
            number = text.count("\n", 0, match.start()) + 1
            reference = " ".join(match[0].rstrip(".").split())
            problems.append(f"{name}:{number}: names source reference {reference}")
    return problems


def package_pointer_problems(texts):
    """Report source references in staged text."""
    return [problem for name, text in texts for problem in source_pointer_problems(name, text)]


def check_scope_texts(texts, scripts, scope, *, pointer_problems=()):
    """Fail naming every scope violation and any supplied source-reference findings."""
    deny = scope_deny(scripts, scope)
    problems = [problem for name, text in texts for problem in readme_scope_problems(name, text, deny)]
    messages = []
    if problems:
        messages.append(f"The package text disagrees with release scope {scope}: " + "; ".join(problems))
    if pointer_problems:
        messages.append("The package text names source references:\n" + "\n".join(pointer_problems))
    require(not messages, "\n".join(messages))
    return f"{len(texts)} package text(s) agree with scope {scope}.\n"


def expected_scope(version):
    """The scope a version is to be cut with, or None where no row binds it."""
    number = tuple(map(int, version.split(".")))
    rows = [scope for first, scope in EXPECTED_SCOPE if number >= first]
    return rows[-1] if rows else None


def check_scope_guard(version, args):
    """A cut with another scope than the version's own is an exception, with a reason on record."""
    expected = expected_scope(version)
    if expected is None or args.scope == expected:
        return ""
    reason = (getattr(args, "scope_strip_reason", "") or "").strip()
    require(getattr(args, "allow_scope_strip", False) and reason,
            f"Version {version} is cut with scope {expected}: scope {args.scope} differs "
            "and needs --allow-scope-strip with --scope-strip-reason")
    require(reason.isascii(), "The scope strip reason must be ASCII")
    return reason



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
             "WARN (PENDING)" if result == "GATES PENDING" else True)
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


GATE_SUITES = ("stress", "upgrade", "install")
REHEARSAL_MARKER = "REHEARSAL.txt"
# With a previous release in the evidence these optional upgrade legs block the release.
NATIVE_UPGRADE = ("98se-upg", "98se-uas", "xp-upg", "7x64-uas", "10x64-restage")


def gate_verdict(code, verdict, suite, commit, payload=None, package=None):
    if code == 1:
        return "FAIL"
    candidate = verdict.get("candidate") if isinstance(verdict, dict) else None
    if isinstance(candidate, dict):
        evidence_commit = str(candidate.get("commit", ""))
        evidence_payload = str(candidate.get("payload_sha256", ""))
        # A folder candidate records its staged ZIP hash apart from its listing hash.
        evidence_package = str(candidate.get("zip_sha256") or candidate.get("sha256", ""))
        if evidence_commit.lower() != commit.lower() or (
                payload and evidence_payload and evidence_payload.lower() != payload.lower()) or (
                package and evidence_package.lower() != package.lower()):
            return "UNDECIDED"
    if suite == "upgrade" and isinstance(verdict, dict) and verdict.get("previous"):
        rows = {leg.get("id"): leg.get("verdict") for leg in verdict.get("legs", []) if isinstance(leg, dict)}
        states = [rows.get(leg, "missing") for leg in NATIVE_UPGRADE]
        if "FAIL" in states:
            return "FAIL"
        if any(state not in ("PASS", "FLAKE-PASS") for state in states):
            return "UNDECIDED"
    if code == 0 and isinstance(candidate, dict) and HEX64.fullmatch(evidence_payload):
        if verdict.get("schema") == 1 and verdict.get("suite") == suite and verdict.get("verdict") == "PASS":
            return "PASS"
    return "UNDECIDED"


def judge(root, out, evidence, commit, dry, log, payload=None, package=None, folder="gates"):
    """Judge both suites' evidence for the commit.

    A suite whose evidence is absent is not a mismatch: a real cut signs first and the
    gates are recorded afterwards against the signed ZIP (record_gates), so absent evidence
    on a real cut gives GATES PENDING. Evidence that is present but stale, incomplete or for
    another commit or payload is UNDECIDED and refuses a real cut, and a failing suite
    always refuses. `package` is the SHA-256 of the signed ZIP the evidence must name.
    """
    results = []
    absent = []
    if payload:
        log.write_text(f"Cut unsigned payload SHA-256 {payload}\n", encoding="ascii")
    for suite in GATE_SUITES:
        script = root / "tests/guests" / suite / "gate.py"
        target = out / folder / suite
        target.mkdir(parents=True)
        suite_log = target / "judge.log"
        verdict = None
        code = None
        present = bool(evidence) and (evidence / suite).exists()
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
            if not present:
                # Genuinely no evidence. Evidence that is there but cannot be judged (no gate
                # script, not a folder) is undecided and refuses a real cut.
                absent.append(suite)
        result = gate_verdict(code, verdict, suite, commit, payload, package)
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
        if dry:
            return "GATES UNDECIDED"
        undecided = {suite for suite, result in zip(GATE_SUITES, results) if result == "UNDECIDED"}
        require(undecided <= set(absent), f"GATES UNDECIDED, see {log}")
        with log.open("a", encoding="ascii") as stream:
            stream.write("GATES PENDING: to be recorded against the signed ZIP\n")
        return "GATES PENDING"
    if not dry and package is None:
        # Evidence judged before signing names no ZIP, so it cannot pass the signed
        # download: it only had to hold no failure. The gates are recorded afterwards.
        with log.open("a", encoding="ascii") as stream:
            stream.write("GATES PENDING: the evidence names no signed ZIP; record-gates decides\n")
        return "GATES PENDING"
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
    require(args.dry_run or b"TO BE WRITTEN" not in content,
            f"{source}: release readme contains TO BE WRITTEN; complete it before a release cut")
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
                     "build-release.py", "repack-release.py", "verify-downloads.py", "check-f6-oem.py",
                     "stamp-pe.py", "make-packages.ps1", "make-f6-floppy.ps1", "check-version.ps1", "check-draft-markers.ps1",
                     "release-cut-gates.ps1"):
            require((tooling / leaf).read_bytes() == (HERE / leaf).read_bytes(),
                    f"Run the cut from the tagged tooling ({leaf} differs)")
    version = version_at(root)
    if not args.dry_run and PACK["settings_wanted"](version):
        require((tooling / "md2txt.py").read_bytes() == (HERE / "md2txt.py").read_bytes(),
                "Run the cut from the tagged tooling (md2txt.py differs)")
    require(not args.version or args.version == version, f"-Version must agree with the source header ({version})")
    previous = previous_snapshot(args, root, version)
    require(args.dry_run or not (root / "releases" / version / "SHA256.TXT").is_file(),
            f"Version {version} already has a published snapshot")
    strip_reason = step(out, "scope-guard", lambda log: check_scope_guard(version, args),
                        keep_going=args.dry_run) or ""
    readme = step(out, "release-readme", lambda log: readme_for(args, root, version, previous),
                  keep_going=args.dry_run)

    def readme_scope(log):
        text = Path(readme or out / "readme.txt").read_text(encoding="ascii")
        texts = [("readme.txt", text)]
        # From the first version with a scope (0.1.5.0) the download carries INTEGRATE.TXT, which the repack
        # adds from the source tree; it is read under the same scope.
        if expected_scope(version):
            integrate = root / "docs/using/integrate.txt"
            require(integrate.is_file(), f"{integrate}: the download's INTEGRATE.TXT source is missing")
            texts.append(("INTEGRATE.TXT", integrate.read_text(encoding="ascii")))
        if PACK["settings_wanted"](version):
            command([sys.executable, "-I", "-B", tooling / "md2txt.py", "--root", root,
                     "--out", "docs/using/settings.txt", "--check"], root, log)
            settings = root / PACK["SETTINGS_SOURCE"]
            texts.append((PACK["SETTINGS"], settings.read_text(encoding="ascii")))
        shipped_texts = texts + [(name, (root / name).read_text(encoding="ascii"))
                                 for name in SHIPPED_SOURCE_READMES if (root / name).is_file()]
        release_notes = [root / name.format(version=version) for name in SOURCE_RELEASE_NOTES]
        notes_texts = [(path.relative_to(root).as_posix(), path.read_text(encoding="ascii"))
                       for path in release_notes if path.is_file()]
        check_draft_markers(shipped_texts + notes_texts, log, dry_run=args.dry_run)
        problems = [problem for name, text in shipped_texts for problem in source_pointer_problems(name, text)]
        require(not problems, "Shipped text names source references:\n" + "\n".join(problems))
        with log.open("a", encoding="ascii") as stream:
            stream.write(check_scope_texts(texts, tooling, args.scope))

    step(out, "readme-scope", readme_scope, keep_going=args.dry_run)
    check = HERE / "check-draft-markers.ps1"
    step(out, "check-draft-markers", lambda log: command(
        PS(check, "-Root", root, "-Readme", Path(readme or out / "readme.txt")), root, log),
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
            "previous": str(previous) if previous else "",
            "previous_manifest": sha256((previous / "SHA256.TXT").read_bytes().replace(b"\r\n", b"\n")).hexdigest()
            if previous else "", "readme": str(readme or out / "readme.txt"),
            "date": args.date.isoformat(), "scope": args.scope, "scope_strip_reason": strip_reason, "pins": pins, "sign": args.sign,
            "dry_run": args.dry_run, **{name: str(path) for name, path in copies.items()}}
    return meta


def paths(meta):
    return (Path(meta[key]) for key in ("root", "tooling", "core", "ehci", "function"))


def workers_argument(script):
    """-Workers 1 for a self-test script that takes an allowance (a candidate before it does has none)."""
    return ["-Workers", "1"] if "[int]$Workers" in Path(script).read_text(encoding="ascii") else []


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


# The one reason a self-test case may be skipped (tests/test-checks.ps1,
# $script:PrivilegeSkip): Windows refused a symbolic link for lack of privilege.
PRIVILEGE_SKIP = "symbolic links need a privilege this shell lacks"


def verify_check_shards(outputs, expected):
    seen = set()
    for index, output in enumerate(outputs):
        cases = re.findall(r"(?m)^CASE (\d+)\.(\d+)\.(\d+): (.+)$", output)
        skips = re.findall(r"(?m)^SKIP (\d+)\.(\d+)\.(\d+): (.+?)\r?$", output)
        totals = re.findall(r"(?m)^All (\d+) cases passed\s*$", output)
        require(cases and totals == [str(len(cases))], f"Shard {index + 1}: missing or failed cases")
        for group, line, ordinal, text in skips:
            require(text.endswith(": " + PRIVILEGE_SKIP),
                    f"Shard {index + 1}: case {group}.{line}.{ordinal} skipped for a reason the cut does not accept: {text}")
        for group, line, ordinal, _ in cases + skips:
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
                   f"{index + 1}/{count}", *workers_argument(script)), root, outputs[index], env)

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


def worker_budget(total, extra_core):
    """One budget of `total` workers for the cut: each job's share, and its weight against the budget.

    A job's weight is the most workers it can have at once: the build's own pool, the host suites'
    pool (passed to the runner), the check shards (each with one scheduler worker beside it), and one
    for each of the other jobs. A job heavier than the budget runs alone."""
    total = max(1, total)
    singles = 4 if extra_core else 3
    build = max(1, total // 3)
    host = max(1, total // 4)
    shards = max(1, total - build - host - singles - 6)
    weights = {"shipped-build": build, "source-checks": 1, "check-self-tests": shards, "scheduler-fixtures": 6,
               "windows-host": host, "core-host": 1, "ehci-core-host": 1}
    return {"build": build, "host": host, "shards": shards,
            "weights": {name: min(total, weight) for name, weight in weights.items()}}


def run_weighted(jobs, weights, total, work, report, keep_going=False):
    """Run jobs so that the weights of those running never add up to more than `total`.

    Jobs start in order; a failure stops starting more unless keep_going. Raises ValueError if any failed."""
    import threading
    condition = threading.Condition()
    state = {"used": 0, "failed": False}
    errors = []

    def one(job, weight):
        started = time.monotonic()
        error = None
        try:
            work(job)
        except BaseException as caught:  # reported below, with the job
            error = caught
        try:
            report(job, error, time.monotonic() - started)
        except BaseException as caught:  # a report that cannot be written fails the job too
            error = error or caught
        finally:
            with condition:
                state["used"] -= weight
                if error is not None:
                    state["failed"] = True
                    errors.append(error)
                condition.notify_all()

    threads = []
    for job in jobs:
        weight = min(total, max(1, weights.get(job[0], 1)))
        with condition:
            while state["used"] + weight > total:
                condition.wait()
            if state["failed"] and not keep_going:
                break
            state["used"] += weight
        thread = threading.Thread(target=one, args=(job, weight))
        thread.start()
        threads.append(thread)
    for thread in threads:
        thread.join()
    if errors:
        raise ValueError("One or more parallel steps failed")


def run_scheduler_fixtures(root, out, log, env, workers, run=None):
    """The checks that need several processes of their own, each command with a log of its own.

    The commands use at most `workers` processes at once (the weight of the job in the budget), and
    their logs are named in the job's log and in the report."""
    run = run or RUN
    if not (root / "tests/test-stepsched.ps1").is_file():
        log.write_text("The tree has no scheduler self-test.\n", encoding="ascii")
        return
    commands = (
        ("scheduler-fixtures-stepsched",
         PS(root / "tests/test-stepsched.ps1", "-WorkDir", out / "check-fixtures-sched", "-Workers", str(workers))),
        ("scheduler-fixtures-checks",
         PS(root / "tests/test-checks.ps1", "-WorkDir", out / "check-fixtures-jobs", "-Shard", "5/100",
            "-Workers", str(min(2, workers)))))
    log.write_text("".join(f"{name}: {out / 'logs' / (name + '.log')}\n" for name, _ in commands), encoding="utf-8")
    failures = []
    for name, argv in commands:
        part = out / "logs" / f"{name}.log"
        started = time.monotonic()
        rc = run(argv, root, part, env)
        report(out, name, rc == 0, time.monotonic() - started, part)
        if rc != 0:
            failures.append(f"{name} exited {rc}, see {part}")
    require(not failures, "; ".join(failures))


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
    budget = worker_budget(args.jobs, ehci != core)
    build_jobs = budget["build"]
    shard_jobs = budget["shards"]
    host_jobs = budget["host"]
    build = [sys.executable, "-I", "-B", scripts / "build-release.py", "--root", root, "--core", core,
             "--ehci", ehci, "--function", fd, "--scope", args.scope,
             "--cache", args.cache, "--jobs", str(build_jobs), "--logs", out / "logs/build"]
    if args.dry_run:
        build += ["--dry-run"]
    if args.boot_inputs:
        build += ["--boot-inputs", args.boot_inputs]
    # One process: the cut already runs its jobs side by side, and counts this one as one.
    source = PS(scripts / "build.ps1", "-SourceChecksOnly", "-Jobs", "1", "-Root", root, "-CoreDir", core,
                "-ReleaseScope", args.scope)
    jobs = [("shipped-build", build, root), ("source-checks", source, root),
            ("check-self-tests", None, root), ("scheduler-fixtures", None, root), ("windows-host", None, root),
            ("core-host", None, core)]
    if ehci != core:
        jobs.append(("ehci-core-host", None, ehci))

    def run_job(job):
        name, argv, repo = job
        log = out / "logs" / f"{name}.log"
        if argv is not None:
            command(argv, repo, log, env)
            return
        if name == "scheduler-fixtures":
            # The checks that need several processes of their own run here, on the workers this job is
            # weighed for; the shards run with one.
            check_env = dict(env)
            check_env.pop("RDCU_RELEASE_BUILD")
            run_scheduler_fixtures(root, out, log, check_env, budget["weights"]["scheduler-fixtures"])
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
                command(PS(candidate, "-WorkDir", out / "check-fixtures", *workers_argument(candidate)), root, log, check_env)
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
                          "-CoreDir", core, "-ClassDir", fd, "-CacheDir", host_cache / key,
                          "-Jobs", str(host_jobs))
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
        run_weighted(jobs, budget["weights"], max(1, args.jobs), run_job, job_report,
                     keep_going=args.dry_run)
    except ValueError:
        if not args.dry_run:
            raise

    baseline = root / "out/dl"
    staged = baseline / "base/release"
    check_outputs(out, meta, env, staged, baseline)

    def gates(log):
        return judge(root, out, args.gate_evidence, meta["commit"], args.dry_run, log,
                     meta.get("unsigned_payload_sha256"))
    def unsigned(log):
        files = checked_payload(staged, expected_unsigned(baseline, meta["version"]))
        inventory = {name: PACK["zip_digest"](file) for name, file in files.items()}
        require({name.lower(): digest for name, digest in inventory.items()} == expected_unsigned(baseline, meta["version"]),
                "Unsigned package bytes differ from the manifest")
        meta["unsigned"] = inventory
        meta["unsigned_payload_sha256"] = sha256(PACK["manifest"](meta["unsigned"])).hexdigest()
        log.write_text(f"{meta['unsigned_payload_sha256']}\n", encoding="ascii")
    run("unsigned-inventory", unsigned)
    meta["gates"] = run("gates", gates) or "GATES FAIL"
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


def checked_payload(root, expected=None, digests=False):
    actual = PACK["tree"](root)
    require(actual, f"Missing or empty payload: {root}")
    expected = {name.lower(): digest for name, digest in expected.items()} if expected is not None else None
    if expected is not None:
        require(expected and {name.lower() for name in actual} == expected.keys(),
                f"{root}: payload inventory differs from its manifest")
    require_files(*actual.values())
    if digests and expected is not None:
        for name, path in actual.items():
            require(PACK["zip_digest"](path) == expected[name.lower()], f"{path}: bytes differ from the manifest")
    return actual


def manifest_at(path):
    require_files(path)
    return PACK["VERIFY"]["sums"](path.read_bytes())


def cut_version(meta):
    version = meta.get("version")
    require(isinstance(version, str) and re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", version),
            "cut.json must contain a release version with four numeric components")
    return version


version_has_f6 = PACK["VERIFY"]["version_has_f6"]


def expected_unsigned(baseline, version):
    require_files(baseline / "rdcu-release.zip")
    names = manifest_at(baseline / "base/release/SHA256.TXT")
    verify = PACK["VERIFY"]
    required = verify["REQUIRED"] | verify["TREE_REQUIRED"]
    if version_has_f6(version):
        required |= verify["F6_REQUIRED"]
    missing = required - names.keys()
    require(not missing, f"Unsigned package inventory is missing {sorted(missing)}")
    return names


def check_outputs(out, meta, env, staged, baseline):
    root, scripts, core, _, fd = paths(meta)
    version = cut_version(meta)
    run = partial(step, out, keep_going=meta["dry_run"])

    def run_output_check(name, command_flags, log, *, package=False):
        if package or not meta["dry_run"]:
            checked_payload(staged, expected_unsigned(baseline, version))
        command(PS(scripts / (name + ".ps1"), *command_flags), root, log, env)

    for name, command_flags in (
            ("check-imports", ["-Flavour", "release", "-ReleaseScope", meta["scope"]]),
            ("check-names", ["-ReleaseOnly"]), ("check-no-winwdm-ndis", ["-Require"]),
            ("check-paths", ["-CoreDir", core]),
            ("check-keys", []), ("check-driverver", ["-Release"])):
        run(name, lambda log: run_output_check(name, ["-Root", root, *command_flags], log))
    run("check-98me", lambda log: run_output_check("check-98me", ["-Root", staged, "-RequireOffers"], log,
                                                   package=True))

    def verify_unsigned(log):
        checked_payload(staged, expected_unsigned(baseline, version))
        verifier = scripts / "verify-downloads.py"
        args = [sys.executable, "-I", verifier, baseline, out / "verified-unsigned",
                "--release-scope", meta["scope"]]
        # Rehearsals can select a verifier from before the F6 version gate.
        options = verifier.read_text(encoding="ascii")
        if "--build-version" in options:
            args += ["--root", root, "--build-version", version]
        if "--allow-unsigned" in options:
            args.append("--allow-unsigned")
        command(args, root, log, env)

    run("verify-unsigned-downloads", verify_unsigned)

    def staged_texts(log):
        texts = package_texts(staged)
        check_draft_markers(texts, log, dry_run=meta["dry_run"])
        pointers = package_pointer_problems(texts)
        with log.open("a", encoding="ascii") as stream:
            stream.write(check_scope_texts(texts, scripts, meta["scope"], pointer_problems=pointers))

    run("package-text-scope", staged_texts)
    run("package-draft-markers", lambda log: command(
        PS(HERE / "check-draft-markers.ps1", "-Root", root, "-PackageDir", staged), root, log, env))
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
        audit_cut_warnings(audit_logs(out / "logs"), log, required=required, defaults=defaults,
                           dry_run=meta["dry_run"])

    run("warning-audit", warnings)


def audit_logs(directory):
    return {child for child in BUILD["tree_files"](directory)
            if child.suffix.lower() in BUILD["LOG_TYPES"]}


def audit_cut_warnings(files, log, *, required=(), defaults=(), dry_run=False):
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
            if dry_run and child in (log.with_name("readme-scope.log"), log.with_name("package-text-scope.log")):
                warnings = [line for line in warnings if not re.fullmatch(r"warning: .+:\d+: draft marker .+", line)]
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


def verify_signing_delta(original, signed, images, catalogs, *, certificate=True):
    additions = catalogs | ({"nt-x64/rdcutest.cer"} if certificate else set())
    require(images and catalogs and images <= original.keys() and
            all(path.startswith("nt-x64/") for path in images | additions),
            "Unexpected Windows signing plan")
    require(not original.keys() & additions and signed.keys() == original.keys() | additions,
            "Signing changed the release inventory")
    require({name for name in original if original[name] != signed[name]} == images,
            "Signing changed bytes outside its driver list or left a driver unchanged")


def verify_sign_changes(base, meta, plan_path):
    original = meta.get("unsigned")
    require(original, "Unsigned package inventory was not verified")
    signed = {name: PACK["zip_digest"](file) for name, file in checked_payload(base).items()}
    if meta["sign"] == "None":
        require(original == signed, "Unsigned payload changed")
        return
    plan = json.loads(plan_path.read_text(encoding="ascii"))
    images = set(plan["Images"])
    verify_signing_delta(original, signed, images, {row["Path"] for row in plan["Catalogs"]})
    audit = runpy.run_path(str(Path(meta["tooling"]) / "audit-release.py"))
    for name in images:
        unsigned = Path(meta["root"]) / "out/dl/base/release" / name
        read = audit["coff_timestamp"]
        require(read(unsigned.read_bytes()) == read((base / name).read_bytes()) is not None,
                f"{name}: signing changed the COFF timestamp")


def finish_cut(out, signer_thumbprint=None):
    if signer_thumbprint is not None:
        require(HEX40.fullmatch(signer_thumbprint), "Expected a 40-digit SHA-1 signer thumbprint")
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
        # The release download is made by the launcher's packaging script (a
        # rehearsal of an older candidate has none of its own), from the signed
        # payload, and read back by its own check (tasks 13.11, 13.13).
        unsigned = ["-AllowUnsigned"] if meta["sign"] == "None" else []
        command(PS(HERE / "make-packages.ps1", "-ReleaseZip", "-Root", root, "-Payload", base,
                   "-Readme", Path(meta["readme"]), "-ZipOut", dest, "-ReleaseDate", meta["date"],
                   "-Version", meta["version"], "-ReleaseScope", meta["scope"], *unsigned), root, log)

    run("check-signing-changes", lambda log: verify_sign_changes(base, meta, plan))
    run("repack", repack)

    final = out / "verified-final"
    def verify_final(log):
        require_files(*(dest / name for name in PACK["download_files"](meta["version"])))
        verifier = scripts / "verify-downloads.py"
        args = [sys.executable, "-I", verifier, dest, final, "--version",
                meta["version"], "--release-scope", meta["scope"]]
        options = verifier.read_text(encoding="ascii")
        if "--root" in options:
            args += ["--root", root]
        if "--candidate" in options:
            args.append("--candidate")
        if meta["sign"] == "None" and "--allow-unsigned" in options:
            args.append("--allow-unsigned")
        command(args, root, log)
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
        if signing:
            # The verifier's interface must match the launcher when cutting an older candidate.
            signer = [] if signer_thumbprint is None else ["-SignerThumbprint", signer_thumbprint]
            args = PS(HERE / "verify-release-signing.ps1", "-Base", payload, "-Plan", plan, *signer)
        else:
            args = audit_args(meta, payload) + extra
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

    # The signed download keeps every pinned function-driver file, the UAS set
    # in nt-x64/ and the shared certificate included (design record 0072,
    # section 2.4): the authoritative check, whatever the signing script did.
    def signed_fd(log):
        archive = dest / PACK["downloads"](meta["version"])[0]
        require_files(archive)
        signer = [] if signer_thumbprint is None else ["--signer-thumbprint", signer_thumbprint]
        command([sys.executable, "-I", "-B", HERE / "fill-sign-win.py", "--check-signed", archive, out,
                 *signer], root, log)

    if meta["sign"] != "None":
        run("signed-fd-check", signed_fd)

    def record(log):
        archive = dest / PACK["downloads"](meta["version"])[0]
        require_files(*(dest / name for name in PACK["download_files"](meta["version"])))
        require_signed_fd(out, meta)
        record_cut(out, meta, final_payload(), dest, log)
        # record-gates holds the gates to exactly this ZIP.
        meta["final_zip_sha256"] = PACK["zip_digest"](archive)
        save_meta(out, meta)

    run("record", record)


GUEST_NAMES = {"98se": "Windows 98 SE", "me": "Windows ME", "2000": "Windows 2000", "xp": "Windows XP",
               "7x64": "Windows 7", "10x64": "Windows 10", "764": "Windows 7", "1064": "Windows 10"}


def source_text(root):
    """The source by the Git trees of its folders: the release reaches main as one
    squashed commit, which keeps these and not the cut's commit."""
    rows = [line.split() for line in git(root, "ls-tree", "-d", "HEAD", "src", "scripts", "docs/using").splitlines()]
    return "the Git trees " + ", ".join(f"`{row[3]}` `{row[2]}`" for row in rows)


def install_legs_text(meta, archive, package, out, folder, evidence):
    """The install legs of a release download as a testing record (roadmap task 13.15).

    Every leg row names the archive, the guest Windows version and architecture, the
    install path and the result, read from the judged verdicts and the retained leg results.
    """
    rows = []
    for suite in GATE_SUITES:
        path = out / folder / suite / "verdict.json"
        require(path.is_file(), f"No {suite} verdict for the install legs record")
        verdict = json.loads(path.read_text(encoding="utf-8-sig"))
        for leg in verdict.get("legs", []):
            if leg["verdict"] == "INCOMPLETE" and "not selected" in str(leg.get("reason", "")):
                continue
            result = {}
            result_path = evidence / suite / leg["id"] / "result.json"
            if result_path.is_file():
                try:
                    result = json.loads(result_path.read_text(encoding="utf-8-sig"))
                except ValueError:
                    result = {}
            guest = result.get("guest_os") or GUEST_NAMES.get(str(leg.get("os")), str(leg.get("os")))
            arch = result.get("guest_arch") or ("x64" if str(leg.get("os", "")).endswith("64") else "x86")
            if result.get("install_path"):
                path_text = result["install_path"]
            elif suite == "stress":
                path_text = f"Fresh Setup, {leg.get('controller')} controller, stress rig"
            elif leg["id"].startswith("x98-"):
                path_text = "Upgrade over xHCI98 3.6.0.0, bridge leg"
            else:
                path_text = "Candidate Setup over the previous release"
            native = suite == "upgrade" and leg["id"] in NATIVE_UPGRADE and verdict.get("previous")
            rows.append((suite, leg["id"], guest, arch, path_text, leg["verdict"],
                         "required" if leg.get("required") or native else "optional"))
    lines = [f"# Release {meta['version']} install legs", "",
             f"Archive `{archive}`, SHA-256 `{package}`. {source_text(meta['root'])}. "
             "Each leg installed this signed download in an emulator guest; the Result column is the "
             "gate verdict of the leg (roadmap task 13.15, 13.17). The raw captures stay with the gate evidence.", "",
             "| Suite | Leg | Guest Windows | Architecture | Install path | Result | Gate |",
             "|---|---|---|---|---|---|---|"]
    for row in rows:
        lines.append("| " + " | ".join(str(cell).replace("|", "/") for cell in row) + " |")
    return "\r\n".join(lines) + "\r\n"


def record_cut(out, meta, snapshot, downloads, log, folder="record"):
    root = Path(meta["root"])
    record = out / folder
    version = meta["version"]
    if version_has_f6(version):
        require_files(*(downloads / name for name in PACK["download_files"](version)))
        PACK["F6"]["check_download_images"](downloads, snapshot, root, PACK["f6_image_names"](version),
                                          allow_unsigned=meta["sign"] == "None", version=version)
    release = record / "releases" / version
    shutil.copytree(snapshot, release)
    readme = record / "releases/README.md"
    lines = [f"## Release {version}", "",
             f"[releases/{version}/]({version}/) holds the exact files from the base download.", "",
             f"- Release source (rdc-usb-windows): {source_text(root)}.",
             f"- Release scope is `{meta['scope']}`."]
    if meta.get("scope_strip_reason"):
        lines.append(f"- Scope {meta['scope']} strips folders by exception: {meta['scope_strip_reason']}")
    for name, label in (("core", "rdc-usb-core (xHCI)"), ("ehci", "rdc-usb-core (EHCI)"),
                        ("function", "rdc-usb-function-drivers")):
        lines.append(f"- {label} is pinned at `{meta['pins'][name]}`.")
    if meta["gates"] == "GATES PASS" and meta.get("gates_package"):
        lines += ["", f"Gates passed on the signed download (SHA-256 `{meta['gates_package']}`)."]
        require(meta["sign"] != "None", "Gates are recorded against a signed download")
    elif meta["gates"] != "GATES PASS":
        lines += ["", meta["gates"] + "."]
        if meta["gates"] == "GATES PENDING":
            lines += ["", "The stress, upgrade and install gates are recorded against the signed download "
                      "after the cut (release-cut.py record-gates)."]
    install_name = f"release-install-{version}.md"
    if meta.get("install_legs"):
        lines += ["", f"Install legs of the download: [docs/testing/{install_name}](../docs/testing/{install_name})."]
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
        previous_bytes = (previous / "SHA256.TXT").read_bytes()
        pinned = meta.get("previous_manifest")
        if pinned and sha256(previous_bytes.replace(b"\r\n", b"\n")).hexdigest() != pinned:
            raise ValueError(f"The snapshot {previous.name} changed since the cut was prepared: its SHA256.TXT "
                             "is not the one the comparison and the upgrade legs were pinned to")
        old = PACK["VERIFY"]["sums"](previous_bytes)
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
    if meta.get("install_legs"):
        (record / "docs/testing").mkdir(parents=True, exist_ok=True)
        (record / "docs/testing" / install_name).write_bytes(meta["install_legs"].encode("ascii"))
        selected.append(f"docs/testing/{install_name}")
    subprocess.run(gl + ["add", "-A", "--", *selected], cwd=record, env=env, check=True)
    with (record / "release-record.patch").open("wb") as stream:
        subprocess.run(gl + ["diff", "--cached", "--binary", "--", *selected],
                       cwd=record, env=env, stdout=stream, check=True)
    (record / "patch.index").unlink()
    git(root, "apply", "--check", str(record / "release-record.patch"))
    assert_checkout(root, meta["commit"])
    assert_no_ignored_sources(root)
    log.write_text("Release snapshot, README section and applicable patch written.\n", encoding="ascii")


def zip_matches_tree(archive, tree):
    """The extracted tree holds exactly the signed ZIP's members, byte for byte (SHA256.TXT included)."""
    import zipfile
    with zipfile.ZipFile(archive) as zf:
        members = {info.filename: info for info in zf.infolist() if not info.is_dir()}
        files = {path.relative_to(tree).as_posix(): path for path in tree.rglob("*") if path.is_file()}
        require(members.keys() == files.keys(),
                f"{tree}: file names differ from the signed ZIP {archive.name}")
        for name, path in files.items():
            require(sha256(zf.read(members[name])).hexdigest() == PACK["zip_digest"](path),
                    f"{path}: bytes differ from the signed ZIP {archive.name}")


def previous_zip_matches_snapshot(previous, evidence_upgrade, snapshot, pinned=None):
    """The previous release ZIP the upgrade legs used carries the SHA256.TXT of the snapshot the cut compared with."""
    import zipfile
    candidates = [Path(str(previous.get("path", "")))] + sorted(evidence_upgrade.glob("*/previous.zip"))
    zip_path = next((path for path in candidates if path.is_file()
                     and PACK["zip_digest"](path) == previous.get("sha256")), None)
    require(zip_path, "The previous release ZIP named by the upgrade evidence is not available to check")
    with zipfile.ZipFile(zip_path) as zf:
        names = [name for name in zf.namelist() if name.lower() == "sha256.txt"]
        require(len(names) == 1, f"{zip_path.name}: expected one SHA256.TXT")
        taken = zf.read(names[0]).replace(b"\r\n", b"\n")
    wanted = pinned or sha256((snapshot / "SHA256.TXT").read_bytes().replace(b"\r\n", b"\n")).hexdigest()
    require(sha256(taken).hexdigest() == wanted,
            f"The upgrade evidence used {zip_path.name} as the previous release, but its manifest is not "
            f"the one of the snapshot {snapshot.name} the cut compared with")


def require_signed_fd(out, meta):
    """A signed cut is recorded, and its gates recorded, only after its signed
    download passed the pinned function-driver check (signed-fd-check)."""
    if meta["sign"] == "None":
        return
    report = (out / "CUT-REPORT.txt").read_text(encoding="ascii") if (out / "CUT-REPORT.txt").is_file() else ""
    require(re.search(r"(?m)^signed-fd-check PASS ", report),
            "The signed download has not passed signed-fd-check: no release record is written")


def record_gates(out, evidence):
    """Record the guest gates against the signed ZIP of a finished real cut.

    The cut signs first without gate evidence (GATES PENDING). The gates then run on the
    signed ZIP and are judged here: the evidence must name the cut commit, the cut's
    unsigned payload hash and the signed ZIP's SHA-256. PASS rewrites the release record
    (out/record, the old one kept as out/record-pending) so it says so; anything else
    leaves the cut as it was and the caller recuts.
    """
    meta = load_meta(out)
    for marker in [evidence / REHEARSAL_MARKER, *(evidence / suite / REHEARSAL_MARKER for suite in GATE_SUITES)]:
        require(not marker.exists(), f"{evidence}: rehearsal evidence cannot be recorded against a release")
    for suite in GATE_SUITES:
        inputs = evidence / suite / "gate-inputs.json"
        if inputs.is_file():
            round_name = str(json.loads(inputs.read_text(encoding="utf-8-sig")).get("round") or "")
            require(not round_name.startswith("rh-"),
                    f"{evidence}: the {suite} evidence is from the rehearsal round {round_name}")
    require(not meta["dry_run"], "A dry-run cut has no signed release to gate")
    require(meta["gates"] == "GATES PENDING", f"The cut's gates are {meta['gates']}, not pending")
    require(meta["sign"] != "None", "The cut was not signed: there is no signed ZIP to gate")
    require_signed_fd(out, meta)
    require((out / "record").is_dir(), "The cut has no release record to update")
    root = Path(meta["root"])
    # The gate scripts are judged from the candidate checkout: it must be the cut commit, untouched.
    assert_checkout(root, meta["commit"])
    version = meta["version"]
    archive = out / "downloads" / PACK["downloads"](version)[0]
    require_files(archive)
    package = PACK["zip_digest"](archive)
    require(meta.get("final_zip_sha256") == package,
            "The ZIP differs from the one the cut verified (or the cut did not finish)")
    payload = meta.get("unsigned_payload_sha256")
    require(payload, "The cut has no unsigned payload hash")
    count = 1
    while (out / "logs" / f"gates-signed-{count}.log").exists():
        count += 1
    name = f"gates-signed-{count}"

    def gates(log):
        log.write_text(f"Signed ZIP SHA-256 {package}\n", encoding="ascii")
        return judge(root, out, evidence, meta["commit"], True, log, payload, package, name)

    result = step(out, name, gates)
    if result != "GATES PASS":
        raise ValueError(f"{result}: recut, see {out / 'logs' / (name + '.log')}")
    final = out / "verified-final/base"
    checked_payload(final, manifest_at(final / "SHA256.TXT"), digests=True)
    zip_matches_tree(archive, final)
    if meta.get("previous"):
        upgrade = json.loads((out / name / "upgrade/verdict.json").read_text(encoding="utf-8-sig"))
        require(upgrade.get("previous"),
                "The cut names a previous release but the upgrade evidence was taken without one: "
                "rerun the guest gates with the previous release ZIP")
        previous_zip_matches_snapshot(upgrade["previous"], evidence / "upgrade", Path(meta["previous"]),
                                      meta.get("previous_manifest"))
    meta["gates"] = result
    meta["gates_package"] = package
    meta["install_legs"] = install_legs_text(meta, archive.name, package, out, name, evidence)
    require(PACK["zip_digest"](archive) == package, "The ZIP changed while the gates were recorded")
    # Build the new record beside the old one; only a complete one replaces it.
    new = out / "record-new"
    if new.exists():
        shutil.rmtree(new)
    step(out, name + "-record", lambda log: record_cut(out, meta, final, out / "downloads", log, "record-new"))
    require(PACK["zip_digest"](archive) == package, "The ZIP changed while the record was written")
    checked_payload(final, manifest_at(final / "SHA256.TXT"), digests=True)
    zip_matches_tree(archive, final)
    zip_matches_tree(archive, new / "releases" / meta["version"])  # the copy the record actually carries
    old = out / "record-pending"
    count = 1
    while old.exists():
        count += 1
        old = out / f"record-pending-{count}"
    (out / "record").rename(old)
    try:
        new.rename(out / "record")
        save_meta(out, meta)
    except BaseException:
        if (out / "record").exists() and not new.exists():
            (out / "record").rename(new)
        old.rename(out / "record")
        raise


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
    for name in ("tag", "commit", "version"):
        start.add_argument(f"--{name}", default="")
    start.add_argument("--dry-run", action="store_true")
    start.add_argument("--whole-check-suite", action="store_true")
    start.add_argument("--sign", required=True, choices=("Release", "Test", "None"))
    start.add_argument("--date", type=release_day, required=True)
    start.add_argument("--scope", choices=("98-up", "noboot", "full"), required=True)
    start.add_argument("--jobs", type=int, required=True)
    start.add_argument("--allow-scope-strip", action="store_true")
    start.add_argument("--scope-strip-reason", default="")
    end = sub.add_parser("finish")
    end.add_argument("--out", required=True, type=directory)
    end.add_argument("--signer-thumbprint", metavar="SHA1",
                     help="Override the approved release certificate for a rehearsal")
    gates = sub.add_parser("record-gates")
    gates.add_argument("--out", required=True, type=directory)
    gates.add_argument("--gate-evidence", required=True, type=directory)
    args = parser.parse_args()
    if (args.mode == "prepare" and args.allow_scope_strip and not args.scope_strip_reason
            and os.environ.get("RDCU_SCOPE_STRIP_FROM_WRAPPER") == "1"):
        # The wrapper passes the reason in the environment, quotes intact; no other run reads it.
        args.scope_strip_reason = os.environ.get("RDCU_SCOPE_STRIP_REASON", "")
    if args.mode == "prepare":
        prepare_cut(args)
    elif args.mode == "record-gates":
        record_gates(args.out, args.gate_evidence)
    else:
        finish_cut(args.out, signer_thumbprint=args.signer_thumbprint)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
