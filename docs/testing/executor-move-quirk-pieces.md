# The executor's move: the controller quirks' remaining pieces

What was run and read for the move of xHCI98's last controller quirk pieces out of `src/wdm/rdcu_hcd_quirk.c` into rdc-usb-core's `candidate/xhci98/xhci_quirkctl.c` (`roadmap.md`, question 103; rdc-usb-core's design record 0025), after this branch took in the development branch. The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-transfer-path.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-2`) | This repository (branch `wt/move-2`) |
|---|---|---|
| The development branches taken in | `7e2ebc1` | `6020443` |
| Design record 0025, with the contract's two sentences | `fad0c25`, `c0c5a62` | - |
| The pieces, with their provenance rows | `69aec41`, `1474d1c` | `2b99828` |

## What changed

- The ASMedia flow-control write with its wait, the quirk's note and publication, the AMD bit before a suspend, the shutdown entry's body (the routing hand-back and the reset after the halt), the stuck-link arming after a resume and the link no-op test are the core's (record 0025, section 3). This driver keeps, written new, its verdict on its own state (started with its BAR mapped, in D0) and the calls its suspend and shutdown paths make; the test build's stand-in for a listed controller at the shutdown and the shutdown's log flush stay here.
- `RdcuSvcAtomicAdd` takes a delta of +1 or -1 alone (record 0025, section 6): one interlocked increment or decrement; a debug build prints another delta, since the kit's assertion (`RtlAssert`) is not among Windows 98's exports and the import check refused it.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `ranges.py check` (9 sources, 254 ranges, 409 edits), `strip_compare.py` (121 files) | 0 failures, 0 differences |
| `find_citations.py` over the changed core files | 0 citations |
| `xhci_quirkctl.c`, `xhci_xferio.c`, `xhci_staging.c`, `xhci_devev.c`, `xhci_core.c`, `xhci_reset.c` compiled alone, four variants | no warning |
| rdc-usb-core's host suites | "Host tests PASSED" (2,338 checks); its contract compile checks pass |
| This repository's `arrival.py check` | 0 differences (299 regions; the pins of `hcd_quirk.c` lowered with the moved sites) |
| `arrival.py --self-test` | 0 failures |
| The four images | built; warning line counts as at the merge (289, 291, 0, 8) |
| `check-imports.ps1` (release and qemu), `check-text.ps1` (580 files), `check-settings.ps1` (128 settings) | pass |
| `tests\run-host-tests.ps1 -CoreDir` | 24 passed (read before the debug print replaced the assertion, a change of debug builds only) |

## The images

| Image | At the merge | The pieces |
|---|---|---|
| x86 release | 504,268 | 504,284 |
| x86 qemu | 600,094 | 600,174 |
| amd64 release | 559,616 | 559,616 |
| amd64 qemu | 1,088,512 | 1,089,024 |

## The guest reading

The test build: `x86\rdcuxhci.sys` SHA-256 `07662dc13da17a9eb06a129056260410fa4c0be219f2311106943ee729cffabe`, 600,174 bytes; `rdcuxhci.inf` `9e10397fdd16f725003e7543819fd6c6dfe572d993ea8b1d681db46df2a56c10`. Windows 98 SE on the machine and with the method of `executor-move-transfer-path.md`, on a qcow2 overlay of its base, which was only read. No listed quirk applies to this machine's controller, so the reading shows the paths around the moved calls, not the quirks' writes.

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys` |
| The driver loads | `RDCUXHCI.SYS` 600,174 bytes; "init complete", the No Op self-test matched; the controller and root hub problem 0 |
| Keyboard, mouse | token `K531846` arrived; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass; high speed in the trace |
| 64 MiB both ways | to the stick and back, `fc /b` pass |
| Injected failure | `controller reset requested`, `qemu inject: fired=011C0004`, the self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K774019`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | no wizard; token `K482650`, the mouse, 1 MiB pass |
| Removal and Refresh | removed with no restart asked; the release down to the BAR, staging's counters 0, every DMA block freed; Refresh: the devices again; token `K319507`, the mouse, 1 MiB pass |
| Unplug during a write | "Error Reading Disk in Drive F:", then "Disk Write Error"; the stick's PDO's remove request about 2 min 22 s after the unplug; the copy ended and the desktop came back; the replug enumerated, 1 MiB pass |
| Read back on the host | `RAND1` to `RAND5` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes |
| Trace | 653 and 989 lines; no failure, refusal or time-out line with a counter other than zero; no `quirk` line |
| Reading | about 73 min |

Issue 0002 was not seen in this single reading. A first package of this step was withdrawn before its reading began: its image imported `RtlAssert`.

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; any system twice; the release flavour on a guest.
- The quirks' own writes: the ASMedia, AMD and Intel controllers they serve, and the shutdown on a listed controller (the test build's model of one is not set up by these scripts).
