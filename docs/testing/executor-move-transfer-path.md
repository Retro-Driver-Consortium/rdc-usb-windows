# The executor's move, third step ended: the transfer path's pipe engine

What was run and read for the last part of the third step of the move of xHCI98's controller engine out of `src/wdm` into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-executor-move.md`, sections 12 to 14): the pipe engine of `rdcu_hcd_io.c` moved into rdc-usb-core's `candidate/xhci98/xhci_xferio.c` (section 12.7), with selective suspend's third edge entry (section 14.3). The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-completion-staging.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-2`) | This repository (branch `wt/move-2`) |
|---|---|---|
| Before | `d77a5a2` | `bab8f28` |
| The pipe engine, with its provenance rows | `0a20f7f` | `3c245d9` |

## What changed

- **The pipe engine** (note 12.7). A record's start and publication through the transfer engine, the wide entries and refills, a pipe's pause and resume, the cancel marks and the cancelled wait, the retirement onto the done list and the drains of a pipe, a device and the controller at shutdown are `xhci_xferio.c` (nine ranges of xHCI98's `hcd_io.c`), taking the core's state; `xhci_xferio.h`, written new, declares the engine's functions this host calls and the interim seam's calls into this host. The constants of `hcd.h` the engine reads (a refill's waits, `HcdIoXferOf`, the wide entries' count and their TRB scratch) are the core's `xhci_rec.h`.
- **What stays with this host, against note 12.7.** The functions that read a Windows object stay whole, as staging's splits did: the fill from the URB with its MDL and the wide entry's claim (`hcdFill`, `hcdWideClaim`), an isochronous URB's admission, fill, publication and completion, which read its packets, the launch with its cancel routine's arming (`hcdGo`), the PDO's cancel (`HcdIoCancelPdo`), the wait for a pipe and the departing device's wait (`HcdIoWaitPipe`, `HcdIoDeviceGone`), which read the waiting IRPs, the cancel routines' count and the UAS telemetry. The engine calls the isochronous fill and publication and the waiting IRPs' take and refusal through the seam.
- **The seam's new calls.** `HcdXferHasRequest` answers whether a claimed record serves an IRP, where the cancel marks read the record's IRP; `HcdIoWaitTick` waits 1 ms, where the cancelled wait called the kernel's delay. Whether a pipe has waiting IRPs is the device layer's `HcdPipeWaiting`. The record's start is named `hcdIoStart` in the core: `rdcu_hcd_pnp.c` keeps a static `hcdStart` of its own.
- **Selective suspend's departure.** The device drain calls `XhciSuspEdgeDeviceGone`, which with `XHCI_SUSP` calls the suspend unit's `HcdSuspDeviceGone` and without it does nothing. The device layer's and staging's calls of `HcdIoRetired`, `HcdIoRefillFlush` and `HcdIoMapped` are now calls within the core.

## The checks

| Check | The pipe engine |
|---|---|
| rdc-usb-core `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 failures (9 sources, 240 ranges, 389 edits) |
| rdc-usb-core `strip_compare.py` (121 files, 619,324 code tokens) | 0 differences |
| `find_citations.py` over the files the step changed | 0 citations |
| The moved and including core files compiled alone (`xhci_xferio.c`, `xhci_staging.c`, `xhci_devev.c`, `xhci_suspedge.c`, `xhci_core.c`, `xhci_reset.c`), MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST` with rdc-usb-core's `src/include`, with `XHCI_SUSP` plain, DBG with `XHCI_DBG_LIVE`, with `XHCI_FLAVOUR_QEMU`, and without `XHCI_SUSP` | no warning |
| rdc-usb-core's host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1) | "Host tests PASSED", 41 suite runs |
| This repository's `arrival.py check` | 0 differences (364 regions: 102 added, 8 gone, 2 joined with the calls beside them; 53 line rules, one of them new) |
| Its field-path rule (`field_moves`): entries, fields, sites | 11, 232, 3,035 (the pins of `hcd_io.c` lowered with the moved sites; `hcd_enum.c` 172, two sites now inside regions) |
| Its record rule (`record_moves`): entries, fields, sites | 2, 2, 20 |
| `arrival.py --self-test` | 0 failures |
| The four images, `scripts\build-wdm.ps1` with the core's worktree | built; warning line counts unchanged (281, 283, 0, 8) |
| Each image's imports, by `scripts\check-imports.ps1 -Report`, against the images built before the state step | the same |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass, 14 binaries each |
| `scripts\check-text.ps1` | pass (549 files) |
| `scripts\check-settings.ps1 -CoreDir` | pass, 117 settings |
| This repository's host suites, `tests\run-host-tests.ps1 -CoreDir` | 22 passed |

The kits were MSVC 6.0, the Windows 2000 DDK and WDK 7.1 from their copies outside the repositories.

## The images

Bytes, and the code section's virtual size:

| Image | Staging (before) | The pipe engine |
|---|---|---|
| x86 release | 441,148; 387,334 | 441,164; 387,328 |
| x86 qemu | 536,590; 474,212 | 536,606; 474,216 |
| amd64 release | 502,272; 468,883 | 502,272; 468,739 |
| amd64 qemu | 994,816; 950,515 | 994,816; 950,419 |

The same functions compiled in the core's file; the few bytes either way are the seam's calls in place of the reads they replace and the six functions no longer static.

## What changed in behaviour, and what did not

- The same functions with the same locks and in the same order. The cancel marks ask the host whether a record serves an IRP, which reads the same field; the cancelled wait's 1 ms delay is the same kernel call in this host; the device drain reaches the suspend unit through one more call.

## The guest reading

The test build (`qemu`) of this step: `x86\rdcuxhci.sys` SHA-256 `cc4c4b79e1f86db99a0c4f2e9903b4e69d2a18f26a810d956b76f1376dd9cbee`, 536,606 bytes. QEMU, TCG. The guest ran on a qcow2 overlay of its base, which was only read.

Windows 98 SE: xHCI98's `vm/t26/win98-clean.qcow2`, the machine of `tests/guests/rdcu-9x/README.md` (four USB 2.0 ports, no SuperSpeed port), its CD read-only, driven by hand with `vm9x.py` and the guest batch files of `executor-move-io-fields.md`, each screen read from its screendump; a new 64 MiB file of random bytes on the medium.

| Item | Windows 98 SE |
|---|---|
| Install | the Add New Hardware wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys` |
| The driver loads, the controller and root hub start | `RDCUXHCI.SYS` 536,606 bytes; "init complete", the No Op self-test matched; the controller's and the root hub's devnodes problem 0 |
| Keyboard | the HID wizard with the CD; token `K418273` typed with the USB keyboard arrived |
| Mouse | the HID wizard; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | the storage wizard; drive F:; 1 MiB written and compared: pass; the trace and `info usb` at high speed |
| 64 MiB both ways | to the stick `fc /b` pass; back to `C:` pass |
| Injected failure | the trigger by `regedit /s`; the trace: the Host Controller Event, `controller reset requested`, `qemu inject: fired=011C0004`, the No Op self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K650921`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | the devices again with no wizard; token `K937154`, the mouse, 1 MiB pass |
| Removal and Refresh | Device Manager: the controller removed with no restart asked (the trace: the root hub detached, the stop, the thread gone, the release down to the BAR, staging's counters 0, every DMA block freed); Refresh: the controller again, the storage and HID wizards; token `K205886`, the mouse, 1 MiB pass |
| Unplug during a write | the stick unplugged about 18 s into the long copy: the port change, the root hub's relations; "Error Reading Disk in Drive F:" (Enter repeated it), then "Disk Write Error" after each dismissal; the stick's PDO's remove request about 4 min 40 s after the unplug (after the retries); the copy ended and the desktop came back; the replug enumerated and configured, 1 MiB pass |
| Read back on the host after the shut down | `RAND1` to `RAND5` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes |
| Trace | 653 and 988 lines over the two starts after the install, as in staging's reading; no line naming a failure, refusal or time-out with a counter other than zero |
| Reading | about 65 min |

Issue 0002 (a hang at an unplug during a write) was not seen in this single reading. The disk images were deleted when the run ended; its logs, screens and results are kept outside the repository.

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; each system a second time; the release flavour on a guest; Windows 98 SE at SuperSpeed (its machine has no USB 3 port).
- An isochronous device, a wide (two-TD) transfer and a stream pipe: the reading's devices use none of them.
- The reading shows that the images load, serve devices, copy 64 MiB both ways, recover from one injected failure and survive an unplug during a write as before; it does not show that every moved path was taken.
