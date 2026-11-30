# The xHCI transfer layer's split: slices 2 to 8, the isochronous path, the fill, staging's copies, the claim and start, the completion pass, the PDO's cancel and waits, staging's open and close

What was run and read for rdc-usb-core's design record 0047, slices 2 and 3, on this host (the plan's slice 1 is `executor-move-xfer-request.md`):
- Slice 2: the isochronous admission, fill, publication and completion made the core's, on the contract's transfer.
- Slice 3: the core's part of a record's fill.

The guest readings are emulator readings, in QEMU; each slice was read once with its build, and slice 2's audio failure was read again with the development build. Nothing here was read on a real machine.

## The commits

| Step | rdc-usb-core (branch `wt/move-4c`) | This repository (branch `wt/move-4c`) |
|---|---|---|
| Before | `66f34e9` | `d7b1b92` |
| Slice 2 | `87c0829` | `6465e2b` |
| `dev` merged in | `fc9047d` (dev `c14f4fa`: record 0048, steps 0 and 1) | `fd9b6c6` (dev `e73ca76`), `cf71948` (dev `1fe6fbf`, `wt/xstep01`), pinning `fc9047d` |
| Slice 3 | `416d577` | `be10035` |
| The records | `3ee4912` | this record and the note's section 15 |

## What changed here

- **Slice 2.**
  - `hcdXferOfRequest` writes an isochronous request's packets into the transfer: each offset into the record's host part's list of the contract's packets, the count, the start frame, and the list of exact USBD statuses named by the transfer's `Core[HCD_XFER_ISO_USBD]` (rdc-usb-core's question 300). A count past the list's 128 entries is kept, so the core's admission refuses it as before.
  - `hcdFill` calls the core's `hcdIsoAdmit` and reads the staged share's start from the transfer.
  - `hcdXferEnding` writes the URB from the transfer and the status list: each packet's `Length` (the bytes for IN, 0 for OUT) and exact `Status`, `ErrorCount` (the packets not a success, a data underrun already stored as success), and `StartFrame` (an ASAP request's chosen frame).
  - `hcdStageCopyOut` reads the offsets and the count from the transfer.
  - Each record of an isochronous pipe has its two lists in its host part, allocated with the pipe (`HCD_ISO_PIPE_BYTES`, `HCD_ISO_LISTS`, `rdcu_hcd_cfg.c`).
- **Slice 3.**
  - `hcdFill` calls the core's `hcdIoFillReset` for the staging, wide and refill state.
  - It calls `hcdIoFill` once `hcdXferOfRequest` has written the transfer.
  - It calls `hcdIoFillStaged` for a staged request's bounds, dropping its MDL on a refusal.
  - `HCD_XFER_HOST.LengthOut`, where the URB's `TransferBufferLength` is written, stays (question 400).

## The checks

| Check | Slice 2 | Slice 3 |
|---|---|---|
| rdc-usb-core `strip_compare.py`; `ranges.py check` on `hcd-ranges.json` | 0 differences; 0 failures | the same |
| `find_citations.py` over `xhci_xferio.c` and `xhci_xferio.h` | 0 | 0 |
| Every candidate `xhci_*.c` compiled alone at `/W3 /WX /Za` (MSVC 6.0): host unit with and without `XHCI_SUSP`, and the test build's and debug build's defines | no warning | no warning |
| rdc-usb-core's candidate host suites (`run-host-tests.cmd`) | passed, 2,338 checks | passed |
| rdc-usb-core `scripts/test-usb.ps1 -Rebuild` (MSVC 6.0 and Open Watcom 2) | 58 programs each, every one exit 0 | 61 programs each, every one exit 0 |
| The slice's host test | `test_xhci_iso` 0 failures; ten mutants each caught on both compilers | `test_xhci_fill` 0 failures; ten mutants each caught on both compilers |
| This repository's `arrival.py check --core` at the pin, and `--self-test` | 0 differences (420 regions); 0 failures | 0 differences (542 regions, `dev`'s included); 0 failures |
| The four images, `scripts\build-wdm.ps1` | built; warning lines as before | built; warning lines as before |
| Each image's imports, release and qemu (`check-imports.ps1 -Report`), against the images of the development branch at the same base | the same | the same |
| The import check of both flavours; the text and settings checks | pass | pass |
| This repository's host suites | 33 passed | 34 passed (`dev`'s added one) |

`test_xhci_iso`'s mutants: the last packet's length off by one; a client's packet length kept; a data underrun not stored as success in the USBD list; the contract's status kept in place of the USBD one; an ASAP start not written; the gap's time not from the host; an OUT packet's bytes reported; the pipe's bound dropped; an explicit start ignored; the order check dropped. `test_xhci_fill`'s: `StageMapFails` not cleared; `wLength` dropped; the short-IN flag inverted; ASAP regardless of the policy; the SG header not cleared; an admission's refusal ignored; a refused control stage's address kept; the share's start not set; a share refusal not counted; the slab bound off by one.

## The images

| Image | Development branch at the base | Slice 2 | Slice 3 (with `dev` merged) |
|---|---|---|---|
| x86 release | 512,002 | 512,413 | 512,525 |
| x86 qemu | 608,244 | 608,687 | 608,799 |
| amd64 release | 566,784 | 566,784 | 566,784 |
| amd64 qemu | 1,103,872 | 1,104,896 | 1,104,896 |

## The guest readings

Windows 98 SE in QEMU with the method of `executor-move-dma-retention.md`, each reading on a new qcow2 overlay of its base, which was only read.

**Slice 2:** `x86\rdcuxhci.sys` SHA-256 `841809947905c3fceb0d9f48197edc6ff5f86d41d280622b69acba4518ddc6d6`, 608,687 bytes. QEMU's `usb-audio` was added on the fourth root port, its output captured to a file. The reading took about 60 minutes over seven starts.

| Item | Windows 98 SE |
|---|---|
| Install, the driver loads | passed: "init complete", the No Op self-test matched, problem 0 |
| Keyboard, mouse, stick at High Speed | tokens arrived, the pointer moved; 1 MiB written and compared |
| Isochronous audio | "USB Audio Device" installed from the CD, working properly. Each play after a restart: one URB of 10 packets ASAP, published as 10 TRBs; a Ring Underrun event; a reset pipe answered as an invalid handle; an abort and a reset; then "A fatal exception 00 has occurred at 0028:FF0F03B4 in VXD USBAUDIO(01) + 00002ED4", three times in three. 10 ms of sound captured. No refusal or error counter other than zero |
| The same with the development build (SHA-256 `240076ba7ca710a7d2941407c299862305c9782860ded595b05ddf24437ad627`) | the same trace and the same fault at the same offset and address. With the audio device plugged on its own, a hang at its start in two of three starts. So the failure is not this slice's: issue 0019 (branch `wt/isoissue`) |
| Removal and Refresh | passed; every block freed; the devices found again |
| Shut down, read back | passed |

**Slice 3:** `x86\rdcuxhci.sys` SHA-256 `d56cc9037a5d8575f6b83bfe80910f32f4b68cb779b4ac8b2abe1d81544a99ba`, 608,799 bytes. The reading took about 45 minutes over three starts.

| Item | Windows 98 SE |
|---|---|
| Install, the driver loads | passed: "init complete", the No Op self-test matched, problem 0 on the controller and the root hub |
| Keyboard, mouse | token `K959044`; the pointer moved |
| Stick at High Speed | 1 MiB written and compared |
| 16 MiB both ways | compared with `fc /b`, both ways, and once more after the Refresh |
| Removal and Refresh | removed with no restart asked; "made, freed, kept, left" 2 blocks of 0x66 pages made and freed, 0 kept; the devices found again; 1 MiB, token `K169926` |
| Unplug during a write | the system hung, as issue 0002 records; the stick's removal never reached the root hub's PDO |
| Cold start, shut down | the devices with no wizard, token `K450583`, 1 MiB; shut down in 5 s with "quiesce: halted" |
| Read back on the host | `W1.BIN` to `W3.BIN` equal to their source |
| Trace | 938 and 440 lines; no failure, refusal or time-out counter other than zero |

## Slices 4 and 5

| Step | rdc-usb-core (branch `wt/move-4c`) | This repository (branch `wt/move-4c`) |
|---|---|---|
| `dev` merged in | `c4734fa` (dev `76d3c8e`) | `c089104` (dev `7a2d225`) |
| Slice 4 | `75d96f4` | `eeb967b` |
| Slice 5 | `3c346e7` | `7fb93a0` |

- **Slice 4.** `RdcuSvcXbufMap` and `RdcuSvcXbufUnmap` are defined in `rdcu_hcd_stage.c`; the copies (`hcdStageMove`, `hcdStageCopy`, `hcdStageCopyOut`) are the core's.
  - The host part is found from the record's own transfer.
  - A buffer's own system address is given as is: its TransferBuffer when there is no MDL (the record's `SysVa` case), or its MDL's system address. Any other buffer is mapped through a free window MDL over its MDL.
  - `RDCU_E_BUSY` is returned when no window is free or the map fails.
  - A window map is counted and resets the retry's period.
  - The test build's checks are made there: the detached record, the direct address, the injected map failures, the probe and the window-98 switch.
  - Each busy window's address is kept for its give-back (`HCD_CONTROLLER.StageWinVa`).
  - The x86 string-move routine stays in the file, unused (question 401).
- **Slice 5.** `hcdTakeRecord` calls the core's `XhciXferClaimLocked` under the controller lock that `HcdIoSubmit` and `hcdWaitingStart` hold across their checks of the pipe, and gives the record its IRP and transfer in the same hold. `hcdGo` arms the cancel routine and calls `XhciXferStart`.

| Check | Slice 4 | Slice 5 |
|---|---|---|
| rdc-usb-core `strip_compare.py`; `ranges.py check` on `hcd-ranges.json`; citations | 0; 0 failures; 0 | the same |
| Every candidate file compiled alone, three ways (MSVC 6.0) | no warning | no warning |
| Candidate host suites; `test-usb.ps1 -Rebuild` (MSVC 6.0 and Open Watcom 2) | passed; 65 programs each, every one exit 0 | passed; 66 programs each, every one exit 0 |
| The slice's host test | `test_xhci_stagecopy` 0 failures; ten mutants each caught on both compilers | `test_xhci_claim` 0 failures; ten mutants each caught on both compilers |
| This repository's `arrival.py check --core` at the pin; `--self-test` | 0 differences (550 regions); 0 failures | 0 differences (548 regions); 0 failures |
| The four images; warning lines | built; as before (295, 297, 0, 8) | built; as before |
| Imports, release and qemu, against the development branch's images at `7a2d225` with rdc-usb-core `416d577` | the same | the same |
| The import, text and settings checks; host suites | pass; 34 passed | pass; 34 passed |

| Image | `7a2d225` (core `416d577`) | Slice 4 | Slice 5 |
|---|---|---|---|
| x86 release | 512,530 | 512,621 | 512,653 |
| x86 qemu | 608,804 | 608,831 | 608,863 |
| amd64 release | 566,784 | 566,784 | 566,784 |
| amd64 qemu | 1,104,896 | 1,104,896 | 1,104,896 |

**Slice 4's reading** (Windows 98 SE in QEMU, single; `x86\rdcuxhci.sys` SHA-256 `587aeea3d9e62f4498b4620e133b9a6b728d698be3618d0ca894dc954104f642`, about 58 minutes over two starts).

| Item | Seen |
|---|---|
| Defaults | install, the driver loads, token `K565193`, the pointer moved, 1 MiB at High Speed |
| `RdcUsbDmaStaging` 1, `RdcUsbQemuStageFault` 2 (every MDL copy through a window) | effective 1, self-test matched. 1 MiB passed; 16 MiB both ways with `fc /b` passed. Counters: 0x6F9 copies through a TransferBuffer, 0x361 through an MDL's address, 0x361 window maps, 0 map failures, 0 low, 0 detached. DMA: 0x2C blocks made and freed, 0 kept |
| The same with `RdcUsbQemuStageFault` 0x302 (three map failures injected) | 1 MiB and 16 MiB both ways passed, and a cold read of the earlier 16 MiB file. Window maps 0xC2B against 0xC2E MDL copies; window map failures 3 |
| Settings removed | effective 0; 1 MiB, token `K607710` |
| Shutdown, read back | passed; every written file equal to its source |
| Trace | 2,054 lines over four starts; no failure, refusal or time-out counter other than the three injected map failures |

**Slice 5's reading** (Windows 98 SE in QEMU, single; SHA-256 `011976dbec788c1cd22b82e993f6126b08adb4affe3deae950293082dfdaf742`, about 59 minutes over four starts).

| Item | Seen |
|---|---|
| Install, keyboard, mouse, stick | the driver loads; token `K537983`; the pointer moved; 1 MiB at High Speed |
| 16 MiB both ways | compared with `fc /b` |
| Three copies at once (two reads and a write) | all three compared |
| Removal during a copy | the keyboard's and mouse's interrupt pipes aborted with requests outstanding ("transfers cancelled" 1 to 4). Windows did not remove the busy stick and asked for a restart; answered No, then Refresh, token `K735989`, 1 MiB |
| Removal and Refresh, the stick idle | the stop and release in order; 2 blocks made and freed, 0 kept; the devices found again; token `K941121`, 1 MiB |
| Unplug during a write | no hang this time (issue 0002 not seen); the stick's removal came between 1 min 22 s and 2 min 29 s after; no "transfers cancelled" line at the unplug, as in slice 3's reading; the replug found the stick, 1 MiB |
| Cold start, shutdown, read back | passed; every written file equal to its source |
| Trace | 580, 997 and 419 lines; no failure, refusal or time-out counter other than zero |

## Slices 6 to 8

What was run and read for rdc-usb-core's design record 0047, slices 6, 7 and 8, on this host:
- Slice 6: the completion pass made the core's (`XhciXferDonePass`), record 0039's shadow transfer gone.
- Slice 7: the core's parts of a function PDO's cancel, the pipe's wait and the device's departure.
- Slice 8: staging's open, drain, readings and close, its deferred work and the hold's let-go made the core's.

The guest readings are emulator readings, in QEMU, each read once, after slice 8; nothing here was read on a real machine.

| Step | rdc-usb-core (branch `wt/move-4d`) | This repository (branch `wt/move-4d`) |
|---|---|---|
| Before | `89a0caa` (its dev) | `5fefc08` (dev, pinning `9e5fe2a`, whose core folders are `89a0caa`'s) |
| Slice 6 | `7c4d335` | `55cbbc3` |
| Slice 7 | `6b0d5bd` | `21551b9` |
| Slice 8 | `61170e5` | `eb65e18` |
| Both `dev` merged in | `b1b2837` (dev `86e0fd7`, record 0051's step 4) | `c988b42` (dev `59ffb08`), pinning `b1b2837` |

### What changed here

- **Slice 6.** `HcdIoDeferred` and the owed passes of the kept notices' gate call the core's `XhciXferDonePass` inside the gate; the gate itself is unchanged.
  - The pass's calls are defined here: `HcdIoXferEnding` (the usbdx notes, the Bulk-Only machine told, `hcdXferEnding`), `HcdIoRecordReleaseLocked` (the record's hand-over to a waiting IRP, by `hcdRecordRelease`, under the pass's hold of the controller lock) and `HcdIoReleased` (the device's reference returned and the record that went to a waiting IRP launched, by `hcdWaitingLaunch`, which reads the IRP the pass read).
  - `hcdXferDone` is the transfer's `Complete`, set with its `Context` at the claim and at the hand-over (question 402); it finds the controller from the PDO, since the record may be another request's by the time it runs.
  - `hcdPlanChunk` is no longer static (the core's pass calls it for a next chunk until the DMA layer moves); `hcdXferRdcuStatus` went to the core with the pass.
  - `RdcuSvcXferKept` is told the record's own transfer, its `Context` the IRP, the core's shadow gone (its question 303).
- **Slice 7.** `hcdCancelPdoPipe` finds the records whose request is its PDO's by the IRP their transfer names and has the core's `XhciXferMarkLocked` mark each; `HcdIoWaitPipe` is the core's, its three callers in `rdcu_hcd_cfg.c` passing `hc->Core`; `HcdIoDeviceGone` calls the core's `XhciXferDeviceGone` and keeps the class drivers' telemetry; `HcdIoCancelsRunning` answers the core's waits.
- **Slice 8.** `HcdStageOpen` keeps the probe's and the Bulk-Only keep's words and window, then opens staging through the core in three steps around its own objects (`XhciStageOpen`, the test build's probe, `XhciStageOpenPool`, the window MDLs, `XhciStageOpenEnd` given its counts), the source's order kept.
  - `HcdStageDrain` is gone: the core's stop drains (`XhciStageDrain`), and `hcdRelease` calls it for a start that failed before the core's stop.
  - `HcdStageNotes` and `HcdStageClose` keep this host's counts and its window MDLs, Bulk-Only window and probe, called by the core's release after its `XhciStageNotes` and `XhciStageClose`.
  - The DPC runs the core's `XhciStageRun`; `HcdStageHoldLetGo` went to the core, with `HcdStageDpcDone` dropping the DPC's count for it; `HcdStageDpcsInFlight` answers the core's drain; the test build's two switches the open reads are the core's (`xhci_rec.h`).

### The checks

| Check | Slice 6 | Slice 7 | Slice 8 | Merged |
|---|---|---|---|---|
| rdc-usb-core `strip_compare.py`; `ranges.py check` on `hcd-ranges.json` | 0 differences; 0 failures | the same | the same | the same, and `cm-ranges.json` 0 failures |
| `find_citations.py` over the changed candidate files | no citation added | none | no citation added | - |
| Every candidate `xhci_*.c` compiled alone at `/W3 /WX /Za` (MSVC 6.0): host unit, and the test build's and debug build's defines | no warning | no warning | no warning | no warning |
| rdc-usb-core's candidate host suites (`run-host-tests.cmd`) | passed, 2,338 checks | passed | passed | passed, 2,338 checks |
| rdc-usb-core `scripts/test-usb.ps1 -Rebuild` (MSVC 6.0 and Open Watcom 2) | 76 programs each, every one exit 0 | 77 each, every one exit 0 | 78 each, every one exit 0 | 78 each, every one exit 0 |
| The slice's host test | `test_xhci_done` 0 failures; eleven mutants each caught on both compilers, and two of the hold caught by `test_xhci_ctl` | `test_xhci_gone` 0 failures; twelve mutants each caught on both compilers | `test_xhci_stageopen` 0 failures; thirteen mutants each caught on both compilers | - |
| This repository's `arrival.py check --core` at the pin, and `--self-test` | 0 differences (584 regions); 0 failures | 0 differences (585 regions); 0 failures | 0 differences (578 regions); 0 failures | 0 differences (579 regions, 136 files); 0 failures |
| The arrival manifest check (`check-arrival-sha.ps1`), rows refreshed by `refresh-arrival-sha.ps1` | passes (2 rows) | passes (3 rows) | passes (3 rows) | passes (no row to refresh) |
| The four images, `scripts\build-wdm.ps1`; warning lines | built; as before (295, 297, 0, 8) | the same | the same | built; as before |
| Each image's imports, release and qemu (`check-imports.ps1 -Report`), against the development branch's images at the base | the same | the same | the same | the same |
| The import check of both flavours; the text check; this repository's host suites | pass; pass; 35 suites, 0 failures | the same | the same | pass; pass; 37 suites (the development branch's two added), 0 failures |
| The settings check (`check-settings.ps1 -CoreDir`) | fails on `rdcu_hcd_quirk.c` line 62 (a value name read from a table indexed by a variable), exactly as on the development branch at `5fefc08` | the same | the same | the same |

The mutants of `test_xhci_done`: the held record not left; a USBD status mapped to the wrong contract status; the bytes not written; the ending step made before the core's end; the ending step under the lock; the callback under the lock; the copy taken after the release; the containment not copied; the default pipe's park handle not NULL; the host told before the callback; the hand-over ignored. Of the hold (`test_xhci_ctl`): the record not marked held; a record held twice. Of `test_xhci_gone`: the pending mark, the cancel mark and the stop each dropped, the cancel's own status ignored; the waiting requests ignored or asked outside the lock; the cancel routines ignored; the records ignored; the streams not waited for; the drain's answer ignored; the references ignored; the cancel routines ignored at the departure. Of `test_xhci_stageopen`: staging off leaving admission open; a start's word not cleared; the shortfall counted wrong; the free count wrong; a refused table kept (a fault in the test, caught by its exit); admission opened with no window; admission never opened; the drain not closing admission; the retry cancelled outside the staging lock; the owners or the host's routines not waited for; the slabs freed under the staging lock; the table not freed.

### The images

| Image | Development branch at the base | Slice 6 | Slice 7 | Slice 8 | Merged |
|---|---|---|---|---|---|
| x86 release | 515,613 | 515,597 | 515,677 | 515,533 | 515,533 |
| x86 qemu | 611,887 | 611,871 | 611,951 | 611,727 | 611,727 |
| amd64 release | 569,856 | 569,856 | 569,856 | 569,856 | 569,856 |
| amd64 qemu | 1,110,528 | 1,110,528 | 1,110,528 | 1,110,528 | 1,110,528 |

### The guest readings

Each on a new qcow2 overlay of its base, which was only read; the test build of slice 8, `x86\rdcuxhci.sys` SHA-256 `c1f57f6c4915a5034d978f5cee05ab7f830dfbb935f94e987a08f727db6100be`, 611,727 bytes; the merged build's ten images are the slice's under the masked comparison of scripts\compare-sections.py (10 compared, 0 differing), so the readings hold for it.

**Windows 98 SE** (by hand, the method of `executor-move-dma-retention.md`, single; about 59 minutes over three starts).

| Item | Seen |
|---|---|
| Install, the driver loads | the wizard found the controller in `D:\RDCU`, the CD for `usbd.sys`; "init complete", the No Op self-test matched, problem 0 on the controller and the root hub |
| Keyboard, mouse | token `K234229`; the pointer moved |
| Stick at High Speed | 1 MiB written and compared |
| 16 MiB both ways | compared with `fc /b`, both ways, and again after a cold start |
| Three copies at once (two reads and a write) | all three overlapping and compared |
| Removal and Refresh, the stick idle | no restart asked; the stop, "quiesce: halted" and the release in order to the BAR (timers first, as the development branch's release has had since record 0039); 2 blocks of 0x66 pages made and freed, 0 kept; the devices found again, token `K860437`, 1 MiB |
| Cold start, shut down | no wizard, token `K643413`, 1 MiB; both shutdowns "quiesce: halted" |
| Unplug during a write | no hang (issue 0002 not seen); "transfers cancelled" 1 at the unplug, the write outstanding, where slice 5's reading saw none; the stick's removal 2 min 8 s to 2 min 56 s after; the replug found it, token `K362425`, 1 MiB |
| Read back on the host | every written file equal to its source; the cut write's file 0 bytes |
| Trace | 926 and 608 lines over the two starts that log; no failure, refusal or time-out counter other than zero |

**Windows 2000 SP4** (unattended, profile 2000, the method of `executor-move-start-stop.md`, single; 2,320 s).

| Item | Seen |
|---|---|
| Install and the start | "init complete", the No Op self-test matched, problem 0; token `K606805`, the mouse, a SuperSpeed stick's 1 MiB |
| The stop proven, by disable and enable (keyboard and mouse unplugged first) | the stop, "quiesce: halted" and the release in order; "dma.alloc" 2 made, 2 freed, 0 kept; the ledger 0 and 0; one `kept.done=00000000` per release; staging's readings in the log ring, read through `RdcUsbLogDebugView` 1; the next start worked, token `K376104` |
| The refused start (`RdcUsbQemuHciVersion` 0x0090) | `start.refused.step=4`, `start.refused.status=4`, no `kept.done` for it, Code 10, back after remove and rescan |
| The stop not proven (`RdcUsbDmaStaging` 1, `RdcUsbQemuStageFault` 1) | `qemu.stage.unproven=1`, 0x23 blocks (0x276 pages) kept; staging 0 by remove completing with 2 blocks (0x66 pages) kept |
| Read back on the host | RAND1 to RAND7 equal to their sources |
| Trace | 3,416 lines over nine starts, start for start as the reading after slices 4 and 5 (691, 535, 117, 353, 576, 248, 240, 361, 290); the release order, the notes and the non-zero counters the same, the copy timings apart |
