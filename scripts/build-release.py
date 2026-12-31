"""Run the shipped build targets and assemble their unsigned downloads."""

import argparse
from collections import Counter
from contextlib import contextmanager
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from hashlib import sha256
import json
import os
import ntpath
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import threading
from tempfile import TemporaryDirectory
import time


SUPPRESSION = re.compile(r"""[/-]?wd\d+|[/-]wd\b|[/-]?ignore:[^\s"'\x60]*|
    [/-]w(?:[1-4]\d{4}\b|cd(?=\d|\W|$)|-[\w-]+|=0\b|(?![\w+-]))|
    \b(?:op(?:t(?:i(?:o(?:n)?)?)?)?\s+disa(?:b(?:l(?:e)?)?)?\b|
        disa(?:b(?:l(?:e)?)?)?\s*(?:=\s*|\s+)\d+\b)
    """, re.I | re.X)
WARNING_LEVEL = re.compile(r"[/-]w([0-4])(?![\w+-])", re.I)
FLAG_PATH = r"""[ \t]*(?:"([^"]+)"|'([^']+)'|([^\s"'\x60,;]+))"""
FORCE_INCLUDE = re.compile(
    r"""(?:^|[\s'=,>])"(?:(?i:/FI(?:=|[ \t]+)|-fi=)|(?-i:-FI))([^"]+)"(?=\s|$)"""
    r"""|(?:^|[\s"'=,>])(?:(?i:/FI=?|-fi=)|(?-i:-FI))""" + FLAG_PATH, re.I)
INCLUDE_DIR = re.compile(r"""(?:^|[\s"'=,>])[/-]I=?""" + FLAG_PATH, re.I)
C_STRING = r'"(?:\\.|[^"\\\n])*"'
C_CHAR = r"'(?:\\.|[^'\\\n])*'"
C_COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*|" + C_STRING + "|" + C_CHAR, re.S)
HEADER_TOKENS = re.compile(
    r'^[ \t]*\#[ \t]*(?:include[ \t]*"(?P<include>[^"\n]+)"|pragma\b(?P<directive>[^\n]*))'
    r'|\b__pragma\s*\(\s*(?P<msvc>warning\s*\([^)]*\))\s*\)'
    r'|\b_Pragma\s*\(\s*L?(?P<standard>' + C_STRING + r')\s*\)'
    r'|' + C_STRING + r'|' + C_CHAR, re.M | re.I)
WARNING_PRAGMA = re.compile(
    r"\s*(?:disable_message\s*\(|warning\s+(?:\*|\d+)\s+\d+\b|"
    r"warning\s*\([^)]*(?:\b(?:disable|suppress)\s*:|\b[1-4]\s*:\s*\d))", re.I)
WARNING_PUSH = re.compile(r"\s*warning\s*\(\s*push\s*,\s*([0-4])\s*\)", re.I)
# Check @ even inside an argument. A digits-only stdcall suffix attached
# to an identifier is the exception.
RESPONSE_FILE = re.compile(
    r"""(?!(?<=[A-Za-z0-9_$.])@[0-9]+(?=$|[\s"'\x60,);&|]))@(?:"([^"]+)"|([^\s"'\x60,);&|@]*))""")
FLAG_VARIABLES = ("CL", "_CL_", "LINK", "WCL", "WCL386", "WCC", "WCC386", "WLINK",
                  "USER_C_FLAGS", "LINKER_FLAGS", "LIBRARIAN_FLAGS", "C_DEFINES",
                  "MSC_WARNING_LEVEL", "COMPILER_WARNINGS", "PROJECT_COMPILER_WARNINGS")
TOOL_FLAG_ENV = re.compile(r"(?:CL|_CL_|LINK|WCL\w*|WCC\w*|WLINK)", re.I)
KIT_LINK_VARIABLES = {"LINK_LIB_IGNORE", "LINK_LIB_IGNORE_FLAG", "DEFAULT_LINK_LIB_IGNORE"}
DIAGNOSTIC = re.compile(r"\bwarning!?\s*(?:(?:C|D|RC|W|A|LNK)?\d+\s*:|:\s*\S)"
                        r"|^\s*(?:\d+>\s*)?WARNING\b|\bwarnings?\s+(?:ignored|disabled|suppressed)\b", re.I)
ERROR = re.compile(r"\berror\s+(?:C|D|RC|W|A|LNK|U)\d+\s*:", re.I)
SUMMARY = re.compile(r"^\s*\d+ files? compiled(?:\s*-\s*([1-9]\d*) Warnings?)?(?=\s*(?:-|$))", re.I)
PATH_NOTICE = re.compile(r"path contains nonexistant (?:[a-z]:\\|\\\\).+, removing", re.I)
BUILD_LOG = re.compile(r"build(?:fre|chk)[^./]*\.log", re.I)
BUILD_DIR = re.compile(r"^BUILD: (?:Examining|Compiling(?: and Linking)?) (.+?) directory\b", re.I)
LOG_TYPES = {".log", ".wrn", ".err"}
AUDIT_FAIL = "RELEASE AUDIT FAIL "
SCRIPTS = Path(__file__).resolve().parent
STAMP = runpy.run_path(str(SCRIPTS / "stamp-pe.py"))


def file_hash(path):
    digest = sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def stamp(value):
    return sha256(json.dumps(value, sort_keys=True, ensure_ascii=True).encode("ascii")).hexdigest()


def tree_files(path):
    return sorted(item for item in path.rglob("*") if item.is_file())


def inventory(root):
    return {file.relative_to(root).as_posix(): file_hash(file) for file in tree_files(root)}


def git_files(root, paths, *, local=False):
    options = ["--cached", "--others", "--exclude-standard"] if local else []
    data = subprocess.check_output(["git", "-C", root, "ls-files", "-z", *options, "--", *paths])
    return {file: file_hash(root / file) for file in data.decode("utf-8").split("\0") if file}


def shared_repo_inputs(root):
    # Root-level project inputs and tables can affect generated files without
    # being copied into a stage. Include newly added paths automatically.
    return git_files(root, [":(exclude)tests"], local=True)


def target_input_files(root, paths, shared):
    return {**shared, **input_files(root, paths)}


def input_files(root, paths):
    files = {}
    for relative in paths:
        path = root / relative
        items = tree_files(path) if path.is_dir() else [path] if path.is_file() else []
        for file in items:
            if "__pycache__" not in file.parts and file.suffix != ".pyc":
                files[file.relative_to(root).as_posix()] = file_hash(file)
    return files


def log_text(path):
    data = path.read_bytes()
    if data.startswith((b"\xff\xfe", b"\xfe\xff")):
        return data.decode("utf-16")
    return data.decode("utf-8", errors="replace")


def env_lookup(env, name):
    return next((value for key, value in env.items() if key.upper() == name.upper()), None)


KIT_DIRS = {"RDCU_WDK71": "WinDDK71", "RDCU_W2KDDK": "ntddk"}


def kit_force_include(body, setenv, flag):
    assignment = re.search(r"(?m)^COMPILER_WARNINGS=([/-]FI\$\(SDK_INC_PATH\)\\warning\.h)(?:[ \t\r]|$)", body)
    sdk = re.search(r"(?m)^set SDK_INC_PATH=%BASEDIR%(\\[^\r\n]+)\r?$", setenv)
    if assignment and sdk:
        header = sdk[1] + r"\warning.h"
        if flag == assignment[1].replace("$(SDK_INC_PATH)", "$(BASEDIR)" + sdk[1]):
            return header[1:].replace("\\", "/")
    raise ValueError(f"Kit force-include expansion changed: {flag}")


def expanded_kit_defaults(relative, body, setenv):
    body = "\n".join(body.splitlines())
    if relative.endswith("setenv.bat"):
        return {line.removeprefix("@ECHO ") for line in body.splitlines()
                if line.startswith("@ECHO WARNING: x64 Native compiling ")}
    if relative.endswith("makefile.def"):
        return set(re.findall(r"(?m)^LINK_LIB_IGNORE_FLAG=(-IGNORE:[0-9,]+)\s*$", body))
    if relative.endswith("makefile.new"):
        base = re.search(r"(?m)^DEFAULT_LINK_LIB_IGNORE=([0-9,]+)$", body)
        prefix = re.search(r"(?m)^set LINK_LIB_IGNORE=(\d+)$", "\n".join(setenv.splitlines()))
        suffixes = []
        for condition in (r"\$\(IA64\) \|\| \$\(AMD64\)",
                          r"defined\(LINK_TIME_CODE_GENERATION\) && !defined\(FORCENATIVEOBJECT\)"):
            branch = re.search(r"(?mis)^!if " + condition + r"[ \t]*\n(.*?)^!endif\b", body)
            suffix = re.search(r"(?m)^LINK_LIB_IGNORE_FLAG=[ \t]*\$\(LINK_LIB_IGNORE_FLAG\)(,[0-9,]+)$",
                               branch[1]) if branch else None
            if not suffix:
                return set()
            suffixes.append(suffix[1])
        if not base or not prefix:
            return set()
        # The amd64 driver builds enable LTCG. The x86 helper uses neither branch.
        x86 = "/IGNORE:" + prefix[1] + "," + base[1]
        return {x86, x86 + "".join(suffixes)}
    return {flag for line in body.splitlines() if line.startswith("CFLAGS=")
            for flag in line.split() if re.fullmatch(r"/wd\d+", flag)}


def kit_defaults(root, env, table=None):
    table = table or SCRIPTS / "release-kit-defaults.json"
    rows = json.loads(table.read_text(encoding="ascii"))
    checked = {}
    for kit, relative, digest, kind, flag in rows:
        kit_root = Path(env_lookup(env, kit) or root / "tools" / KIT_DIRS[kit])
        path = kit_root / relative
        if path not in checked:
            checked[path] = file_hash(path) if path.is_file() else None
        if checked[path] != digest:
            raise ValueError(f"Kit default provenance changed: {path} (expected SHA-256 {digest})")
        setenv = kit_root / "bin/setenv.bat"
        if relative == "bin/makefile.new" or kind == "force-include":
            if not setenv.is_file() or not any(
                    row[:3] == [kit, "bin/setenv.bat", file_hash(setenv)] for row in rows):
                raise ValueError(f"Kit expansion also requires verified {setenv}")
        if kind in {"setup", "header"}:
            continue
        if kind == "force-include":
            header = kit_force_include(log_text(path), log_text(setenv), flag)
            source = kit_root / header
            digest_header = file_hash(source) if source.is_file() else None
            if [kit, header, digest_header, "header", ""] not in rows or digest_header is None:
                raise ValueError(f"Kit force-include provenance changed: {source}")
            yield kit, relative, digest, "expanded-include", flag.replace(
                "$(BASEDIR)", str(kit_root.resolve()))
            for line in log_text(source).splitlines():
                if re.match(r"^\s*#\s*pragma\b", line):
                    yield kit, header, digest_header, "pragma", line.split("//", 1)[0].strip()
            continue
        if flag not in expanded_kit_defaults(relative, log_text(path),
                                             log_text(setenv) if relative == "bin/makefile.new" else ""):
            raise ValueError(f"Kit default text changed: {path}: {flag}")
        yield kit, relative, digest, kind, flag


def target_kit_defaults(name, defaults):
    users = {"ehci", "pfw-wdm", "class-msc", "class-ntav", "class-hidclass",
             "class-hidmini", "class-serial", "class-printer"}
    if name in users or name.startswith(("xhci-", "cm-", "network-")):
        return defaults
    return ()


def default_report(row):
    kit, relative, digest, _, flag = row
    label = {"RDCU_WDK71": "WinDDK71", "RDCU_W2KDDK": "ntddk"}[kit]
    return f"KIT DEFAULT {flag} ({label}/{relative} {digest})"



def winwdm_import_inputs(function_root, env, cwd=Path(".")):
    path = (cwd / (env_lookup(env, "RDCU_WINWDM") or function_root.parent / "rdc-winwdm")).resolve()
    inputs = input_files(path, ["docs/testing/wdm-10-surface/coverage.csv"])
    inputs.update({file.relative_to(path).as_posix(): file_hash(file)
                   for file in sorted((path / "src/kernel").glob("*.c")) if file.is_file()})
    if path.is_dir():
        head = subprocess.run(["git", "-C", path, "rev-parse", "HEAD"],
                              capture_output=True, text=True)
        inputs["HEAD"] = head.stdout.strip() if head.returncode == 0 else None
        # Ancestry can become readable when a shallow checkout is deepened
        # without changing HEAD or its working-tree bytes.
        if head.returncode == 0:
            shallow = subprocess.check_output(
                ["git", "-C", path, "rev-parse", "--git-path", "shallow"], text=True).strip()
            shallow = path / shallow
            inputs["shallow"] = file_hash(shallow) if shallow.is_file() else None
    return inputs


def warning_floor(text, floor=3):
    text = text.removeprefix("RELEASE COMMAND ")
    if "-DOSR21_COMPAT" in text and re.search(r"\brdcu_usbd_kit\.c\b", text, re.I):
        floor = 2
    if re.match(r'(?i)^\s*"?(?:[^"\s]*[\\/])?(?:wcc|wcl)(?:386)?(?:\.exe)?(?:"|\s)', text):
        return 4
    return max([floor, *(int(match[1]) for match in WARNING_LEVEL.finditer(text))])


def suppression_matches(text, floor=3):
    yield from SUPPRESSION.finditer(text)
    yield from (match for match in WARNING_LEVEL.finditer(text) if int(match[1]) < floor)


def is_flag_variable(name):
    return name.upper() in FLAG_VARIABLES or bool(TOOL_FLAG_ENV.fullmatch(name))


def input_warning_floor(path, line):
    # The USBD OSR2.1 header comparison deliberately compiles at level 2.
    if path.name.lower() in {"build-usbd.ps1", "kit2000osr21.cmd"} and "-DOSR21_COMPAT" in line:
        return 2
    if path.name.lower() in {"build-pfw.ps1", "build-pages.ps1"} or "rdcuqual" in path.parts:
        return 4
    return warning_floor(line)


def force_include_findings(text, directories, allowed=(), floor=3):
    names = {next(field for field in match.groups() if field)
             for match in FORCE_INCLUDE.finditer(text) if force_include_text(match) not in allowed}
    if not names:
        return
    extra_dirs = {next(field for field in groups if field) for groups in INCLUDE_DIR.findall(text)}
    search = set(directories)
    search.update(directory / entry for directory in directories for entry in extra_dirs)
    pending = []
    for name in sorted(names):
        headers = [header for header in sorted({directory / name for directory in search}) if header.is_file()]
        if not headers:
            yield f"{name}: force-included file not found"
        pending.extend((header, frozenset()) for header in headers)

    visited = set()
    reported = set()
    while pending:
        header, parents = pending.pop()
        header = header.resolve()
        parents = parents | {header.parent}
        if (header, parents) in visited:
            continue
        visited.add((header, parents))
        # C line splicing precedes comment removal and directive parsing.
        body = re.sub(r"\\\r?\n", "", log_text(header))
        body = C_COMMENTS.sub(lambda match: " " if match[0].startswith("/") else match[0], body)
        for token in HEADER_TOKENS.finditer(body):
            if name := token["include"]:
                # MSVC also searches the directories of enclosing headers.
                pending.extend((candidate, parents) for directory in sorted(search | parents)
                               if (candidate := directory / name).is_file())
                continue
            if header in reported:
                continue
            pragma = token["directive"] or token["msvc"]
            if token["standard"]:
                # _Pragma destringizes escaped quotes and backslashes.
                pragma = re.sub(r'\\(["\\])', r'\1', token["standard"][1:-1])
            if pragma is None:
                continue
            push = WARNING_PUSH.match(pragma)
            if WARNING_PRAGMA.match(pragma) or (push and int(push[1]) < floor):
                reported.add(header)
                yield f"{header}: force-included warning suppression pragma"


def force_include_text(match):
    return match[0].lstrip(" \t'=,>")


def input_warning_findings(files, env, defaults, root, floor=3, responses=()):
    overrides = re.compile(
        r"""^\s*['"]?(?:@?set\s+['"]*|\$env:)?
            (?:LINK_LIB_IGNORE(?:_FLAG)?|DEFAULT_LINK_LIB_IGNORE|(?:PROJECT_)?COMPILER_WARNINGS|SDK_INC_PATH|
              RDCU_RELEASE_(?:DRY_RUN|AUDIT_PYTHON))\s*=""",
        re.I | re.X)
    banners = {flag for _, _, _, kind, flag in defaults if kind == "banner"}
    directories = [root, *(root / part.strip('"') for part in
                           (env_lookup(env, "INCLUDE") or "").split(os.pathsep) if part)]
    pending = [(path, False) for path in files] + [(path, True) for path in responses]
    for name, value in env.items():
        level = 4 if name.upper().startswith(("WCC", "WCL")) else floor
        if (next(suppression_matches(value, level), None)
                or name.upper() == "SDK_INC_PATH" and value
                or name.upper() in KIT_LINK_VARIABLES and value):
            yield f"Warning suppression in environment variable {name}"
        if is_flag_variable(name):
            pending.extend((root / (quoted or bare), True)
                           for quoted, bare in RESPONSE_FILE.findall(value))
            yield from force_include_findings(value, directories, floor=warning_floor(value, level))

    visited = set()
    while pending:
        path, response = pending.pop()
        if path in visited:
            continue
        # These batch files are delivered to run on the installed system.
        if not response and path.parent.name.lower() == "installer" and path.name.lower() in {
                "install.bat", "rdcuson.bat", "rdcusoff.bat"}:
            continue
        if not response and path.suffix.lower() not in {
                ".ps1", ".psm1", ".py", ".cmd", ".bat", ".rsp", ".mak", ".mk", ".inc", ".lnk",
                ".json", ".tsv", ".list"} \
                and not path.name.lower().startswith(("sources", "makefile")):
            continue
        visited.add(path)
        if not path.is_file():
            if response:
                yield f"{path}: response file not found"
            continue
        for number, line in enumerate(log_text(path).splitlines(), 1):
            if line.lstrip().lower().startswith(("#", "@rem ", "rem ", "::")):
                continue
            level = max(floor, input_warning_floor(path, line)) if response else input_warning_floor(path, line)
            flags = " ".join(match[0] for match in suppression_matches(line, level))
            if flags or overrides.search(line) or any(banner in line for banner in banners):
                detail = f": {flags}" if flags else ""
                yield f"{path}:{number}: warning suppression supplied by build input{detail}"
            yield from force_include_findings(line, [path.parent, *directories], floor=max(floor, level))
            # PowerShell arrays and batch prefixes also use @. Follow literal
            # response paths that exist, including nested response files.
            for quoted, bare in RESPONSE_FILE.findall(line):
                candidates = [directory / (quoted or bare) for directory in (path.parent, root)]
                if response_path := next((item for item in candidates if item.is_file()), None):
                    pending.append((response_path, True))
                elif response:
                    yield f"{candidates[0]}: response file not found"


class AuditFinding(ValueError):
    pass


def check_default_inputs(files, env, defaults, root=Path(".")):
    if finding := next(input_warning_findings(files, env, defaults, root), None):
        raise AuditFinding(finding)


def runtime_audit(command, env, cwd, *, floor=3, stage=False):
    print(f"RELEASE COMMAND {command}", flush=True)
    flags = {key.upper(): value for key, value in env.items() if is_flag_variable(key)}
    for key in sorted(set(flags) | set(FLAG_VARIABLES)):
        print(f"RELEASE ENV {key}={flags.get(key, '')}", flush=True)
    files = []
    if stage:
        files = tree_files(cwd)
        # The parent audit checks overrides before setenv. Generated
        # sources and makefiles are checked before build.exe reads them.
        flags.update({key: value for key, value in env.items() if key.upper() in KIT_LINK_VARIABLES
                      and key.upper() != "LINK_LIB_IGNORE"})
        ignore = env_lookup(env, "LINK_LIB_IGNORE")
        if ignore:
            wdk = Path(env_lookup(env, "DDKROOT") or env_lookup(env, "BASEDIR") or "")
            setenv = wdk / "bin/setenv.bat"
            rows = json.loads((SCRIPTS / "release-kit-defaults.json").read_text(encoding="ascii"))
            if (not setenv.is_file() or not any(
                    row[:3] == ["RDCU_WDK71", "bin/setenv.bat", file_hash(setenv)] for row in rows)
                    or f"set LINK_LIB_IGNORE={ignore}" not in log_text(setenv).splitlines()):
                raise AuditFinding("Unverified LINK_LIB_IGNORE after kit setup")
    directories = [cwd, *(cwd / part.strip('"') for part in
                          (env_lookup(env, "INCLUDE") or "").split(os.pathsep) if part)]
    floor = warning_floor(command, floor)
    if suppressed := [match[0] for match in suppression_matches(command, floor)]:
        raise AuditFinding(f"Warning suppression in assembled command: {' '.join(suppressed)}")
    if finding := next(force_include_findings(command, directories, floor=floor), None):
        raise AuditFinding(finding)
    flags["INCLUDE"] = env_lookup(env, "INCLUDE") or ""
    responses = [cwd / (quoted or bare) for quoted, bare in RESPONSE_FILE.findall(command)]
    if finding := next(input_warning_findings(files, flags, (), cwd, floor, responses), None):
        raise AuditFinding(finding)


def audit_entry(arguments):
    mode, *values = arguments
    if mode == "--audit-command":
        path, number, floor = values
        line = log_text(Path(path)).splitlines()[int(number) - 1]
        # The shipped batch recipes use ordinary cmd environment expansion.
        command = re.sub(r"%([^%]+)%", lambda match: env_lookup(os.environ, match[1]) or "", line)
        runtime_audit(command, os.environ, Path.cwd(), floor=int(floor))
    elif mode == "--audit-program":
        path, floor = values
        commands = log_text(Path(path)).splitlines()
        flags = [value for name, value in os.environ.items()
                 if is_flag_variable(name) or name.upper() == "INCLUDE"]
        if (any("%" in command for command in commands)
                or any(RESPONSE_FILE.search(text) or FORCE_INCLUDE.search(text)
                       for text in (*commands, *flags))):
            # An earlier tool may create or change a response file or header.
            # Keep checking these inputs immediately before each invocation.
            sys.exit(2)
        for command in commands:
            try:
                runtime_audit(command, os.environ, Path.cwd(), floor=int(floor))
            except AuditFinding as error:
                if env_lookup(os.environ, "RDCU_RELEASE_DRY_RUN") != "1":
                    raise
                print(f"{AUDIT_FAIL}{error}", flush=True)
    elif mode == "--audit-stage":
        runtime_audit(" ".join(values), os.environ, Path.cwd(), stage=True)
    elif mode == "--audit-batch":
        batch = Path(values[0])
        check_default_inputs([batch], os.environ, (), batch.parent)
    else:
        runtime_audit(sys.stdin.buffer.read().decode("utf-8").rstrip("\r\n"),
                      os.environ, Path.cwd(), floor=int(values[0]))


def target_scripts(scripts, names):
    """Follow literal script references from the shipped entry points."""
    by_name = {path.name.lower(): path for path in scripts}
    pending = [name.lower() for name in names]
    selected = set()
    while pending:
        path = by_name.get(pending.pop())
        if path is None or path in selected:
            continue
        # The auditor interprets build inputs and the kit table as data.
        if path.name.lower() == "build-release.py":
            continue
        selected.add(path)
        for line in log_text(path).splitlines():
            if not line.lstrip().startswith("#"):
                pending.extend(re.findall(r"(?i)[\w-]+\.(?:psm1|ps1|py|cmd|bat|rsp|mak|mk|inc|lnk|json|tsv|list)\b", line.lower()))
    return sorted(selected)


def dependency_build_inputs(args, dependencies, targets):
    # Most dependency inputs are source or published payload. Select the
    # class builders the Windows entry point can dispatch in this scope.
    class_builders = {
        "class-video": {"build-video.ps1"},
        "class-msc": {"build-msfe.ps1", "msboot-receipt.ps1"},
        "class-serial": {"build-srfe.ps1"},
        "class-printer": {"build-prn.ps1", "build-prnmon.ps1"},
        "class-ntav": {"build-aufe.ps1", "build-midi.ps1"},
        "class-hidclass": {"build-hidclass.ps1"},
        "class-hidmini": {"build-hidmini.ps1"},
    }
    family_scripts = set().union(*(class_builders.get(job[0], ()) for job in targets))
    function_files = [args.function / name for name in dependencies["function"]]
    yield from target_scripts([path for path in function_files if path.is_file()], family_scripts)
    yield from (path for path in function_files if path.is_relative_to(args.function / "src"))
    for repo in ("core", "ehci"):
        yield from (getattr(args, repo) / name for name in dependencies[repo]
                    if name.startswith(("src/", "rdcuqual/")))


def audit_input_warnings(files, env, defaults, root, log, defer):
    if not defer:
        check_default_inputs(files, env, defaults, root)
        return
    findings = list(input_warning_findings(files, env, defaults, root))
    if findings:
        with log.open("a", encoding="utf-8") as stream:
            for finding in findings:
                stream.write(f"{AUDIT_FAIL}{finding}\n")


def clean_path(value):
    entries = (entry.strip('"') for entry in value.split(os.pathsep))
    return os.pathsep.join(entry for entry in entries if entry and Path(entry).is_dir())


def log_suppressions(lines, defaults, log):
    driver_log = bool(BUILD_LOG.fullmatch(log.name))
    compiler = {arch: {flag for _, path, _, kind, flag in defaults
                       if kind == "flag" and path == f"bin/{arch}mk.inc"}
                for arch in ("i386", "amd64")}
    includes = {kit: {flag for label, _, _, kind, flag in defaults
                      if label == kit and kind == "expanded-include"} for kit in KIT_DIRS}
    ddk_link = {flag for _, path, _, kind, flag in defaults
                if kind == "flag" and path == "bin/makefile.def"}
    wdk_link = sorted({flag for _, path, _, kind, flag in defaults
                       if kind == "flag" and path == "bin/makefile.new"}, key=len)
    warnings = []
    expected = set()
    counts = Counter()
    command = ""
    linking = False
    directories = [log.parent]
    recorded_commands = {line.removeprefix(AUDIT_FAIL + "Warning suppression in assembled command: ")
                         for line in lines
                         if line.startswith(AUDIT_FAIL + "Warning suppression in assembled command: ")}

    def finish():
        for flag in sorted(expected):
            if counts[flag] != 1:
                warnings.append(f"{command}: expected one {flag}; found {counts[flag]}")

    for line in lines:
        if line.startswith("--- ") and line.endswith(" ---"):
            finish()
            sidecar = Path(line[4:-4])
            driver_log = bool(BUILD_LOG.fullmatch(ntpath.basename(line[4:-4])))
            directories = [sidecar.parent]
            expected = set()
            counts.clear()
            command = ""
            linking = False
            continue
        text = re.sub(r"^\d+>", "", line).strip()
        if driver_log:
            # build.exe traces "cl @file" followed by the compiler echo
            # beginning "cl /Fo". Those lines start one compiler command.
            echo = (re.match(r"(?i)^\d+>cl(?:\.exe)?\s+/Fo", line)
                    and re.match(r"(?i)^cl(?:\.exe)?\s+@", command))
            if re.match(r"(?i)^cl(?:\.exe)?\s", text) and not echo:
                finish()
                command = text
                arch = "amd64" if re.search(r"(?i)[\\/]amd64[\\/]", text) else "i386"
                expected = (compiler[arch] | includes["RDCU_WDK71"] if re.match(r"^\d+>", line)
                            else includes["RDCU_W2KDDK"])
                counts.clear()
                linking = False
            elif re.match(r"(?i)^(?:link|lib)(?:\.exe)?\s", text):
                finish()
                command = text
                expected = ddk_link
                if re.match(r"^\d+>", line):
                    expected = set()
                    if wdk_link:
                        expected = {wdk_link[-1] if "/machine:amd64" in text.lower() else wdk_link[0]}
                counts.clear()
                linking = True
            elif linking and re.search(r"(?i)\bobj\s*:\s*.*\brestarting link with /LTCG\b", text):
                # The linker replays its response after restarting for LTCG.
                finish()
                counts.clear()
        if text in expected:
            counts[text] += 1
        else:
            flags = [match[0] for match in suppression_matches(text, warning_floor(text))
                     if match.start() == 0 or text[match.start() - 1] in " \t\"'=,>"]
            if flags and " ".join(flags) not in recorded_commands and not line.startswith(AUDIT_FAIL):
                warnings.append(line)
            for match in FORCE_INCLUDE.finditer(text):
                flag = force_include_text(match)
                if flag in expected:
                    counts[flag] += 1
            warnings.extend(force_include_findings(text, directories, expected, warning_floor(text)))
    finish()
    return warnings


def warning_lines(log, defaults=(), *, kit_report=()):
    reports = {default_report(row) for row in kit_report}
    lines = [line for line in log_text(log).splitlines() if line not in reports]
    warnings = []
    evidence = {}
    summaries = []
    console_dir = ""
    path_notices = 0
    wdk = any(row[0] == "RDCU_WDK71" for row in defaults)
    build_logs = set()
    sidecar = log if log.suffix.lower() in {".wrn", ".err"} else None
    sidecar_has_content = False
    sidecar_has_diagnostic = False
    recorded_commands = {line.split("assembled command: ", 1)[1] for line in lines
                         if line.startswith(AUDIT_FAIL + "Warning suppression in assembled command: ")}
    for index, line in enumerate(lines):
        if line.startswith("--- ") and line.endswith(" ---"):
            if sidecar_has_content and not sidecar_has_diagnostic:
                warnings.append(f"Nonempty diagnostic sidecar: {sidecar}")
            sidecar = Path(line[4:-4])
            sidecar_has_content = False
            sidecar_has_diagnostic = False
            if (BUILD_LOG.fullmatch(sidecar.name) and index + 1 < len(lines)
                    and lines[index + 1].strip() and not lines[index + 1].startswith("--- ")):
                build_logs.add(ntpath.normcase(ntpath.normpath(str(sidecar.parent))))
            continue
        if sidecar and sidecar.suffix.lower() in {".wrn", ".err"} and line.strip():
            sidecar_has_content = True
        if sidecar is None:
            if match := BUILD_DIR.search(line):
                console_dir = ntpath.normcase(ntpath.normpath(match[1]))
            if not console_dir and PATH_NOTICE.fullmatch(line):
                path_notices += 1
            if match := SUMMARY.search(line):
                if match[1]:
                    summaries.append((line, int(match[1]), console_dir, path_notices))
                path_notices = 0
                console_dir = ""
        diagnostic = line
        if re.search(r"\bwarning!?\s*$", line, re.I) and index + 1 < len(lines):
            diagnostic += " " + lines[index + 1].lstrip()
        if any(kind == "banner" and line == flag for _, _, _, kind, flag in defaults):
            continue
        if line.startswith(AUDIT_FAIL) and " supplied by build input: " in line:
            if line.split(" supplied by build input: ", 1)[1] in recorded_commands:
                continue  # The executed command supplies the same evidence.
        if line.startswith(AUDIT_FAIL) or DIAGNOSTIC.search(diagnostic) or ERROR.search(diagnostic):
            sidecar_has_diagnostic = True
            warnings.append(diagnostic)
            if sidecar and sidecar.suffix.lower() in {".wrn", ".log"}:
                key = ntpath.normcase(ntpath.normpath(str(sidecar.parent)))
                evidence.setdefault(key, set()).add(re.sub(r"^\d+>", "", diagnostic).strip())
    if sidecar_has_content and not sidecar_has_diagnostic:
        warnings.append(f"Nonempty diagnostic sidecar: {sidecar}")
    for line, count, directory, notices in summaries:
        if wdk and directory in build_logs:
            count -= notices
        if not directory and len(summaries) == 1:
            diagnostics = set().union(*evidence.values())
        elif sum(scope == directory for _, _, scope, _ in summaries) == 1:
            diagnostics = evidence.get(directory, ())
        else:
            diagnostics = ()
        if count != len(diagnostics):
            warnings.append(line)
    return warnings + log_suppressions(lines, defaults, log)


def audit_warnings(log, defaults=()):
    warnings = warning_lines(log, defaults)
    if warnings:
        raise ValueError(f"{log}: {len(warnings)} warning(s), first: {warnings[0]}")


_SETENV_LOCKS = {}
_SETENV_GUARD = threading.Lock()


def required_kits(name):
    """The kits whose setenv.bat a target runs, as the environment names that give their folders.

    Each rewrites files in its kit the first time (the Windows 2000 DDK on every run, WDK 7.1 when its root has
    no dirs file), so two targets that name one kit must not run together."""
    arch = name.rsplit("-", 1)[-1]
    family = name.split("-")[0]
    kits = []
    if family in ("xhci", "cm", "network"):
        kits.append("RDCU_WDK71")
        if arch == "x86":
            kits.append("RDCU_W2KDDK")
    elif name in ("ehci", "pfw-wdm"):
        kits.append("RDCU_W2KDDK")
    elif name.startswith("class-"):
        kits += ["RDCU_W2KDDK", "RDCU_WDK71"]
    return kits


def kit_lock_keys(name, env, root):
    """The canonical folders of the kits a target needs, in the order every target takes them."""
    default = {"RDCU_W2KDDK": "tools/ntddk", "RDCU_WDK71": "tools/WinDDK71"}
    keys = set()
    for kit in required_kits(name):
        folder = Path(env[kit]) if env.get(kit) else Path(root) / default[kit]
        keys.add(os.path.normcase(os.path.realpath(folder)))
    return sorted(keys)


@contextmanager
def setenv_guard(name, env, root):
    """Hold the lock of every kit the target runs setenv.bat on, taken in one stable order."""
    keys = kit_lock_keys(name, env, root)
    with _SETENV_GUARD:
        locks = [_SETENV_LOCKS.setdefault(key, threading.Lock()) for key in keys]
    held = []
    try:
        for lock in locks:
            lock.acquire()
            held.append(lock)
        yield
    finally:
        for lock in reversed(held):
            lock.release()


def run_logged(command, cwd, log, env=None):
    with log.open("wb") as output:
        return subprocess.run(command, cwd=cwd, env=env, stdout=output,
                              stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL).returncode


def powershell(script, *arguments):
    return [ntpath.join(os.environ["SystemRoot"], "System32", "WindowsPowerShell", "v1.0", "powershell.exe")
            if os.name == "nt" else "pwsh", "-NoProfile", "-NonInteractive",
            "-ExecutionPolicy", "Bypass", "-File", str(script), *map(str, arguments)]


def run_batch(jobs, work, limit, report, keep_going=False):
    """Stop queueing on failure and collect the verdict of each started child."""
    pending = iter(jobs)
    running = {}
    failed = False
    with ThreadPoolExecutor(max_workers=limit) as executor:
        def fill():
            while (keep_going or not failed) and len(running) < limit:
                job = next(pending, None)
                if job is None:
                    break
                running[executor.submit(work, job)] = (job, time.monotonic())
        fill()
        while running:
            completed, _ = wait(running, return_when=FIRST_COMPLETED)
            for future in completed:
                job, started = running.pop(future)
                error = future.exception()
                failed |= error is not None
                report(job, error, time.monotonic() - started)
            fill()
    if failed:
        raise ValueError("One or more parallel steps failed")


def copy_output(source, destination):
    if source.is_dir():
        shutil.copytree(source, destination)
    else:
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, destination)


def target_cache(key_inputs, cache, root, outputs, log, build, *, defer_warnings=False, defaults=()):
    entry = cache / stamp(key_inputs) if cache is not None else None
    if entry is not None and entry.is_dir():
        files = entry / "files"
        manifest = json.loads((entry / "inventory.json").read_text(encoding="ascii"))
        stored_key = json.loads((entry / "key-manifest.json").read_text(encoding="ascii"))
        if (stored_key != key_inputs or inventory(files) != manifest["files"]
                or file_hash(entry / "build.log") != manifest["log"]):
            raise ValueError(f"Damaged target cache entry {entry}")
        shutil.copyfile(entry / "build.log", log)
        if not defer_warnings:
            audit_warnings(log, defaults)
        for relative in outputs:
            copy_output(files / relative, root / relative)
        return "cache hit"
    build()
    if not defer_warnings:
        audit_warnings(log, defaults)
    for relative in outputs:
        path = root / relative
        if not path.exists() or (path.is_dir() and not tree_files(path)) or (path.is_file() and not path.stat().st_size):
            raise ValueError(f"Missing target output {path}")
    if cache is not None:
        cache.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=cache, prefix=".target-") as scratch:
            stage = Path(scratch) / "entry"
            files = stage / "files"
            for relative in outputs:
                copy_output(root / relative, files / relative)
            shutil.copyfile(log, stage / "build.log")
            manifest = {"files": inventory(files), "log": file_hash(log)}
            (stage / "inventory.json").write_text(json.dumps(manifest, sort_keys=True), encoding="ascii")
            (stage / "key-manifest.json").write_text(
                json.dumps(key_inputs, sort_keys=True, indent=2) + "\n", encoding="ascii")
            try:
                stage.rename(entry)
            except OSError:
                if not entry.is_dir():
                    raise
    return "built"


def build_targets(args):
    root, core, fd = args.root, args.core, args.function
    scope = ["-ReleaseScope", args.scope]
    core_args = ["-CoreDir", core]
    class_args = ["-ClassDir", fd, *core_args, *scope]
    targets = []

    def add(name, script, inputs, outputs, logs, *flags, cwd=root):
        targets.append((name, script, inputs, outputs, logs, flags, cwd))

    add("vxd", "build-vxd.ps1", ["src/vxd", "src/include"],
        ["out/vxd/x86"], ["out/vxd/pfw"], "-Shipped")
    add("ehci", "build-ehci.ps1", ["src/wdm", "src/include"],
        ["out/ehci/x86/release"], ["out/ehci/stage/x86-release"],
        "-CoreDir", args.ehci, "-Flavour", "release")
    add("pfw-wdm", "build-pfwsys.ps1", ["src/wdm", "src/vxd", "src/include"],
        ["out/wdm/x86/release/pfw"], ["out/wdm/stage/x86-release-pfw"], "-Flavour", "release")
    installer = "out/installer" if args.scope == "full" else f"out/installer-{args.scope}"
    program_inputs = ["src/installer", "src/tree", "src/include", "src/wdm", "src/bootconv", "src/ntboot"]
    for arch in ("x86", "amd64"):
        wdm = f"out/wdm/{arch}/release"
        stage = f"out/wdm/stage/{arch}-release"
        bus = [f"{wdm}/rdcuxhci.{ext}" for ext in ("sys", "inf")]
        if arch == "x86":
            bus.append(f"{wdm}/rdcuhlpr.sys")
        common = (*core_args, "-Arch", arch, "-Flavour", "release")
        add(f"xhci-{arch}", "build-wdm.ps1", ["src/wdm", "src/include"],
            bus, [stage, stage + "-hlpr"], *common, "-Target", "Bus")
        add(f"cm-{arch}", "build-wdm.ps1", ["src/wdm", "src/include"],
            [f"{wdm}/cm"], [stage + "-cm"], *common, "-Target", "Cm")
        network_outputs = [f"{wdm}/net"]
        network_logs = [stage + "-net", stage + "-net6"]
        if arch == "x86":
            for sources, suffix in (("sources31", "-net31"), ("sources95", "-net95"), ("sources", "-netnt")):
                if (root / "src/wdm/net/ndisn" / sources).is_file():
                    network_logs.append(stage + suffix)
            if len(network_logs) > 2:
                network_outputs.append(f"{wdm}/ndisn")
        add(f"network-{arch}", "build-wdm.ps1", ["src/wdm", "src/include"],
            network_outputs, network_logs, *common, "-Target", "Network")
        add(f"mark-{arch}", "build-mark.ps1", program_inputs,
            [f"out/wdm/mark/{arch}"], [f"out/wdm/mark/stage-{arch}"], *core_args, "-Arch", arch, "-IndependentArch")
        add(f"tree-{arch}", "build-tree.ps1", program_inputs, [f"out/tree/{arch}"],
            [f"out/tree/stage-{arch}"], *core_args, *scope, "-Arch", arch, "-IndependentArch")
    for arch in ("x86", "amd64", "win16"):
        add(f"installer-{arch}", "build-installer.ps1", program_inputs, [f"{installer}/{arch}"],
            [f"{installer}/stage-{arch}"], *core_args, *scope, "-Arch", arch, "-IndependentArch")
    # The release inventory already supplies storage, UAS and test UAC1.
    # The camera build stages the Windows-owned INF used by the package.
    families = ["video"]
    if args.scope != "98-up":
        families += ["msc", "serial", "printer", "ntav", "hidclass", "hidmini"]
        add("pages", "build-pages.ps1", ["src/wdm/pages", "src/wdm/rdcu_perf.h"],
            ["out/pages/win16/rdcupg.dll"], ["out/pages/win16"])
        add("usbd", "build-usbd.ps1", ["src/wdm/usbd", "src/include"],
            ["out/usbd/x86"], ["out/usbd/stage"])
    if args.scope == "full":
        add("bootconv", "build-bootconv.ps1", program_inputs + ["docs/legal-provenance.md"],
            ["obj/bootconv/CONVERT", "obj/bootconv/W9X"], ["obj/bootconv"], *scope)
    for family in families:
        add(f"class-{family}", "build-class.ps1", ["src/wdm/class", "src/include"],
            [f"out/class/{family}"], ["obj/class/rdcuaud", "obj/class/rdcumidi"]
            if family == "ntav" else [f"obj/class/{family}"],
            *class_args, "-Family", family)
    if (core / "rdcuqual/hardware-testing.md").is_file():
        add("rdcuqual", "rdcuqual", [],
            ["out/rdcuqual-build/rdcuqual/rdcuqual.exe"], ["out/rdcuqual-build"], cwd=core)
    return targets


def tool_inputs(root, env):
    paths = set()
    for key in ("RDCU_MSVC6", "RDCU_W2KDDK", "RDCU_WDK71", "RDCU_W98DDK", "RDCU_DDK98",
                "RDCU_WATCOM", "WATCOM", "RDCU_W95DDK", "RDCU_NT4DDK", "RDCU_NASM", "RDCU_VXD_TOOLS"):
        if env.get(key):
            paths.add(Path(env[key]).resolve(strict=True))
    for key in ("INCLUDE", "LIB", "LIBPATH", *(name for name in env if name.endswith("_INCLUDE"))):
        paths.update(Path(part).resolve(strict=True) for part in env.get(key, "").split(";") if part)
    if (root / "tools").is_dir():
        paths.update(path.resolve() for path in (root / "tools").iterdir() if path.is_dir())
    paths.update(Path(path) for path in effective_environment(env)["TOOLS"].values())
    for key, value in env.items():
        if not is_flag_variable(key):
            continue
        for quoted, bare in RESPONSE_FILE.findall(value):
            path = Path(quoted or bare)
            if not path.is_absolute() or not path.is_file():
                raise ValueError(f"Cannot fingerprint response file in {key}: {path}")
            paths.add(path.resolve())
    if env.get("COMSPEC"):
        paths.add(Path(env["COMSPEC"]).resolve(strict=True))
    interpreter = Path(sys.executable).resolve()
    paths.add(interpreter)
    paths.update(interpreter.parent.glob("python*.dll"))
    paths.update(interpreter.parent.glob("vcruntime*.dll"))
    library = interpreter.parent / "Lib"
    paths.update(file for file in tree_files(library) if file.suffix in {".py", ".pyd"}
                 and "site-packages" not in file.parts)
    ddk = Path(env["RDCU_W2KDDK"]).resolve() if env.get("RDCU_W2KDDK") else root / "tools/ntddk"
    return {str(path): tool_inventory(path, ddk) if path.is_dir() else file_hash(path)
            for path in sorted(paths)}


def tool_inventory(path, ddk):
    files = {}
    for file in tree_files(path):
        if file.name.lower() == "dirs" and (file.parent == ddk or (ddk / "src") in file.parents):
            # setenv runs MkCDir in the Windows 2000 DDK. build.exe runs
            # in the target stage, whose sources and makefile are checked.
            continue
        files[file.relative_to(path).as_posix()] = file_hash(file)
    return files


TOOLS = ("cmd", "git", "powershell", "python", "nasm", "wcl", "wcl386", "wcc",
         "wcc386", "wlink", "dosbox-x", "cl", "link", "lib", "nmake", "build", "rc", "ml")
BUILD_VARIABLES = set("""
    COMSPEC SYSTEMROOT PATHEXT INCLUDE LIB LIBPATH CL _CL_ LINK WATCOM WCL WCL386
    WCC WCC386 WLINK FORCE MSVCDIR MSDEVDIR VCINSTALLDIR VSINSTALLDIR DDKROOT
    BASEDIR NTMAKEENV DDKBUILDENV BUILD_ALT_DIR BUILD_DEFAULT BUILD_DEFAULT_TARGETS
    BUILD_MAKE_PROGRAM BUILD_OPTIONS USER_C_FLAGS LINKER_FLAGS LIBRARIAN_FLAGS C_DEFINES
    LINK_LIB_IGNORE LINK_LIB_IGNORE_FLAG DEFAULT_LINK_LIB_IGNORE XHCI_EXTRA_DEFINES
    EDPATH INCLUDE386 LIB386 WATCOM_INCLUDE PROCESSOR_ARCHITECTURE
""".split())
RDCU_PATHS_WITH_HASHED_CONTENTS = {"RDCU_CORE_ROOT", "RDCU_CORE", "RDCU_CORE_DIR",
                                  "RDCU_FUNCTION_DIR"}


def effective_environment(env):
    env = {key.upper(): value for key, value in env.items()}
    result = {key: value for key, value in env.items()
              if (key in BUILD_VARIABLES or is_flag_variable(key) or key.endswith("_INCLUDE") or key.startswith("RDCU_"))
              and key not in RDCU_PATHS_WITH_HASHED_CONTENTS and not key.startswith("RDCU_TESTSIGN_")
              and key != "RDCU_EXTERNAL_DIR"}
    result["TOOLS"] = {exe: path for exe in TOOLS
                       if (path := shutil.which(exe, path=env.get("PATH", "")))}
    return result


def key_path_normalizer(args):
    roots = {}
    for name in ("root", "core", "ehci", "function", "logs"):
        path = getattr(args, name)
        roots.setdefault(str(path), "@" + name)
    variants = {variant: alias for path, alias in roots.items()
                for variant in {path.replace("\\", "/"), path.replace("/", "\\")}}
    pattern = re.compile("|".join(re.escape(path) for path in sorted(variants, key=len, reverse=True)),
                         re.I if os.name == "nt" else 0)
    aliases = {os.path.normcase(path): alias for path, alias in variants.items()}

    def normalize(value):
        # Match whole path components, including paths embedded in options.
        value = str(value)
        return pattern.sub(lambda match: aliases[os.path.normcase(match[0])]
                           if match.end() == len(value) or value[match.end()] in "\\/;\"' ,"
                           else match[0], value)

    return normalize


def cache_key_inputs(args, script_inputs, checkout_scripts, pins, tools, env):
    normalize = key_path_normalizer(args)
    effective = effective_environment(env)
    resolved = effective.pop("TOOLS")
    return {
        "driver scripts": script_inputs,
        "checkout scripts": checkout_scripts,
        "pins and version": pins,
        "tool files": {normalize(path): files for path, files in tools.items()},
        "PATH tools": {name: stamp(normalize(path)) for name, path in resolved.items()},
        "environment": {name: stamp(normalize(value)) for name, value in effective.items()},
    }


def target_key_inputs(args, job, common, declared, dependencies, winwdm):
    name, script, _, _, _, flags, _ = job
    relevant = ["ehci"] if name == "ehci" else ["core"]
    if name.startswith("class-"):
        relevant.append("function")
    normalize = key_path_normalizer(args)
    return {
        **common,
        "target": name,
        "scope": stamp(args.scope),
        "recipe": stamp(script),
        "arguments": {str(i): stamp(normalize(flag)) for i, flag in enumerate(flags)},
        "Windows files": declared,
        "dependency files": {key: dependencies[key] for key in relevant},
        "winwdm boundary": winwdm if name == "class-msc" else {},
    }


def check_staged_inputs(root, files, declared, known):
    # A file from an omitted Windows source root must invalidate the stamp.
    # Compare a staged source's name and content, since the kits flatten trees.
    included = {(Path(name).name.lower(), digest) for name, digest in declared.items()}
    outside = {(Path(name).name.lower(), digest) for name, digest in known.items()
               if name not in declared}
    outside -= included
    omitted_names = {name for name, _ in outside}
    for file in files:
        leaf = file.name.lower()
        if leaf in omitted_names and (leaf, file_hash(file)) in outside:
            raise ValueError(f"{file.relative_to(root)}: staged source outside the target inputs")


def require_outputs(root, outputs):
    files = {}
    for relative in outputs:
        path = root / relative
        contents = tree_files(path) if path.is_dir() else [path] if path.is_file() else []
        if not contents or any(not item.stat().st_size for item in contents):
            raise ValueError(f"Missing or empty target output {path}")
        files.update({str(item): file_hash(item) for item in contents})
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("root", "core", "ehci", "function", "cache", "logs"):
        parser.add_argument(f"--{name}", required=True, type=lambda value: Path(value).resolve())
    parser.add_argument("--jobs", required=True, type=int)
    parser.add_argument("--scope", required=True, choices=("98-up", "noboot", "full"))
    parser.add_argument("--boot-inputs", default="")
    parser.add_argument("--dry-run", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    root = args.root
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.scope == "full" and not args.boot_inputs:
        parser.error("full scope requires prepared BOOT inputs")
    args.logs.mkdir(parents=True, exist_ok=True)
    env = dict((key.upper(), value) for key, value in os.environ.items())
    env["RDCU_RELEASE_BUILD"] = "1"
    env["RDCU_RELEASE_DRY_RUN"] = "1" if args.dry_run else "0"
    env["RDCU_RELEASE_AUDIT_PYTHON"] = sys.executable
    env["PATH"] = clean_path(env.get("PATH", ""))
    if env.get("RDCU_WATCOM"):
        env["WATCOM"] = env["RDCU_WATCOM"]
    if not env.get("RDCU_DRIVERVER_DATE"):
        parser.error("RDCU_DRIVERVER_DATE is required")
    defaults = list(kit_defaults(root, env))
    for row in defaults:
        print(default_report(row), flush=True)
    script_inputs = input_files(SCRIPTS.parent, ["scripts"])
    checkout_scripts = input_files(root, ["scripts"]) if root != SCRIPTS.parent else script_inputs
    # Read bytes from the checkout, including scripts in a bootstrap worktree.
    source_pins = input_files(root, ["src/wdm/core.commit", "src/wdm/ehci/core.commit",
                                  "src/wdm/class.commit",
                                  "src/include/rdcu_version.h"])
    core_inputs = ["src", "scripts", "rdcuqual", "hostlib"]
    dependencies = {name: input_files(getattr(args, name), core_inputs) for name in ("core", "ehci")}
    dependencies["function"] = input_files(args.function, ["src", "scripts", "releases",
        "docs/design/0050-midi-in-the-audio-driver.md", "docs/design/0058-printer-older-systems.md"])
    # The standalone build retains the existing tools-folder fallbacks.
    # Reuse is enabled when the selected kits are explicit and fingerprinted.
    named_kits = ["RDCU_MSVC6", "RDCU_W2KDDK", "RDCU_WDK71", "RDCU_W98DDK", "WATCOM"]
    if args.scope != "98-up":
        named_kits += ["RDCU_W95DDK", "RDCU_NT4DDK"]
    cache = args.cache / "targets" if all(env.get(name) for name in named_kits) else None
    kits = tool_inputs(root, env) if cache is not None else {}
    common_inputs = cache_key_inputs(args, script_inputs, checkout_scripts, source_pins, kits, env)
    shared_inputs = shared_repo_inputs(root)
    tracked_sources = git_files(root, ["src", "tests"])
    targets = build_targets(args)
    winwdm = winwdm_import_inputs(args.function, env, root) if args.scope != "98-up" else {}
    names = {job[1] for job in targets} | {"make-packages.ps1"}
    build_inputs = [root / name for name in tracked_sources if name.startswith("src/")]
    build_inputs += target_scripts([SCRIPTS.parent / name for name in script_inputs], names)
    if root != SCRIPTS.parent:
        build_inputs += target_scripts([root / name for name in checkout_scripts], names)
    build_inputs.extend(dependency_build_inputs(args, dependencies, targets))
    audit_input_warnings(build_inputs, env, defaults, root,
                         args.logs / "build-inputs.log", args.dry_run)
    receipts = {}
    epoch = STAMP["commit_epoch"](root)
    print(f"PE images are stamped with {epoch} (SOURCE_DATE_EPOCH, else the commit time)", flush=True)

    def work(job):
        name, script, inputs, outputs, logs, flags, cwd = job
        script = SCRIPTS / script
        log = args.logs / f"{name}.log"
        declared = target_input_files(root, inputs, shared_inputs)
        key_inputs = target_key_inputs(args, job, common_inputs, declared, dependencies, winwdm)
        # Standalone repeat runs may have outputs already. Remove only the
        # target's named publication paths, never a sibling's stage.
        for relative in outputs:
            old = cwd / relative
            if old.resolve() != old:
                raise ValueError(f"Output resolves outside its declared location: {old}")
            if old.is_dir():
                shutil.rmtree(old)
            elif old.exists():
                old.unlink()
        def build_unlocked():
            temp = args.logs / (name + "-tmp")
            temp.mkdir()
            child_env = dict(env, TEMP=str(temp), TMP=str(temp), TMPDIR=str(temp))
            if name == "rdcuqual":
                stage = cwd / "out/rdcuqual-build"
                if stage.is_dir():
                    if stage.resolve() != stage:
                        raise ValueError(f"Unsafe RDCUQUAL stage {stage}")
                    shutil.rmtree(stage)
                # Mirror the pinned Core wrapper's source selection. Its
                # build.cmd owns the DOS build and the NOHOSTTEST switch.
                paths = ["rdcuqual", "src/include/rdcutypes.h"]
                paths += [f"src/xhci/{leaf}" for leaf in ("xhci_pirq.c", "xhci_pirq.h", "xhci_types.h")]
                for relative in git_files(cwd, paths):
                    copy_output(cwd / relative, stage / relative)
                command = [env_lookup(env, "ComSpec") or "cmd.exe", "/d", "/c", r"call .\build.cmd NOHOSTTEST"]
                cwd_qual = stage / "rdcuqual"
                with log.open("wb") as output:
                    rc = subprocess.run([sys.executable, "-I", "-B", __file__, "--audit-stage",
                                         "wmake -h"], cwd=cwd_qual, env=child_env,
                                        stdout=output, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL).returncode
                    if rc == 0:
                        rc = subprocess.run(command, cwd=cwd_qual, env=child_env, stdout=output,
                                            stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL).returncode
            else:
                command = powershell(script, "-Root", root, *flags)
                rc = run_logged(command, cwd, log, child_env)
            staged = [file for pattern in logs for directory in sorted(cwd.glob(pattern))
                      for file in tree_files(directory)]
            check_staged_inputs(cwd, staged, declared, tracked_sources)
            audit_input_warnings(staged, {}, defaults, cwd, log, args.dry_run)
            with log.open("a", encoding="utf-8") as stream:
                for sidecar in staged:
                    if sidecar.suffix.lower() in LOG_TYPES:
                        stream.write(f"\n--- {sidecar} ---\n{log_text(sidecar)}\n")
            if rc:
                raise ValueError(f"exit {rc}, see {log}")
        def build():
            with setenv_guard(name, env, root):
                build_unlocked()
        target_defaults = target_kit_defaults(name, defaults)
        result = target_cache(key_inputs, cache, cwd, outputs, log, build,
                              defer_warnings=args.dry_run, defaults=target_defaults)
        # The linkers write the time of the link into every image. Set it, and the other
        # build-time fields, from the commit so any build of the commit gives the same bytes
        # (stamp-pe.py). The cache keeps the images as linked; this runs after it, each time.
        for relative in outputs:
            STAMP["stamp"]([cwd / relative], epoch, skip_signed=True)
        if name == "rdcuqual":
            # Open Watcom's DOS program carries its compile time as a string (stamp-pe.py).
            exe = cwd / outputs[0]
            exe.write_bytes(STAMP["stamp_build_string"](exe.read_bytes(), epoch))
        receipts[name] = require_outputs(cwd, outputs)
        if name.startswith("xhci-"):
            # A standalone retry may restore a complete cache entry over
            # an earlier interrupted bus build. Clear its marker last.
            for relative in outputs:
                if relative.endswith(".sys"):
                    (cwd / relative).with_suffix(".pdb").unlink(missing_ok=True)
            (cwd / outputs[0]).with_suffix(".pending").unlink(missing_ok=True)
        with log.open("a", encoding="ascii") as stream:
            stream.write(f"\n{name}: {result}\n")

    def report(job, error, seconds):
        name = job[0]
        print(f"{name} {'FAIL' if error else 'PASS'} {seconds:.1f}s {args.logs / (name + '.log')}",
              flush=True)
        if error:
            print(error, flush=True)

    failed = False
    try:
        run_batch(targets, work, args.jobs, report, keep_going=args.dry_run)
    except ValueError:
        if not args.dry_run:
            raise
        failed = True
    for name, _, _, outputs, _, _, cwd in targets:
        try:
            if require_outputs(cwd, outputs) != receipts.get(name):
                raise ValueError(f"{name}: target output changed after publication")
        except ValueError as error:
            if not args.dry_run:
                raise
            print(error, flush=True)
            failed = True
    if not failed:
        print(f"Verified {sum(map(len, receipts.values()))} outputs across {len(targets)} targets", flush=True)
    flags = ["-Root", root, "-CoreDir", args.core, "-ClassDir", args.function,
             "-ReleaseScope", args.scope, "-Flavour", "release", "-Release"]
    if args.boot_inputs:
        flags += ["-BootInputs", args.boot_inputs]
    name = "package-base"
    log = args.logs / f"{name}.log"
    if run_logged(powershell(SCRIPTS / "make-packages.ps1", *flags), root, log, env):
        if not args.dry_run:
            raise ValueError(f"{name} failed, see {log}")
        print(f"{name} failed, see {log}", flush=True)
        failed = True
    if not args.dry_run:
        audit_warnings(log)
    maker = args.logs / "check-maker.log"
    if run_logged([sys.executable, "-I", "-B", SCRIPTS / "check-maker.py", "--exempt", SCRIPTS / "maker/exempt.allow",
                   root / "out/dl/base/release"], root, maker, env):
        # No ZIP stays of a download that names no maker somewhere.
        (root / "out/dl/rdcu-release.zip").unlink(missing_ok=True)
        if not args.dry_run:
            raise ValueError(f"check-maker failed, see {maker}")
        print(f"check-maker failed, see {maker}", flush=True)
        failed = True
    if failed:
        raise ValueError("One or more build or packaging steps failed")


if __name__ == "__main__":
    audit = sys.argv[1:2] and sys.argv[1] in {
        "--audit-command", "--audit-program", "--audit-stage", "--audit-batch", "--audit-stdin"}
    try:
        if audit:
            audit_entry(sys.argv[1:])
        else:
            main()
    except AuditFinding as error:
        if not audit:
            sys.exit(str(error))
        print(f"{AUDIT_FAIL}{error}", flush=True)
        sys.exit(0 if env_lookup(os.environ, "RDCU_RELEASE_DRY_RUN") == "1" else 1)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        if audit:
            print(f"WARNING: {error}", flush=True)
            sys.exit(1)
        sys.exit(str(error))
