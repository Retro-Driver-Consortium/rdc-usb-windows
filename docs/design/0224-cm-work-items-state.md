# 0224. Connection manager work items: the state in the tree, and what is read

**Status: Agreed** under the maintainers' blanket decision, an independent
review agreeing. The maintainers decided that the connection manager's work
items move from `ExInitializeWorkItem` and `ExQueueWorkItem` (with
`#pragma warning(disable:4995/4996)` on amd64) to `IoAllocateWorkItem` and
`IoQueueWorkItem`, which keep the driver loaded while the item runs, on the
platforms that have them, with the Windows 98 and ME path kept correct.

## The move is already in the tree

Design record [0136](0136-cm-work-item-warnings.md) (release 0.1.2.0)
amended record [0121](0121-cm-net-warnings.md) and made the move for the
only work item the connection manager queues in its built code, the
kept-child item of `src/wdm/cm/rdcu_cm_filt.c`:

- amd64: `IoAllocateWorkItem` when the child is made (`rdcu_cm_reenum.c`,
  before the attach, failure path included), `IoQueueWorkItem` in
  `cmKeptLast`, `IoFreeWorkItem` in `cmKeptDestroy`. No `#pragma warning` is
  left in `src/` (`grep "pragma warning" src` finds none).
- x86: the embedded `WORK_QUEUE_ITEM` with `ExInitializeWorkItem` and
  `ExQueueWorkItem`. The one x86 image serves Windows 98 SE through
  Windows 7 and 8.1 x86, and NTKERN on Windows 98 SE exports no
  `IoAllocateWorkItem`, `IoQueueWorkItem` or `IoFreeWorkItem`
  (`docs/gap-analysis/wdm9x.csv`). The x86 build never raised the
  deprecation warnings (C4995 and C4996 come from the WDK 7.1 amd64 checked
  build). The kept child is NT 6.3's alone, Windows 8.1 and Server 2012 R2
  (`CmKeptOn`, `CmPortsKeptOs`), where `DriverEntry` clears `DriverUnload`, so the image
  is resident while an x86 item runs; an Io work item would add nothing there
  and would need a run-time lookup for the 98 SE import.
- Windows 98 SE and ME queue no connection manager work item: the kept
  child and the wake-power-up item (`CM_WPU_R2_BUILT` is 0, not built) are
  not on that path.

This record changes no driver code. The decision's driver change was already
made; the audit confirms it is clean.

## Checks

The strict input audit (`input_warning_findings` in
`scripts/build-release.py`) finds no suppression in any `scripts/*.ps1`
build script but `build-ntwdm.ps1` line 96 (the `SDK_INC_PATH` override of
the WDM 1.0 test driver's build, not a target of the release cut). The
`cm` target builds warning-free on amd64 and x86 (build record
[cm-arrival-build](../testing/cm-arrival-build.md), kept-child section).

The state machine of the kept child (the last release destroys inline at
PASSIVE_LEVEL, or queues once above it) is covered by
`tests/host/test_cm_ports.c` (the destroy-by-work-item cases).

## Guest reading

Read by testing record [0228](../testing/cm81-w81-kept-child.md), on Windows
8.1 x64 with the enclosure plugged and pulled six and eight times in one boot
(`tests/guests/cmkept`), with Driver Verifier on `rdcucm.sys` (`0x609BF`: the
standard flags and both low-resources simulations) in the closing run. Log
notes (`cm.kept.made`, `cm.kept.queued`, `cm.kept.work`, `cm.kept.allocfail`)
tell the inline and the queued destruction apart, and two test-flavour-only
switches ([record 0229](0229-cm-kept-qemu.md): `RdcUsbCmQemuForceQueuedRelease`,
`RdcUsbCmQemuFailWorkItemAlloc`, absent from the release image) make the two
paths happen. Guest proof, as read, from the guest's own log in one run
(`cm81-both-r3`):

- the queued destruction: every kept child's last release took the work item
  route at `PASSIVE_LEVEL` through the switch, `cm.kept.queued` 7, `cm.kept.work`
  7, `cm.kept.final` 7 after them, one per child (by device object), none inline,
  no `cm.kept.zero`;
- the `IoAllocateWorkItem` failure path: two kept children refused
  (`cm.kept.allocfail` 2, `STATUS_INSUFFICIENT_RESOURCES`, no work item to
  free), no bugcheck, the driver running throughout, and the following plugs made
  and destroyed their kept child again.

Without the switches (six and eight cycles, with and without Verifier) every
kept child is made once per plug and destroyed once, inline at `PASSIVE_LEVEL`:
the model reaches neither path by itself, and Driver Verifier's low-resources
simulations did not fail `IoAllocateWorkItem`. Both paths are therefore read
through the switches, not through a natural release above `PASSIVE_LEVEL` or a
real exhaustion; the host test `test_cm_kept_work` covers both in source as well.
