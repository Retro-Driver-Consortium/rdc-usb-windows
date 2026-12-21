#!/usr/bin/env python3
"""Run HCD performance fixtures and altered copies with a 32-bit C compiler.

Run under WSL with --core pointing to the pinned rdc-usb-core checkout and
--out pointing to a writable scratch directory.
SPDX-License-Identifier: GPL-2.0-or-later
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess


ROOT = Path(__file__).resolve().parent.parent
SUITES = {
    "test_hcdperf": (),
    "test_hcdmap": ("../wdm/rdcu_wsvc_pure.c",),
    "test_snap": ("../include/xhci_snap.c",),
    "test_hcddrain": (),
    "test_xhci_work": ("../wdm/rdcu_wsvc_pure.c",),
}
HEADER_MUTATIONS = (
    ("sample-maximum", "if (value > t->Max)", "if (value < t->Max)"),
    ("measure-crossed", "if (from->Cpu != to->Cpu)", "if (from->Cpu == to->Cpu)"),
    ("iu-boundary", "stream == 0 && length <= 64UL", "stream == 0 && length < 64UL"),
    ("iu-status-boundary", "length <= 288UL", "length < 288UL"),
    ("urb-total", "&u->Dispatch, complete);", "&u->Submit, complete);"),
    ("isr-tag", "0x80000000UL | ((isr->Hi", "0UL | ((isr->Hi"),
    ("isr-wrap", "if (hi > (dpc->Hi & 0x007FFFFFUL))",
     "if (hi < (dpc->Hi & 0x007FFFFFUL))"),
    ("report-map", '" deferred=", p->MapsDeferred', '" deferred=", p->MapsInline'),
)
SOURCE_MUTATIONS = (
    ("pump-setting-off", "test_hcdmap", "rdcu_hcd_urb.c",
     "return hc->UasMapPump && pdo->OwnClient &&", "return pdo->OwnClient &&"),
    ("pump-foreign-client", "test_hcdmap", "rdcu_hcd_urb.c",
     "return hc->UasMapPump && pdo->OwnClient &&", "return hc->UasMapPump &&"),
    ("pump-non-uas", "test_hcdmap", "rdcu_hcd_urb.c",
     "pdo->Xport.Transport == XHCI_XPORT_UAS &&\n           function",
     "function"),
    ("pump-read-after-allocator", "test_hcdmap", "rdcu_hcd_dma.c",
     "} else if (hc->MapGrantState != HCD_MAP_GRANT_INLINE)",
     "} else if (!u->PumpOk || hc->MapGrantState != HCD_MAP_GRANT_INLINE)"),
    ("pump-ordinary-next", "test_hcdmap", "rdcu_hcd_dma.c",
     "remaining == 0 || !u->PumpOk", "remaining == 0"),
    ("pump-refusal-stays-asked", "test_hcdmap", "rdcu_hcd_dma.c",
     "/* No request is outstanding: the drain must not see ASKED. */\n"
     "            hc->MapPhase = HCD_MAP_PHASE_IDLE;\n",
     "/* No request is outstanding: the drain must not see ASKED. */\n"),
    ("pump-count-maps-inline", "test_hcdmap", "rdcu_hcd_dma.c",
     "hc->PerfStages.PumpRetiredInline++;", "hc->PerfStages.MapsInline++;"),
    ("door-timing-word", "test_snap", "rdcu_hcd_door.c",
     "[word - HCD_PERF_SNAP_TIMING]",
     "[word - HCD_PERF_SNAP_TIMING + (word == HCD_PERF_SNAP_TIMING)]"),
    ("map-grant-selection", "test_xhci_work", "rdcu_hcd_dma.c",
     "if (synchronous) {\n            hc->PerfStages.MapsInline++;",
     "if (!synchronous) {\n            hc->PerfStages.MapsInline++;"),
    ("isr-dpc-events", "test_hcddrain", "rdcu_hcd_ctl.c",
     "if (hc->PerfEnabled && Arg2 != NULL)", "if (hc->PerfEnabled)"),
    ("urb-end-measure", "test_xhci_work", "rdcu_hcd_io.c",
     "measure = how == HCD_UX_END_DONE && HCD_IO_UX_MEASURED(u);",
     "measure = HCD_IO_UX_MEASURED(u);"),
    ("bulk-dispatch-stamp", "test_xhci_work", "rdcu_hcd_urb.c",
     "function == URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER) {\n        HcdTscStamp",
     "function != URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER) {\n        HcdTscStamp"),
)


def one(source, pattern):
    matches = re.findall(pattern, source, re.M | re.S)
    if len(matches) != 1:
        raise ValueError(f"expected one fixture block for {pattern!r}, got {len(matches)}")
    return matches[0]


def body(source, name):
    return one(source, rf"^(?:[\w ]+ {name}\([^;{{}}]*\)|"
                       rf"static HCD_WORK_ROUTINE\({name}\))\s*\{{.*?^\}}")


def stage_fixtures(core, out, sources):
    test = out / "test"
    wdm = out / "wdm"
    include = out / "include"
    for folder in (test, wdm, include):
        folder.mkdir(parents=True, exist_ok=True)
    for name in ("test_harness.h", "rdcu_nodialog.h", *(suite + ".c" for suite in SUITES)):
        shutil.copyfile(ROOT / "tests" / "host" / name, test / name)
    for name in ("xhci.h", "xhci_poll.h", "xhci_snap.c"):
        shutil.copyfile(core / "src/xhci" / name, include / name)
    shutil.copyfile(ROOT / "src/include/rdcu_hcdperf_snap.h", include / "rdcu_hcdperf_snap.h")
    for name in ("rdcu_wsvc_pure.c", "rdcu_wsvc_pure.h", "rdcu_hcdmap.h"):
        shutil.copyfile(ROOT / "src/wdm" / name, wdm / name)
    for name, source in sources.items():
        (wdm / name).write_text(source, encoding="ascii")

    # Use the release bodies with the same fakes as run-host-tests.ps1.
    ctl = sources["rdcu_hcd_ctl.c"]
    adapt = (core / "src/xhci/xhci_adapt.c").read_text(encoding="ascii")
    tags = re.findall(r"^#define (?:HCD_DRAIN_FROM_PEEK|HCD_DEFER_(?:RUN|JUDGE|PEEK))[^\n]+",
                      ctl, re.M)
    if len(tags) != 4:
        raise ValueError("expected four interrupt drain fixture constants")
    drain = tags + [body(adapt, "xhciAdaptCtlInterrupt")] + [
        body(ctl, name) for name in ("hcdIsr", "hcdCtlDeferredRun", "HcdCtlDeferredRun", "hcdIsrDpc")
    ]
    (test / "test_hcddrain.inc").write_text("\n".join(drain) + "\n", encoding="ascii")
    (test / "test_hcdstart.inc").write_text(body(ctl, "hcdStartContract") + "\n", encoding="ascii")

    macros = one(sources["rdcu_hcd.h"],
                 r"^#if defined\(_M_AMD64\)\ntypedef PIO_WORKITEM HCD_WORK_ITEM;.*?^#endif\b")
    (test / "xhci_work_macros.h").write_text(macros + "\n", encoding="ascii")
    io = sources["rdcu_hcd_io.c"]
    work = [one(io, rf"^#define HCD_UX_END_{end} [^\n]+") for end in ("DONE", "REFUSED")]
    for name in ("hcdUxFree", "HcdIoUxReleaseKeptWork", "hcdUxDrop",
                 "hcdUxBounceFreeWork", "hcdUxEnd", "hcdUxBounceQueue"):
        block = body(io, name)
        if name == "HcdIoUxReleaseKeptWork":
            block = f"#if defined(_M_AMD64)\n{block}\n#endif"
        work.append(block)
    (test / "xhci_work_bodies.h").write_text("\n".join(work) + "\n", encoding="ascii")

    dma = sources["rdcu_hcd_dma.c"]
    map_source = sources["rdcu_hcd.h"]
    mapping = [one(map_source, rf"^#define HCD_MAP_PHASE_{part} [^\n]+")
               for part in ("IDLE", "ASKED", "ROUTINE")]
    mapping.append(one(dma, r"^#define HCD_MAP_QUARANTINE_ROUNDS [^\n]+"))
    mapping.extend(body(dma, name) for name in (
        "hcdUxVa", "hcdMapProcessor", "hcdMapQueueDone", "hcdMapPumpHandOff",
        "hcdMapPump", "hcdMapStart", "hcdMapDoneDpc", "hcdMapDpc", "HcdDmaMapKick",
        "hcdMapExecute", "HcdDmaUxQueue", "HcdDmaUxUnmap", "HcdDmaMapDrain",
    ))
    mapping.append(body(io, "hcdUxMapPiece"))
    (test / "test_hcdmap.inc").write_text("\n".join(mapping) + "\n", encoding="ascii")
    candidate = body(sources["rdcu_hcd_urb.c"], "hcdMapPumpCandidate")
    eligibility = one(io, r"^        u->PumpOk = [^\n]+;")
    (test / "test_hcdmap_eligibility.inc").write_text(
        candidate + "\nstatic VOID set_pump_eligibility(PHCD_URB_XFER u, "
        "ULONG pumpCandidate, ULONG pipeType)\n{\n" + eligibility + "\n}\n",
        encoding="ascii",
    )

    for fixture, name, first, end in (
        ("xhci_work_map.inc", "rdcu_hcd_dma.c",
         r"    synchronous = hc->MapInCall;", r"    u->MapBase = MapRegisterBase;"),
        ("xhci_work_dispatch.inc", "rdcu_hcd_urb.c",
         r"    function = urb->UrbHeader.Function;\n    dispatch = NULL;",
         r"    if \(function < HCD_URB_FUNCTIONS\)"),
        ("test_snap_perf.inc", "rdcu_hcd_door.c",
         r"            if \(word == HCD_PERF_SNAP_ENABLED\)",
         r"            hcdPut32\(payload, i \* 4, value\);"),
    ):
        block = one(sources[name], rf"^{first}.*?(?=^{end})")
        (test / fixture).write_text(block, encoding="ascii")


def check(core, test, name, suite, expected):
    exe = test / ("original-" + suite if expected == 0 else name)
    # The core snapshot source uses compiler extensions in its offset checks.
    dialect = ["-std=c89", "-pedantic-errors"] if suite == "test_hcdperf" else ["-std=gnu89"]
    command = [
        os.environ.get("CC", "cc"), "-m32", "-D__stdcall=", "-DXHCI_HOST_TEST",
        "-Werror=implicit-function-declaration", "-Werror=incompatible-pointer-types",
        *dialect, "-I../include", "-I../wdm",
        *("-I" + str(core / "src" / folder) for folder in ("include", "xhci", "common")),
        suite + ".c", *SUITES[suite], "-o", str(exe),
    ]
    subprocess.run(command, cwd=test, check=True)
    result = subprocess.run(
        [str(exe)], cwd=test, stdout=subprocess.PIPE, text=True, timeout=30
    )
    summary = result.stdout.splitlines()
    assertion_failed = any(line.startswith("FAIL ") for line in summary)
    if result.returncode != expected or not summary or assertion_failed != (expected == 1):
        raise RuntimeError(f"{name} ({suite}): unexpected exit {result.returncode}\n{result.stdout}")
    print(f"{name} ({suite}): exit {result.returncode}, {summary[-1]}", flush=True)


def run(core, out):
    header = "rdcu_hcdperf.h"
    names = {header, "rdcu_hcd.h"} | {entry[2] for entry in SOURCE_MUTATIONS}
    original = {name: (ROOT / "src/wdm" / name).read_text(encoding="ascii") for name in names}
    mutations = [
        (name, "test_hcdperf", header, old, new) for name, old, new in HEADER_MUTATIONS
    ] + list(SOURCE_MUTATIONS)

    stage_fixtures(core, out, original)
    for suite in SUITES:
        check(core, out / "test", "original", suite, 0)
    try:
        for name, suite, file, old, new in mutations:
            if original[file].count(old) != 1:
                raise ValueError(f"{name}: expected exactly one mutation site in {file}")
            altered = dict(original)
            altered[file] = original[file].replace(old, new)
            stage_fixtures(core, out, altered)
            check(core, out / "test", name, suite, 1)
    finally:
        stage_fixtures(core, out, original)
    print(f"{len(mutations)} altered copies caught", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    run(args.core.resolve(), args.out.resolve())
