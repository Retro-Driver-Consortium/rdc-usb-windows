# The xHCI core's direct calls through the contract: the first nine

What was run and read for rdc-usb-core's first adaptation of the arrived xHCI candidate files in place (its roadmap task 4.3; its design record 0030): the stalls, the register accessors and the start epoch's increment made through the contract's services, which this driver now gives. The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-quirk-pieces.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-3`) | This repository (branch `wt/move-3`) |
|---|---|---|
| Design record 0030 | `bc742ce` | - |
| The nine calls, the check of an adaptation | `e72cae7` | `0cda593` |
| The development branch taken in (rdc-usb-core dev at `4b55059`), the record renumbered 0030 and its questions 56 to 58 | `c9c8b23`, `ea2063d` (dev at `e637b5f`) | `b31335e` |

## What changed

- In rdc-usb-core's `candidate/xhci98`: `xhci_init.c`'s two stalls, `xhci_pci.c`'s two and `xhci_quirkctl.c`'s one call `RdcuSvcStall`; `XhciRead32` and `XhciWrite32` call `RdcuSvcRegRead32` and `RdcuSvcRegWrite32` on the BAR's mapping; the start epoch is an `RDCU_U32` advanced by `RdcuSvcAtomicAdd(+1)`. The values, bounds and order are the same (record 0030, section 6). The controller lock and the test build's live channel are its questions 57 and 58, not built.
- Here, `src/wdm/rdcu_hcd_svc.c` gives `RdcuSvcStall` (the kit's `KeStallExecutionProcessor`) and `RdcuSvcRegRead32` and `RdcuSvcRegWrite32` as functions over the kit's `READ_REGISTER_ULONG` and `WRITE_REGISTER_ULONG` (`RDCU_REG_INLINE` not defined), one region of the arrival check widened; `src/wdm/core.commit` pins `e72cae7`.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (121 files; 21 regions, 14 of them adaptations) and its self-test (56 checks); `ranges.py check` (9 sources, 254 ranges, 410 edits) | 0 differences, 0 failures |
| `find_citations.py` over the changed core files | 0 citations |
| `xhci_quirkctl.c` compiled alone, four variants | no warning |
| rdc-usb-core's host suites (41 runs, `test_cmd` 725 checks) | "Host tests PASSED" |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED |
| This repository's `arrival.py check` and `--self-test` | 0 differences (299 regions); 0 failures |
| `scripts\build.ps1`: the checks' self-tests (170 cases), the text check (585 files), the settings check (128 settings), each folder's build, the import check (16 binaries) | pass; `src/nt` and `src/vxd` built at their own pin (rdc-usb-core `b3b7c8e`), which a single core checkout cannot serve beside `src/wdm`'s |
| `tests\run-host-tests.ps1 -CoreDir` | 24 passed |
| The four images' imports | the same as before the step, all four |

## The images

| Image | Before | The nine calls |
|---|---|---|
| x86 release | 504,284 | 504,364 |
| x86 qemu | 600,174 | 600,286 |
| amd64 release | 559,616 | 559,616 |
| amd64 qemu | 1,089,024 | 1,089,024 |

Warning line counts unchanged (289, 291, 0, 8).

## The guest reading

The test build: `x86\rdcuxhci.sys` SHA-256 `3a10a59f59f76871bb7fb0b60c7771866dd80e8d18b5771ca8692f87bc596ad2`, 600,286 bytes; `rdcuxhci.inf` `d3be5463c21afa1420e91eab8a6aa43af0624a0c09874ee984ffb90e97cb38d1`. Windows 98 SE on the machine and with the method of `executor-move-transfer-path.md`, on a qcow2 overlay of its base, which was only read; a new 64 MiB file of random bytes on the medium.

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys` |
| The driver loads | `RDCUXHCI.SYS` 600,286 bytes; "init complete", the No Op self-test matched; the controller and root hub problem 0 |
| Keyboard, mouse | token `K628417` arrived; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass; high speed in the trace |
| 64 MiB both ways | to the stick and back, `fc /b` pass |
| Injected failure | `controller reset requested`, `qemu inject: fired=011C0004`, the self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K390572`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | no wizard; token `K815063`, the mouse, 1 MiB pass |
| Removal and Refresh | removed with no restart asked; the release down to the BAR, staging's counters 0, every DMA block freed; Refresh: the devices again; token `K207396`, the mouse, 1 MiB pass |
| Unplug during a write | "Error Reading Disk in Drive F:", then "Disk Write Error"; the stick's PDO's remove request came before the desktop returned, about 2 min 14 s after the unplug (the trace has no times); the copy ended and the desktop came back; the replug enumerated, 1 MiB pass |
| Read back on the host | `RAND1` to `RAND5` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes |
| Trace | 653 and 989 lines, as in the reading before; no failure, refusal or time-out line with a counter other than zero; no `quirk` line |
| Reading | about 71 min |

Issue 0002 was not seen in this single reading.

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; any system twice; the release flavour on a guest.
- The paths the changed stalls serve that the machine does not take: the AMD halt delay (no listed quirk on QEMU's controller), the stall form of `XhciDelayMs` (the in-place recovery's deferred run), the ASMedia write.
