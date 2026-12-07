#!/usr/bin/env python3
"""check-irql.py - the IRQL and lock tag gap of src/wdm's rdcu_hcd_*.c files
(design record 0060, step W1; task 2.10), of src/wdm/rdcu_usbid.c, and of
UsbdiQueryId, the one function of rdcuehci.sys's usbdi.c that calls it (design
record 0251; the file's other functions are not checked, not yet tagged).

Every function definition in the arriving files of src/wdm must carry, in the
comment above it, an IRQL tag and a lock statement (AGENTS.md: "Every
function, no blanket"; design record 0060, section 10). The tag is the word
IRQL in the comment; the lock statement is a phrase that says a lock is held,
taken or let go, or that none is (the tag record's own words, "which the
caller holds, which the function takes and lets go, or 'takes no lock'"): "no
lock", or a verb of holding (held, holds, takes, lets go, releases, acquires,
owned) within a clause of a lock noun (lock, a name ending in Lock, spin lock,
mutex, gate, semaphore, serialised). A bare word such as "held" or "lock"
elsewhere in a sentence does not count. A definition whose
preceding comment holds neither, or one of the two, is a gap. The first count
is recorded by step W1; the files are tagged in later steps and the count falls
to 0.

    python scripts/check-irql.py [--self-test] [--root DIR] [--list]

The definition is found in the source with comments and strings blanked: a
function name at the start of a line, its return type on the same line or on
the lines above it, then a balanced parameter list and an opening brace. The
comment above is read from the untouched source, back from the function's head
over blank lines and the return type's own lines; a preprocessor line (an
#include, an #if or an #endif) between the comment and the function ends the
look back, so a comment above such a line is not the function's own. With
--list, the names of the functions with a gap are printed, each with the
line of its definition, as well as the counts; a gap is counted for each
definition, so two definitions of one name (in the branches of a
conditional) are two. Exit 0 when no definition has a gap and every file and scoped function is
there, 1 otherwise.

Python 3, standard library only.
"""

import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, ".."))

# A function's return type and name on one line: the name is the last
# identifier before the opening parenthesis, the separator before it space,
# tab or a pointer star. Requires a return type, so a macro call or a keyword
# is not a definition.
HEAD_RE = re.compile(r"^(.*?[ \t\*])([A-Za-z_][A-Za-z0-9_]*)[ \t]*\(", re.M)
# A function name alone at the start of a line (its return type on a line of
# its own). The opening brace after the parameter list tells a definition from
# a macro call or a keyword.
NAME_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*)[ \t]*\(", re.M)
# A line of the return type's own words, skipped when looking back for the
# comment above a function whose name is on its own line.
TYPELINE_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_ \t\*]*$")
KEYWORDS = set("""
if for while switch return sizeof else do case default goto break continue
typedef struct union enum static extern const volatile inline __inline
""".split())
IRQL_RE = re.compile(r"\birql\b", re.I)
# A lock statement, in the tag record's own form ("which the caller holds,
# which the function takes and lets go, or 'takes no lock'"): either "no lock"
# (also "no spin lock", "no lock of its own"), or a verb of holding and a lock
# noun in one clause (no full stop or semicolon between them), in either order.
# A lock's own name (PdoListLock, hcdSerialLock) is a lock noun, so "the
# controller lock is held" and "holds PdoListLock" both count; the bare word
# "held" in a sentence about something else does not. A name is a lock's
# only when it ends in Lock, matched with its case: block, clock and a
# function named ...Locked are not lock nouns, nor is the bare word serial.
LOCK_NOUN = (r"(?:(?-i:[A-Za-z_][A-Za-z0-9_]*Lock)|locks?|spin[ -]?locks?|mutex(?:es)?|"
             r"semaphores?|gates?|serialis(?:e|es|ed|ing)|serializ(?:e|es|ed|ing))")
LOCK_VERB = (r"(?:held|holds?|holding|takes?|taken|taking|acquires?|acquired|"
             r"acquiring|releases?|released|releasing|lets? go|let go|owned|"
             r"owns|enters?|entered|leaves?|left|under)")
LOCK_GAP = r"[^.;]{0,80}?"
LOCK_RE = re.compile(
    r"\bno\s+(?:[A-Za-z_]+\s+)?" + LOCK_NOUN + r"\b"
    r"|\b" + LOCK_VERB + r"\b" + LOCK_GAP + r"\b" + LOCK_NOUN + r"\b"
    r"|\b" + LOCK_NOUN + r"\b" + LOCK_GAP + r"\b" + LOCK_VERB + r"\b",
    re.I)


def strip_code(text):
    """text with every comment and string or character literal blanked, the
    newlines kept, so that a match's line number is the source's.

    A quote in a preprocessor directive is bounded by its own line: a
    directive is a line whose first thing, past blanks and comments, is a
    '#', so a comment before the '#' does not hide it; in one, a quote that
    closes on the same line is a literal as ever, and one that does not (the
    apostrophe of an #error message, "the flavour's line flag") is blanked
    alone and starts no literal that would swallow the source behind it."""
    out = []
    i = 0
    n = len(text)
    line_start = True       # only blanks and comments since the line began
    in_directive = False
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "\n":
            out.append(c)
            i += 1
            # A directive goes on past a newline only after a backslash.
            j = i - 2
            if j >= 0 and text[j] == "\r":
                j -= 1
            if in_directive and j >= 0 and text[j] == "\\":
                continue
            in_directive = False
            line_start = True
        elif c == "/" and nxt == "/":
            while i < n and text[i] != "\n":
                out.append(" ")
                i += 1
        elif c == "/" and nxt == "*":
            out.append("  ")
            i += 2
            while i < n:
                if text[i] == "*" and i + 1 < n and text[i + 1] == "/":
                    out.append("  ")
                    i += 2
                    break
                out.append("\n" if text[i] == "\n" else " ")
                i += 1
        elif c == '"' or c == "'":
            line_start = False
            quote = c
            if in_directive:
                # Closes on this line, or is no literal at all.
                k = i + 1
                close = -1
                while k < n and text[k] != "\n":
                    if text[k] == "\\":
                        # a backslash and its newline (LF or CRLF) splice
                        # the line, so the literal goes on past it
                        k += 3 if text[k + 1:k + 3] == "\r\n" else 2
                        continue
                    if text[k] == quote:
                        close = k
                        break
                    k += 1
                if close < 0:
                    out.append(" ")
                    i += 1
                    continue
            out.append(" ")
            i += 1
            while i < n:
                if text[i] == "\\":
                    out.append("  " if i + 1 >= n or text[i + 1] != "\n"
                               else " \n")
                    i += 2
                    continue
                if text[i] == quote:
                    out.append(" ")
                    i += 1
                    break
                out.append("\n" if text[i] == "\n" else " ")
                i += 1
        else:
            if c == "#" and line_start:
                in_directive = True
            if c not in " \t\r":
                line_start = False
            out.append(c)
            i += 1
    return "".join(out)


def match_paren(text, open_pos):
    """The index of the parenthesis that closes the one at open_pos, or None
    when there is none."""
    depth = 0
    i = open_pos
    n = len(text)
    while i < n:
        c = text[i]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return None


def find_definitions(text):
    """The (name, line) of every function definition in the cleaned text."""
    defs = []
    seen = set()
    for rx, idx in ((HEAD_RE, 2), (NAME_RE, 1)):
        for m in rx.finditer(text):
            name = m.group(idx)
            if name in KEYWORDS:
                continue
            ls = text.rfind("\n", 0, m.start()) + 1
            if text[ls:m.end()].lstrip().startswith("#"):
                continue    # a directive such as '#if defined(X)', not a head
            open_pos = m.end() - 1
            close = match_paren(text, open_pos)
            if close is None:
                continue
            j = close + 1
            while j < len(text) and text[j] in " \t\r\n":
                j += 1
            if j >= len(text) or text[j] != "{":
                continue
            line = text.count("\n", 0, m.start()) + 1
            if (name, line) not in seen:
                seen.add((name, line))
                defs.append((name, line))
    return defs


def comment_above(lines, head_line):
    """The comment above a function whose head begins on the 1-based
    head_line, or the empty string when there is none."""
    j = head_line - 2
    while j >= 0:
        s = lines[j].strip()
        if s == "" or TYPELINE_RE.match(s):
            j -= 1
            continue
        break
    if j < 0 or lines[j].lstrip().startswith("#"):
        return ""
    if lines[j].rstrip().endswith("*/"):
        k = j
        while k >= 0:
            if "/*" in lines[k]:
                return "\n".join(lines[k:j + 1])
            k -= 1
        return "\n".join(lines[:j + 1])
    parts = []
    while j >= 0 and lines[j].lstrip().startswith("//"):
        parts.insert(0, lines[j].strip())
        j -= 1
    return "\n".join(parts)


def analyze(text):
    """(functions, no_irql, no_lock) for one source file's bytes, decoded;
    each a list of (name, line) of the definitions."""
    defs = find_definitions(strip_code(text))
    lines = text.split("\n")
    no_irql = []
    no_lock = []
    for name, line in defs:
        comment = comment_above(lines, line)
        # The comment's line ends and the star that opens each line are
        # one space, so a phrase broken across lines still reads as one.
        flat = re.sub(r"\s*\n\s*(?:\*(?!/)\s*)?", " ", comment)
        if not IRQL_RE.search(comment):
            no_irql.append((name, line))
        if not LOCK_RE.search(flat):
            no_lock.append((name, line))
    return defs, no_irql, no_lock


def self_test():
    fails = []

    def run(desc, text, want):
        defs, no_irql, no_lock = analyze(text)
        got = (len(defs), len(no_irql), len(no_lock))
        if len(want) == 4:
            got += (len(set(no_irql) | set(no_lock)),)
        if got != want:
            fails.append("%s: got %r, expected %r" % (desc, got, want))

    run("a tagged function", (
        "/*\n * IRQL: PASSIVE_LEVEL; no lock held; never waits.\n */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n}\n"), (1, 0, 0))
    run("no IRQL tag", (
        "/* takes no lock, never waits. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n}\n"), (1, 1, 0))
    run("no lock statement", (
        "/* IRQL: PASSIVE_LEVEL; never waits. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n}\n"), (1, 0, 1))
    run("no comment at all", (
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n}\n"), (1, 1, 1))
    run("one tagged, one not", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"
        "void RdcuSvcB(RDCU_HOST *host)\n{\n}\n"), (2, 1, 1))
    run("a name alone with its type above", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "NTSTATUS\nDriverEntry(PDRIVER_OBJECT d, PUNICODE_STRING r)\n{\n}\n"),
        (1, 0, 0))
    run("a macro call and keywords are not definitions", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n"
        "    if (host) {\n    }\n"
        "    while (host) {\n    }\n"
        "    return sizeof(host);\n"
        "}\n"
        "XHCI_C_ASSERT(hcd_foo, sizeof(RDCU_HOST) == 8);\n"), (1, 0, 0))
    run("a pointer return and a static", (
        "/* IRQL: any; no lock taken. */\n"
        "void *RdcuSvcMem(RDCU_SIZE size)\n{\n    return 0;\n}\n"
        "/* IRQL: PASSIVE_LEVEL; takes no lock. */\n"
        "static ULONG rdcuDmaMeets(RDCU_DEVADDR pa)\n{\n    return 0;\n}\n"),
        (2, 0, 0))
    run("a string and a comment holding a fake head are not read", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n"
        "    char *s = \"void notAFunction(int x) {\";\n"
        "    /* int alsoNot(int y) { */\n"
        "    return;\n"
        "}\n"), (1, 0, 0))
    run("a preprocessor line is not a definition", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n"
        "#if defined(X)\n    {\n    }\n#endif\n"
        "}\n"), (1, 0, 0))
    run("two definitions of one name in a conditional's branches, two gaps", (
        "#if A\nvoid f(void)\n{\n}\n#else\nvoid f(void)\n{\n}\n#endif\n"),
        (2, 2, 2, 2))
    run("a bare held or lock is not a lock statement", (
        "/* IRQL: PASSIVE_LEVEL; gives a held request back. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; the poll lock's owner state is set. */\n"
        "void RdcuSvcB(RDCU_HOST *host)\n{\n}\n"), (2, 0, 2, 2))
    run("a holding verb with a lock noun, either order, is one", (
        "/* IRQL: <= DISPATCH_LEVEL; the controller lock is held. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; takes PdoListLock, lets go before return. */\n"
        "void RdcuSvcB(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: any; written under the ledger's lock. */\n"
        "void RdcuSvcC(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: any; takes no lock, the caller may hold any lock. */\n"
        "void RdcuSvcD(RDCU_HOST *host)\n{\n}\n"), (4, 0, 0))
    run("block, clock, a ...Locked name, serial and a bare any lock are not", (
        "/* IRQL: any; any lock. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; no blocking call is made. */\n"
        "void RdcuSvcB(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; the clock is held at its last value. */\n"
        "void RdcuSvcC(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; hcdIdleBatchLocked keeps the slot HELD. */\n"
        "void RdcuSvcD(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; the request held for the serial number. */\n"
        "void RdcuSvcE(RDCU_HOST *host)\n{\n}\n"), (5, 0, 5))
    run("a statement and a lock noun in two sentences is not one", (
        "/* IRQL: PASSIVE_LEVEL; the request is held. A lock is\n"
        " * a thing the ledger has. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"), (1, 0, 1))
    run("a phrase broken across the comment's lines is read whole", (
        "/* IRQL: any; pure, no\n * lock. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"), (1, 0, 0))
    run("a comment above a preprocessor line is not the function's own", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "#include \"rdcu_hcd.h\"\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "#if defined(X)\n"
        "void RdcuSvcB(RDCU_HOST *host)\n{\n}\n"
        "#endif\n"), (2, 2, 2, 2))
    run("an apostrophe in an #error message starts no literal", (
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n}\n"
        "#error the qemu flavour's line flag knows x86 and amd64 only\n"
        "#endif\n"
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcBar(RDCU_HOST *host)\n{\n}\n"), (2, 0, 0))
    run("an unclosed apostrophe hides only its own directive line", (
        "#error don't build this\n"
        "#if defined(XHCI_FLAVOUR_QEMU)\n"
        "#endif\n"
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n}\n"
        "void RdcuSvcBar(RDCU_HOST *host)\n{\n}\n"), (2, 1, 1, 1))
    run("a comment before the # does not hide the directive", (
        "#if 0\n/* diagnostic */ #error don't build\n#endif\n"
        "void missing(void)\n{\n}\n"), (1, 1, 1, 1))
    run("the same with CRLF line ends", (
        "#if 0\r\n/* diagnostic */ #error don't build\r\n#endif\r\n"
        "void missing(void)\r\n{\r\n}\r\n"), (1, 1, 1, 1))
    run("a quoted /* in a directive starts no comment", (
        "#define MARKER \"/*\"\n"
        "void missing(void)\n{\n}\n"), (1, 1, 1, 1))
    run("an escaped quote in a directive string closes nothing", (
        "#define MARKER \"a\\\"/*\"\n"
        "void missing(void)\n{\n}\n"), (1, 1, 1, 1))
    run("a lock name with a digit is a lock noun", (
        "/* IRQL: PASSIVE_LEVEL; takes HcdMsg4Lock. */\n"
        "void RdcuSvcA(RDCU_HOST *host)\n{\n}\n"), (1, 0, 0))
    run("a continued string in a directive, LF", (
        "#define MARKER \"a\\\n/*\"\n"
        "void missing(void)\n{\n}\n"), (1, 1, 1, 1))
    run("a continued string in a directive, CRLF", (
        "#define MARKER \"a\\\r\n/*\"\r\n"
        "void missing(void)\r\n{\r\n}\r\n"), (1, 1, 1, 1))
    run("a quote in code after a directive is a literal again", (
        "#error don't\n"
        "/* IRQL: PASSIVE_LEVEL; no lock held. */\n"
        "void RdcuSvcFoo(RDCU_HOST *host)\n{\n"
        "    char c = '{';\n"
        "}\n"), (1, 0, 0))
    for f in fails:
        print("check-irql self-test: FAIL: " + f)
    if fails:
        return 1
    print("check-irql self-test: ok")
    return 0


# Files read for some functions only: the path under the root and the
# names whose gaps count.
SCOPED = [
    (os.path.join("src", "wdm", "ehci", "usbdi.c"), ("UsbdiQueryId",)),
]


def globs(root):
    files = sorted(glob.glob(os.path.join(root, "src", "wdm", "rdcu_hcd_*.c")))
    files.append(os.path.join(root, "src", "wdm", "rdcu_usbid.c"))
    return files


def scoped(root):
    return [(os.path.join(root, rel), names) for rel, names in SCOPED]


def main(argv):
    root = REPO
    want_list = False
    only_cases = False
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == "--self-test":
            only_cases = True
        elif a == "--root" and args:
            root = os.path.abspath(args.pop(0))
        elif a == "--list":
            want_list = True
        else:
            print("usage: check-irql.py [--self-test] [--root DIR] [--list]")
            return 2
    cases = self_test()
    if cases != 0:
        return cases
    if only_cases:
        return 0
    files = globs(root)
    if not glob.glob(os.path.join(root, "src", "wdm", "rdcu_hcd_*.c")):
        print("check-irql: no rdcu_hcd_*.c under %s" % root)
        return 1
    work = [(p, None) for p in files] + scoped(root)
    total_f = total_i = total_l = 0
    bad = 0
    errors = 0
    read = 0
    for path, names in work:
        if not os.path.isfile(path):
            print("check-irql: %s is missing" % os.path.relpath(path, root))
            errors += 1
            continue
        read += 1
        with open(path, "rb") as f:
            data = f.read()
        text = data.decode("ascii", "replace")
        defs, no_irql, no_lock = analyze(text)
        if names is not None:
            found = [d for d in defs if d[0] in names]
            if len(set(d[0] for d in found)) != len(names):
                print("check-irql: %s: not every one of %s is defined" %
                      (os.path.relpath(path, root), ", ".join(names)))
                errors += 1
            defs = found
            no_irql = [g for g in no_irql if g[0] in names]
            no_lock = [g for g in no_lock if g[0] in names]
        rel = os.path.relpath(path, root)
        gap = set(no_irql) | set(no_lock)
        total_f += len(defs)
        total_i += len(no_irql)
        total_l += len(no_lock)
        bad += len(gap)
        print("check-irql: %s: %d functions, %d without an IRQL tag, %d without "
              "a lock statement (%d gaps)" %
              (rel, len(defs), len(no_irql), len(no_lock), len(gap)))
        if want_list and gap:
            for n, ln in sorted(gap, key=lambda g: (g[1], g[0])):
                print("  %s (line %d)" % (n, ln))
    print("check-irql: %d files, %d functions, %d without an IRQL tag, %d without "
          "a lock statement, %d gaps, %d errors" %
          (read, total_f, total_i, total_l, bad, errors))
    return 1 if bad or errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
