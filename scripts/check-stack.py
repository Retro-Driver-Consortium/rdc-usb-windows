#!/usr/bin/env python3
"""check-stack.py - the 98/ME frame-chain measure of rdcuxhci.sys (design
record 0060, step W8; question 1414, section 9).

The cutover keeps no structure of more than 256 bytes as a local on the paths
from a URB's dispatch, a completion and a PDO's removal, and step W8 measures
the deepest chain of live frames on each path from the build's listings, before
and after the cutover, so that the total, not each local, is compared (design
record 0060, section 9). This check reads the MSVC 6.0 /FAs (or /FAc) listings
the build made, takes each function's frame size from its prologue, builds the
call graph from the direct calls, and reports, for each entry the caller names,
the deepest chain of live frames and its total. It also holds each function's
local frame to the per-local limit, and the deepest chain's total to the stack
limit.

    python scripts/check-stack.py [--self-test] [--dir DIR | --files A B ...]
        [--roots a,b,c] [--local-limit N] [--limit N] [--list]

--dir reads every .asm, .lst and .cod file under DIR; --files reads the named
files. A --dir that is not there or holds no listing, and a --files that names
no listing or a file that is not there, fail rather than pass: a wrong path or
a build that made no listing must not read as a measurement. A listing set
that yields no function fails too. Without either, the self-test cases run and
nothing is measured. The default roots are the record's three paths by their
entry in the interim image: HcdUrbIoRequest (the URB's dispatch),
hcdXferDone (a completion) and HcdDevicePdoGone (a PDO's removal); the
cutover names its own entries with --roots. --local-limit defaults to 256
(the record's per-local rule); --limit defaults to 4096, the Windows 9x kernel
stack's one 4 KB page; the record states no total, only the per-local rule, so
the total is a parameter. Exit 0 when no local frame is over the per-local
limit and no chain is over the total, 1 otherwise; a root not found is a
fault, and so is an asked-for listing that is not there or holds no function.

A function's frame is the bytes it holds while a deeper call runs: 4 for the
return address its caller pushed, 4 for each non-volatile register its prologue
saves (push ebp, ebx, esi or edi), and its local frame, the largest single
"sub esp, N" (or "add esp, -N") in its body; one structure becomes one
contiguous allocation, so that number is what the per-local limit holds. Call
arguments are not counted (they are the caller's pushes, bounded and constant
per call), a call through a register or a pointer is not followed, and a jump
is not followed (a tail call reuses the frame). The deepest chain is the
longest path of distinct functions in the call graph; a recursion cycle is
reported and its members counted once, since no finite chain can pass through a
cycle more than once. The same convention runs before and after the cutover, so
the two totals compare.

Python 3, standard library only.
"""

import contextlib
import glob
import io
import os
import re
import shutil
import sys
import tempfile
from collections import deque

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, ".."))

IDENT = r"[A-Za-z_?@$][A-Za-z0-9_$@?]*"
PROC_RE = re.compile(r"^(" + IDENT + r")\s+PROC\b")
ENDP_RE = re.compile(r"^(" + IDENT + r")\s+ENDP\b")
PUBLIC_RE = re.compile(r"^PUBLIC\s+(" + IDENT + r")\b", re.I)
SUB_RE = re.compile(r"\bsub\s+esp\s*,\s*(\d+)\b", re.I)
ADD_RE = re.compile(r"\badd\s+esp\s*,\s*(-?\d+)\b", re.I)
PUSH_RE = re.compile(r"\bpush\s+(ebp|ebx|esi|edi)\b", re.I)
POP_RE = re.compile(r"\bpop\s+(ebp|ebx|esi|edi)\b", re.I)
CALL_RE = re.compile(r"\bcall\s+(" + IDENT + r")", re.I)

# A direct call's target word that is not a function symbol: the registers and
# the size and distance keywords. Anything else named is taken as a call target
# and resolved against the listings.
SKIP = set((
    "eax", "ecx", "edx", "ebx", "esi", "edi", "ebp", "esp",
    "ax", "cx", "dx", "bx", "si", "di", "bp", "sp",
    "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh",
    "cs", "ds", "es", "ss", "fs", "gs", "st",
    "mm0", "mm1", "mm2", "mm3", "mm4", "mm5", "mm6", "mm7",
    "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
    "cr0", "cr1", "cr2", "cr3", "cr4", "dr0", "dr1", "dr2", "dr3",
    "dr6", "dr7", "word", "byte", "dword", "qword", "tbyte", "near", "far",
))

DEFAULT_ROOTS = "HcdUrbIoRequest,hcdXferDone,HcdDevicePdoGone"
DEFAULT_LOCAL_LIMIT = 256
DEFAULT_LIMIT = 4096


class Func(object):
    """One function of the listing. key is "file\\0symbol", unique across the
    files; symbol is the listing's PROC symbol, cname the C name for output."""
    __slots__ = ("key", "file", "symbol", "cname", "local", "saved", "cost",
                 "public", "pushed", "popped")


def parse_listing(text, filename, acc):
    """One listing's bytes decoded as text: fills acc with the file's functions
    and returns {symbol: key}. A function is found from its PROC to its ENDP;
    between them the prologue's pushes and the largest sub of esp give the
    frame, and each direct call is recorded as a symbol to resolve later."""
    nodes = {}
    publics = set()
    current = None
    for raw in text.split("\n"):
        code, _, comment = raw.partition(";")
        code = code.strip()
        if not code:
            continue
        m = PUBLIC_RE.match(code)
        if m:
            publics.add(m.group(1))
            continue
        m = PROC_RE.match(code)
        if m:
            sym = m.group(1)
            cn = comment.strip().split()[0] if comment.strip() else ""
            if not cn:
                cn = sym[1:] if sym.startswith("_") else sym
            node = Func()
            node.key = filename + "\x00" + sym
            node.file = filename
            node.symbol = sym
            node.cname = cn
            node.local = 0
            node.saved = 0
            node.pushed = set()
            node.popped = set()
            node.cost = 0
            node.public = sym in publics
            nodes[sym] = node.key
            current = node
            acc["raw_edges"][node.key] = set()
            continue
        m = ENDP_RE.match(code)
        if m:
            if current is not None:
                current.saved = 4 * len(current.pushed & current.popped)
                current.cost = 4 + current.local + current.saved
                acc["nodes"][current.key] = current
                if current.public:
                    acc["publics"][current.symbol] = current.key
                acc["order"].append(current.key)
            current = None
            continue
        if current is None:
            continue
        for m in SUB_RE.finditer(code):
            v = int(m.group(1))
            if v > current.local:
                current.local = v
        for m in ADD_RE.finditer(code):
            v = int(m.group(1))
            if v < 0:
                v = -v
                if v > current.local:
                    current.local = v
        # A register is saved when it is pushed and popped again: the push
        # of an argument that is a register value is not a save.
        for m in PUSH_RE.finditer(code):
            current.pushed.add(m.group(1).lower())
        for m in POP_RE.finditer(code):
            current.popped.add(m.group(1).lower())
        m = CALL_RE.search(code)
        if m:
            t = m.group(1).lower()
            if t not in SKIP:
                acc["raw_edges"][current.key].add(m.group(1))
    if current is not None:
        current.saved = 4 * len(current.pushed & current.popped)
        current.cost = 4 + current.local + current.saved
        acc["nodes"][current.key] = current
        if current.public:
            acc["publics"][current.symbol] = current.key
        acc["order"].append(current.key)
    return nodes


def load(files):
    """(nodes, edges, order) over the (filename, text) listings. nodes maps the
    key to its Func; edges maps a key to the set of keys it calls directly. A
    call resolves to the same file's symbol first, then to a public symbol of
    another file; anything else (an import, an indirect call) is a leaf."""
    acc = {"nodes": {}, "publics": {}, "order": [], "raw_edges": {}}
    file_nodes = {}
    for filename, text in files:
        file_nodes[filename] = parse_listing(text, filename, acc)
    edges = {}
    for key in acc["nodes"]:
        edges[key] = set()
    for key, syms in acc["raw_edges"].items():
        fn = acc["nodes"][key]
        local = file_nodes.get(fn.file, {})
        for sym in syms:
            if sym in local:
                edges[key].add(local[sym])
            elif sym in acc["publics"]:
                edges[key].add(acc["publics"][sym])
    return acc["nodes"], edges, acc["order"]


def dfs(start, adj, visited, post):
    """An iterative depth-first walk from start over adj, appending each node
    to post as it is finished. Deterministic: neighbours are walked sorted."""
    visited.add(start)
    stack = [(start, iter(sorted(adj.get(start, ()))))]
    while stack:
        node, it = stack[-1]
        advanced = False
        for nxt in it:
            if nxt not in visited:
                visited.add(nxt)
                stack.append((nxt, iter(sorted(adj.get(nxt, ())))))
                advanced = True
                break
        if advanced:
            continue
        post.append(node)
        stack.pop()


def components(nodes, edges):
    """(comp_of, comps): the strongly connected components of the call graph,
    Kosaraju's two passes. comp_of maps a key to its component's index, comps
    is the list of member key lists."""
    keys = list(nodes)
    visited = set()
    order = []
    for k in keys:
        if k not in visited:
            dfs(k, edges, visited, order)
    tadj = {}
    for k in keys:
        tadj[k] = []
    for caller, callees in edges.items():
        for c in callees:
            if c in tadj:
                tadj[c].append(caller)
    visited = set()
    comp_of = {}
    comps = []
    for k in reversed(order):
        if k in visited:
            continue
        comp = []
        dfs(k, tadj, visited, comp)
        cid = len(comps)
        comps.append(comp)
        for m in comp:
            comp_of[m] = cid
    return comp_of, comps


def plan(roots, nodes, edges, comp_of, comps):
    """The deepest chain from each root, as a list of dicts in the roots' order:
    {root, found, total, steps}. steps is [(name, cost)] from the root down;
    a recursion cycle is one step naming its members and marked (cycle), its
    members counted once."""
    weight = [sum(nodes[m].cost for m in members) for members in comps]
    cycle = [len(m) > 1 or (len(m) == 1 and m[0] in edges.get(m[0], ()))
             for m in comps]
    succ = [set() for _ in comps]
    for caller, callees in edges.items():
        a = comp_of[caller]
        for c in callees:
            b = comp_of[c]
            if a != b:
                succ[a].add(b)
    indeg = [0] * len(comps)
    for a in range(len(comps)):
        for b in succ[a]:
            indeg[b] += 1
    q = deque(i for i in range(len(comps)) if indeg[i] == 0)
    topo = []
    while q:
        a = q.popleft()
        topo.append(a)
        for b in succ[a]:
            indeg[b] -= 1
            if indeg[b] == 0:
                q.append(b)
    depth = [0] * len(comps)
    nxt = [None] * len(comps)
    for a in reversed(topo):
        best = 0
        best_s = None
        for b in succ[a]:
            if depth[b] > best:
                best = depth[b]
                best_s = b
        depth[a] = weight[a] + best
        nxt[a] = best_s
    out = []
    for root in roots:
        key = None
        for k, f in nodes.items():
            if f.cname == root:
                key = k
                break
        if key is None:
            out.append({"root": root, "found": False, "total": None, "steps": []})
            continue
        c = comp_of[key]
        steps = []
        while c is not None:
            members = sorted(comps[c], key=lambda m: nodes[m].cname)
            if cycle[c]:
                name = ",".join(nodes[m].cname for m in members) + " (cycle)"
                scost = sum(nodes[m].cost for m in members)
            else:
                name = nodes[members[0]].cname
                scost = nodes[members[0]].cost
            steps.append((name, scost))
            c = nxt[c]
        out.append({"root": root, "found": True, "total": depth[comp_of[key]],
                    "steps": steps})
    return out


def local_violations(nodes, limit):
    """[(cname, local)] for the functions whose local frame is over the limit,
    sorted by name."""
    out = []
    for f in nodes.values():
        if f.local > limit:
            out.append((f.cname, f.local))
    return sorted(out)


def total_violations(results, limit):
    """[(root, total)] for the found roots whose deepest chain is over the
    limit, sorted by name."""
    out = []
    for r in results:
        if r["found"] and r["total"] > limit:
            out.append((r["root"], r["total"]))
    return sorted(out)


def format_report(nodes, edges, files, results, local_bad, total_bad, roots,
                  local_limit, limit):
    lines = []
    lines.append("check-stack: %d file(s), %d functions, %d edges"
                 % (len(files), len(nodes), sum(len(e) for e in edges.values())))
    for r in results:
        if not r["found"]:
            lines.append("check-stack: root %s: not found in the listings"
                         % r["root"])
            continue
        chain = " ".join("%s(%d)" % (n, c) for n, c in r["steps"])
        lines.append("check-stack: root %s: %d bytes: %s"
                     % (r["root"], r["total"], chain))
    for name, local in local_bad:
        lines.append("check-stack: local frame over %d bytes: %s (%d)"
                     % (local_limit, name, local))
    for root, total in total_bad:
        lines.append("check-stack: chain over %d bytes: %s (%d)"
                     % (limit, root, total))
    return lines


def self_test():
    fails = []

    def eq(desc, got, want):
        if got != want:
            fails.append("%s: got %r, expected %r" % (desc, got, want))

    one = (
        "\tTITLE\tstacktest.c\n"
        "\t.386P\n"
        "include listing.inc\n"
        "\t.model\tFLAT\n\n"
        "PUBLIC\t_Dispatch\n"
        "PUBLIC\t_Removal\n"
        "EXTRN\t_IoCompleteRequest@12:NEAR\n"
        "_TEXT\tSEGMENT\n"
        "_p$ = 8\n"
        "_Dispatch PROC NEAR\t\t\t\t\t; Dispatch\n\n"
        "; the dispatch allocates 40 bytes, saves ebp and ebx\n\n"
        "\tpush\tebp\n"
        "\tmov\tebp, esp\n"
        "\tsub\tesp, 40\t\t\t\t\t; 00000028H\n"
        "\tpush\tebx\n\n"
        "; 5    :     Config();\n\n"
        "\tcall\t_Config\n"
        "\tadd\tesp, 0\n\n"
        "\tpop\tebx\n"
        "\tmov\tesp, ebp\n"
        "\tpop\tebp\n"
        "\tret\t0\n"
        "_Dispatch ENDP\t\t\t\t\t\t; Dispatch\n\n"
        "_Config PROC NEAR\t\t\t\t\t; Config\n\n"
        "; saves ebp, 8 bytes of locals, saves esi\n\n"
        "\tpush\tebp\n"
        "\tmov\tebp, esp\n"
        "\tsub\tesp, 8\t\t\t\t\t; 00000008H\n"
        "\tpush\tesi\n\n"
        "; a direct call and an indirect one (the second not followed)\n\n"
        "\tcall\t_Complete\n"
        "\tcall\teax\n"
        "\tadd\tesp, 0\n\n"
        "\tpop\tesi\n"
        "\tmov\tesp, ebp\n"
        "\tpop\tebp\n"
        "\tret\t0\n"
        "_Config ENDP\t\t\t\t\t\t; Config\n\n"
        "_Complete PROC NEAR\t\t\t\t\t; Complete\n\n"
        "; a leaf: no locals, no saves, one external call\n\n"
        "\tcall\t_IoCompleteRequest@12\n"
        "\tret\t0\n"
        "_Complete ENDP\t\t\t\t\t\t; Complete\n\n"
        "_Removal PROC NEAR\t\t\t\t\t; Removal\n\n"
        "; a removal path with a 300-byte local (over the 256 limit)\n\n"
        "\tpush\tebp\n"
        "\tmov\tebp, esp\n"
        "\tsub\tesp, 300\t\t\t\t\t; 0000012CH\n\n"
        "\tcall\t_Complete\n"
        "\tadd\tesp, 0\n\n"
        "\tmov\tesp, ebp\n"
        "\tpop\tebp\n"
        "\tret\t0\n"
        "_Removal ENDP\t\t\t\t\t\t; Removal\n"
        "_Args PROC NEAR\t\t\t\t\t; Args\n\n"
        "; one saved register, and pushes of a register as an argument\n\n"
        "\tpush\tebp\n"
        "\tmov\tebp, esp\n"
        "\tpush\tesi\n"
        "\tpush\tesi\n"
        "\tcall\t_Complete\n"
        "\tadd\tesp, 4\n"
        "\tpush\tesi\n"
        "\tcall\t_Complete\n"
        "\tadd\tesp, 4\n"
        "\tpop\tesi\n"
        "\tpop\tebp\n"
        "\tret\t0\n"
        "_Args ENDP\t\t\t\t\t\t; Args\n"
        "_TEXT\tENDS\n"
        "END\n")

    nodes, edges, order = load([("stacktest.c", one)])
    eq("five functions read", len(nodes), 5)
    eq("definitions in order", len(order), 5)
    by = {}
    for k in nodes:
        by[nodes[k].cname] = nodes[k]
    eq("Dispatch cost", by["Dispatch"].cost, 52)
    eq("Dispatch local", by["Dispatch"].local, 40)
    eq("Dispatch saved", by["Dispatch"].saved, 8)
    eq("Config cost", by["Config"].cost, 20)
    eq("Complete cost", by["Complete"].cost, 4)
    eq("Removal cost", by["Removal"].cost, 308)
    eq("Removal local", by["Removal"].local, 300)
    eq("Args saved: one register, not its argument pushes", by["Args"].saved, 8)
    disp_key = None
    for k in nodes:
        if nodes[k].cname == "Dispatch":
            disp_key = k
    eq("Dispatch calls", sorted(nodes[e].cname for e in edges[disp_key]),
       ["Config"])

    comp_of, comps = components(nodes, edges)
    res = plan(["Dispatch", "Removal", "Absent"], nodes, edges, comp_of, comps)
    eq("Dispatch found", res[0]["found"], True)
    eq("Dispatch chain total", res[0]["total"], 76)
    eq("Dispatch chain", res[0]["steps"],
       [("Dispatch", 52), ("Config", 20), ("Complete", 4)])
    eq("Removal chain total", res[1]["total"], 312)
    eq("Removal chain", res[1]["steps"], [("Removal", 308), ("Complete", 4)])
    eq("a root not in the listings", res[2]["found"], False)
    eq("the local over 256", local_violations(nodes, 256), [("Removal", 300)])
    eq("no local over 512", local_violations(nodes, 512), [])
    eq("no chain over 4096", total_violations(res, 4096), [])
    eq("Removal over 100", total_violations(res, 100), [("Removal", 312)])

    a = ("\tTITLE\ta.c\n"
         "\t.model\tFLAT\n\n"
         "PUBLIC\t_Top\n"
         "EXTRN\t_Leaf:NEAR\n"
         "_TEXT\tSEGMENT\n"
         "_Top PROC NEAR\t\t\t\t\t; Top\n"
         "\tpush\tebp\n"
         "\tmov\tebp, esp\n"
         "\tsub\tesp, 16\t\t\t\t\t; 00000010H\n"
         "\tcall\t_Leaf\n"
         "\tmov\tesp, ebp\n"
         "\tpop\tebp\n"
         "\tret\t0\n"
         "_Top ENDP\n"
         "_TEXT\tENDS\n"
         "END\n")
    b = ("\tTITLE\tb.c\n"
         "\t.model\tFLAT\n\n"
         "PUBLIC\t_Leaf\n"
         "_TEXT\tSEGMENT\n"
         "_Leaf PROC NEAR\t\t\t\t\t; Leaf\n"
         "\tsub\tesp, 4\t\t\t\t\t; 00000004H\n"
         "\tret\t0\n"
         "_Leaf ENDP\n"
         "_TEXT\tENDS\n"
         "END\n")
    nodes, edges, order = load([("a.c", a), ("b.c", b)])
    comp_of, comps = components(nodes, edges)
    res = plan(["Top"], nodes, edges, comp_of, comps)
    eq("a call across files resolves to the public symbol", res[0]["total"], 32)

    cyc = ("\tTITLE\tcyc.c\n"
           "\t.model\tFLAT\n\n"
           "_TEXT\tSEGMENT\n"
           "_A PROC NEAR\t\t\t\t\t; A\n"
           "\tsub\tesp, 4\n"
           "\tcall\t_B\n"
           "\tret\t0\n"
           "_A ENDP\n"
           "_B PROC NEAR\t\t\t\t\t; B\n"
           "\tsub\tesp, 8\n"
           "\tcall\t_A\n"
           "\tret\t0\n"
           "_B ENDP\n"
           "_TEXT\tENDS\n"
           "END\n")
    nodes, edges, order = load([("cyc.c", cyc)])
    comp_of, comps = components(nodes, edges)
    res = plan(["A"], nodes, edges, comp_of, comps)
    eq("a cycle is counted once", res[0]["total"], 20)
    eq("a cycle is named", res[0]["steps"], [("A,B (cycle)", 20)])

    # The input cases: a folder or a file that was asked for and is not there,
    # a request that names no listing, and a listing with no function must
    # fail rather than read as no finding.
    tmp = tempfile.mkdtemp(prefix="check-stack-")
    try:
        one_path = os.path.join(tmp, "stacktest.asm")
        with open(one_path, "wb") as f:
            f.write(one.encode("ascii"))
        empty = os.path.join(tmp, "empty")
        os.mkdir(empty)
        blank = os.path.join(tmp, "blank.asm")
        with open(blank, "wb") as f:
            f.write(b"; a listing with no function\n")
        absent = os.path.join(tmp, "absent")
        quiet = contextlib.redirect_stdout(io.StringIO())
        with quiet:
            eq("a folder holding a listing measures",
               scan(tmp, None, ["Dispatch"], 500, 4096, False), 0)
            eq("a named listing measures",
               scan(None, [one_path], ["Dispatch"], 500, 4096, False), 0)
            eq("a missing listing folder fails",
               scan(absent, None, ["Dispatch"], 500, 4096, False), 1)
            eq("a folder with no listing fails",
               scan(empty, None, ["Dispatch"], 500, 4096, False), 1)
            eq("a missing listing file fails",
               scan(None, [os.path.join(tmp, "absent.asm")], ["Dispatch"],
                    500, 4096, False), 1)
            eq("an empty --files fails",
               scan(None, [], ["Dispatch"], 500, 4096, False), 1)
            eq("a listing with no function fails",
               scan(None, [blank], ["Dispatch"], 500, 4096, False), 1)
            eq("no listing asked for is the self-test alone",
               scan(None, None, ["Dispatch"], 500, 4096, False), 0)
    finally:
        shutil.rmtree(tmp)

    for f in fails:
        print("check-stack self-test: FAIL: " + f)
    if fails:
        return 1
    print("check-stack self-test: ok")
    return 0


def scan(root, files, roots, local_limit, limit, want_list):
    """Measure the listings named by --files or found under --dir. A listing
    asked for and not there, a request that names no listing, and a listing
    set holding no function all fail: the check must not pass having measured
    nothing. With neither asked for, only the self-test has run."""
    pairs = []
    if files is not None:
        for p in files:
            if not os.path.isfile(p):
                print("check-stack: the listing is not there: %s" % p)
                return 1
            pairs.append((os.path.basename(p), p))
        if not pairs:
            print("check-stack: --files named no listing")
            return 1
    elif root is not None:
        if not os.path.isdir(root):
            print("check-stack: the listing folder is not there: %s" % root)
            return 1
        names = []
        for pat in ("*.asm", "*.lst", "*.cod"):
            names.extend(glob.glob(os.path.join(root, pat)))
        for p in sorted(set(names)):
            pairs.append((os.path.basename(p), p))
        if not pairs:
            print("check-stack: no listing (.asm, .lst or .cod) under %s" % root)
            return 1
    else:
        print("check-stack: no listing asked for; the self-test cases ran")
        return 0
    texts = []
    try:
        for name, p in pairs:
            with open(p, "rb") as f:
                texts.append((name, f.read().decode("ascii", "replace")))
    except OSError as e:
        print("check-stack: not read: %s" % e)
        return 1
    nodes, edges, order = load(texts)
    if not nodes:
        print("check-stack: no function found in the listing(s)")
        return 1
    comp_of, comps = components(nodes, edges)
    results = plan(roots, nodes, edges, comp_of, comps)
    local_bad = local_violations(nodes, local_limit)
    total_bad = total_violations(results, limit)
    for line in format_report(nodes, edges, pairs, results, local_bad,
                              total_bad, roots, local_limit, limit):
        print(line)
    if want_list:
        for k in order:
            f = nodes[k]
            print("  %-24s local %4d saved %4d frame %4d%s"
                  % (f.cname, f.local, f.saved, f.cost,
                     " (over %d)" % local_limit if f.local > local_limit else ""))
    missing = [r["root"] for r in results if not r["found"]]
    bad = len(local_bad) + len(total_bad) + len(missing)
    return 1 if bad else 0


def main(argv):
    root = None
    files = None
    roots = DEFAULT_ROOTS.split(",")
    local_limit = DEFAULT_LOCAL_LIMIT
    limit = DEFAULT_LIMIT
    want_list = False
    only_cases = False
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == "--self-test":
            only_cases = True
        elif a == "--dir" and args:
            root = os.path.abspath(args.pop(0))
        elif a == "--files":
            files = list(args)
            args = []
        elif a == "--roots" and args:
            roots = [r for r in args.pop(0).split(",") if r]
        elif a == "--local-limit" and args:
            local_limit = int(args.pop(0))
        elif a == "--limit" and args:
            limit = int(args.pop(0))
        elif a == "--list":
            want_list = True
        else:
            print("usage: check-stack.py [--self-test] [--dir DIR | --files A B ...] "
                  "[--roots a,b,c] [--local-limit N] [--limit N] [--list]")
            return 2
    cases = self_test()
    if cases != 0:
        return cases
    if only_cases:
        return 0
    return scan(root, files, roots, local_limit, limit, want_list)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
