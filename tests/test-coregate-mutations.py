#!/usr/bin/env python3
"""Altered copies of the core gate (design record 0291): each must fail its suite.

Run after tests/run-host-tests.ps1 -Suite test_coregate,test_ehci, whose stage
it copies from:
    python tests/test-coregate-mutations.py --out <scratch folder> [--stage out/tests/host] [--msvc6 <dir>]
SPDX-License-Identifier: GPL-2.0-or-later
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent
INCLUDES = ["/I..\\ehciinc", "/I..\\include", "/I..\\coreinc", "/I..\\corecom"]
SOURCES = {
    "test_coregate": ["..\\corecom\\rdcuhcwin.c"],
    "test_ehci": ["..\\corecom\\rdcuclock.c", "..\\corecom\\rdcuhcwin.c"],
}
PURE, HEAD, BODY = "ehci/rdcu_ehci_pure.c", "ehci/rdcu_ehci_pure.h", "test/test_coregate.inc"
CORE = "test/test_ehci_coreenter.inc"
MUTATIONS = (
    ("passes without a limit (the gate as it was)", "test_coregate", HEAD, "CGATE_PASSES   2", "CGATE_PASSES   1000000000"),
    ("woken without a boost", "test_coregate", BODY, "CORE_WAKE_BOOST 8", "CORE_WAKE_BOOST 0"),
    ("a release that wakes nobody", "test_coregate", BODY,
     "r = RdcuEhciCoreGateLeave(&CoreState);\n    CoreWakeFirst(r);", "r = RdcuEhciCoreGateLeave(&CoreState);"),
    ("the limit counted across holds", "test_coregate", BODY, "            unsatisfied = 0;\n        } else if", "        } else if"),
    ("no poll after a mark", "test_ehci", PURE, "        r |= RDCU_EHCI_CGATE_QUEUE;\n", ""),
    ("DPCs without a limit", "test_ehci", PURE, "G->First != 0 && G->Lost >= RDCU_EHCI_CGATE_LOST", "0"),
    ("a DPC held off for good", "test_ehci", PURE, "        G->Lost = 0;\n        due = 1;", "        due = 1;"),
    ("a refusal kept past a look at a held gate", "test_ehci", PURE, "    if (G->Refused) {", "    if (G->Refused && !G->Held) {"),
    ("losses forgotten at every look", "test_ehci", PURE, "    if (G->Refused) {", "    if (1) {"),
    ("a look at a held gate not counted", "test_ehci", PURE, "    if (w == 0) {\n        return 0;", "    if (w == 0 || G->Held) {\n        return 0;"),
    ("a waiter that came counted late", "test_ehci", PURE, "if (w->Woken && ++G->Late", "if (++G->Late"),
    ("a look at a held gate that wakes", "test_ehci", PURE, "return due && !G->Held ?", "return due ?"),
    ("a loss counted to a waiter that did not run", "test_ehci", PURE, "    G->ByDpc = 1;\n",
     "    G->ByDpc = 1;\n    if (G->First != 0) G->Lost++;\n"),
    ("a waiter out of order", "test_ehci", PURE, "if (G->First == W || W->Woken) {", "if (1) {"),
    ("a woken waiter moved back and turned away", "test_ehci", PURE, "if (G->First == W || W->Woken) {",
     "if (G->First == W) {"),
    ("a late waiter's wake forgotten", "test_ehci", PURE, "        w->Woken = 1;\n", ""),
    ("a used wake kept", "test_ehci", PURE, "                G->Lost++;\n            }\n        }\n        W->Woken = 0;",
     "                G->Lost++;\n            }\n        }"),
    ("the limit one too low", "test_ehci", CORE, "} else if (unsatisfied == limit) {",
     "} else if (unsatisfied + 1 == limit) {"),
    ("no last try", "test_ehci", CORE, "        r = RdcuEhciCoreGateEnter(&CoreState, &me.W);",
     "        r = unsatisfied == limit ? RDCU_EHCI_CGATE_WAIT : RdcuEhciCoreGateEnter(&CoreState, &me.W);"),
    ("the passes not given back", "test_ehci", PURE, "        G->Passes = 0;\n        G->Lost = 0;\n", ""),
    ("a late waiter keeps its place", "test_coregate", PURE, "++G->Late >= RDCU_EHCI_CGATE_LATE", "0"),
    ("a late waiter dropped", "test_ehci", PURE, "        CoreGateAppend(G, w);\n", ""),
    ("the end of the queue forgotten", "test_ehci", PURE, "        G->Last = prev;\n", "        ;\n"),
    ("a waiter that gives up wakes nobody", "test_ehci", PURE, "return G->Held ? 0 : CoreGateOwed(G);", "return 0;"),
    ("a waiter that gives up stays queued", "test_ehci", PURE, "    CoreGateUnlink(G, W);\n    return", "    return"),
    ("queued twice", "test_ehci", PURE, "    if (!W->Queued) {\n        CoreGateAppend", "    if (1) {\n        CoreGateAppend"),
    ("a release that leaves the gate held", "test_ehci", PURE, "    G->Held = 0;\n", ""),
    ("a held gate taken", "test_ehci", PURE, "    if (!G->Held) {\n        if (W->Queued)", "    {\n        if (W->Queued)"),
)


def run(work, suite, env):
    test = work / "test"
    build = subprocess.run(
        ["cl.exe", "/nologo", "/W3", "/Za", "/DXHCI_HOST_TEST", *INCLUDES, suite + ".c", *SOURCES[suite],
         "..\\ehci\\rdcu_ehci_pure.c", "..\\include\\xhci_func.c", "..\\include\\xhci_xport.c", "/Fe" + suite + "_m.exe"],
        cwd=test, env=env, shell=True, capture_output=True, text=True)
    if build.returncode != 0:
        raise SystemExit("does not build:\n" + build.stdout)
    try:
        done = subprocess.run([str(test / (suite + "_m.exe"))], cwd=test, capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired:
        return 1, "no end within 120 s"
    fails = [line for line in done.stdout.splitlines() if line.startswith("FAIL ")]
    return done.returncode, fails[0] if fails else done.stdout.splitlines()[-1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--stage", type=Path, default=ROOT / "out/tests/host")
    parser.add_argument("--msvc6", type=Path, default=Path(os.environ.get("RDCU_MSVC6", ROOT / "tools/MSVC600")))
    args = parser.parse_args()
    kit = args.msvc6.resolve()
    env = dict(os.environ, INCLUDE=str(kit / "VC98/Include"), LIB=str(kit / "VC98/Lib"))
    env["PATH"] = f"{kit / 'VC98/Bin'};{kit / 'Common/MSDev98/Bin'};{env['PATH']}"
    work = args.out.resolve() / "coregate-mutations"
    for folder in ("test", "ehci", "ehciinc", "include", "coreinc", "corecom", "wdm", "msbv"):
        if (args.stage / folder).is_dir():
            shutil.copytree(args.stage / folder, work / folder, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns("*.exe", "*.obj"))
    for suite in SOURCES:
        code, line = run(work, suite, env)
        if code != 0:
            raise SystemExit(f"{suite} unaltered: {line}")
        print(f"{suite} unaltered: {line}", flush=True)
    missed = 0
    for name, suite, file, old, new in MUTATIONS:
        path = work / file
        kept = path.read_bytes()
        text = kept.decode("ascii").replace("\r\n", "\n")
        if text.count(old) != 1:
            raise SystemExit(f"{name}: {text.count(old)} places in {file}")
        path.write_bytes(text.replace(old, new).encode("ascii"))
        code, line = run(work, suite, env)
        path.write_bytes(kept)
        missed += code == 0
        print(f"{'NOT CAUGHT' if code == 0 else 'caught'}: {name}: {line}", flush=True)
    print(f"{len(MUTATIONS) - missed} of {len(MUTATIONS)} altered copies caught")
    return missed != 0


if __name__ == "__main__":
    raise SystemExit(main())
