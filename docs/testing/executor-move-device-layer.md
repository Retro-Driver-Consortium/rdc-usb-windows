# The executor's move, third step continued: the transfer's fill and the device layer

What was run and read for the third part of the third step of the move of xHCI98's controller engine out of `src/wdm` into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-executor-move.md`, sections 12 to 14): the transfer record's fields filled from the contract's transfer it carries, then the device layer, the functions of `rdcu_hcd_dev.c`, moved into rdc-usb-core's `candidate/xhci98/xhci_devev.c` with selective suspend's two reaches behind its edge, `xhci_suspedge.c`. The guest readings are emulator readings, in QEMU, each single. Nothing here was read on a real machine. The part before is `executor-move-records.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-2`) | This repository (branch `wt/move-2`) |
|---|---|---|
| Before | `bab8f28` (`dev` merged in after the fields left for the lists) | `b724be4` (that part recorded), `12ed44e` (`dev` merged in) |
| `Client` in the transfer record | `c92667d` | `c550b8b` |
| The transfer's fill | unchanged, `c92667d` | `89fbc6c` |
| The device layer | `dff40fb` | `e3dfe4e` |
| Its provenance rows | `597d79c` | `f8922a5` (the pin only) |
| `dev` merged in | - | `2e159cd` (`src/wdm/core.commit` kept at `597d79c`, a descendant of the `8988115` that `dev` pins) |

Each commit here that moves the pin sets `src/wdm/core.commit` to the rdc-usb-core commit of its step. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## What moved

- **`Client` in the transfer record.** `HCD_XFER` carries, while it is claimed, a pointer `Client` to the contract's `RDCU_XFER`, which the record's host part holds (`HCD_XFER_HOST.Xfer`); so no transfer allocates. `HcdIoPipeInitCount` sets each transfer's `Context` (the host part, at this step) and a free record's `Client` to NULL; `hcdTakeRecord` and `hcdRecordRelease` set `Client` at a claim and at a hand-over to a waiting IRP and clear it at a free. Nothing read the transfer yet. Its checks as the next step's: rdc-usb-core's ranges 0 failures and comparison 0 differences, its files compiled alone with no warning, its host suites passing; here the check 0 differences (220 regions, 3 added and 2 changed), the self-tests 0 failures, the four images built with their imports as before, the text, settings and import checks passing. Its images' sizes were not kept apart from the fill's.
- **The transfer's fill.** `hcdFill`'s host part, `hcdXferOfRequest`, fills the contract's `RDCU_XFER` that the claimed record holds in `Client` from the URB's request: the pipe, the buffer and its length, the direction, `RDCU_XFER_SHORT_OK` for a short IN the client allows, the SETUP bytes and the isochronous start policy, after holding the URB's function to its pipe's type as `hcdFill` did. `hcdFill` then sets the engine's fields (`Control`, `Isoch`, `In`, `Asap`, `ShortOk`, `Setup`, `Length`) from the transfer and the pipe's type. The MDL, staging and map branches are as they were. No function moved; rdc-usb-core did not change.
- **The device layer.** The functions of `rdcu_hcd_dev.c` (xHCI98's `hcd_dev.c`, seven ranges) are `xhci_devev.c`, taking the core's state `XHCI_CORE`: the engine's call-outs `XhciSlot*` and `XhciRootHub*` with the command completions, the slot-fatal marks, the Transfer Event's routing, the stream trace, soft retry's replay, the stop's settle, the save gate, the invalidation and the root port marks. `xhci_devev.h`, written new, declares the functions this host calls (`HcdDevRetryReplay`, `HcdTraceLocked`, `HcdTrace`, `HcdTraceCapture`, `HcdDevStopSettle`) and the interim seam's calls to this host. Selective suspend's two reaches go through its edge (note, section 14.3): `xhci_suspedge.h` declares `XhciSuspEdgeNotification` and `XhciSuspEdgeStopSeen` under the switch `XHCI_SUSP` and makes each an empty expression without it; `xhci_suspedge.c`, built only with the switch, holds the Device Notification Event's hook and the Stop Endpoint test (two ranges). `HCD_DEV_FROZEN` is in `xhci_rec.h`. What stays here: `hcdSysUnitsNow` (the system time in the notes' units; no contract service gives one) and `HcdPipeWaiting`, whether requests wait for a pipe's record, this host's part of the save gate's `hcdPipeSaveBusy`. This driver builds the edge: `src/wdm/sources` defines `XHCI_SUSP` for both flavours.

## The checks, after each step

| Check | The transfer's fill | The device layer |
|---|---|---|
| rdc-usb-core `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 failures (unchanged) | 0 failures (7 sources, 186 ranges, 219 edits; 2 new files) |
| rdc-usb-core `strip_compare.py` (121 files, 619,324 code tokens) | 0 differences | 0 differences |
| `find_citations.py` over the files the step changed | 0 citations | 0 citations |
| The moved and including core files compiled alone (`xhci_devev.c`, `xhci_suspedge.c`, `xhci_core.c`, `xhci_reset.c`), MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST` with rdc-usb-core's `src/include`, with `XHCI_SUSP` plain, with `DBG=1` and `XHCI_DBG_LIVE`, and with `XHCI_FLAVOUR_QEMU`, and a fourth time without `XHCI_SUSP` | - | no warning, no error |
| rdc-usb-core's host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1) | - | "Host tests PASSED", 41 suite runs |
| This repository's `arrival.py check` | 0 differences (225 regions, 5 of them this step's) | 0 differences (239 regions: 18 added, 1 changed, 4 gone; 51 line rules, one of them new) |
| Its field-path rule (`field_moves`): entries, fields, sites | 11, 232, 3,374 | 11, 232, 3,284 (the pins of `hcd_dev.c` gone) |
| Its record rule (`record_moves`): entries, fields, sites | 2, 2, 21 | 2, 2, 21 (the one site of `hcd_dev.c` now in `HcdPipeWaiting`) |
| `arrival.py --self-test` | 0 failures | 0 failures |
| The four images, `scripts\build-wdm.ps1` with the core's worktree | built | built; warning line counts unchanged |
| Each image's imports, by `scripts\check-imports.ps1 -Report`, against the images built before the state step | the same | the same |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass, 14 binaries each | pass, 14 binaries each |
| `scripts\check-text.ps1` | pass (517 files) | pass (517 files) |
| `scripts\check-settings.ps1 -CoreDir` | pass, 113 settings | pass, 113 settings |

At the provenance rows' pin (`f8922a5`) the check was 0 differences and the four images built, each of the size it had at the device layer's step. After `dev` was merged in (`2e159cd`): the check 0 differences, the self-tests 0 failures, the four images of the same sizes, the imports the same, `check-text.ps1` pass (547 files), `check-settings.ps1` pass (117 settings), the import checks pass, and this repository's host suites (`tests\run-host-tests.ps1 -CoreDir` with the core's `candidate\xhci98`) 22 passed. Read again at the tip for this record: `ranges.py` 0 failures, `strip_compare.py` 0 differences, `arrival.py check` 0 differences, the self-tests 0 failures.

The kits were MSVC 6.0, the Windows 2000 DDK and WDK 7.1 from their copies outside the repositories.

## The images

Bytes, and the code section's virtual size:

| Image | Before | The transfer's fill | The device layer |
|---|---|---|---|
| x86 release | 440,828; 387,182 | 441,068; 387,410 | 440,956; 387,228 |
| x86 qemu | 536,350; 474,120 | 536,590; 474,344 | 536,446; 474,160 |
| amd64 release | 502,272; 468,754 | 502,784; 469,074 | 502,272; 468,850 |
| amd64 qemu | 994,304; 949,860 | 994,816; 950,612 | 994,816; 950,372 |

Why: with `Client` and the fill, the transfer is written first and the record's fields from it after, where the record's fields were written from the URB (224 to 752 bytes of code larger than before, the two steps together). The device layer's step makes the code 182 to 240 bytes smaller than at the fill: the same functions compiled in the core's files against the core's state, the callers of the stream trace, the replay and the stop's settle passing that state. The amd64 `.pdata` grew by 12 bytes (release) and 36 (test build) at that step, the edge's functions. The sizes were read; the instructions were not compared one by one.

## What changed in behaviour, and what did not

- **The fill.** Each field of the record has the value the request gave it before; the transfer is written in between. No order or lock changed.
- **The device layer.** The same functions, compiled in the core's files, with the same locks; the three command events and the EP0 event set through `RdcuSvcEventSet`; the Device Notification Event and the Stop Endpoint's evidence through the edge, which this driver builds, so selective suspend is as before.

## The guest readings

The test build (`qemu`) of the device layer's step: `x86\rdcuxhci.sys` SHA-256 `0e05ce842560318bd2f2ca1ebc76e1eba7509c8373a18e75ebad8acf3672a25c`, 536,446 bytes; `amd64\rdcuxhci.sys` as signed in the package with a throwaway certificate `360cf2e940e535e0759d8f2d8538e9f32f5a44d8f4f77d18670275234b411216`, 996,280 bytes. QEMU 11.1.0, TCG, the host's processors busy with other guests. Each guest ran on a qcow2 overlay of its base, which was only read. The scripts are those of `executor-move-io-fields.md`, "The guest readings". The transfer's fill was not read on a guest by itself.

| Item | Windows 2000 SP4 (profile `2000`) | Windows 7 SP1 x64 (profile `764`) |
|---|---|---|
| Install | `havedisk` exit 0 | `rdcudev update` exit 0 |
| Keyboard | token `K516425` arrived | `K431042` (the second try) |
| Mouse, tablet | active each; 639 and 620 pixels changed | active each; 325 pixels changed, the tablet's screen changed |
| Stick at SuperSpeed, 1 MiB and 64 MiB both ways | pass | pass |
| Unplug 3 s into the 256 MiB copy | the copy ended exit 1; after the replug the drive back in 5 s, `RAND4.BIN` pass | the same |
| Injected failure | the trace's reset, `fired=011C0004`, the slots invalidated; the stick there at once, `RAND3.BIN` pass and `BIG1.BIN` read again pass (issue 0001 did not occur in this reading) | the same, pass |
| Stick at High Speed after the restart | 1 MiB and 64 MiB pass | the same |
| Read back on the host after the switch-off | `RAND1` to `RAND4`, `BIG1` and `BIG3` SHA-256 equal to their sources'; `BIG2.BIN` (the cancelled copy) 200,343,552 bytes | the same; `BIG2.BIN` 0 bytes |
| Trace (port 0xE9) | 217, 988 and 399 lines over the three starts | 234, 1,013 and 419 lines |
| Uninstall | `uninstall` and `rescan` exit 0 | the same |
| Run | 1,166 s | 1,658 s |

Windows 98 SE: xHCI98's `vm/t26/win98-clean.qcow2`, the machine of `tests/guests/rdcu-9x/README.md` (four USB 2.0 ports, no SuperSpeed port), its CD read-only, driven by hand with `vm9x.py` and the guest batch files of `executor-move-io-fields.md`, each screen read from its screendump; a 64 MiB file of random bytes on the medium.

| Item | Windows 98 SE |
|---|---|
| Install | the Add New Hardware wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys`; the first Run after the wizard did not open and was sent again |
| The driver loads, the controller and root hub start | `RDCUXHCI.SYS` 536,446 bytes; the controller's and the root hub's devnodes problem 0 |
| Keyboard | the HID wizard with the CD; token `K604218` typed with the USB keyboard arrived |
| Mouse | the HID wizard; `info mice` named the USB mouse active; the pointer moved |
| Stick at High Speed | the storage wizard; drive F:; 1 MiB written and compared, the stick's own file compared: pass |
| 64 MiB both ways | to the stick `fc /b` pass; back to `C:` pass |
| Injected failure | the trigger under `HKLM\System\CurrentControlSet\Services\RdcUsb` (`regedit /s`); the trace: `controller reset requested`, `qemu inject: fired=011C0004`, the No Op self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass (`RAND3.BIN`), a keyboard token (`K731590`), the mouse, every USB devnode problem 0; the key removed |
| Shut down and cold start | the devices again with no wizard; token `K258063`, the mouse, 1 MiB pass (`RAND2.BIN`) |
| Removal and Refresh | Device Manager: the controller removed with no restart asked (the trace: the root hub detached, the stop, the thread gone, the release down to the BAR, no DMA block left); Refresh offered the controller's wizard, which took the INF from `INF\OTHER` with no CD, then the storage and both HID wizards again (the CD for `hidclass.sys`); after, token `K419372`, the mouse, 1 MiB pass (`RAND4.BIN`), every USB devnode problem 0 |
| Unplug during a write | the stick unplugged 12 s into the long copy (four times the 64 MiB file): the port change, the root hub's relations, the stick's PDO's remove request; "Error Reading Disk in Drive F:", then "Disk Write Error" after each dismissal, until after about twenty the copy ended ("Invalid unit") and the desktop was back. At the replug the stick was configured again and 1 MiB passed (`RAND5.BIN`). Issue 0002's hang did not occur in this reading |
| Read back on the host after the shut down | `RAND1` to `RAND5` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes |
| Trace | 653 and 988 lines over the two starts after the install; no line naming a failure, refusal or time-out with a counter other than zero |
| Reading | about 55 min |

The disk images of the three runs were deleted when the runs ended; their logs, screens and results are kept outside the repository.

## Not read

- Each system a second time; the release flavour on a guest; Windows 98 SE at SuperSpeed (its machine has no USB 3 port).
- A build without `XHCI_SUSP` as a driver: only its compile, alone, as a host unit.
- Selective suspend's paths through the edge: no guest device here is suspended selectively in these scripts.
- The readings show that the images load, serve devices, copy 64 MiB both ways and recover from one injected failure as before; they do not show that every moved path was taken.
