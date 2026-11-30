# The xHCI core's controller lock and live channel through the contract, and its types without the kit

What was run and read for rdc-usb-core's last direct calls of the operating system in the arrived xHCI candidate (its design record 0030, section 8: the controller lock and the test build's live trace channel) and for its types header without the kit (its record 0031). The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-direct-calls.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-4`) | This repository (branch `wt/move-4`) |
|---|---|---|
| Record 0030, section 8 (design) | `a502916` | - |
| The controller lock and the live channel | `982829e` | `215ac95` |
| Record 0031 (design), question 59 | `236947d` | - |
| `xhci_compat.h` without the kit; RDCUQUAL's build with it | `b876217`, `0e3242e` | `2f0ee02`, this record |
| `KIRQL` guarded by the kit's `ntdef.h`; question 59 decided | `847dade` | the pin; the four images rebuilt, sizes and imports as above |

## What changed

- **The controller lock** (record 0030, section 8). The core's `XhciControllerLockAcquire` and `XhciControllerLockRelease` take the contract's lock, `RdcuSvcCtlLock` and `RdcuSvcCtlUnlock`, keeping its token in the core's state; the callers' `KIRQL` is a placeholder written 0, which none of them uses but to release. Here, `rdcu_hcd_svc.c` gives the two services on the controller's spin lock, the acquire's IRQL as the token, so each release returns to the IRQL its acquire found, as before.
- **The live channel** (record 0030, section 8). The core keeps the line builder; its port 0xE9 machinery and debugger print are here now, in `rdcu_hcd_log.c` under `XHCI_DBG_TRACE`, behind `HcdDbgEmit` and `HcdDbgContext`, carried from xHCI98's `src/xhci_dbg.c` as it arrived in the core (one region of the arrival check, its source named; `docs/legal-provenance.md`).
- **The types** (record 0031). The core's `xhci_compat.h` includes no operating-system header; here `rdcu_hcd.h` includes `<ntddk.h>` itself first, with the two lines undoing the kit's pool macros that the core's header carried (one region), and `scripts\build-wdm.ps1` and the programs' stage (`scripts\build-programs.psm1`, which the host suites and the installer's and tree's builds use) stage rdc-usb-core's `src/include/rdcutypes.h` beside its files, the driver's build holding it to the pin as it holds `rdcuhost.h`.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (121 files; 31 regions, 24 of them adaptations), `ranges.py check` | 0 differences, 0 failures, after each step |
| `find_citations.py` over the changed core files | 0 citations |
| rdc-usb-core: every `xhci_*.c` of the candidate compiled alone with MSVC 6.0 at `/W3 /WX` with no kit header, as a host unit and with the qemu flavour's defines (after record 0031) | no warning |
| rdc-usb-core's host suites (41 runs; `test_cmd` 725 checks, `test_dbg` 35,573) | "Host tests PASSED", after each step |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED (after each step's last commit) |
| This repository's `arrival.py check` and `--self-test` | 0 differences (304 regions); 0 failures |
| `scripts\build.ps1`: the checks' self-tests (170 cases), the text check (611 files), the settings check (128 settings), each folder's build with the packages, the import check (20 binaries) | pass; `src/nt` and `src/vxd` built at their own pin (rdc-usb-core `18a3075`) |
| `tests\run-host-tests.ps1 -CoreDir` | 26 passed |
| The four images' imports | the same as before the steps, all four |

## The images

| Image | Dev (`4d76b86`) | The lock and the channel | Without the kit |
|---|---|---|---|
| x86 release | 504,364 | 504,700 | 504,860 |
| x86 qemu | 600,286 | 600,734 | 600,894 |
| amd64 release | 559,616 | 559,104 | 559,104 |
| amd64 qemu | 1,089,024 | 1,090,048 | 1,090,560 |

Warning line counts unchanged (289, 291, 0, 8). The first column is the development branch's pin as built in `executor-move-direct-calls.md`; the development branch took in other work since, so the step's own share of each difference is not read apart. Without the kit, the candidate's files take the core's own list operations (`xhci_list.h`, `static` functions) where they took the kit's.

## The guest reading

The test build of the controller lock and the live channel: `x86\rdcuxhci.sys` SHA-256 `e45cd98d1bf8f3d1a8e215bbb61346a08bc0c2d8bea797a8293b843979dc662d`, 600,734 bytes; `rdcuxhci.inf` `d3be5463c21afa1420e91eab8a6aa43af0624a0c09874ee984ffb90e97cb38d1`. Windows 98 SE on the machine and with the method of `executor-move-transfer-path.md`, on a qcow2 overlay of its base, which was only read; a new 64 MiB file of random bytes on the medium. Record 0031's images were not read on a guest: that step changes where the candidate's names come from and no behaviour (its record, section 5).

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys` |
| The driver loads | `RDCUXHCI.SYS` 600,734 bytes; "init complete", the No Op self-test matched; the controller and root hub problem 0 |
| Keyboard, mouse | token `K878671` arrived; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass; high speed in the trace |
| 64 MiB both ways | to the stick and back, `fc /b` pass |
| Injected failure | `controller reset requested`, `qemu inject: fired=011C0004`, the self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K834548`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | no wizard; token `K247537`, the mouse, 1 MiB pass |
| Removal and Refresh | removed with no restart asked; the release down to the BAR, staging's counters 0, every DMA block freed, the trace of it the same as the reading before; Refresh: the devices again; token `K870897`, the mouse, 1 MiB pass |
| Unplug during a write | "Disk Write Error"; then issue 0002: the stick's PDO never asked to remove, the desktop not back in 11 min 47 s, the USB mouse still served; a replug enumerated by the driver, but Windows did not ask the root hub's relations again; the guest stopped from the host, a memory capture taken first |
| Read back on the host | `RAND1` to `RAND4` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes; `RAND5` not written |
| Trace | 653 lines in the second start, as in the reading before; 920 in the third, cut short by the hang, its lines up to the unplug the reading before's with the counter dumps in another order; every line through `HcdDbgEmit`; no failure, refusal or time-out line with a counter other than zero; no `quirk` line |
| Reading | about 75 min |

Issue 0002 was seen in this single reading (`docs/issues/0002-w98se-hang-after-unplug-during-write.md`, where it is entered). It was seen before the executor move and has no reading tying it to either step.

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; any system twice; the release flavour on a guest; record 0031's images on any guest.
