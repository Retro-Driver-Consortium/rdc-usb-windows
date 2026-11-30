#!/usr/bin/env python3
"""check-suites.py - the host suites' registration.

tests\\run-host-tests.ps1 is the one place a host suite is built and run, and
tests\\host is where its sources are. The check holds three things together:

  - every tests\\host\\test_*.c has a row of its own in the runner's $suites
    table, and every suite Name appears only once. Only the table's active
    lines are read: a row-shaped line in a line or block comment, or outside
    the table, is no row;
  - every source file a row names is in the stage a run makes: where
    PowerShell and a core checkout are, the runner itself is asked
    (tests\\run-host-tests.ps1 -CheckStage, which stages as a run does into a
    scratch folder, prints the rows of its $suites table as PowerShell
    evaluates them and each file a row names that the stage lacks), and
    those rows and files are the ones the check holds; otherwise the table
    is read as text and the files looked for in the tree's folders (and the
    core's), which counts a file the stage does not carry as there, and the
    check says so;
  - every suite a README lists is a row, or that README declares it not
    carried: a line that, after an optional list marker and any emphasis,
    begins "Not carried:" declares every suite name on it, for that README
    alone. A suite there is a backticked name of the form test_x or
    test_x.c; a phrase elsewhere in a file, however worded, exempts no
    name, and neither does a declaration in another README. A name declared
    not carried that has a row, and a "Not carried:" line naming no suite,
    are faults too. The READMEs read are tests\\README.md and every
    README.md under src\\ (the folders whose host tests they describe).

    python scripts/check-suites.py [--root DIR] [--core DIR]
    python scripts/check-suites.py --self-test

In the fallback a row's paths are the stage's, which tests\\run-host-tests.ps1 and
scripts\\build-programs.psm1 (New-ProgramStage) make: a bare name is
tests\\host's file; ..\\X\\... is src\\X's, or a folder the stage makes of
it (..\\pfw\\ is src\\vxd\\pfw's or src\\wdm\\pfw's, ..\\vsd\\ is
src\\vxd\\vsd's, ..\\include\\cm\\ is src\\wdm\\cm's, and ..\\ehci\\,
..\\usbd\\ and ..\\wdm\\net\\ are src\\wdm's). A file only the core has
comes from its src\\xhci, src\\include or src\\usb4, flat,
as the one staging takes them (design record 0018, section 3). The core's
files are checked where a checkout is found (--core, else RDCU_CORE_ROOT,
else ..\\rdc-usb-core); without one they are counted as not checked and the
check says so.

Python 3, standard library only. Exit 0 when every rule holds, 1 otherwise.
The self-test cases run on every invocation, before anything is read;
--self-test runs them alone.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, ".."))

RUNNER = os.path.join("tests", "run-host-tests.ps1")
ROW = re.compile(r'@\{\s*Name\s*=\s*"([^"]+)"\s*;\s*Src\s*=\s*"([^"]+)"')
SPAN = re.compile(r"`([^`\r\n]+)`")
NAME = re.compile(r"^test_[a-z0-9_]+(?:\.[ch])?$")
TABLE_START = re.compile(r"^\s*\$suites\s*=\s*@\(\s*$")
TABLE_END = re.compile(r"^\s*\)\s*$")
DECLARATION = re.compile(r"^[\s>*_+\-]*not carried:", re.IGNORECASE)
CORE_FOLDERS = (("src", "xhci"), ("src", "include"),
                ("src", "usb4"))


def read_text(path):
    with open(path, "rb") as f:
        return f.read().decode("ascii", "replace")


def suite_files(root):
    """The names of tests\\host\\test_*.c, sorted."""
    d = os.path.join(root, "tests", "host")
    if not os.path.isdir(d):
        return []
    out = []
    for name in os.listdir(d):
        if name.startswith("test_") and name.endswith(".c"):
            if os.path.isfile(os.path.join(d, name)):
                out.append(name)
    return sorted(out)


def blank(s):
    """s with everything but its line endings made spaces."""
    return "".join(c if c in "\r\n" else " " for c in s)


def strip_comments(text):
    """The text with PowerShell's comments made blank and its line endings
    kept, so line numbers still hold: a '#' line comment and a '<# ... #>'
    block comment, outside a quoted string."""
    out = []
    i = 0
    n = len(text)
    quote = ""
    while i < n:
        c = text[i]
        if quote:
            out.append(c)
            if c == quote:
                if i + 1 < n and text[i + 1] == quote:
                    out.append(quote)
                    i += 2
                    continue
                quote = ""
            elif c == "`" and quote == '"' and i + 1 < n:
                out.append(text[i + 1])
                i += 2
                continue
            i += 1
        elif c == '"' or c == "'":
            quote = c
            out.append(c)
            i += 1
        elif text.startswith("<#", i):
            j = text.find("#>", i + 2)
            j = n if j < 0 else j + 2
            out.append(blank(text[i:j]))
            i = j
        elif c == "#":
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(blank(text[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def parse_runner(text):
    """(name, src, line) for every active row of the runner's $suites table.
    A row in a comment, or outside the table, is no row."""
    rows = []
    inside = False
    for n, line in enumerate(strip_comments(text).splitlines(), 1):
        if not inside:
            if TABLE_START.match(line):
                inside = True
            continue
        if TABLE_END.match(line):
            break
        for m in ROW.finditer(line):
            rows.append((m.group(1), m.group(2), n))
    return rows


def runner_has_table(text):
    """Whether the runner holds the $suites table at all."""
    return any(TABLE_START.match(line)
               for line in strip_comments(text).splitlines())


def source_tokens(src):
    """The files a row's Src names, its flags (a leading '/') left out."""
    return [t for t in src.split() if not t.startswith("/")]


def plain_token(tok):
    """A source token as the bare name of the file it names, a leading
    "./" dropped, so that a row's test_x.c is the suite file tests/host's."""
    tok = tok.replace("\\", "/")
    while tok.startswith("./"):
        tok = tok[2:]
    return tok


def is_include_token(tok):
    p = tok.replace("\\", "/").split("/")
    return len(p) > 2 and p[0] == ".." and p[1] == "include"


def repo_candidates(root, tok):
    """Where a row's path may be in this tree, in the order the stage makes
    it: src\\<folder>'s, the folders the stage takes from beside them, and
    ..\\include\\cm's own sources in src\\wdm\\cm."""
    tok = tok.replace("\\", "/")
    parts = [p for p in tok.split("/") if p not in ("", ".")]
    if not parts:
        return []
    if ".." not in parts:
        return [os.path.join(root, "tests", "host", tok)]
    if parts[0] != ".." or len(parts) < 3:
        return []
    folder, tail = parts[1], parts[2:]
    out = [os.path.join(root, "src", folder, *tail),
           os.path.join(root, "src", "vxd", folder, *tail),
           os.path.join(root, "src", "wdm", folder, *tail)]
    if folder == "include" and len(tail) > 1 and tail[0] == "cm":
        out.append(os.path.join(root, "src", "wdm", "cm", *tail[1:]))
    return out


def core_candidates(core, tok):
    """Where the one staging finds a file only rdc-usb-core has, flat, by
    its name; empty for a path that is not under ..\\include\\."""
    if not is_include_token(tok):
        return []
    base = tok.replace("\\", "/").split("/")[-1]
    return [os.path.join(core, *(f + (base,))) for f in CORE_FOLDERS]


def find_powershell():
    for name in ("powershell", "powershell.exe", "pwsh", "pwsh.exe"):
        found = shutil.which(name)
        if found:
            return found
    return None


def stage_rows(root, core, runner):
    """(rows, missing) as the runner itself reports them with -CheckStage:
    the rows of its $suites table as PowerShell evaluates them, as (name,
    sources), and the (name, token) pairs the stage does not hold, the stage
    being the one a run makes (New-ProgramStage and the runner's own copies,
    into a scratch folder). Raises RuntimeError when it cannot be asked."""
    ps = find_powershell()
    if ps is None:
        raise RuntimeError("PowerShell is not on PATH")
    scratch = tempfile.mkdtemp(prefix="check-suites-stage-")
    try:
        cmd = [ps, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", runner,
               "-Root", root, "-CoreDir", core, "-CheckStage", "-StageDir",
               os.path.join(scratch, "stage")]
        r = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, timeout=600)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    out = r.stdout.decode("latin-1").splitlines()
    rows, missing, done = [], [], False
    for line in out:
        if line.startswith("row: "):
            name, _, src = line[5:].partition(" ")
            rows.append((name, src.strip()))
        elif line.startswith("missing: "):
            name, _, tok = line[9:].partition(" ")
            missing.append((name, tok.strip()))
        elif line.startswith("staged: "):
            done = True
    if not done or r.returncode not in (0, 1):
        raise RuntimeError("the runner's -CheckStage did not finish (exit %d): %s"
                           % (r.returncode, (r.stdout.decode("latin-1")
                                             + r.stderr.decode("latin-1")).strip()[-400:]))
    return rows, missing


def at_line(line):
    return "line %d" % line if line else "(its table, as PowerShell reads it)"


def readme_files(root):
    """tests\\README.md and every README.md under src\\, sorted."""
    out = []
    p = os.path.join(root, "tests", "README.md")
    if os.path.isfile(p):
        out.append(p)
    for base, dirs, names in os.walk(os.path.join(root, "src")):
        dirs.sort()
        if "README.md" in names:
            out.append(os.path.join(base, "README.md"))
    return sorted(out)


def line_suites(line):
    """The suite names a line of a README holds backticked; a name ending
    .h is no suite (test_harness.h), and .c is dropped."""
    out = []
    for m in SPAN.finditer(line):
        s = m.group(1)
        if not NAME.match(s) or s.endswith(".h"):
            continue
        if s.endswith(".c"):
            s = s[:-2]
        out.append(s)
    return out


def readme_claims(path):
    """(suite name, line) for every backticked test_ name a README holds."""
    out = []
    for n, line in enumerate(read_text(path).splitlines(), 1):
        for s in line_suites(line):
            out.append((s, n))
    return out


def readme_declarations(path):
    """The suites a README declares not carried, and its faults: (declared
    name -> line of its first declaration), and the lines of its "Not
    carried:" lines that name no suite. A declaration is a line that,
    after an optional list marker and any emphasis, begins "Not carried:";
    every suite name on that line is declared, for that README alone."""
    declared = {}
    empty = []
    for n, line in enumerate(read_text(path).splitlines(), 1):
        if not DECLARATION.match(line):
            continue
        found = line_suites(line)
        if not found:
            empty.append(n)
        for s in found:
            declared.setdefault(s, n)
    return declared, empty


def scan(root, core, runner=None, execute=True):
    """The faults, the notes, and the counts, for a tree. With execute, the
    rows and the files a row names that the stage lacks come from the runner's
    own -CheckStage when PowerShell and a core checkout are there (runner
    names another copy of the script to ask); otherwise the runner's table is
    read as text and the files looked for in the tree's folders, which holds
    a file the stage does not carry as found, and says so."""
    problems = []
    notes = []
    stats = {"files": 0, "rows": 0, "repo": 0, "core": 0, "unchecked": 0,
             "staged": False}
    files = suite_files(root)
    stats["files"] = len(files)
    runner = runner or os.path.join(root, RUNNER)
    rows = []
    staged_missing = None
    core_ok = bool(core) and os.path.isdir(os.path.join(core, "src", "include"))
    if os.path.isfile(runner):
        runner_text = read_text(runner)
        reason = None
        if not execute:
            reason = "not asked for"
        elif not core_ok:
            reason = "no rdc-usb-core checkout at %s" % (core if core else "(none)")
        elif find_powershell() is None:
            reason = "PowerShell is not on PATH"
        if reason is None:
            try:
                got, staged_missing = stage_rows(root, core, runner)
                rows = [(n, s, 0) for n, s in got]
                stats["staged"] = True
            except (RuntimeError, OSError, subprocess.SubprocessError) as ex:
                problems.append("tests/run-host-tests.ps1 could not be asked "
                                "for its stage: %s" % ex)
        else:
            rows = parse_runner(runner_text)
            if not runner_has_table(runner_text):
                problems.append("tests/run-host-tests.ps1 holds no $suites table")
            if execute:
                notes.append("the stage was not run (%s): a row's source files "
                             "were looked for in the tree's folders, which "
                             "holds a file the stage does not carry as found"
                             % reason)
    elif files:
        problems.append("tests/host holds %d suite file(s) but tests/"
                        "run-host-tests.ps1 is not there" % len(files))
    stats["rows"] = len(rows)
    names = set(row[0] for row in rows)
    by_name = {}
    for name, src, line in rows:
        if name in by_name:
            problems.append("tests/run-host-tests.ps1 %s: duplicate suite Name %s"
                            % (at_line(line), name))
        by_name.setdefault(name, []).append((line, source_tokens(src)))
    for f in files:
        stem = f[:-2]
        held = by_name.get(stem)
        if not held:
            problems.append("tests/host/%s has no row in tests/"
                            "run-host-tests.ps1" % f)
            continue
        for line, toks in held:
            if not any(plain_token(t) == f for t in toks):
                problems.append("tests/run-host-tests.ps1 %s: the row of "
                                "%s does not name %s among its sources, so "
                                "that suite file is not built and run"
                                % (at_line(line), stem, f))

    unchecked = set()
    if staged_missing is not None:
        for name, tok in staged_missing:
            problems.append("tests/run-host-tests.ps1: the row of %s names %s, "
                            "which the stage a run makes does not hold"
                            % (name, tok))
    for name, src, line in rows:
        toks = source_tokens(src)
        if not toks:
            problems.append("tests/run-host-tests.ps1 %s: the row of %s "
                            "names no source file" % (at_line(line), name))
        if staged_missing is not None:
            continue
        for tok in toks:
            if any(os.path.isfile(p) for p in repo_candidates(root, tok)):
                stats["repo"] += 1
                continue
            if core_ok and any(os.path.isfile(p) for p in
                               core_candidates(core, tok)):
                stats["core"] += 1
                continue
            if not core_ok and is_include_token(tok):
                unchecked.add(tok)
                stats["unchecked"] += 1
                continue
            if core_ok:
                where = ("which is in neither the tree nor rdc-usb-core at %s"
                         % core)
            else:
                where = "which is in no folder of the tree"
            problems.append("tests/run-host-tests.ps1 %s: the row of %s "
                            "names %s, %s" % (at_line(line), name, tok, where))

    if unchecked:
        notes.append("the core's file(s) not checked, no rdc-usb-core "
                     "checkout at %s: %s"
                     % (core if core else "(none)",
                        ", ".join(sorted(unchecked))))

    for path in readme_files(root):
        rel = os.path.relpath(path, root).replace(os.sep, "/")
        declared, empty = readme_declarations(path)
        for line in empty:
            problems.append("%s:%d: a \"Not carried:\" line names no suite"
                            % (rel, line))
        for nm in sorted(declared):
            if nm in names:
                problems.append("%s:%d: `%s` is declared not carried but "
                                "tests/run-host-tests.ps1 has its row"
                                % (rel, declared[nm], nm))
        occ = {}
        for nm, line in readme_claims(path):
            if nm in names or nm in declared:
                continue
            occ.setdefault(nm, line)
        for nm in sorted(occ):
            problems.append("%s:%d: `%s` has no row in tests/"
                            "run-host-tests.ps1 and is not declared not "
                            "carried" % (rel, occ[nm], nm))
    return problems, notes, stats


def write(path, text):
    d = os.path.dirname(path)
    if d and not os.path.isdir(d):
        os.makedirs(d)
    with open(path, "wb") as f:
        f.write(text.encode("ascii"))


def fixture(tmp, name, rows, readme="", extra=(), readmes=(), runner=True,
            runner_text=None):
    """A tree with one suite, one source, and the rows and README given;
    readmes adds further READMEs, (path, text); runner_text, when given,
    is the runner's whole text instead."""
    root = os.path.join(tmp, name)
    write(os.path.join(root, "tests", "host", "test_a.c"), "int a;\n")
    write(os.path.join(root, "src", "installer", "rdcu_one.c"), "int one;\n")
    for rel in extra:
        write(os.path.join(root, rel), "int x;\n")
    if runner_text is not None:
        write(os.path.join(root, RUNNER), runner_text)
    elif runner:
        lines = ["$suites = @("]
        for rname, src in rows:
            lines.append('    @{ Name = "%s"; Src = "%s" },' % (rname, src))
        lines.append(")")
        write(os.path.join(root, RUNNER), "\n".join(lines) + "\n")
    if readme:
        write(os.path.join(root, "tests", "README.md"), readme)
    for rel, text in readmes:
        write(os.path.join(root, rel), text)
    return root


def self_test(core_dir=None):
    fails = []
    count = [0]

    def expect(what, root, core, wants=(), forbids=(), clean=False, note=None):
        count[0] += 1
        problems, notes, stats = scan(root, core, execute=False)
        if clean and problems:
            fails.append("%s: %s" % (what, "; ".join(problems)))
        for w in wants:
            if not any(w in p for p in problems):
                fails.append("%s: no fault holds %r (%s)"
                             % (what, w, "; ".join(problems) or "none"))
        for f in forbids:
            if any(f in p for p in problems):
                fails.append("%s: a fault holds %r (%s)"
                             % (what, f, "; ".join(problems)))
        if note is not None and not any(note in n for n in notes):
            fails.append("%s: no note holds %r" % (what, note))
        return stats

    tmp = tempfile.mkdtemp(prefix="check-suites-self-test-")
    try:
        ok_rows = [("test_a", r"test_a.c ..\installer\rdcu_one.c")]
        ok_readme = "# t\n\n`test_a` is a suite.\n"
        root = fixture(tmp, "clean", ok_rows, ok_readme)
        stats = expect("a clean tree", root, None, clean=True)
        if stats["files"] != 1 or stats["rows"] != 1:
            fails.append("a clean tree: counted %d file(s), %d row(s)"
                         % (stats["files"], stats["rows"]))

        root = fixture(tmp, "duplicate", ok_rows + ok_rows, ok_readme)
        expect("a suite Name listed twice", root, None,
               wants=["line 3: duplicate suite Name test_a"])

        root = fixture(tmp, "no-row", ok_rows, ok_readme)
        write(os.path.join(root, "tests", "host", "test_b.c"), "int b;\n")
        expect("a suite file with no row", root, None,
               wants=["test_b.c has no row"])

        root = fixture(tmp, "missing", [("test_a",
                       r"test_a.c ..\installer\gone.c")], ok_readme)
        expect("a row naming a missing file", root, None,
               wants=["..\\installer\\gone.c"])

        root = fixture(tmp, "other-source", [("test_a", "test_b.c")],
                       ok_readme,
                       extra=[os.path.join("tests", "host", "test_b.c")])
        expect("a row naming another suite's source", root, None,
               wants=["does not name test_a.c"])

        root = fixture(tmp, "ghost", ok_rows,
                       "# t\n\n`test_ghost` is a suite.\n")
        expect("a README name with neither row nor qualifier", root, None,
               wants=["test_ghost"])

        root = fixture(tmp, "not-carried", ok_rows,
                       "# t\n\nNot carried: xHCI98's `test_old`.\n")
        expect("a README name declared not carried", root, None, clean=True)

        root = fixture(tmp, "harness", ok_rows,
                       "# t\n\nWith `test_harness.h` and `test_a`.\n")
        expect("a header's name is no suite", root, None, clean=True)

        root = fixture(tmp, "flags", [("test_a",
                       r"/DONE /I..\include test_a.c")], ok_readme)
        expect("a row's flags are not source files", root, None, clean=True)

        row = ('    @{ Name = "test_a"; Src = "test_a.c '
               '..\\installer\\rdcu_one.c" },')
        root = fixture(tmp, "commented-row", [],
                       runner_text="$suites = @(\n#%s\n)\n" % row)
        expect("a row in a line comment is no row", root, None,
               wants=["test_a.c has no row"])
        root = fixture(tmp, "block-row", [],
                       runner_text="$suites = @(\n<#\n%s\n#>\n)\n" % row)
        expect("a row in a block comment is no row", root, None,
               wants=["test_a.c has no row"])
        root = fixture(tmp, "outside-row", [],
                       runner_text="%s\n$suites = @(\n)\n" % row)
        expect("a row outside the table is no row", root, None,
               wants=["test_a.c has no row"])
        root = fixture(tmp, "no-table", [], runner_text="# no table here\n")
        expect("a runner with no table", root, None,
               wants=["holds no $suites table", "test_a.c has no row"])
        root = fixture(tmp, "commented-then-row", ok_rows, ok_readme,
                       runner_text=('#    @{ Name = "test_b"; Src = "test_b.c" },\n'
                                    "$suites = @(\n%s\n)\n" % row))
        expect("a commented row does not hide the table's row", root, None,
               clean=True)

        root = fixture(tmp, "readme-phrase", ok_rows,
                       "# t\n\nxHCI98's `test_old` is not carried here.\n")
        expect("a phrase is no declaration", root, None,
               wants=["test_old"])
        root = fixture(tmp, "readme-line", ok_rows,
                       "# t\n\n`test_a` runs here, xHCI98's `test_old` is "
                       "not carried here, and `test_missing` runs here.\n"
                       "Not carried: `test_old`\n")
        expect("a declaration exempts its own name and no other", root, None,
               wants=["test_missing"], forbids=["test_old"])
        root = fixture(tmp, "readme-list", ok_rows,
                       "# t\n\n- **Not carried:** xHCI98's `test_old` and "
                       "`test_trset`.\n")
        expect("a declaration names every suite on its line", root, None,
               clean=True)
        root = fixture(tmp, "readme-empty", ok_rows,
                       "# t\n\nNot carried: the icons.\n")
        expect("a declaration naming no suite", root, None,
               wants=["names no suite"])
        root = fixture(tmp, "readme-stale", ok_rows,
                       "# t\n\nNot carried: `test_a`.\n")
        expect("a declaration of a suite that has a row", root, None,
               wants=["declared not carried but"])
        root = fixture(tmp, "readme-other", ok_rows, ok_readme,
                       readmes=[(os.path.join("src", "installer",
                                              "README.md"),
                                 "# i\n\nxHCI98's `test_old` is here.\n")])
        expect("a declaration holds for its own README alone", root, None,
               wants=["installer/README.md:3: `test_old`"])

        root = fixture(tmp, "no-runner", [], ok_readme, runner=False)
        expect("a suite file with no runner", root, None,
               wants=["tests/run-host-tests.ps1 is not there"])

        core = os.path.join(tmp, "core")
        write(os.path.join(core, "src", "include", "xhci_pipe.c"), "int p;\n")
        root = fixture(tmp, "core-given", [("test_a",
                       r"test_a.c ..\include\xhci_pipe.c")], ok_readme)
        stats = expect("a file of the core's, the core given", root, core,
                       clean=True)
        if stats["core"] != 1:
            fails.append("a file of the core's, the core given: %d core "
                         "file(s) checked" % stats["core"])
        expect("a file of the core's, no core checkout", root, None,
               clean=True, note="not checked")
        empty = os.path.join(tmp, "empty-core")
        write(os.path.join(empty, "src", "include", "other.c"), "int o;\n")
        expect("a file of the core's, the core without it", root, empty,
               wants=["xhci_pipe.c"])

        root = fixture(tmp, "pfw", [("test_a", r"test_a.c ..\pfw\x.c")],
                       ok_readme, extra=[os.path.join("src", "vxd", "pfw",
                                                     "x.c")])
        expect("a path under the stage's pfw folder", root, None, clean=True)
        root = fixture(tmp, "cminc", [("test_a", r"test_a.c ..\include\cm\x.c")],
                       ok_readme, extra=[os.path.join("src", "wdm", "cm",
                                                     "x.c")])
        expect("a path under the stage's include\\cm folder", root, None,
               clean=True)

        # The stage a run makes is the runner's own: this tree's runner and
        # modules, altered copies of the runner, and this tree as the root.
        # Run where PowerShell and a core checkout are.
        core_here = core_dir or default_core()
        have_assets = (os.path.isfile(os.path.join(REPO, RUNNER))
                       and os.path.isdir(os.path.join(REPO, "scripts")))
        if not have_assets:
            print("NOTE: suites check self-test: the integration cases were "
                  "skipped: no tests/run-host-tests.ps1 beside this script "
                  "(a scratch tree of the checks' own tests)")
        elif not find_powershell() or not os.path.isdir(os.path.join(core_here, "src", "include")):
            print("NOTE: suites check self-test: the integration cases were "
                  "skipped: %s" % ("PowerShell is not on PATH" if not find_powershell()
                                   else "no rdc-usb-core checkout at %s" % core_here))
        else:
            alt = os.path.join(tmp, "alt")
            os.makedirs(os.path.join(alt, "tests"))
            os.makedirs(os.path.join(alt, "scripts"))
            for sub, exts in (("tests", (".ps1",)), ("scripts", (".ps1", ".psm1"))):
                src_dir = os.path.join(REPO, sub)
                for n in os.listdir(src_dir):
                    if n.endswith(exts) and os.path.isfile(os.path.join(src_dir, n)):
                        shutil.copyfile(os.path.join(src_dir, n), os.path.join(alt, sub, n))
            real_runner = read_text(os.path.join(REPO, RUNNER))

            def staged(what, text, wants=(), forbids=(), clean=False):
                count[0] += 1
                path = os.path.join(alt, RUNNER)
                write(path, text)
                problems, notes, stats = scan(REPO, core_here, runner=path)
                if not stats["staged"]:
                    fails.append("%s: the stage was not run (%s)" % (what, "; ".join(problems)))
                    return
                if clean and problems:
                    fails.append("%s (core checkout at %s): %s"
                                 % (what, core_here, "; ".join(problems)))
                for w in wants:
                    if not any(w in q for q in problems):
                        fails.append("%s: no fault holds %r (%s)" % (what, w, "; ".join(problems) or "none"))
                for f in forbids:
                    if any(f in q for q in problems):
                        fails.append("%s: a fault holds %r" % (what, f))

            staged("the runner's own stage, unaltered", real_runner, clean=True)
            m4 = "..\\wdm\\rdcu_m4gate.c"
            if m4 not in real_runner or not os.path.isfile(os.path.join(REPO, "src", "wdm", "rdcu_hcd_pnp.c")):
                fails.append("the test_m4gate row or src/wdm/rdcu_hcd_pnp.c is not there to alter")
            else:
                staged("a row naming a file that exists in src but that the stage does not carry",
                       real_runner.replace(m4, "..\\wdm\\rdcu_hcd_pnp.c"),
                       wants=["rdcu_hcd_pnp.c"])
            row_m = re.search(r'^[ \t]*@\{ Name = "test_trpop";[^\r\n]*\r?\n', real_runner, re.MULTILINE)
            if not row_m:
                fails.append("the test_trpop row is not in the runner")
            else:
                staged("a suite Name repeated in the table the runner evaluates",
                       real_runner.replace(row_m.group(0), row_m.group(0) * 2),
                       wants=["duplicate suite Name test_trpop"])
                staged("a row removed from the table the runner evaluates",
                       real_runner.replace(row_m.group(0), ""),
                       wants=["test_trpop.c has no row"])
                staged("a row commented out in the table the runner evaluates",
                       real_runner.replace(row_m.group(0), "<#\r\n" + row_m.group(0) + "#>\r\n"),
                       wants=["test_trpop.c has no row"])
    except PermissionError as exc:
        if not exc.filename or not os.path.normcase(os.path.abspath(exc.filename)).startswith(
                os.path.normcase(tmp) + os.sep):
            raise
        fails.append("cannot write in Python's scratch directory %s: %s. "
                     "Run with a Python process that can write inside the temporary directories it creates."
                     % (tmp, exc))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if fails:
        for f in fails:
            print("check-suites self-test: FAIL: " + f)
        return 1
    print("OK: suites check self-test: %d cases" % count[0])
    return 0


def run_check(root, core):
    cases = self_test(core)
    if cases != 0:
        return cases
    problems, notes, stats = scan(root, core)
    for p in problems:
        print("ERROR: suites check: " + p)
    for n in notes:
        print("NOTE: suites check: " + n)
    if problems:
        print("ERROR: suites check: %d fault(s)" % len(problems))
        return 1
    if stats["staged"]:
        sources = ("every row's source file is in the stage a run makes "
                   "(the runner's own -CheckStage)")
    elif stats["unchecked"]:
        sources = ("every row's source file the check read is there (%d in "
                   "the tree, %d in rdc-usb-core; %d of the core's not "
                   "checked)"
                   % (stats["repo"], stats["core"], stats["unchecked"]))
    else:
        sources = ("every row's source file is there (%d in the tree, %d in "
                   "rdc-usb-core)" % (stats["repo"], stats["core"]))
    print("OK: suites check: %d suite file(s), %d row(s), every suite file has "
          "its row and its source, %s, every README suite name is a row or "
          "declared not carried"
          % (stats["files"], stats["rows"], sources))
    return 0


def default_core():
    core = os.environ.get("RDCU_CORE_ROOT", "")
    if not core:
        core = os.path.normpath(os.path.join(REPO, "..", "rdc-usb-core"))
    return core


def main(argv):
    root = REPO
    core = default_core()
    only_self_test = False
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--self-test":
            only_self_test = True
            i += 1
        elif a == "--root" and i + 1 < len(argv):
            root = argv[i + 1]
            i += 2
        elif a == "--core" and i + 1 < len(argv):
            core = argv[i + 1]
            i += 2
        else:
            print(__doc__)
            return 1
    if only_self_test:
        return self_test(core)
    if not os.path.isdir(root):
        print("check-suites: no tree at %s" % root)
        return 1
    return run_check(os.path.abspath(root), core)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
