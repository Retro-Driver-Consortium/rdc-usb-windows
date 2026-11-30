#!/usr/bin/env python3
"""check-state.py - the state inventory of rdcuxhci.sys (design record 0060,
step W1; task 2.3).

The host reaches the core's state only through the fields the xHCI part lists
(design record 0060, section 5.1, question 1403). This check reads every
access to a field of the controller, the core, a device, a pipe or a transfer
record, or of a device's, pipe's or transfer's host part, in the src/wdm
rdcu_hcd_*.c files, through any name, nested fields and arrays included, and
marks each read or write. Without a list it prints the inventory - the
distinct (kind, field path) pairs with their read and write counts - and the
totals. With a list it holds every distinct pair to the list and fails on one
that is not there. With the xHCI part's state list instead (--part-list,
rdc-usb-core's scripts/rules/xhci-part-state.txt, one 'RECORD FIELD RW LOCK'
a line; design record 0060, step W6) it holds every access to a field of the
core, a device, a pipe or a transfer record to a row of the list, a write to
a row with w and a read to a row with r, and refuses every field of a host
part; the controller's own fields are this driver's and are not held.
--file NAME, given once or more, reads those rdcu_hcd_*.c files alone (a
name that is not one of them fails).

    python scripts/check-state.py [--self-test] [--root DIR]
                                  [--list FILE | --part-list FILE]
                                  [--file NAME ...] [--accesses]

How a file is read. Lines are joined at each backslash-newline first, as C
joins them (every later line keeping its number). Comments are blanked,
each string or character literal
is read as an operand whose contents are not read, and the text is cut into
C tokens. The preprocessor runs as C runs it, line by line: each #define and
#undef takes effect at its line, an #include of a header of src/wdm by a
quoted name is read in at its place (once), and every macro is expanded -
object-like and function-like, variadic (an empty argument passed on in
its place), # and ## (an empty operand a placemarker), an argument expanded
first unless it is next to ##, the replacement rescanned with the rest of
the text and a macro's own name not expanded again inside it (the names
hidden in a call's replacement those hidden at both its name and its
closing parenthesis, and the name). #pragma push_macro("X") and
pop_macro("X") save and restore a definition. Conditional
lines (#if, #ifdef) are not evaluated: the code of every branch is read.
The text is read first with every #define and #undef in force in order;
then, for each macro that the #defines and #undefs inside conditionals (an
include guard, #ifndef X followed by #define X, is none) leave in more than
one state, once with each state, where a state can change a designation (a
function-like macro, or a body with a name in it). A macro's states are
each of those #defines and #undefs taken alone, and none of them taken
(what an unconditional one before them left, or no definition) unless each
branch of one conditional with an #else holds one of them. Macros met in
the same statement (each ;, { and } of the expanded text ends one; a macro
in another's argument is met where the call is) are taken together, every
state of each with every state of the others, each statement's macros
apart (two statements are not joined through a macro they share); a macro
first met in such a read is taken in turn. An access is kept as many times as the read that
found it most often. A read may hold a state no configuration has (an
#undef without the #define after it): more paths, never fewer. Not read
together: states of macros met only in different statements (a macro that
chooses a declaration's type and one that chooses a field used through it
later). More than 4096 reads of a file is refused.

The declarations are read from the expanded tokens. A record type is one of
the pointer typedefs, value types and struct tags below, or a typedef made of
one, in scope from its declarator to the end of its block. Every declarator
of a declaration of a record type is a root, with qualifiers (const,
volatile, calling conventions in any of their spellings) anywhere, storage
words, __declspec(...) and __attribute__((...)) before or after the type
and after a declarator, stars, a parenthesised declarator and array
suffixes:
PHCD_CONTROLLER a, b[2]; and PHCD_CONTROLLER volatile (c); make a, b and c
roots. A root is in scope from its declarator to the end of the block it is
declared in; a parameter's block is its function's body, and a for's first
clause's declaration lasts to the end of the block the for is in (a
function returning a function pointer or an array pointer, void
(*f(PHCD_CONTROLLER hc))(void), or with its name in parentheses, void
(f)(PHCD_CONTROLLER hc) or ((f)), its body too; a prototype's parameters
inside another parameter list, its list alone). A name declared again in
the same block (C allows it only in the branches of a conditional) is a
root of each kind it is declared with there, and a typedef so declared
again a record type of each kind and form it is declared with (a record, a
pointer, a function returning one; a cast to it is read with the latest
alone). A name
assigned a cast to a record pointer type is a root from there to the end of
its block. A struct or union member declared with a record type is a member
root, and a function, a function pointer (an array of them included) or a
typedef of either declared to return a record type is a record function, in
scope as a root is (a struct member so declared a record function member).

The tokens are then parsed as C expressions, with C's precedence, by a small
walker that gives each expression the record it designates, if any:

- a root by its name; a member root reached through -> or . on an expression
  that designates no record; a call of a record function or record function
  member, however the function is reached ((get)(), (*fp)(), get[0](),
  s->get()); a cast to a record pointer type of
  any operand, its pointer in parentheses too ((HCD_CONTROLLER (*))p); a
  parenthesised name before + or - is read both as a cast and as a sum
  ((OFFSET) + hc designates hc, and the cast's record where the name is a
  record type), and one before ++ or -- with no operand after it as an
  increment ((OFFSET)++ + hc); attributes in a cast's type are passed
  over;
  CONTAINING_RECORD(address, type, field) of a record type or a typedef of
  one;
- a member step, -> or ., which adds the member to the designated path;
- a subscript, which keeps the path: a record itself on either side of []
  is the pointer (hc[i], i[hc]); else the base when it designates anything,
  the index expression read in its turn to any depth; else the index is
  read and kept too (0[hc->Core->Ports].Speed);
- a dereference, an address, parentheses, and a pointer plus or minus an
  integer (an array of record functions too, (*(get + 1))()), which keep
  it: (*hc).Field, (&hc->Ports[0])->Speed,
  (hc->Core)->UsbCmd and (hc + n)->Core read as the plain forms;
- an assignment (plain or compound) and an increment or decrement, which
  designate what their target does, the target written: (hc++)->Core;
- a comma's last operand; both operands of a plain assignment; both arms of
  a conditional (each recorded once); each of expressions side by side in
  parentheses, as the branches of a conditional leave them ((#if X a->Core
  #else b->Core #endif)->UsbCmd). Elsewhere, branches that are not each
  whole (one splits an expression, or opens a block or a parenthesis that
  the code after the #endif closes, as each branch opening its own { does)
  are read joined: their tokens are read for their accesses, but a
  designation through them is not carried on and a declaration in one of
  them may be taken for one in a nested block, its kind lost after the
  other's.

An access is recorded where its designated path ends, at the outermost
expression that still designates it: a write when that expression is the
target of an assignment (plain or compound) or of an increment or decrement,
and a read otherwise (an address taken for a call counts as a read; the list
holds an access whichever way). A controller's Core starts the core's paths
and a device's, pipe's or transfer's Host its host part's. Where the walker
cannot tell a pointer from an integer - a plus whose operands both designate
fields, a subscript of a base that designates nothing by an index that
designates a field - it keeps both, so the inventory may hold a path that is
no field: it errs towards more paths, never fewer.

A part of the core's state that this driver keeps a pointer to is a record
type too (PART_PLACES): a type held by value inside XHCI_CORE, as
XHCI_EXTENSION at Hc or XHCI_TOL_RETRY at Hc.Retry, is a core root whose
paths begin at its place, so ext->PollService through a PXHCI_EXTENSION is
the core's Hc.PollService; a type held at two places (XHCI_TOL_LOC at
Hc.Tol.HubLoc and Hc.Tol.RootLoc) gives a path at each, more, never fewer.

Not followed: a pointer reached through a call of a function not declared to
return a record type, a cast to a type that is not a record pointer type, or
a variable, member or parameter not declared with a record type (an alias
through another type, a pointer to a part of a record that is neither a
record type nor one of the core's parts above included: a pointer to a
member of the controller's own record is no access; containers that this
driver's own records hold too, a list entry, an event, a ring, a TRB, a
deadline or a reset record, are not parts); a macro
defined only in a header that is not in src/wdm (rdc-usb-core's and the
kits' headers) is not expanded. A root's name is not hidden by an inner
declaration of another type, so an access through such a name counts as the
record's (more, never fewer). An included header is read for its
declarations and macros; code in a header (a static function's body) is not
read for accesses. A member root is known by its name, so a member of the
same name in a struct this check does not read counts as the record's.

What this reads is C as the forms above name them; a form of C they do not
name (a declarator, a cast or a preprocessor construct src/wdm does not use)
is not promised to be read, and the self-test cases are the forms held to.
The inventory of src/wdm is read whole: every one of its files is read with
these rules and the result was read against the source.

Python 3, standard library only.
"""

import collections
import glob
import itertools
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, ".."))

IDENT = r"[A-Za-z_][A-Za-z0-9_]*"

# The most ways of taking a file's conditional #defines and #undefs read
# (inventory).
MAX_CONFIGS = 4096

# The record kinds, the pointer typedefs, the value type names and the struct
# tags that declare a root of each.
KINDS = [
    ("controller", "PHCD_CONTROLLER", "HCD_CONTROLLER", "_HCD_CONTROLLER"),
    ("core", "PXHCI_CORE", "XHCI_CORE", "_XHCI_CORE"),
    ("device", "PHCD_USB_DEVICE", "HCD_USB_DEVICE", "_HCD_USB_DEVICE"),
    ("pipe", "PHCD_PIPE", "HCD_PIPE", "_HCD_PIPE"),
    ("transfer", "PHCD_XFER", "HCD_XFER", "_HCD_XFER"),
    ("device_host", "PHCD_DEVICE_HOST", "HCD_DEVICE_HOST", "_HCD_DEVICE_HOST"),
    ("pipe_host", "PHCD_PIPE_HOST", "HCD_PIPE_HOST", "_HCD_PIPE_HOST"),
    ("transfer_host", "PHCD_XFER_HOST", "HCD_XFER_HOST", "_HCD_XFER_HOST"),
]

HOST_KIND = {"device": "device_host", "pipe": "pipe_host", "transfer": "transfer_host"}

# The parts of the core's state that this driver keeps a pointer to (design
# record 0060, step W6): each type of a record held inside XHCI_CORE, by
# value, with the places it is held at, from rdc-usb-core's xhci_core.h,
# xhci.h and xhci_counters.h at src/wdm/core.commit. A root of one of them is
# a core root whose paths start at its place (ext->PollService is the core's
# Hc.PollService); a type held at two places gives a path at each (more,
# never fewer). Containers that this driver's own records hold too (lists,
# events, rings, TRBs, deadlines, reset records) are not parts.
PART_PLACES = [
    ("XHCI_EXTENSION", ("Hc",)),
    ("XHCIHC_COUNTERS", ("Counters",)),
    ("HCD_PORT", ("Ports",)),
    ("HCD_HUB", ("Hubs",)),
    ("XHCI_ID_PLACE", ("IdPlaces", "Ports.Id")),
    ("XHCI_LOG", ("Hc.Log",)),
    ("XHCI_QUIRK_STATE", ("Hc.Quirk",)),
    ("XHCI_SUSP_FUNC", ("SuspFuncs",)),
    ("XHCI_SUSP_IDLE_FUNC", ("SuspIdle",)),
    ("XHCI_TOL_LOC", ("Hc.Tol.HubLoc", "Hc.Tol.RootLoc")),
    ("XHCI_TOL_RETRY", ("Hc.Retry",)),
    ("XHCI_TOL_STATS", ("Hc.Tol.Stats",)),
    ("XHCI_XSTAT", ("Xstat",)),
]
PART_KIND = "core@"
KINDS.extend((PART_KIND + "|".join(places), "P" + t, t, "_" + t)
             for t, places in PART_PLACES)

# The C punctuators, longest first.
PUNCT = ["...", "<<=", ">>=", "->", "++", "--", "<<", ">>", "<=", ">=", "==",
         "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
         "##"]
TOKEN_RE = re.compile(
    r"(?P<id>" + IDENT + r")|(?P<num>\.?[0-9](?:[eEpP][+-]|[0-9A-Za-z_.])*)|"
    r"(?P<op>" + "|".join(re.escape(p) for p in PUNCT) +
    r"|[{}()\[\];,:?~!%^&*+\-=<>/|.#])")

ASSIGN_OPS = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="}
# Binary operators and their precedence, higher binding tighter.
BINARY = {"||": 1, "&&": 2, "|": 3, "^": 4, "&": 5, "==": 6, "!=": 6,
          "<": 7, ">": 7, "<=": 7, ">=": 7, "<<": 8, ">>": 8,
          "+": 9, "-": 9, "*": 10, "/": 10, "%": 10}
# Keywords that head a statement with a parenthesised part of its own.
GROUP_KEYWORDS = {"if", "while", "for", "switch"}
# Keywords and storage words passed over where an expression may start.
SKIP_KEYWORDS = {
    "return", "case", "default", "else", "do", "goto", "break", "continue",
    "typedef", "static", "extern", "register", "auto", "const", "volatile",
    "struct", "union", "enum", "inline", "__inline", "__forceinline",
    "__stdcall", "__cdecl", "__fastcall", "__declspec", "__try", "__except",
    "__finally", "__leave"}
# Words a declarator may hold besides stars and its name.
QUALIFIERS = {"const", "volatile", "__unaligned", "__ptr64", "__ptr32",
              "__far", "__near", "far", "near", "FAR", "NEAR", "CONST",
              "UNALIGNED", "IN", "OUT", "OPTIONAL", "__restrict", "restrict",
              "__cdecl", "__stdcall", "__fastcall", "NTAPI", "WINAPI",
              "STDCALL", "cdecl", "_cdecl", "_stdcall", "_fastcall",
              "__thiscall", "__vectorcall", "pascal", "_pascal", "__pascal",
              "APIENTRY", "CALLBACK", "FASTCALL", "__w64", "_far", "_near",
              "_huge", "__huge", "huge"}
STORAGE = {"typedef", "static", "extern", "register", "auto", "inline",
           "__inline", "__forceinline"}
# Words whose parenthesised argument a declaration's specifiers may hold.
ATTRIBUTES = {"__declspec", "__attribute__", "DECLSPEC_ALIGN"}
C_TYPE_WORDS = {"void", "char", "short", "int", "long", "float", "double",
                "signed", "unsigned", "const", "volatile", "struct", "union",
                "enum"}
TYPEISH_RE = re.compile(r"^(?:[A-Z][A-Z0-9_]*|_[A-Z][A-Za-z0-9_]*|[a-z_][a-z0-9_]*_t)$")
OPERAND_START = {"(", "*", "&", "-", "+", "!", "~", "++", "--"}
PRAGMA_RE = re.compile(r'^\s*#\s*pragma\s+(push|pop)_macro\s*\(\s*"([^"]+)"\s*\)')
DIRECTIVE_RE = re.compile(r"^\s*#\s*(define|undef|include)\b\s*(.*)$", re.S)
COND_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b")
INCLUDE_RE = re.compile(r'^\s*"([^"]+)"')


def splice(text):
    """text with each backslash-newline removed, as C joins lines before
    anything else, and the newlines it took put back at the end of the
    joined line, so that every later line keeps its number."""
    out = []
    owed = 0
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == "\\" and text.startswith("\n", i + 1):
            owed += 1
            i += 2
            continue
        if c == "\\" and text.startswith("\r\n", i + 1):
            owed += 1
            i += 3
            continue
        if c == "\n":
            out.append("\n" * (1 + owed))
            owed = 0
        else:
            out.append(c)
        i += 1
    out.append("\n" * owed)
    return "".join(out)


def strip_comments(text):
    """text with comments blanked and each string or character literal made
    the operand 0 (its contents blanked, a wide literal's L too), the
    newlines kept, so an offset's line number is the source's and an
    expression holding a literal still parses. Lines are spliced first."""
    text = splice(text)
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "/":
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
            quote = c
            if out and out[-1] == "L" and (len(out) < 2 or not (
                    out[-2].isalnum() or out[-2] == "_")):
                out[-1] = " "
            out.append(" 0 ")
            i += 1
            while i < n:
                if text[i] == "\\":
                    out.append(" ")
                    i += 1
                    if i < n:
                        out.append("\n" if text[i] == "\n" else " ")
                        i += 1
                    continue
                if text[i] == quote:
                    out.append(" ")
                    i += 1
                    break
                out.append("\n" if text[i] == "\n" else " ")
                i += 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def split_source(s):
    """(code, directives) of comment-stripped text: code with every
    preprocessor line blanked (the newlines kept) and [(line, text)] of the
    directives, backslash continuations joined, line counted from 1."""
    lines = s.split("\n")
    directives = []
    j = 0
    while j < len(lines):
        if lines[j].lstrip().startswith("#"):
            first = j
            parts = []
            while True:
                cur = lines[j]
                cont = cur.rstrip().endswith("\\")
                parts.append(cur.rstrip()[:-1] if cont else cur)
                lines[j] = ""
                if not cont or j + 1 >= len(lines):
                    break
                j += 1
            directives.append((first + 1, " ".join(parts)))
        j += 1
    return "\n".join(lines), directives


def strip(text):
    """text with comments, literals and preprocessor lines blanked."""
    return split_source(strip_comments(text))[0]


def tokens(s, line=None):
    """[(kind, text, line)] of the C tokens of the stripped text s; kind is
    'id', 'num' or 'op'. With line, every token takes that line."""
    out = []
    ln = 1
    pos = 0
    n = len(s)
    while pos < n:
        c = s[pos]
        if c == "\n":
            ln += 1
            pos += 1
            continue
        if c in " \t\r\f\v\\":
            pos += 1
            continue
        m = TOKEN_RE.match(s, pos)
        if m is None:
            pos += 1
            continue
        out.append((m.lastgroup, m.group(0), ln if line is None else line))
        pos = m.end()
    return out


def define_of(text):
    """(name, macro) of a #define's text after the word define, or None.
    macro is (params or None, variadic, body tokens)."""
    m = re.match(r"\s*(" + IDENT + r")", text)
    if m is None:
        return None
    name = m.group(1)
    rest = text[m.end():]
    params = None
    variadic = False
    if rest.startswith("("):
        close = rest.find(")")
        if close < 0:
            return None
        params = []
        for p in rest[1:close].split(","):
            p = p.strip()
            if not p:
                continue
            if p == "...":
                variadic = True
                params.append("__VA_ARGS__")
            elif p.endswith("..."):
                variadic = True
                params.append(p[:-3].strip())
            else:
                params.append(p)
        rest = rest[close + 1:]
    body = [(k, t) for k, t, _ in tokens(rest, 0)]
    return name, (params, variadic, body)


def live_state(state):
    """1 when a macro state (a definition, or None) can change what a use
    designates: a function-like macro, or a body with a name or # in it."""
    if state is None:
        return False
    params, _, body = state
    return params is not None or \
        any(k == "id" or t in ("#", "##") for k, t in body)


class Expander(object):
    """The preprocessor's macro expansion over a token list, the macros in
    force changing as the directives' lines are passed."""

    def __init__(self, macros=None, choice=None):
        self.macros = dict(macros or {})
        self.budget = 3000000
        # #if lines are not evaluated, so a #define or #undef inside a
        # conditional may or may not be in force. A name in choice takes, of
        # its conditional #defines and #undefs, the one its index names
        # alone (-1: none of them); any other name takes them all, in order.
        # states records, for every name, what each of its conditional ones
        # leaves it as (a definition, or None for an #undef); uncond what its
        # unconditional ones left it as; branches, for each conditional one
        # directly inside an outermost conditional, that conditional and its
        # branch; used, the statements where each such name was met.
        self.choice = dict(choice or {})
        self.stack = []         # [group, branch, is an include guard]
        self.groups = []        # [branches, has #else]
        self.guard = None       # an #ifndef X that a #define X may follow
        self.cidx = {}
        self.pushed = {}        # #pragma push_macro's saved definitions
        self.states = {}
        self.uncond = {}
        self.branches = {}
        self.used = {}
        # The statement the text has reached (each ;, { and } of the
        # expanded text ends one), counted by the outermost expander.
        self.where = [0]
        self.counts = True

    def depth(self):
        """The conditionals the directives are inside, include guards (an
        #ifndef X whose next directive is #define X) not counted."""
        return sum(1 for e in self.stack if not e[2])

    def directive(self, text):
        guard, self.guard = self.guard, None
        m = COND_RE.match(text)
        if m is not None:
            w = m.group(1)
            if w in ("if", "ifdef", "ifndef"):
                e = [len(self.groups), 0, False]
                self.groups.append([1, False])
                self.stack.append(e)
                if w == "ifndef":
                    self.guard = (e, text[m.end():].strip())
            elif w in ("elif", "else") and self.stack:
                e = self.stack[-1]
                e[1] += 1
                self.groups[e[0]][0] += 1
                if w == "else":
                    self.groups[e[0]][1] = True
            elif w == "endif" and self.stack:
                self.stack.pop()
            return
        m = PRAGMA_RE.match(text)
        if m is not None:
            name = m.group(2)
            if m.group(1) == "push":
                self.pushed.setdefault(name, []).append(
                    self.macros.get(name))
            elif self.pushed.get(name):
                d = self.pushed[name].pop()
                if d is None:
                    self.macros.pop(name, None)
                else:
                    self.macros[name] = d
            return
        m = DIRECTIVE_RE.match(text)
        if m is None:
            return
        if m.group(1) == "define":
            d = define_of(m.group(2))
            if d is None:
                return
            if guard is not None and guard[1] == d[0] and \
                    self.stack and self.stack[-1] is guard[0]:
                guard[0][2] = True
            if self.takes(d[0], d[1]):
                self.macros[d[0]] = d[1]
        elif m.group(1) == "undef":
            name = m.group(2).strip()
            if self.takes(name, None):
                self.macros.pop(name, None)

    def takes(self, name, state):
        """1 when this #define (state its definition) or #undef (state
        None) of name is in force in this run."""
        depth = self.depth()
        if depth == 0:
            self.uncond[name] = state
            self.states.setdefault(name, [])
            return True
        idx = self.cidx.get(name, 0)
        self.cidx[name] = idx + 1
        self.states.setdefault(name, []).append(state)
        if depth == 1:
            e = [x for x in self.stack if not x[2]][0]
            self.branches.setdefault(name, set()).add((e[0], e[1]))
        return name not in self.choice or self.choice[name] == idx

    def covered(self, name):
        """1 when every branch of one outermost conditional that has an
        #else holds a #define or #undef of name: one of them is in force."""
        got = self.branches.get(name, set())
        for g, (n, has_else) in enumerate(self.groups):
            if has_else and all((g, b) in got for b in range(n)):
                return True
        return False

    def alternatives(self):
        """{name: [index, ...]} for every name met in the text whose
        conditional #defines and #undefs leave it in more than one state, one
        of which can change what a use of it designates: the index of each
        conditional one, and -1 (none of them taken) unless every branch of
        a conditional with an #else holds one. A state that is a number or operators alone (no name, no
        parameter), or no definition, changes no designation."""
        alts = {}
        for name, conds in self.states.items():
            if name not in self.used or not conds:
                continue
            none = not self.covered(name)
            states = list(conds) + ([self.uncond.get(name)] if none else [])
            if len(set(map(repr, states))) < 2 or \
                    not any(live_state(s) for s in states):
                continue
            alts[name] = list(range(len(conds))) + ([-1] if none else [])
        return alts

    def run(self, toks, directives=(), include=None):
        """The expanded tokens of toks, applying each (line, text) directive
        before the first token after its line; an #include's tokens, as
        include(line) gives them expanded, are put in at its place."""
        out = []
        inp = collections.deque(
            (t[0], t[1], t[2], t[3] if len(t) > 3 else frozenset())
            for t in toks)
        pend = list(directives)
        di = 0

        def apply(d):
            m = DIRECTIVE_RE.match(d[1])
            if m is not None and m.group(1) == "include":
                if include is not None:
                    out.extend(include(d[0]))
            else:
                self.directive(d[1])

        while inp:
            k, t, ln, hide = inp[0]
            while di < len(pend) and pend[di][0] < ln:
                apply(pend[di])
                di += 1
            inp.popleft()
            if k == "id" and t in self.states:
                self.used.setdefault(t, set()).add(self.where[0])
            if k != "id" or t not in self.macros or t in hide:
                out.append((k, t, ln, hide))
                if self.counts and t in (";", "{", "}"):
                    self.where[0] += 1
                continue
            params, variadic, body = self.macros[t]
            if params is None:
                repl = self.paste(
                    [None if bt == "##" else [(bk, bt, ln, hide | {t})]
                     for bk, bt in body], ln, hide | {t})
                self.charge(len(repl))
                inp.extendleft(reversed(repl))
                continue
            if not inp or inp[0][1] != "(":
                out.append((k, t, ln, hide))
                continue
            got = self.arguments(inp)
            if got is None:
                out.append((k, t, ln, hide))
                continue
            args, close_hide = got
            # The names hidden in the replacement: those hidden at both the
            # name and its closing parenthesis, and the name itself (so
            # ID(NEXT)(hc), NEXT's call closed outside ID's, expands ID
            # again).
            repl = self.substitute(t, params, variadic, body, args, ln,
                                   (hide & close_hide) | {t})
            self.charge(len(repl))
            inp.extendleft(reversed(repl))
        while di < len(pend):
            apply(pend[di])
            di += 1
        return out

    def charge(self, n):
        self.budget -= n
        if self.budget < 0:
            raise RuntimeError("check-state: macro expansion did not end")

    @staticmethod
    def arguments(inp):
        """(arguments, the hidden names of the closing parenthesis) of a
        call whose ( is first in inp, taken from inp; None when the call is
        not closed."""
        depth = 0
        args = [[]]
        taken = []
        while inp:
            tok = inp.popleft()
            taken.append(tok)
            t = tok[1]
            if t == "(":
                depth += 1
                if depth == 1:
                    continue
            elif t == ")":
                depth -= 1
                if depth == 0:
                    return args, tok[3]
            elif t == "," and depth == 1:
                args.append([])
                continue
            args[-1].append(tok)
        inp.extendleft(reversed(taken))
        return None

    def substitute(self, name, params, variadic, body, args, line, hide):
        if params == [] and args == [[]]:
            args = []
        if variadic:
            fixed = len(params) - 1
            if len(args) > fixed:
                rest = []
                for k, a in enumerate(args[fixed:]):
                    if k > 0:
                        rest.append(("op", ",", line, frozenset()))
                    rest.extend(a)
                args = args[:fixed] + [rest]
            while len(args) < len(params):
                args.append([])
        bind = {}
        for p, a in zip(params, args):
            bind[p] = a
        # The replacement as pieces, a ## between two of them a None: a
        # stringised argument is the operand 0, an argument next to ## is
        # its tokens as written, any other argument is expanded first.
        pieces = []
        i = 0
        n = len(body)
        while i < n:
            bk, bt = body[i]
            if bt == "#" and i + 1 < n and body[i + 1][1] in bind:
                pieces.append([("num", "0", line, hide)])
                i += 2
                continue
            if bt == "##":
                pieces.append(None)
            elif bk == "id" and bt in bind:
                pasted = (i + 1 < n and body[i + 1][1] == "##") or \
                         (i > 0 and body[i - 1][1] == "##")
                if pasted:
                    pieces.append([(ak, at, line, hide)
                                   for ak, at, _, _ in bind[bt]])
                else:
                    sub = Expander(self.macros)
                    sub.budget = self.budget
                    sub.states = self.states
                    sub.used = self.used
                    sub.where = self.where
                    sub.counts = False
                    # The argument's tokens keep the names they were
                    # expanded from hidden (an argument read from A's own
                    # replacement does not expand A again).
                    pieces.append([(ak, at, line, hide | ah)
                                   for ak, at, _, ah in sub.run(
                                       [(ak, at, line, ah)
                                        for ak, at, _, ah in bind[bt]])])
                    self.budget = sub.budget
            else:
                pieces.append([(bk, bt, line, hide)])
            i += 1
        return self.paste(pieces, line, hide)

    @staticmethod
    def paste(pieces, line, hide):
        """The pieces joined, each ## pasting the last token before it and
        the first after it into one, read again as tokens. An empty piece is
        a placemarker, as C has it: pasted with a token it gives that token,
        so a ## b with a empty is b, and a ## b ## c with b empty is ac."""
        mark = ("mark", "", line, hide)
        out = []
        join = False
        for piece in pieces:
            if piece is None:
                join = True
                continue
            piece = list(piece) or [mark]
            if join and out:
                left = out.pop()
                right = piece.pop(0)
                if left[0] == "mark":
                    out.append(right)
                elif right[0] == "mark":
                    out.append(left)
                else:
                    out.extend((k, t, line, hide)
                               for k, t, _ in tokens(left[1] + right[1], 0))
            join = False
            out.extend(piece)
        return [t for t in out if t[0] != "mark"]


def kind_of_type(t):
    """The record kind a declared or cast type name names, or None."""
    t = re.sub(r"\s+", " ", t.strip())
    for kind, ptr, val, struct in KINDS:
        if t == ptr or t == val or t == struct or t == "struct " + struct:
            return kind
    return None


def base_types():
    """{type name: (kind, is_pointer)} of the record types, and {tag:
    kind} of their struct tags."""
    types = {}
    tags = {}
    for kind, ptr, val, struct in KINDS:
        types[ptr] = (kind, True)
        types[val] = (kind, False)
        tags[struct] = kind
    return types, tags


def classify_all(root_kind, chain):
    """[(kind, path)] for a member chain from a root of root_kind: one, or,
    for a part of the core held at several places, one at each."""
    if root_kind.startswith(PART_KIND):
        places = root_kind[len(PART_KIND):].split("|")
        return [("core", ".".join([p] + list(chain))) for p in places]
    return [classify(root_kind, chain)]


def classify(root_kind, chain):
    """(kind, path) for a member chain from a root of root_kind."""
    if not chain:
        return root_kind, ""
    first = chain[0]
    rest = chain[1:]
    if first == "Core" and root_kind == "controller" and rest:
        return "core", ".".join(rest)
    if first == "Host" and rest:
        host = HOST_KIND.get(root_kind)
        if host is not None:
            return host, ".".join(rest)
    return root_kind, ".".join(chain)


class Unit(object):
    """One file's tokens, its headers' before them, with the brackets
    matched, the declarations read and the scopes they hold in."""

    def __init__(self, toks, first):
        self.t = toks
        self.first = first          # the file's first token
        self.match = {}
        self.encl = [None] * len(toks)
        stack = []
        for i, tok in enumerate(toks):
            self.encl[i] = stack[-1] if stack else None
            if tok[0] != "op":
                continue
            if tok[1] in ("(", "[", "{"):
                stack.append(i)
            elif tok[1] in (")", "]", "}"):
                want = {")": "(", "]": "[", "}": "{"}[tok[1]]
                while stack and toks[stack[-1]][1] != want:
                    stack.pop()
                if stack:
                    self.match[stack.pop()] = i
                    self.encl[i] = stack[-1] if stack else None
        self.types, self.tags = base_types()
        self.tdefs = {}             # typedef name -> [(start, end, kind,
                                    # is_pointer, is_function)]
        self.decls = {}             # name -> [(start, end, kind)]
        self.members = {}           # member name -> set of kinds
        self.funcs = {}             # record function name -> [(start, end,
                                    # kind)]
        self.mfuncs = {}            # record function member -> set of kinds
        self.declare_all()

    def text(self, i):
        return self.t[i][1] if 0 <= i < len(self.t) else ""

    def close(self, i):
        return self.match.get(i, len(self.t))

    def is_body(self, b):
        """1 when the brace at b opens a struct or union body: struct, its
        attributes (__declspec(...), __attribute__((...))) and its tag
        before it."""
        j = self.attributes_before(b - 1)
        if j >= 0 and self.t[j][0] == "id" and \
                self.text(j) not in ("struct", "union"):
            j = self.attributes_before(j - 1)
        return j >= 0 and self.text(j) in ("struct", "union")

    def attributes_before(self, j):
        """The index before the attributes that end at j, or j."""
        while j >= 0 and self.text(j) == ")":
            g = self.opener_of(j)
            if g is None or self.text(g - 1) not in ATTRIBUTES:
                break
            j = g - 2
        return j

    def attributes_after(self, j):
        """The index after the attributes that start at j, or j."""
        while self.text(j) in ATTRIBUTES and self.text(j + 1) == "(":
            j = self.close(j + 1) + 1
        return j

    def opener_of(self, c):
        """The ( or [ or { that the bracket at c closes, or None."""
        if not hasattr(self, "opener"):
            self.opener = dict((k2, k) for k, k2 in self.match.items())
        return self.opener.get(c)

    def declarator_head(self, o):
        """The start of the declarator's name a parameter list at o follows:
        the name itself, or the ( of a group holding stars, qualifiers and
        the name ((f), (* const f)); None when the list follows anything
        else."""
        if o <= 0:
            return None
        if self.t[o - 1][0] == "id":
            return o - 1
        if self.text(o - 1) != ")":
            return None
        if not hasattr(self, "opener"):
            self.opener = dict((c, k) for k, c in self.match.items())
        g = self.opener.get(o - 1)
        if g is None or not self.name_group(g, o - 1):
            return None
        return g

    def name_group(self, g, e):
        """1 when the parentheses g to e hold stars, qualifiers and then a
        name or another such group: (f), (* f), ((f))."""
        k = g + 1
        while k < e and (self.text(k) == "*" or self.text(k) in QUALIFIERS):
            k += 1
        if k == e - 1 and self.t[k][0] == "id":
            return True
        return self.text(k) == "(" and self.close(k) == e - 1 and \
            self.name_group(k, e - 1)

    def scope_of(self, i):
        """(kind, end) of the scope a declaration at i is in: 'member' in a
        struct body, 'param' in a parenthesised list (its end the body of a
        function defined there, else the list's end), 'block' or 'file'."""
        o = self.encl[i]
        if o is None:
            return "file", len(self.t)
        if self.text(o) == "{":
            if self.is_body(o):
                return "member", self.close(o)
            return "block", self.close(o)
        if self.text(o) == "(":
            if self.text(o - 1) == "for":
                # A for's first clause: to the end of the block the for is
                # in, its statement braced or not.
                oo = self.encl[o]
                return "for", (len(self.t) if oo is None else self.close(oo))
            c = self.close(o)
            j = c + 1
            head = self.declarator_head(o)
            if head is not None:
                # The list follows a declarator's name, in parentheses or
                # not: step out of the declarator's groups ("(*f(...))(void)",
                # "(*f(...))[3]", "(f)(...)") to what follows the whole
                # declarator.
                while True:
                    while self.text(j) in ("(", "["):
                        j = self.close(j) + 1
                    g = self.encl[head]
                    if self.text(j) != ")" or g is None or \
                            self.text(g) != "(" or self.close(g) != j or \
                            self.abstract_stars(g + 1, head) is None:
                        break
                    head = g
                    j += 1
            if self.text(j) == "{":
                return "param", self.close(j)
            return "param", c
        return None, i

    def type_at(self, i):
        """(kind, is_pointer, end, is_function) of a record type name at i,
        or None: a record type, or a typedef of one in scope at i
        (is_function for a typedef of a function returning one)."""
        t = self.text(i)
        if t in ("struct", "union") and \
                self.text(self.attributes_after(i + 1)) in self.tags:
            i = self.attributes_after(i + 1) - 1
            j = i + 2
            if self.text(j) == "{":
                j = self.close(j) + 1
            return self.tags[self.text(i + 1)], False, j, False
        if self.t[i][0] != "id":
            return None
        best = None
        for s, e, k, p, f in self.tdefs.get(t, ()):
            if s <= i < e and (best is None or s >= best[0]):
                best = (s, k, p, f)
        if best is not None:
            return best[1], best[2], i + 1, best[3]
        if t in self.types:
            k, p = self.types[t]
            return k, p, i + 1, False
        return None

    def other_types(self, i):
        """(kind, is_pointer, is_function) of each typedef of the name at i,
        other than type_at's, declared in the same block as the one in scope
        (C allows it only in the branches of a conditional)."""
        t = self.text(i)
        best = None
        for s, e, k, p, f in self.tdefs.get(t, ()):
            if s <= i < e and (best is None or s >= best[0]):
                best = (s, e, (k, p, f))
        if best is None:
            return []
        return sorted(set((k, p, f) for s, e, k, p, f in self.tdefs.get(t, ())
                          if s <= i < e and e == best[1] and
                          (k, p, f) != best[2]))

    def declarator(self, j, hi):
        """(name, stars, is_function, end) of the declarator at j, or None."""
        stars = 0
        while j < hi and (self.text(j) == "*" or self.text(j) in QUALIFIERS or
                          self.text(j) in ATTRIBUTES):
            if self.text(j) in ATTRIBUTES:
                j = self.attributes_after(j)
                if j == hi or self.text(j - 1) != ")":
                    return None
                continue
            if self.text(j) == "*":
                stars += 1
            j += 1
        if j >= hi:
            return None
        func = False
        if self.text(j) == "(":
            c = self.close(j)
            inner = self.declarator(j + 1, c)
            if inner is None or inner[3] != c:
                return None
            name, s2, f2, _ = inner
            stars += s2
            func = f2
            j = c + 1
        elif self.t[j][0] == "id" and self.text(j) not in SKIP_KEYWORDS and \
                self.text(j) not in GROUP_KEYWORDS and self.text(j) != "sizeof":
            name = self.text(j)
            j += 1
        else:
            return None
        while j < hi:
            if self.text(j) == "[":
                j = self.close(j) + 1
            elif self.text(j) == "(":
                func = True
                j = self.close(j) + 1
            elif self.text(j) in QUALIFIERS:
                j += 1
            elif self.text(j) in ATTRIBUTES and self.text(j + 1) == "(":
                j = self.attributes_after(j)
            else:
                break
        return name, stars, func, j

    def declare(self, name, kind, start, scope, end):
        if scope == "member":
            self.members.setdefault(name, set()).add(kind)
        elif scope is not None:
            self.decls.setdefault(name, []).append((start, end, kind))

    def declare_all(self):
        n = len(self.t)
        i = 0
        while i < n:
            ty = self.type_at(i)
            if ty is None:
                if self.text(i) == "=" and self.text(i + 1) == "(" and \
                        i > 0 and self.t[i - 1][0] == "id" and \
                        self.text(i - 2) not in ("->", "."):
                    c = self.close(i + 1)
                    rec = self.cast_kind(i + 1, c)
                    if rec:
                        scope, end = self.scope_of(i)
                        if scope in ("block", "file", "param", "for"):
                            self.decls.setdefault(self.text(i - 1), []).append(
                                (i, end, rec))
                i += 1
                continue
            kind, ptr, j, fntype = ty
            kinds = [(kind, ptr, fntype)] + self.other_types(i)
            typedef = False
            b = i - 1
            while b >= 0:
                if self.text(b) in STORAGE or self.text(b) in QUALIFIERS:
                    if self.text(b) == "typedef":
                        typedef = True
                    b -= 1
                elif self.text(b) == ")" and \
                        self.opener_of(b) is not None and \
                        self.text(self.opener_of(b) - 1) in ATTRIBUTES:
                    b = self.opener_of(b) - 2
                else:
                    break
            scope, end = self.scope_of(i)
            # Specifiers after the type too: qualifiers, storage words
            # (PHCD_CONTROLLER static hc; a typedef among them) and
            # __declspec(...) or __attribute__((...)).
            while j < n:
                if self.text(j) in QUALIFIERS or self.text(j) in STORAGE:
                    if self.text(j) == "typedef":
                        typedef = True
                    j += 1
                elif self.text(j) in ATTRIBUTES and self.text(j + 1) == "(":
                    j = self.close(j + 1) + 1
                else:
                    break
            hi = n
            while True:
                d = self.declarator(j, hi)
                if d is None:
                    break
                name, stars, func, k = d
                if self.text(k) not in (",", ";", ")", "=", "{", ":") and \
                        k < n:
                    break
                for kd, pt, ft in kinds:
                    if typedef:
                        # A typedef in scope from here to its block's end;
                        # one of a function returning a record names a
                        # function type.
                        self.tdefs.setdefault(name, []).append(
                            (j, end if scope in ("block", "file", "for")
                             else len(self.t),
                             kd, pt or (stars > 0 and not func) or ft,
                             func or ft))
                    elif func or ft:
                        if scope == "member":
                            self.mfuncs.setdefault(name, set()).add(kd)
                        elif scope is not None:
                            self.funcs.setdefault(name, []).append(
                                (j, end, kd))
                    else:
                        self.declare(name, kd, j, scope, end)
                if self.text(k) == "=":
                    k = self.initialiser_end(k)
                if self.text(k) != "," or scope == "param":
                    break
                j = k + 1
            i += 1

    def initialiser_end(self, k):
        """The index of the , or ; that ends the initialiser after the = at
        k, or of the bracket that closes its list."""
        k += 1
        n = len(self.t)
        while k < n:
            t = self.text(k)
            if t in ("(", "[", "{"):
                k = self.close(k) + 1
                continue
            if t in (",", ";", ")", "]", "}"):
                return k
            k += 1
        return k

    def record_type(self, k, c):
        """The record kind of the type name of tokens k to c when it names a
        record itself (no pointer): a record type, or a typedef of one in
        scope; None otherwise."""
        while k < c and self.text(k) in QUALIFIERS:
            k += 1
        ty = self.type_at(k) if k < c else None
        if ty is not None:
            kind, ptr, e, fntype = ty
            if not ptr and not fntype and self.abstract_stars(e, c) == 0:
                return kind
            return None
        return kind_of_type(" ".join(self.text(j) for j in range(k, c)))

    def abstract_stars(self, k, c):
        """The stars of the abstract declarator of a cast, tokens k to c:
        stars and qualifiers, in parentheses too ((*), (* const)); None
        when it is anything else (a function's or an array's)."""
        stars = 0
        while k < c:
            if self.text(k) == "*":
                stars += 1
                k += 1
            elif self.text(k) in QUALIFIERS:
                k += 1
            elif self.text(k) in ATTRIBUTES and self.text(k + 1) == "(":
                k = self.close(k + 1) + 1
            elif self.text(k) == "(":
                e = self.close(k)
                inner = self.abstract_stars(k + 1, e)
                if inner is None or e >= c:
                    return None
                stars += inner
                k = e + 1
            else:
                return None
        return stars

    def cast_kind(self, i, c):
        """For the parenthesised tokens (i, c) that read as a type name: the
        record kind of a record pointer type, '' for another type, None when
        they are no type name."""
        if c <= i + 1:
            return None
        j = i + 1
        while j < c and self.text(j) in QUALIFIERS:
            j += 1
        ty = self.type_at(j)
        if ty is not None:
            kind, ptr, k, fntype = ty
            stars = self.abstract_stars(k, c)
            if stars is not None:
                return kind if (ptr or stars > 0) and not fntype else ""
            return None
        words = []
        stars = 0
        for k in range(i + 1, c):
            kind, text, _ = self.t[k]
            if text == "*":
                stars += 1
            elif kind == "id" and text in QUALIFIERS:
                continue
            elif kind == "id" and stars == 0:
                words.append(text)
            else:
                return None
        names = [w for w in words if w not in C_TYPE_WORDS]
        if len(names) > 1:
            return None
        if not names:
            return "" if words else None
        name = names[0]
        if self.resolve(name, i) is not None:
            return None     # a variable or a function, in parentheses
        if stars > 0 or any(w in C_TYPE_WORDS for w in words) or \
                TYPEISH_RE.match(name):
            return ""
        return None

    def lookup(self, name, i):
        """The kind of the root name at i, or None."""
        r = self.resolve(name, i)
        return r[1] if r is not None and r[0] == "root" else None

    def resolve(self, name, i):
        """('root', kind) or ('function', kind) for the declaration of name
        in scope at i, the innermost (latest) one, or None."""
        found = self.resolve_all(name, i)
        return found[-1] if found else None

    def resolve_all(self, name, i):
        """[('root', kind) or ('function', kind)] for the declarations of
        name in scope at i: the innermost (latest) one, and every other one
        of the same block, which C allows only in the branches of a
        conditional (#if X PHCD_CONTROLLER p; #else PHCD_USB_DEVICE p;),
        each kind once."""
        found = []
        for s, e, k in self.decls.get(name, ()):
            if s <= i < e:
                found.append((s, e, "root", k))
        for s, e, k in self.funcs.get(name, ()):
            if s <= i < e:
                found.append((s, e, "function", k))
        if not found:
            return []
        best = max(found, key=lambda f: f[0])
        out = []
        for s, e, what, k in sorted(found):
            if e == best[1] and (what, k) not in out:
                out.append((what, k))
        return out


class Walker(object):
    """The expression walker over a unit's file tokens. A value is a list of
    designations (root kind, member tuple, line, recorded), empty when the
    expression designates no record; recorded marks one already counted, so
    it adds an access only once extended by a member step."""

    def __init__(self, unit):
        self.u = unit
        self.t = unit.t
        self.out = []

    def text(self, i):
        return self.t[i][1] if 0 <= i < len(self.t) else ""

    def close(self, i, hi):
        j = self.u.match.get(i)
        if j is None or j >= hi:
            return hi
        return j

    def done(self, v, rw):
        """Record the accesses of v, one for each distinct path (both arms
        of a conditional may designate the same)."""
        seen = set()
        for kind, chain, line, rec in v or []:
            if chain and not rec and line != 0:
                for k, path in classify_all(kind, chain):
                    if (k, path) not in seen:
                        seen.add((k, path))
                        self.out.append((k, path, rw, line))

    @staticmethod
    def mark(v):
        return [(k, c, ln, True) for k, c, ln, _ in v or []]

    @staticmethod
    def rooted(v):
        """The designations of v that are a record itself, no field."""
        return [a for a in v or [] if a[1] == ()]

    @staticmethod
    def data(v):
        """The designations of v that are a record or a field, not a
        function."""
        return [a for a in v or [] if a[1] is not None]

    def plus(self, v, r):
        """The value of v + r, and of v[r] and r[v] before the element is
        taken: the pointer is the operand that is a record itself; with
        neither (or both), the one that designates something, the left
        first, the other kept too for a member step. The integer is read
        here; the pointer is left to its consumer, so *(p + 1) = 0 and
        p[1] = 0 write it."""
        # A function designation (an array of record functions, get + 1)
        # is kept for the call after it.
        funcs = [a for a in (v or []) + (r or []) if a[1] is None]
        return self.plus_data(v, r) + funcs

    def plus_data(self, v, r):
        v = self.data(v)
        r = self.data(r)
        if (self.rooted(r) and not self.rooted(v)) or (r and not v):
            v, r = r, v
        self.done(r, "read")
        if not self.rooted(v) and r:
            return v + self.mark(r)
        return v

    def scan(self, lo, hi):
        """Read every expression of the tokens [lo, hi)."""
        i = lo
        while i < hi:
            kind, text, line = self.t[i][:3]
            if kind == "id" and text in GROUP_KEYWORDS and \
                    i + 1 < hi and self.text(i + 1) == "(":
                c = self.close(i + 1, hi)
                self.scan(i + 2, c)
                i = c + 1
                continue
            if kind == "id" and text in SKIP_KEYWORDS:
                i += 1
                continue
            v, j = self.expr(i, hi)
            if j <= i:
                i += 1
                continue
            self.done(v, "read")
            i = j

    def expr(self, i, hi):
        """A comma expression: its last operand's value."""
        v, i = self.assign(i, hi)
        while i < hi and self.text(i) == "," and v is not None:
            r, j = self.assign(i + 1, hi)
            if j <= i + 1:
                break
            self.done(v, "read")
            v, i = r, j
        return v, i

    def assign(self, i, hi):
        v, j = self.cond(i, hi)
        if j <= i:
            return None, i
        if j < hi and self.text(j) in ASSIGN_OPS:
            op = self.text(j)
            self.done(v, "write")
            r, k = self.assign(j + 1, hi)
            if k <= j + 1:
                return self.mark(v), j + 1
            if op == "=":
                return self.mark(v) + (r or []), k
            self.done(r, "read")
            return self.mark(v), k
        return v, j

    def cond(self, i, hi):
        c, j = self.binary(i, hi, 1)
        if j <= i:
            return None, i
        if j < hi and self.text(j) == "?":
            self.done(c, "read")
            a, k = self.expr(j + 1, hi)
            if k < hi and self.text(k) == ":":
                b, m = self.cond(k + 1, hi)
                if m > k + 1:
                    return (a or []) + (b or []), m
                return a or [], k + 1
            return a or [], k
        return c, j

    def binary(self, i, hi, min_prec):
        v, i2 = self.cast(i, hi)
        if i2 <= i:
            return None, i
        i = i2
        while i < hi:
            op = self.text(i)
            prec = BINARY.get(op) if self.t[i][0] == "op" else None
            if prec is None or prec < min_prec:
                break
            r, j = self.binary(i + 1, hi, prec + 1)
            if j <= i + 1:
                self.done(v, "read")
                return [], i + 1
            if op == "+":
                v = self.plus(v, r)
            elif op == "-" and not self.rooted(r):
                self.done(r, "read")
            else:
                self.done(v, "read")
                self.done(r, "read")
                v = []
            i = j
        return v, i

    def cast(self, i, hi):
        if i < hi and self.text(i) == "(":
            c = self.close(i, hi)
            if c < hi:
                rec = self.u.cast_kind(i, c)
                nxt = c + 1
                if rec is not None and nxt < hi and \
                        self.text(nxt) in ("+", "-") and nxt + 1 < hi:
                    # (X) + y reads as a cast of +y or as X plus y (X a
                    # variable in parentheses): both are kept, the cast's
                    # record and what y designates.
                    v, j = self.cast(nxt + 1, hi)
                    if j > nxt + 1:
                        v = list(v or [])
                        if rec:
                            v = [(rec, (), self.t[i][2], False)] + v
                        return v, j
                if rec is not None and nxt < hi and \
                        self.text(nxt) in ("++", "--") and not (
                            nxt + 1 < hi and
                            (self.t[nxt + 1][0] in ("id", "num") or
                             self.text(nxt + 1) == "(")):
                    rec = None  # (X)++ + y: X incremented, no cast
                if rec is not None and nxt < hi and (
                        self.t[nxt][0] in ("id", "num") or
                        self.text(nxt) in OPERAND_START):
                    v, j = self.cast(nxt, hi)
                    if j > nxt:
                        self.done(v, "read")
                        if rec:
                            return [(rec, (), self.t[i][2], False)], j
                        return [], j
        return self.unary(i, hi)

    def unary(self, i, hi):
        if i >= hi:
            return None, i
        kind, text, line = self.t[i][:3]
        if kind == "op" and text in ("++", "--"):
            v, j = self.unary(i + 1, hi)
            if j <= i + 1:
                return None, i
            self.done(v, "write")
            return self.mark(v), j
        if kind == "op" and text in ("*", "&"):
            v, j = self.cast(i + 1, hi)
            if j <= i + 1:
                return None, i
            return v, j
        if kind == "op" and text in ("-", "+", "!", "~"):
            v, j = self.cast(i + 1, hi)
            if j <= i + 1:
                return None, i
            self.done(v, "read")
            return [], j
        if kind == "id" and text == "sizeof":
            v, j = self.unary(i + 1, hi)
            if j <= i + 1:
                return [], i + 1
            self.done(v, "read")
            return [], j
        return self.postfix(i, hi)

    def primary(self, i, hi):
        kind, text, line = self.t[i][:3]
        if kind == "id":
            if text in GROUP_KEYWORDS or text in SKIP_KEYWORDS:
                return None, i
            if text == "CONTAINING_RECORD" and i + 1 < hi and \
                    self.text(i + 1) == "(":
                c = self.close(i + 1, hi)
                self.scan(i + 2, c)
                commas = [k for k in range(i + 2, c)
                          if self.text(k) == "," and self.u.encl[k] == i + 1]
                rec = None
                if len(commas) == 2:
                    rec = self.u.record_type(commas[0] + 1, commas[1])
                return ([(rec, (), line, False)] if rec else []), min(c + 1, hi)
            # A root designates its record itself; a record function a
            # designation with no path (None), which a call turns into the
            # record it returns.
            return [(k, () if what == "root" else None, line, False)
                    for what, k in self.u.resolve_all(text, i)], i + 1
        if kind == "num":
            return [], i + 1
        if text == "(":
            c = self.close(i, hi)
            v, j = self.expr(i + 1, c)
            # Expressions side by side in parentheses come from the
            # branches of a conditional ((#if X a->Core #else b->Core
            # #endif)->UsbCmd): each designates what it does.
            while j < c:
                v2, j2 = self.expr(j, c)
                if v2 is None or j2 <= j:
                    break
                v = (v or []) + v2
                j = j2
            if j < c:
                self.done(v, "read")
                self.scan(j, c)
                v = []
            return (v if v is not None else []), min(c + 1, hi)
        return None, i

    def postfix(self, i, hi):
        v, i2 = self.primary(i, hi)
        if v is None or i2 <= i:
            return None, i
        i = i2
        while i < hi:
            kind, text, line = self.t[i][:3]
            if text == "[" and kind == "op":
                c = self.close(i, hi)
                iv, j = self.expr(i + 1, c)
                if iv is None:
                    iv = []
                if j < c:
                    self.done(iv, "read")
                    self.scan(j, c)
                    iv = []
                # a[b] is *(a + b): a record itself on either side is the
                # pointer; else the base when it designates anything, the
                # index read; else, the base designating nothing, the index
                # is read and kept too, being the pointer when the
                # subscript is reversed (0[hc->Core->Ports]).
                fn = [a for a in (v or []) + iv if a[1] is None]
                if self.data(v) and not (self.rooted(iv) and
                                         not self.rooted(v)):
                    self.done(iv, "read")
                    v = self.data(v)
                elif self.rooted(iv):
                    self.done(v, "read")
                    v = self.data(iv)
                else:
                    self.done(iv, "read")
                    v = self.mark(self.data(iv))
                # An array of record functions stays one: get[0]().
                v = v + fn
                i = min(c + 1, hi)
            elif text in ("->", ".") and kind == "op" and i + 1 < hi and \
                    self.t[i + 1][0] == "id":
                name = self.t[i + 1][1]
                if self.data(v):
                    v = [(k, ch + (name,), ln, False)
                         for k, ch, ln, _ in self.data(v)]
                elif name in self.u.members:
                    v = [(k, (), self.t[i + 1][2], False)
                         for k in sorted(self.u.members[name])]
                else:
                    v = []
                # A member declared as a record function: s->get().
                v = v + [(k, None, self.t[i + 1][2], False)
                         for k in sorted(self.u.mfuncs.get(name, ()))]
                i += 2
            elif text == "(" and kind == "op":
                c = self.close(i, hi)
                self.done(v, "read")
                self.scan(i + 1, c)
                v = [(k, (), line, False)
                     for k, ch, ln, _ in v or [] if ch is None]
                i = min(c + 1, hi)
            elif text in ("++", "--") and kind == "op":
                self.done(v, "write")
                v = self.mark(v)
                i += 1
            else:
                break
        return v, i


def include_names(raw):
    """{line: name} of the #include "name" lines of raw."""
    names = {}
    _, directives = split_source(strip_comments_keep_strings(raw))
    for line, d in directives:
        m = DIRECTIVE_RE.match(d)
        if m is None or m.group(1) != "include":
            continue
        q = INCLUDE_RE.match(m.group(2))
        if q is not None:
            names[line] = q.group(1)
    return names


def preprocess(ex, raw, header_dir, seen):
    """The expanded tokens (4-tuples) of raw, its directives applied in line
    order and each header of header_dir it includes by a quoted name put in
    at its #include, expanded the same way, once, its tokens of line 0."""
    code, directives = split_source(strip_comments(raw))
    names = include_names(raw)
    # A #pragma push_macro("X") or pop_macro("X") keeps its string.
    kept = dict(split_source(strip_comments_keep_strings(raw))[1])
    directives = [(line, kept.get(line, d) if PRAGMA_RE.match(
        kept.get(line, "")) else d) for line, d in directives]

    def include(line):
        name = names.get(line)
        if header_dir is None or name is None:
            return []
        base = os.path.normcase(os.path.abspath(header_dir))
        path = os.path.normcase(os.path.abspath(os.path.join(header_dir,
                                                             name)))
        # A header of the folder itself only (src/wdm's): a quoted name that
        # leads out of it ("../installer/x.h") is not read.
        if os.path.dirname(path) != base:
            return []
        if path in seen or not os.path.isfile(path):
            return []
        seen.add(path)
        with open(path, "rb") as f:
            text = f.read().decode("ascii", "replace")
        return [(k, t, 0, h) for k, t, _, h in
                preprocess(ex, text, header_dir, seen)]

    return ex.run(tokens(code), directives, include)


def strip_comments_keep_strings(text):
    """text with comments blanked and literals kept, for the include lines;
    lines spliced first."""
    text = splice(text)
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "/":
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
            quote = c
            out.append(c)
            i += 1
            while i < n and text[i] != quote and text[i] != "\n":
                if text[i] == "\\" and i + 1 < n:
                    out.append(text[i])
                    i += 1
                out.append(text[i])
                i += 1
            if i < n and text[i] == quote:
                out.append(quote)
                i += 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def inventory(text, headers=(), header_dir=None):
    """[(kind, path, rw, line)] for every record field access in the text.
    headers are raw header texts read as if included before its first line
    (the self-test's); header_dir is the folder whose headers an #include
    of the text names, each read at its #include (the scan's).

    #if lines are not evaluated. The text is read first with every #define
    and #undef in force in order; then, for the names whose conditional
    #defines and #undefs leave them in more than one state that can change
    a designation (Expander.alternatives), once for each way of taking
    them: names met in the same statement are taken together, every choice
    of each combined with every choice of the others, and names never met
    in a statement together apart. A read can meet more such names (a
    macro used only in another's other definition), and they are taken in
    turn. An access is kept as many times as the read that found it most
    often. More than MAX_CONFIGS reads of a text is refused (ValueError),
    not read in part."""
    done = {}

    def once(choice):
        key = tuple(sorted(choice.items()))
        if key not in done:
            if len(done) >= MAX_CONFIGS:
                raise ValueError("more than %d ways of taking the "
                                 "conditional #defines and #undefs"
                                 % MAX_CONFIGS)
            done[key] = inventory_once(text, headers, header_dir, choice)
        return done[key]

    base = inventory_once(text, headers, header_dir, None)
    alts, used = dict(base[1]), {n: set(base[2].get(n, ())) for n in base[1]}
    most = collections.Counter(base[0])
    read = set()
    while True:
        groups = name_groups(alts, used)
        todo = [g for g in groups if g not in read]
        if not todo:
            break
        for g in todo:
            read.add(g)
            ways = 1
            for n in g:
                ways *= len(alts[n])
            if ways + len(done) > MAX_CONFIGS:
                raise ValueError("%d ways of taking the conditional #defines "
                                 "and #undefs of %s, more than %d"
                                 % (ways, ", ".join(g), MAX_CONFIGS))
            for pick in itertools.product(*[alts[n] for n in g]):
                accs, more, met = once(dict(zip(g, pick)))
                for a, k in collections.Counter(accs).items():
                    if k > most[a]:
                        most[a] = k
                for n, ix in more.items():
                    alts[n] = sorted(set(alts.get(n, [])) | set(ix))
                    used.setdefault(n, set()).update(met.get(n, ()))
    out = []
    for a in sorted(most, key=lambda a: (a[3], a[0], a[1], a[2])):
        out.extend([a] * most[a])
    return out


def name_groups(alts, used):
    """The names of alts in groups, each a sorted tuple: the names met in
    one statement (used) are a group, a group within another left out, and
    a name met in no statement a group of its own. Statements are not
    joined through a name they share."""
    stmts = {}
    for n in alts:
        for st in used.get(n, ()):
            stmts.setdefault(st, set()).add(n)
    groups = set(tuple(sorted(g)) for g in stmts.values())
    for n in alts:
        if not any(n in g for g in groups):
            groups.add((n,))
    keep = [g for g in groups
            if not any(set(g) < set(h) for h in groups)]
    return sorted(keep)


def inventory_once(text, headers, header_dir, choice):
    """(accesses, alternatives, used): the inventory with the conditional
    #defines and #undefs that choice names (None: all of them, in order),
    the names they leave in more than one state and the lines each such
    name was met on."""
    ex = Expander(choice=choice)
    seen = set()
    toks = []
    for h in headers:
        toks.extend((k, t, 0) for k, t, _, _ in
                    preprocess(ex, h, header_dir, seen))
    out = preprocess(ex, text, header_dir, seen)
    # The file's own tokens are those of a line; an included header's are
    # of line 0 and are read for their declarations alone.
    toks.extend((k, t, ln) for k, t, ln, _ in out)
    first = 0
    while first < len(toks) and toks[first][2] == 0:
        first += 1
    unit = Unit(toks, first)
    w = Walker(unit)
    w.scan(first, len(toks))
    return w.out, ex.alternatives(), ex.used


def distinct(accs):
    """{ (kind, path): (reads, writes) } over the accesses, each a tuple with
    kind, path and read-or-write first and its line and file, if any, after."""
    d = {}
    for a in accs:
        key = (a[0], a[1])
        reads, writes = d.get(key, (0, 0))
        if a[2] == "write":
            writes += 1
        else:
            reads += 1
        d[key] = (reads, writes)
    return d


def unlisted(accs, listed):
    """The distinct (kind, path) pairs of the accesses that no row of the
    list holds, sorted."""
    d = distinct(accs)
    return sorted(k for k in d if k not in listed)


def read_list(path):
    """The (kind, path) pairs a list file holds; one 'KIND PATH' a line, # a
    comment."""
    pairs = set()
    with open(path, "rb") as f:
        for line in f.read().decode("ascii", "replace").split("\n"):
            s = line.split("#", 1)[0].strip()
            if not s:
                continue
            parts = s.split()
            if len(parts) != 2:
                sys.exit("check-state: %s: a row is not 'KIND PATH': %s" % (path, s))
            pairs.add((parts[0], parts[1]))
    return pairs


# The records of the xHCI part's state list (rdc-usb-core's
# scripts/rules/xhci-part-state.txt) and the kind each is read as here.
PART_RECORDS = {"XHCI_CORE": "core", "HCD_USB_DEVICE": "device",
                "HCD_PIPE": "pipe", "HCD_XFER": "transfer"}


def read_part_list(path):
    """{(kind, path): 'r', 'w' or 'rw'} of the xHCI part's state list: one
    'RECORD FIELD RW LOCK' a line, # a comment."""
    rows = {}
    with open(path, "rb") as f:
        for line in f.read().decode("ascii", "replace").split("\n"):
            s = line.split("#", 1)[0].strip()
            if not s:
                continue
            parts = s.split()
            if len(parts) != 4 or parts[0] not in PART_RECORDS or \
                    parts[2] not in ("r", "w", "rw"):
                sys.exit("check-state: %s: a row is not 'RECORD FIELD RW LOCK': %s"
                         % (path, s))
            rows[(PART_RECORDS[parts[0]], parts[1])] = parts[2]
    return rows


def outside_part(accs, rows):
    """The distinct (kind, path, why) of the accesses the part's state list
    does not hold, sorted: a field of the core's records it has no row for
    ('not listed'), one read where its row says w alone or written where it
    says r alone ('read' or 'written'), and any field of a host part, which
    the part has none of ('not listed'). The controller's own fields are
    this driver's."""
    bad = set()
    for a in accs:
        kind, path, rw = a[0], a[1], a[2]
        if kind == "controller":
            continue
        want = rows.get((kind, path))
        if want is None:
            bad.add((kind, path, "not listed"))
        elif rw == "write" and "w" not in want:
            bad.add((kind, path, "written"))
        elif rw == "read" and "r" not in want:
            bad.add((kind, path, "read"))
    return sorted(bad)


HC = "void f(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)\n{\n    %s\n}\n"
F = ("core", "Forbidden", "write")

# (description, text, header text, expected accesses as (kind, path, rw), in
# any order).
CASES = [
    ("a controller field read", HC % "hc->DmaBlocks;", "",
     [("controller", "DmaBlocks", "read")]),
    ("a controller field write", HC % "hc->DmaBlocks = b;", "",
     [("controller", "DmaBlocks", "write")]),
    ("a compound assignment is a write", HC % "hc->Flags |= 4;", "",
     [("controller", "Flags", "write")]),
    ("a prefix increment is a write", HC % "++hc->Count;", "",
     [("controller", "Count", "write")]),
    ("a postfix decrement is a write", HC % "hc->Count--;", "",
     [("controller", "Count", "write")]),
    ("a comparison is a read", HC % "if (hc->Count == 2) x = 1;", "",
     [("controller", "Count", "read")]),
    ("both sides of an assignment", HC % "hc->A = dev->B;", "",
     [("controller", "A", "write"), ("device", "B", "read")]),
    ("a chained assignment", HC % "hc->A = hc->B = 0;", "",
     [("controller", "A", "write"), ("controller", "B", "write")]),
    ("a core field through Core", HC % "hc->Core->UsbCmd;", "",
     [("core", "UsbCmd", "read")]),
    ("the Core pointer itself", HC % "void *c = hc->Core;", "",
     [("controller", "Core", "read")]),
    ("an address taken for a call is a read",
     HC % "KeSetEvent(&hc->Core->CmdDoneEvent, 0, 0);", "",
     [("core", "CmdDoneEvent", "read")]),
    ("a device host part", HC % "dev->Host->Pdo;", "",
     [("device_host", "Pdo", "read")]),
    ("a pipe host part",
     "void f(PHCD_PIPE pipe)\n{\n    pipe->Host->Waiting;\n}\n", "",
     [("pipe_host", "Waiting", "read")]),
    ("a transfer host part",
     "void f(PHCD_XFER x)\n{\n    x->Host->Irp;\n}\n", "",
     [("transfer_host", "Irp", "read")]),
    ("a host part pointer declared as such",
     "void f(PHCD_XFER_HOST h)\n{\n    h->Irp = 0;\n}\n", "",
     [("transfer_host", "Irp", "write")]),
    ("a core pointer declared as such",
     "void f(struct _XHCI_CORE *core)\n{\n    core->UsbCmd = 1;\n}\n", "",
     [("core", "UsbCmd", "write")]),
    ("a record value declared and its pointer member followed",
     HC % "HCD_CONTROLLER copy = *hc; copy.Core->Forbidden = 1;", "", [F]),
    ("an inline cast of a host",
     "void f(void *host)\n{\n    ((PHCD_CONTROLLER)host)->PollLock;\n}\n", "",
     [("controller", "PollLock", "read")]),
    ("an inline cast with a star and a parenthesised operand",
     "void f(void *host)\n{\n    ((HCD_PIPE *)(host))->Dci = 1;\n}\n", "",
     [("pipe", "Dci", "write")]),
    ("a cast of a member chain reads the chain and starts a root",
     HC % "((PHCD_USB_DEVICE)hc->InjCtx)->Slot = 1;", "",
     [("controller", "InjCtx", "read"), ("device", "Slot", "write")]),
    ("a cast to another type reads its operand",
     HC % "x = (ULONG)hc->Count;", "",
     [("controller", "Count", "read")]),
    ("a cast to another type then a parenthesised chain",
     HC % "x = (PUCHAR)(hc->Core)->Base;", "",
     [("core", "Base", "read")]),
    ("a nested array member", HC % "hc->RetryPort[i].Foo;", "",
     [("controller", "RetryPort.Foo", "read")]),
    ("a dereferenced pointer form", HC % "(*hc).BarLength;", "",
     [("controller", "BarLength", "read")]),
    ("a dereference of a member written", HC % "*hc->Buf = 0;", "",
     [("controller", "Buf", "write")]),
    ("a parenthesised member chain continued",
     HC % "(hc->Core)->UsbCmd = 1;", "", [("core", "UsbCmd", "write")]),
    ("doubly parenthesised member chains continued",
     HC % "((hc)->Core)->Ports[1].Speed++;", "",
     [("core", "Ports.Speed", "write")]),
    ("a parenthesised chain written", HC % "(hc->Count) = 1;", "",
     [("controller", "Count", "write")]),
    ("a dereferenced member chain continued",
     HC % "(*hc->Core).UsbCmd = 1;", "", [("core", "UsbCmd", "write")]),
    ("an address of an element continued",
     HC % "(&hc->Core->Ports[0])->Speed = 1;", "",
     [("core", "Ports.Speed", "write")]),
    ("pointer arithmetic on a root",
     HC % "(hc + 1)->Core->Forbidden = 1;", "", [F]),
    ("pointer arithmetic with a field as the integer",
     HC % "(hc + dev->Slot)->Core->Forbidden = 1;", "",
     [F, ("device", "Slot", "read")]),
    ("pointer arithmetic with the integer first",
     HC % "(dev->Slot + hc)->Core->Forbidden = 1;", "",
     [F, ("device", "Slot", "read")]),
    ("a pointer less an integer", HC % "(hc - 1)->Core->Forbidden = 1;", "",
     [F]),
    ("a field pointer plus an integer written through",
     HC % "*(hc->Buf + 1) = 0; *(2 + hc->Buf) = 0;", "",
     [("controller", "Buf", "write"), ("controller", "Buf", "write")]),
    ("a difference of two fields read",
     HC % "n = hc->End - hc->Start;", "",
     [("controller", "End", "read"), ("controller", "Start", "read")]),
    ("a sum of two fields continued through either",
     HC % "(hc->Ports + dev->Slot)->Speed = 1;", "",
     [("controller", "Ports.Speed", "write"), ("device", "Slot", "read"),
      ("device", "Slot.Speed", "write")]),
    ("a postfix increment of a root continued",
     HC % "(hc++)->Core->Forbidden = 1;", "", [F]),
    ("a prefix increment of a root continued",
     HC % "(++hc)->Core->Forbidden = 1;", "", [F]),
    ("a compound assignment of a root continued",
     HC % "(hc += 1)->Core->Forbidden = 1;", "", [F]),
    ("an increment of a member continued",
     HC % "(hc->Ports++)->Speed = 1;", "",
     [("controller", "Ports", "write"), ("controller", "Ports.Speed", "write")]),
    ("a comma expression designates its last operand",
     HC % "(g(), hc)->Core->Forbidden = 1;", "", [F]),
    ("an assignment designates its right operand",
     "void f(PHCD_CONTROLLER hc, void *p)\n{\n"
     "    (p = hc->Core)->UsbCmd = 1;\n}\n", "",
     [("core", "UsbCmd", "write")]),
    ("an assignment designates its target",
     HC % "(hc->Core = c)->UsbCmd = 1;", "",
     [("controller", "Core", "write"), ("core", "UsbCmd", "write")]),
    ("both arms of a conditional",
     "void f(PHCD_CONTROLLER a, PHCD_CONTROLLER b)\n{\n"
     "    (c ? a->Core : b)->Count = 1;\n}\n", "",
     [("core", "Count", "write"), ("controller", "Count", "write")]),
    ("a statement after an if's condition",
     HC % "if (x) (hc->Core)->UsbCmd = 1;", "",
     [("core", "UsbCmd", "write")]),
    ("a member called reads it",
     HC % "hc->Core->Fn(hc->Count)->Other = 1;", "",
     [("core", "Fn", "read"), ("controller", "Count", "read")]),
    ("an index expression's own access",
     HC % "hc->Core->Ports[dev->Location - 1].HoldRecoverFails;", "",
     [("core", "Ports.HoldRecoverFails", "read"),
      ("device", "Location", "read")]),
    ("an index expression is no part of the member path",
     HC % "dev->Pipes[dev->BotDciIn];", "",
     [("device", "Pipes", "read"), ("device", "BotDciIn", "read")]),
    ("a member after an index expression",
     HC % "dev->Pipes[dev->BotDciIn]->EndpointAddress;", "",
     [("device", "Pipes.EndpointAddress", "read"),
      ("device", "BotDciIn", "read")]),
    ("a nested index expression leaves its outer field whole",
     HC % "hc->Core->Ports[dev->Pipes[dev->BotDciIn]->Dci].HoldRecoverFails = 1;",
     "",
     [("core", "Ports.HoldRecoverFails", "write"),
      ("device", "Pipes.Dci", "read"), ("device", "BotDciIn", "read")]),
    ("consecutive index expressions written",
     HC % "dev->Pipes[0][dev->BotDciIn].EndpointAddress = 1;", "",
     [("device", "Pipes.EndpointAddress", "write"),
      ("device", "BotDciIn", "read")]),
    ("two subscripts written", HC % "hc->FilterSnap[s][0] = 1;", "",
     [("controller", "FilterSnap", "write")]),
    ("a reversed subscript", HC % "0[hc].Core->Forbidden = 1;", "", [F]),
    ("a reversed subscript nested",
     HC % "i[j[hc]].Core->Forbidden = 1;", "", [F]),
    ("a cast in an index expression",
     HC % "dev->Pipes[((PHCD_PIPE)x)->Dci];", "",
     [("device", "Pipes", "read"), ("pipe", "Dci", "read")]),
    ("a nested index expression in a cast's chain",
     HC % "((PHCD_PIPE)x)->Pipes[dev->Pipes[dev->BotDciIn]->Dci].EndpointAddress;",
     "",
     [("device", "Pipes.Dci", "read"), ("device", "BotDciIn", "read"),
      ("pipe", "Pipes.EndpointAddress", "read")]),
    ("a name that is not a record root is left alone",
     "void f(void *host)\n{\n    host->Field;\n}\n", "", []),
    ("a local declared and assigned by cast",
     "void f(void *host)\n{\n    PHCD_CONTROLLER hc;\n"
     "    hc = (PHCD_CONTROLLER)host;\n    hc->DmaBlocks;\n}\n", "",
     [("controller", "DmaBlocks", "read")]),
    ("a name of another type assigned a record cast",
     "void f(void *host)\n{\n    PVOID p;\n"
     "    p = (PHCD_CONTROLLER)host;\n    p->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a field through the second declarator of a declaration",
     "void f(void)\n{\n    PHCD_CONTROLLER a, b;\n    b->DmaBlocks;\n}\n", "",
     [("controller", "DmaBlocks", "read")]),
    ("a field through the starred second of a value declaration",
     "void f(void)\n{\n    HCD_PIPE *p, *q;\n    q->Waiting;\n}\n", "",
     [("pipe", "Waiting", "read")]),
    ("a field through the second declarator after an initialiser",
     "void f(void)\n{\n    PHCD_XFER x = g(1, 2), y;\n    y->Host->Irp = 0;\n}\n",
     "", [("transfer_host", "Irp", "write")]),
    ("a second record parameter after a record parameter",
     "void f(PHCD_CONTROLLER a, PHCD_USB_DEVICE b)\n{\n    b->Host->Pdo;\n}\n",
     "", [("device_host", "Pdo", "read")]),
    ("a volatile parameter",
     "void f(PHCD_CONTROLLER volatile hc)\n{\n    hc->Core->Forbidden = 1;\n}\n",
     "", [F]),
    ("a parenthesised declarator",
     "void f(void)\n{\n    PHCD_CONTROLLER (hc);\n    hc->Core->Forbidden = 1;\n}\n",
     "", [F]),
    ("a pointer to a record pointer",
     "void f(PHCD_CONTROLLER *pp)\n{\n    (*pp)->Core->Forbidden = 1;\n"
     "    pp[0]->Core->Forbidden = 1;\n}\n", "", [F, F]),
    ("a type named by a macro",
     "#define ROOT PHCD_CONTROLLER\n"
     "void f(ROOT hc)\n{\n    hc->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a type named by a typedef",
     "typedef PHCD_CONTROLLER MYHC;\ntypedef HCD_PIPE MYPIPE, *PMYPIPE;\n"
     "void f(MYHC hc, PMYPIPE p)\n{\n    hc->Core->Forbidden = 1;\n"
     "    p->Dci = 1;\n}\n", "", [F, ("pipe", "Dci", "write")]),
    ("a root in the scope of its own function only",
     "void f(PHCD_CONTROLLER p) { p->Core->Forbidden = 1; }\n"
     "void g(PHCD_PIPE p) { p->Dci = 1; }\n", "",
     [F, ("pipe", "Dci", "write")]),
    ("an inner declaration of another record kind",
     "void f(PHCD_CONTROLLER p)\n{\n    { PHCD_PIPE p = 0; p->Dci = 1; }\n"
     "    p->Core->Forbidden = 1;\n}\n", "",
     [F, ("pipe", "Dci", "write")]),
    ("a field through an indexed second declarator",
     "void f(void)\n{\n    PHCD_CONTROLLER a, b[2];\n    b[1]->Core->UsbCmd;\n}\n",
     "", [("core", "UsbCmd", "read")]),
    ("a field through a nested index on a root",
     "void f(void)\n{\n    PHCD_CONTROLLER a, b[2];\n"
     "    b[index[i]]->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a write through an indexed root of an array of pointers",
     "void f(void)\n{\n    PHCD_XFER xfers[4];\n    xfers[2]->Host->Irp = 0;\n}\n",
     "", [("transfer_host", "Irp", "write")]),
    ("a field through two subscripts on a root",
     "void f(void)\n{\n    PHCD_CONTROLLER grid[2][2];\n"
     "    grid[i][j]->DmaBlocks;\n}\n", "",
     [("controller", "DmaBlocks", "read")]),
    ("a record member of another struct starts a root",
     "typedef struct _W { PHCD_CONTROLLER Hc; } W;\n"
     "void f(W *w)\n{\n    w->Hc->Core->UsbCmd = 1;\n}\n", "",
     [("core", "UsbCmd", "write")]),
    ("a record member declared in an included header",
     "void f(PHCD_DEVICE_PDO pdo)\n{\n    pdo->Device->Slot = 1;\n}\n",
     "typedef struct _HCD_DEVICE_PDO {\n    PHCD_USB_DEVICE Device;\n"
     "} HCD_DEVICE_PDO, *PHCD_DEVICE_PDO;\n",
     [("device", "Slot", "write")]),
    ("a call of a function declared to return a record",
     "void f(void *e)\n{\n    HcdFind(e)->Core->Forbidden = 1;\n}\n",
     "PHCD_CONTROLLER HcdFind(void *e);\n", [F]),
    ("a record of CONTAINING_RECORD",
     "void f(PLIST_ENTRY e)\n{\n"
     "    CONTAINING_RECORD(e, HCD_XFER, Link)->Host->Irp = 0;\n}\n", "",
     [("transfer_host", "Irp", "write")]),
    ("a macro of an included header that casts to a record",
     "void f(PHCD_PIPE pipe)\n{\n    HOSTS(pipe, 4)[i].IsoPackets = 0;\n}\n",
     "#define HOSTS(pipe, n) \\\n"
     "    ((PHCD_XFER_HOST)((PUCHAR)(pipe) + (n)))\n",
     [("transfer_host", "IsoPackets", "write")]),
    ("a macro of the file whose body reaches a field",
     "#define CORE_OF(h) ((h)->Core)\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    CORE_OF(hc)->UsbCmd = 1;\n}\n", "",
     [("core", "UsbCmd", "write")]),
    ("a macro named by a macro and rescanned with what follows",
     "#define CORE_OF(h) ((h)->Core)\n#define G CORE_OF\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    G(hc)->Forbidden = 1;\n}\n", "", [F]),
    ("a variadic macro",
     "#define CORE_OF(...) ((__VA_ARGS__)->Core)\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    CORE_OF(hc)->Forbidden = 1;\n}\n", "",
     [F]),
    ("a pasted name",
     "#define CORE_OF(a, b) ((a ## b)->Core)\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    CORE_OF(h, c)->Forbidden = 1;\n}\n", "",
     [F]),
    ("a stringised argument is no access",
     "#define NAME(x) #x\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    g(NAME(hc->Core->Forbidden));\n}\n", "",
     []),
    ("an object-like macro is expanded",
     "#define THE_CMD hc->Core->UsbCmd\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    THE_CMD = 1;\n}\n", "",
     [("core", "UsbCmd", "write")]),
    ("a macro in force from its line until its undef",
     "void f(PHCD_CONTROLLER hc)\n{\n    A = 1;\n#define A hc->X\n    A = 1;\n"
     "#undef A\n    A = 1;\n}\n", "",
     [("controller", "X", "write")]),
    ("a recursive macro ends",
     "#define LOOP LOOP\nvoid f(PHCD_CONTROLLER hc)\n{\n    LOOP; hc->A;\n}\n", "",
     [("controller", "A", "read")]),
    ("a character literal in a conditional",
     HC % "('x' ? hc : hc)->Core->Forbidden = 1;", "", [F]),
    ("a string literal in a comma expression",
     HC % "(g(\"a\", L\"b\"), hc)->Core->Forbidden = 1;", "", [F]),
    ("a reversed subscript of a field, read as an index too",
     HC % "0[hc->Core->Ports].Forbidden = 1;", "",
     [("core", "Ports", "read"), ("core", "Ports.Forbidden", "write")]),
    ("an untracked pointer indexed by a field",
     HC % "x = ring->Base[dev->First].Status;", "",
     [("device", "First", "read"), ("device", "First.Status", "read")]),
    ("a paste beside an argument expanded first",
     "#define PAIR hc, 0\n#define PICK(a, b) a\n"
     "#define WITH(x, a, b) PICK(x)->a ## b\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    WITH(PAIR, Co, re)->Forbidden = 1;\n}\n",
     "", [F]),
    ("a header's directives in its own line order",
     "void f(P hc)\n{\n    hc->Core->Forbidden = 1;\n}\n",
     "#define ROOT PHCD_CONTROLLER\ntypedef ROOT P;\n#undef ROOT\n", [F]),
    ("a typedef in scope of its own block only",
     "typedef PHCD_CONTROLLER T;\nvoid f(void)\n{\n"
     "    { typedef PHCD_PIPE T; }\n    T hc;\n    hc->Core->Forbidden = 1;\n}\n",
     "", [F]),
    ("a for's declaration with an unbraced statement",
     "void f(void)\n{\n    for (PHCD_CONTROLLER hc = first; hc; hc = next)\n"
     "        hc->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a record function called through parentheses",
     "PHCD_CONTROLLER get(void);\nvoid f(void)\n{\n"
     "    (get)()->Core->Forbidden = 1;\n    (*get)()->Core->Forbidden = 1;\n}\n",
     "", [F, F]),
    ("a pointer of a typedef of a record function",
     "typedef PHCD_CONTROLLER (*GETFN)(void);\n"
     "void f(GETFN g)\n{\n    g()->Core->Forbidden = 1;\n}\n", "", [F]),
    ("an argument from a macro's own replacement is not expanded again",
     "#define ID(x) x\n#define A ID(A)\n"
     "void f(PHCD_CONTROLLER A)\n{\n    A->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a record function hidden in another function only",
     "PHCD_CONTROLLER get(void);\n"
     "void f(void)\n{\n    PHCD_USB_DEVICE (*get)(void);\n}\n"
     "void g(void)\n{\n    get()->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a parenthesised record function whose name reads like a type",
     "PHCD_CONTROLLER GET(void);\nPHCD_CONTROLLER get_t(void);\n"
     "void f(void)\n{\n    (GET)()->Core->Forbidden = 1;\n"
     "    (get_t)()->Core->Forbidden = 1;\n}\n", "", [F, F]),
    ("an array of record functions",
     "PHCD_CONTROLLER (*get[2])(void);\n"
     "void f(void)\n{\n    get[0]()->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a record function member",
     "struct S { PHCD_CONTROLLER (*get)(void); };\n"
     "void f(struct S *s)\n{\n    s->get()->Core->Forbidden = 1;\n}\n", "", [F]),
    ("a declaration spliced over two lines",
     "void f(PHCD_CON\\\nTROLLER hc)\n{\n    hc->Core->Forbidden = 1;\n}\n", "",
     [F]),
    ("a comment, a string and a preprocessor line are no access",
     "void f(PHCD_CONTROLLER hc)\n{\n    /* hc->A = 1; */ g(\"hc->B\");\n"
     "#if hc->C\n#endif\n}\n", "", []),
    ("an object-like macro that pastes",
     "#define HC h ## c\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    HC->Core->Forbidden = 1;\n}\n", "",
     [F]),
    ("a record parameter of a function returning a function pointer",
     "void (*f(PHCD_CONTROLLER hc))(void)\n{\n    hc->Core->Forbidden = 1;\n"
     "    return 0;\n}\n"
     "int (*g(PHCD_CONTROLLER hc))[3]\n{\n    hc->Core->Forbidden = 1;\n"
     "    return 0;\n}\n"
     "void (*(h)(PHCD_CONTROLLER hc))(void)\n{\n    hc->Core->Forbidden = 1;\n"
     "    return 0;\n}\n"
     "void (k)(PHCD_CONTROLLER hc)\n{\n    hc->Core->Forbidden = 1;\n}\n"
     "void (*((m))(PHCD_CONTROLLER hc))(void)\n{\n"
     "    hc->Core->Forbidden = 1;\n    return 0;\n}\n",
     "", [F, F, F, F, F]),
    ("a record parameter of a prototype inside a parameter list ends there",
     "void f(void (*cb)(PHCD_CONTROLLER hc))\n{\n    hc->Core->Forbidden = 1;\n}\n",
     "", []),
    ("a macro defined in each branch of a conditional",
     "#ifdef CONFIG_X\n#define FIELD Core\n#else\n#define FIELD Other\n#endif\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    hc->FIELD->Forbidden = 1;\n}\n", "",
     [F, ("controller", "Other.Forbidden", "write")]),
    ("two macros of conditionals on one line, every combination",
     "#if X\n#define BASE hc\n#else\n#define BASE dev\n#endif\n"
     "#if Y\n#define FIELD A\n#else\n#define FIELD B\n#endif\n" +
     HC % "BASE->FIELD = 1;", "",
     [("controller", "A", "write"), ("controller", "B", "write"),
      ("device", "A", "write"), ("device", "B", "write")]),
    ("a macro kept where a conditional #undef is not taken",
     "#define GET(x) ((x)->Core)\n#if X\n#undef GET\n#endif\n"
     "#if !X\nvoid f(PHCD_CONTROLLER hc)\n{\n    GET(hc)->Forbidden = 1;\n}\n"
     "#endif\n", "", [F]),
    ("a macro met only in another macro's other definition",
     "#define INNER Core\n#if Y\n#undef INNER\n#define INNER Other\n#endif\n"
     "#if X\n#define OUTER(h) ((h)->INNER)\n#else\n#define OUTER(h) (h)\n"
     "#endif\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    OUTER(hc)->Forbidden = 1;\n}\n", "",
     [F, ("controller", "Forbidden", "write"),
      ("controller", "INNER.Forbidden", "write"),
      ("controller", "Other.Forbidden", "write")]),
    ("a macro defined in a conditional alone, or not at all",
     "void f(PHCD_CONTROLLER p, PHCD_USB_DEVICE d)\n{\n#if X\n#define p d\n"
     "#endif\n    p->Flags = 1;\n}\n", "",
     [("controller", "Flags", "write"), ("device", "Flags", "write")]),
    ("a macro of a conditional in another macro's argument",
     "#define ID(x) x\n#if X\n#define SEL hc\n#else\n#define SEL dev\n#endif\n"
     + HC % "ID(SEL)->Flags = 1;", "",
     [("controller", "Flags", "write"), ("device", "Flags", "write")]),
    ("a typedef of another record type in each branch",
     "#if X\ntypedef PHCD_CONTROLLER P;\n#else\ntypedef PHCD_USB_DEVICE P;\n"
     "#endif\nvoid f(P p)\n{\n    p->Flags = 1;\n}\n", "",
     [("controller", "Flags", "write"), ("device", "Flags", "write")]),
    ("specifiers after the record type",
     "void f(void)\n{\n    PHCD_CONTROLLER static a;\n"
     "    PHCD_CONTROLLER __declspec(align(8)) b;\n"
     "    a->Core->Forbidden = 1;\n    b->Core->Forbidden = 1;\n}\n"
     "PHCD_CONTROLLER typedef T;\n"
     "typedef __declspec(align(8)) PHCD_CONTROLLER U;\n"
     "void g(T c, U d)\n{\n    c->Core->Forbidden = 1;\n"
     "    d->Core->Forbidden = 1;\n}\n", "", [F, F, F, F]),
    ("a parenthesised name before a plus, read as a cast and as a sum",
     "typedef PHCD_PIPE T;\n"
     "void f(PHCD_CONTROLLER hc, int OFFSET, int T)\n{\n"
     "    ((OFFSET) + hc)->Core->Forbidden = 1;\n"
     "    ((T) + hc)->Core->Forbidden = 1;\n}\n", "",
     [F, F, ("pipe", "Core.Forbidden", "write")]),
    ("attributes of a struct and after a declarator",
     "struct __declspec(align(8)) W { PHCD_CONTROLLER Hc; };\n"
     "struct __attribute__((packed)) { PHCD_CONTROLLER Hd; } x;\n"
     "void f(struct W *w)\n{\n    PHCD_CONTROLLER hc __attribute__((unused)), "
     "hd;\n    w->Hc->Core->Forbidden = 1;\n    x.Hd->Core->Forbidden = 1;\n"
     "    hc->Core->Forbidden = 1;\n    hd->Core->Forbidden = 1;\n}\n", "",
     [F, F, F, F]),
    ("calling conventions of the old spellings",
     "PHCD_CONTROLLER _cdecl get(void);\nPHCD_CONTROLLER cdecl get2(void);\n"
     "PHCD_CONTROLLER _stdcall get3(void);\n"
     "PHCD_CONTROLLER _fastcall get4(void);\n"
     "void f(void)\n{\n    get()->Core->Forbidden = 1;\n"
     "    get2()->Core->Forbidden = 1;\n    get3()->Core->Forbidden = 1;\n"
     "    get4()->Core->Forbidden = 1;\n}\n", "", [F, F, F, F]),
    ("an empty argument pasted, and an empty variadic argument passed on",
     "#define DECL(a,b) PHCD_CONTROLLER a ## b\n"
     "#define TAKE(a,b) b\n#define FWD(...) TAKE(__VA_ARGS__)\n"
     "#define CAT3(a,b,c) a ## b ## c\n"
     "void f(void)\n{\n    DECL(,hc);\n    hc->Core->Forbidden = 1;\n}\n"
     "void g(PHCD_CONTROLLER hc)\n{\n    FWD(,hc)->Core->Forbidden = 1;\n"
     "    CAT3(h,,c)->Core->Forbidden = 1;\n}\n", "", [F, F, F]),
    ("an array of record functions through a sum",
     "PHCD_CONTROLLER (*get[2])(void);\n"
     "void f(void)\n{\n    (*(get + 1))()->Core->Forbidden = 1;\n"
     "    (*(1 + get))()->Core->Forbidden = 1;\n}\n", "", [F, F]),
    ("a macro's call closed outside the replacement it came from",
     "#define ID(a) a\n#define NEXT(a) ID(a)\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    ID(NEXT)(hc)->Core->Forbidden = 1;\n}\n",
     "", [F]),
    ("a parenthesised name with record functions and a postfix increment",
     "PHCD_CONTROLLER (*get[2])(void);\n"
     "void f(int OFFSET)\n{\n    (*((OFFSET) + get))()->Core->Forbidden = 1;\n}\n"
     "void g(PHCD_CONTROLLER hc, int OFFSET)\n{\n"
     "    ((OFFSET)++ + hc)->Core->Forbidden = 1;\n"
     "    ((OFFSET)-- + hc)->Core->Forbidden = 1;\n}\n", "", [F, F, F]),
    ("attributes in a function's declarator and in a cast",
     "void (* __attribute__((unused))\n       f(PHCD_CONTROLLER hc))(void)\n{\n"
     "    hc->Core->Forbidden = 1;\n    return 0;\n}\n"
     "void g(void *p)\n{\n"
     "    ((HCD_CONTROLLER __attribute__((aligned(8))) *)p)->Core->Forbidden = 1;\n"
     "    ((HCD_CONTROLLER __declspec(align(8)) *)p)->Core->Forbidden = 1;\n}\n",
     "", [F, F, F]),
    ("a macro restored by pop_macro",
     "#define T PHCD_CONTROLLER\n#pragma push_macro(\"T\")\n#undef T\n"
     "#define T void *\n#pragma pop_macro(\"T\")\n"
     "void f(T hc)\n{\n    hc->Core->Forbidden = 1;\n}\n", "", [F]),
    ("macros of conditionals shared by statements in a chain, each "
     "statement's own combined",
     "".join("#if X%d\n#define M%d A%d\n#else\n#define M%d B%d\n#endif\n"
             % (k, k, k, k, k) for k in range(13)) +
     "void f(PHCD_CONTROLLER hc)\n{\n" +
     "".join("    hc->M%d = hc->M%d;\n" % (k, k + 1) for k in range(12)) +
     "}\n", "",
     sorted([("controller", "%s%d" % (ab, k), "write")
             for k in range(12) for ab in "AB"] +
            [("controller", "%s%d" % (ab, k), "read")
             for k in range(1, 13) for ab in "AB"])),
    ("a macro every branch of a conditional defines again, its earlier "
     "definition gone",
     "#define FIELD Forbidden\n#if X\n#undef FIELD\n#define FIELD One\n"
     "#else\n#undef FIELD\n#define FIELD Two\n#endif\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    hc->FIELD = 1;\n}\n", "",
     [("controller", "FIELD", "write"), ("controller", "One", "write"),
      ("controller", "Two", "write")]),
    ("a typedef of a record type and of a record function in two branches",
     "#if X\ntypedef PHCD_CONTROLLER T;\n#else\n"
     "typedef PHCD_CONTROLLER (*T)(void);\n#endif\n"
     "void f(T p)\n{\n#if X\n    p->Core->Forbidden = 1;\n#else\n"
     "    p()->Core->Other = 1;\n#endif\n}\n", "",
     [F, ("core", "Other", "write")]),
    ("macros of conditionals in one statement over two lines",
     "#if X\n#define A hc\n#define B Core\n#else\n#define A dev\n#define B Host\n"
     "#endif\n" + HC % "A->\n    B->Flags = 1;", "",
     [("controller", "Host.Flags", "write"), ("core", "Flags", "write"),
      ("device", "Core.Flags", "write"), ("device_host", "Flags", "write")]),
    ("branches of a conditional side by side in parentheses",
     "void f(PHCD_CONTROLLER a, PHCD_CONTROLLER b)\n{\n    (\n#if X\n"
     "        a->Core\n#else\n        b->Core\n#endif\n    )->UsbCmd = 0;\n}\n",
     "", [("core", "UsbCmd", "write")]),
    ("CONTAINING_RECORD of a typedef of a record type",
     "typedef HCD_XFER T;\nvoid f(void *e)\n{\n"
     "    CONTAINING_RECORD(e, T, Link)->Host->Irp = 0;\n}\n", "",
     [("transfer_host", "Irp", "write")]),
    ("a cast with a parenthesised pointer declarator",
     "void f(void *p)\n{\n    ((HCD_CONTROLLER (*))p)->Core->UsbCmd = 0;\n"
     "    ((HCD_CONTROLLER (* const))p)->Core->UsbCmd = 0;\n}\n", "",
     [("core", "UsbCmd", "write"), ("core", "UsbCmd", "write")]),
    ("an include guard is no conditional",
     "#ifndef GUARD_H\n#define GUARD_H\n#define FIELD Core\n"
     "#endif\n" + HC % "hc->FIELD->Forbidden = 1;", "", [F]),
    ("a name declared with another record type in each branch",
     "void f(void)\n{\n#if X\n    PHCD_CONTROLLER p;\n#else\n"
     "    PHCD_USB_DEVICE p;\n#endif\n    p->Field = 1;\n}\n", "",
     [("controller", "Field", "write"), ("device", "Field", "write")]),
    ("a part of the core by its pointer: its place begins the path",
     "void f(PXHCI_EXTENSION ext)\n{\n    ext->PollService = 1;\n"
     "    if (ext->EventDelivery) { }\n}\n", "",
     [("core", "Hc.PollService", "write"), ("core", "Hc.EventDelivery", "read")]),
    ("a part's pointer taken from the core, and a part inside a part",
     HC % "PXHCI_EXTENSION ext;\n    PXHCI_TOL_RETRY r;\n"
     "    ext = &hc->Core->Hc;\n    r = &ext->Retry;\n    r->Gen++;", "",
     [("core", "Hc", "read"), ("core", "Hc.Retry", "read"),
      ("core", "Hc.Retry.Gen", "write")]),
    ("a part held at two places gives a path at each",
     "void f(PXHCI_TOL_LOC loc)\n{\n    (void)loc->Port;\n}\n", "",
     [("core", "Hc.Tol.HubLoc.Port", "read"),
      ("core", "Hc.Tol.RootLoc.Port", "read")]),
    ("a cast to a part's pointer, and its value type's pointer",
     "void f(void *p)\n{\n    ((PXHCIHC_COUNTERS)p)->TmrHeld = 0;\n"
     "    ((XHCI_XSTAT *)p)->MapGrant = 0;\n}\n", "",
     [("core", "Counters.TmrHeld", "write"), ("core", "Xstat.MapGrant", "write")]),
    ("a pointer to a part kept in a block of its own scope",
     "void f(void)\n{\n    { PHCD_PORT q; q->Speed = 1; }\n"
     "    { ULONG q; q = 0; }\n}\n", "",
     [("core", "Ports.Speed", "write")]),
]

# (description, text, header text, list, expected unlisted pairs).
LIST_CASES = [
    ("an unlisted core field through a part's pointer fails",
     "void f(PXHCI_EXTENSION ext)\n{\n    ext->PollService = 1;\n}\n", "",
     {("core", "PollService")}, [("core", "Hc.PollService")]),
    ("a listed core field through a part's pointer passes",
     "void f(PXHCI_EXTENSION ext)\n{\n    ext->PollService = 1;\n}\n", "",
     {("core", "Hc.PollService")}, []),
    ("a part at two places listed at one of them fails",
     "void f(PXHCI_TOL_LOC loc)\n{\n    (void)loc->Port;\n}\n", "",
     {("core", "Hc.Tol.RootLoc.Port")}, [("core", "Hc.Tol.HubLoc.Port")]),
    ("an unlisted core field through the second declarator fails",
     "void f(void)\n{\n    PHCD_CONTROLLER a, b;\n    b->Core->Forbidden = 1;\n}\n",
     "", {("controller", "DmaBlocks")}, [("core", "Forbidden")]),
    ("a listed core field through the second declarator passes",
     "void f(void)\n{\n    PHCD_CONTROLLER a, b;\n    b->Core->Forbidden = 1;\n}\n",
     "", {("core", "Forbidden")}, []),
    ("an unlisted core field through a nested index fails",
     "void f(void)\n{\n    PHCD_CONTROLLER a, b[2];\n"
     "    b[index[i]]->Core->Forbidden = 1;\n}\n",
     "", {("controller", "DmaBlocks")}, [("core", "Forbidden")]),
    ("an unlisted core field through a parenthesised chain fails",
     "void f(PHCD_CONTROLLER hc)\n{\n    (hc->Core)->UsbCmd = 1;\n}\n",
     "", {("controller", "Core")}, [("core", "UsbCmd")]),
    ("a listed core field through a parenthesised chain passes",
     "void f(PHCD_CONTROLLER hc)\n{\n    (hc->Core)->UsbCmd = 1;\n}\n",
     "", {("core", "UsbCmd")}, []),
    ("an unlisted core field after an increment fails",
     HC % "(hc++)->Core->Forbidden = 1;", "", set(), [("core", "Forbidden")]),
    ("an unlisted core field after pointer arithmetic with a field fails",
     HC % "(hc + dev->Slot)->Core->Forbidden = 1;", "",
     {("device", "Slot")}, [("core", "Forbidden")]),
    ("an unlisted core field through a reversed subscript fails",
     HC % "0[hc].Core->Forbidden = 1;", "", set(), [("core", "Forbidden")]),
    ("an unlisted core field through a macro-named type fails",
     "#define ROOT PHCD_CONTROLLER\n"
     "void f(ROOT hc)\n{\n    hc->Core->Forbidden = 1;\n}\n", "",
     set(), [("core", "Forbidden")]),
    ("an unlisted core field through a rescanned macro fails",
     "#define CORE_OF(h) ((h)->Core)\n#define G CORE_OF\n"
     "void f(PHCD_CONTROLLER hc)\n{\n    G(hc)->Forbidden = 1;\n}\n", "",
     set(), [("core", "Forbidden")]),
    ("an unlisted core field through a reversed subscript of a field fails",
     HC % "0[hc->Core->Ports].Forbidden = 1;", "", {("core", "Ports")},
     [("core", "Ports.Forbidden")]),
    ("an unlisted core field through a literal's conditional fails",
     HC % "('x' ? hc : hc)->Core->Forbidden = 1;", "", set(),
     [("core", "Forbidden")]),
    ("an unlisted core field through a record function member fails",
     "struct S { PHCD_CONTROLLER (*get)(void); };\n"
     "void f(struct S *s)\n{\n    s->get()->Core->Forbidden = 1;\n}\n", "",
     set(), [("core", "Forbidden")]),
    ("an unlisted core field after a spliced declaration fails",
     "void f(PHCD_CON\\\nTROLLER hc)\n{\n    hc->Core->Forbidden = 1;\n}\n", "",
     set(), [("core", "Forbidden")]),
    ("an allowlist of the paths a nested index once reported fails",
     HC % "hc->Core->Ports[dev->Pipes[dev->BotDciIn]->Dci].HoldRecoverFails = 1;",
     "", {("core", "Ports"), ("device", "Pipes.Dci"), ("device", "BotDciIn")},
     [("core", "Ports.HoldRecoverFails")]),
    ("an allowlist holding every nested-index access passes",
     HC % "hc->Core->Ports[dev->Pipes[dev->BotDciIn]->Dci].HoldRecoverFails = 1;",
     "", {("core", "Ports.HoldRecoverFails"), ("device", "Pipes.Dci"),
          ("device", "BotDciIn")}, []),
    ("an unlisted host part field through a header macro fails",
     "void f(PHCD_PIPE pipe)\n{\n    HOSTS(pipe, 4)[i].IsoPackets = 0;\n}\n",
     "#define HOSTS(pipe, n) ((PHCD_XFER_HOST)((PUCHAR)(pipe) + (n)))\n",
     {("pipe", "Dci")}, [("transfer_host", "IsoPackets")]),
]

# (description, text, the part's list rows, expected (kind, path, why)).
PART_CASES = [
    ("a field the part lists for what is done to it passes",
     HC % "hc->Core->UsbCmd = 1;\n    (void)dev->Slot;\n    hc->Own = 1;",
     "XHCI_CORE UsbCmd rw -\nHCD_USB_DEVICE Slot r controller\n", []),
    ("a field the part does not list fails",
     HC % "hc->Core->Forbidden = 1;", "XHCI_CORE UsbCmd rw -\n",
     [("core", "Forbidden", "not listed")]),
    ("a write of a field listed r fails",
     HC % "hc->Core->UsbCmd = 1;", "XHCI_CORE UsbCmd r -\n",
     [("core", "UsbCmd", "written")]),
    ("a read of a field listed w fails",
     HC % "(void)hc->Core->UsbCmd;", "XHCI_CORE UsbCmd w -\n",
     [("core", "UsbCmd", "read")]),
    ("a field through a part's pointer is held at its place",
     "void f(PXHCI_EXTENSION ext)\n{\n    ext->PollService = 1;\n"
     "    (void)ext->Flags;\n}\n", "XHCI_CORE Hc.PollService w -\n",
     [("core", "Hc.Flags", "not listed")]),
    ("a host part's field fails: the part has none",
     "void f(PHCD_PIPE pipe)\n{\n    pipe->Host->Irp = 0;\n}\n",
     "HCD_PIPE Host w -\n", [("pipe_host", "Irp", "not listed")]),
]


def part_rows(text):
    """read_part_list on a list's text, through a file of its own."""
    fd, path = tempfile.mkstemp(prefix="check-state-", suffix=".txt")
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(text.encode("ascii"))
        return read_part_list(path)
    finally:
        os.remove(path)


def self_test():
    fails = []
    for desc, text, header, want in CASES:
        got = sorted((k, p, rw) for k, p, rw, ln in
                     inventory(text, [header] if header else []))
        if got != sorted(want):
            fails.append("%s: got %r, expected %r" % (desc, got, sorted(want)))
    for desc, text, header, names, want in LIST_CASES:
        got = unlisted(inventory(text, [header] if header else []), names)
        if got != want:
            fails.append("%s: got %r, expected %r" % (desc, got, want))
    for desc, text, rows, want in PART_CASES:
        got = outside_part(inventory(text, []), part_rows(rows))
        if got != want:
            fails.append("%s: got %r, expected %r" % (desc, got, want))
    # The headers an #include reads: its folder's own, not one a quoted
    # name leads out to.
    top = tempfile.mkdtemp(prefix="check-state-")
    try:
        os.mkdir(os.path.join(top, "wdm"))
        with open(os.path.join(top, "wdm", "in.h"), "w") as f:
            f.write("#define INSIDE Core\n")
        with open(os.path.join(top, "out.h"), "w") as f:
            f.write("#define OUTSIDE Core\n")
        got = sorted((k, p, rw) for k, p, rw, ln in inventory(
            '#include "in.h"\n#include "../out.h"\n' +
            HC % "hc->INSIDE->Forbidden = 1; hc->OUTSIDE->Forbidden = 1;",
            (), os.path.join(top, "wdm")))
        want = sorted([F, ("controller", "OUTSIDE.Forbidden", "write")])
        if got != want:
            fails.append("a header of the folder read, one outside it not: "
                         "got %r, expected %r" % (got, want))
    finally:
        shutil.rmtree(top, ignore_errors=True)
    for f in fails:
        print("check-state self-test: FAIL: " + f)
    if fails:
        return 1
    print("check-state self-test: ok (%d access cases, %d list cases, "
          "%d part list cases, 1 header case)"
          % (len(CASES), len(LIST_CASES), len(PART_CASES)))
    return 0


def scan(root, list_path, want_accesses, part_path=None, only=()):
    wdm = os.path.join(root, "src", "wdm")
    files = sorted(glob.glob(os.path.join(wdm, "rdcu_hcd_*.c")))
    if only:
        names = set(only)
        missing = names - set(os.path.basename(p) for p in files)
        if missing:
            print("check-state: --file names no rdcu_hcd_*.c of src/wdm: %s"
                  % " ".join(sorted(missing)))
            return 1
        files = [p for p in files if os.path.basename(p) in names]
    if not files:
        print("check-state: no rdcu_hcd_*.c under %s" % root)
        return 1
    accs = []
    for path in files:
        with open(path, "rb") as f:
            data = f.read()
        text = data.decode("ascii", "replace")
        accs.extend((kind, p, rw, ln, path)
                    for kind, p, rw, ln in inventory(text, (), wdm))
    d = distinct([(k, p, rw, ln) for k, p, rw, ln, path in accs])
    nread = sum(1 for k, p, rw, ln, path in accs if rw == "read")
    nwrite = len(accs) - nread
    print("check-state: %d files, %d access(es) (%d read, %d write), %d distinct "
          "(kind, field)" % (len(files), len(accs), nread, nwrite, len(d)))
    if want_accesses:
        for k, p, rw, ln, path in sorted(accs, key=lambda a: (a[4], a[3], a[1])):
            print("  %s:%d %s %s %s" % (os.path.relpath(path, root), ln, k, p, rw))
    if part_path is not None:
        bad = outside_part(accs, read_part_list(part_path))
        for kind, path, why in bad:
            rws = {"written": ("write",), "read": ("read",)}.get(
                why, ("read", "write"))
            lines = sorted(set("%s:%d" % (os.path.basename(a[4]), a[3])
                               for a in accs if a[0] == kind and a[1] == path
                               and a[2] in rws))
            print("check-state: %s %s %s by the part (%s)"
                  % (kind, path, why, " ".join(lines)))
        print("check-state: %d distinct (kind, field), %d outside the part"
              % (len(d), len(bad)))
        return 1 if bad else 0
    if list_path is None:
        for (kind, path), (reads, writes) in sorted(d.items()):
            print("%s %s %d %d" % (kind, path, reads, writes))
        return 0
    listed = read_list(list_path)
    bad = unlisted(accs, listed)
    for kind, path in bad:
        print("check-state: %s %s is accessed and not listed" % (kind, path))
    print("check-state: %d distinct (kind, field), %d not listed" % (len(d), len(bad)))
    return 1 if bad else 0


def main(argv):
    root = REPO
    list_path = None
    part_path = None
    only = []
    want_accesses = False
    only_cases = False
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == "--self-test":
            only_cases = True
        elif a == "--root" and args:
            root = os.path.abspath(args.pop(0))
        elif a == "--list" and args:
            list_path = args.pop(0)
        elif a == "--part-list" and args:
            part_path = args.pop(0)
        elif a == "--file" and args:
            only.append(args.pop(0))
        elif a == "--accesses":
            want_accesses = True
        else:
            print("usage: check-state.py [--self-test] [--root DIR] [--list FILE | "
                  "--part-list FILE] [--file NAME ...] [--accesses]")
            return 2
    if list_path is not None and part_path is not None:
        print("check-state: --list and --part-list are each a whole check; give one")
        return 2
    cases = self_test()
    if cases != 0:
        return cases
    if only_cases:
        return 0
    return scan(root, list_path, want_accesses, part_path, only)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
