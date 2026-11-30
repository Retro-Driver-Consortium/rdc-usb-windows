# The executor's move, third step continued: the completion pass and staging

What was run and read for the fourth part of the third step of the move of xHCI98's controller engine out of `src/wdm` into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-executor-move.md`, sections 12 to 14): the completion pass reshaped as the contract's transfer callback (section 12.4), then staging, the functions of `rdcu_hcd_stage.c` that hold no Windows object, moved into rdc-usb-core's `candidate/xhci98/xhci_staging.c` (section 12.5). The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-device-layer.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-2`) | This repository (branch `wt/move-2`) |
|---|---|---|
| Before | `597d79c` | `833bc97` (note 12.4's completion pass written before its code) |
| The completion pass | unchanged, `597d79c` | `cef96c7` |
| Staging, with its provenance rows | `d77a5a2` | `23e7224` |

The commit here that moves the pin sets `src/wdm/core.commit` to the rdc-usb-core commit of its step. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## What changed

- **The completion pass** (note 12.4, shape (b)). The transfer a claimed record carries names its IRP as `Context`, set at both claims (`hcdTakeRecord`, and `hcdRecordRelease`'s hand-over to a waiting IRP) and NULL while the record is free. For each record `HcdIoDeferred` takes off the done list: the transfer gets its end as the core will give it (`Status` mapped from the engine's USBD status by `hcdXferRdcuStatus`, `Actual` the bytes done, `Core[1]` the USBD status itself); the usbdx notes and Bulk-Only's end run where they ran; the host's ending step, `hcdXferEnding`, runs before the release (the URB's length and status read from the transfer, the built MDL's free, the cancel routine's disarm outside the controller lock); under the lock the transfer is copied with its IRP and the park's tokens (`Core[2]` the handle, `Core[3]` the parent, `Core[4]` the containment sampled at the done list's take, `Core[5]` whether the ring had it) before `hcdRecordRelease` can claim the record and its host part for the next request; the host's callback, `hcdXferDone`, is given the copy (the URB and the PDO found from the IRP; the park, the refusal at the next tick or the completion, and the PDO's counts, as before); then the device's reference drops and the next IRP is launched, as before. `hcdLaunch`'s refusal loop is unchanged. No function moved; rdc-usb-core did not change.
- **Staging** (note 12.5). The admission pass and its order, the pool's bookkeeping (slabs, reserves, smalls, the isochronous shares), the copy-out's wait and retry, the test build's hold, and the pipes' and streams' staging are `xhci_staging.c` (eight ranges of xHCI98's `hcd_stage.c`), taking the core's state; staging's constants are `xhci_staging.h`, which declares the layer's functions this host calls and the interim seam's calls into this host. The constants of `hcd.h` staging reads (the USBD statuses this driver sets, a cancelled record's status, staging's states and kinds, a reserve's kinds, the test build's hold switch and states) are the core's `xhci_rec.h`. What stays here: the copies, which map the client's buffer (`hcdStageCopy`), an IN's copy-out, which reads an isochronous URB's packets (`hcdStageCopyOut`), the deferred pass (`hcdStageKick`) and the three deferred routines, the windows and the probe, staging's start and stop; and, written new, the staging lock on this host's spin lock (`HcdStageLock`, `HcdStageUnlock`, as the controller lock's interim form) and the two timers armed from a period (`HcdStageTimerArm`, `HcdStageHoldArm`, `defer_at`'s interim form). The moved code's interlocked operations are the contract's `RdcuSvcAtomicAdd` and `RdcuSvcAtomicXchg`, which `rdcu_hcd_svc.c` now gives.

## The checks, after each step

| Check | The completion pass | Staging |
|---|---|---|
| rdc-usb-core `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 failures (unchanged) | 0 failures (8 sources, 215 ranges, 312 edits) |
| rdc-usb-core `strip_compare.py` (121 files, 619,324 code tokens) | 0 differences | 0 differences |
| `find_citations.py` over the files the step changed | - | 0 citations |
| The moved and including core files compiled alone (`xhci_staging.c`, `xhci_devev.c`, `xhci_core.c`, `xhci_reset.c`), MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST` with rdc-usb-core's `src/include`, with `XHCI_SUSP` plain, with `DBG=1` and `XHCI_DBG_LIVE`, with `XHCI_FLAVOUR_QEMU`, and without `XHCI_SUSP` | - | no warning, no error |
| rdc-usb-core's host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1) | - | "Host tests PASSED" |
| This repository's `arrival.py check` | 0 differences (250 regions: 11 added, 3 changed) | 0 differences (272 regions: 27 added, 1 changed, 10 gone; 52 line rules, one of them new) |
| Its field-path rule (`field_moves`): entries, fields, sites | 11, 232, 3,273 (the transfer record's host part in `hcd_io.c` 45 sites, was 56) | 11, 232, 3,146 (the pins of `hcd_stage.c` lowered with the moved sites) |
| Its record rule (`record_moves`): entries, fields, sites | 2, 2, 21 | 2, 2, 21 |
| `arrival.py --self-test` | 0 failures | 0 failures |
| The four images, `scripts\build-wdm.ps1` with the core's worktree | built; warning line counts unchanged | built, the same sizes at the pin; warning line counts unchanged |
| Each image's imports, by `scripts\check-imports.ps1 -Report`, against the images built before the state step | the same | the same |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass, 14 binaries each | pass, 14 binaries each |
| `scripts\check-text.ps1` | pass (548 files) | pass (548 files) |
| `scripts\check-settings.ps1 -CoreDir` | pass, 117 settings | pass, 117 settings |
| This repository's host suites, `tests\run-host-tests.ps1 -CoreDir` | 22 passed | 22 passed |

The kits were MSVC 6.0, the Windows 2000 DDK and WDK 7.1 from their copies outside the repositories.

## The images

Bytes, and the code section's virtual size:

| Image | The device layer (before) | The completion pass | Staging |
|---|---|---|---|
| x86 release | 440,956; 387,228 | 441,260; 387,458 | 441,148; 387,334 |
| x86 qemu | 536,446; 474,160 | 536,718; 474,390 | 536,590; 474,212 |
| amd64 release | 502,272; 468,850 | 502,784; 469,058 | 502,272; 468,883 |
| amd64 qemu | 994,816; 950,372 | 994,816; 950,692 | 994,816; 950,515 |

Why: the completion pass writes the transfer's end and copies it under the lock (208 to 320 bytes of code larger). Staging's move makes the code 124 to 178 bytes smaller than at the completion pass: the same functions compiled in the core's file against the core's state, the staging lock and the timers' arming called through the seam. The amd64 `.pdata` grew by 60 bytes (test build) and shrank by 12 (release) at staging's step. The sizes were read; the instructions were not compared one by one.

## What changed in behaviour, and what did not

- **The completion pass.** The same steps in the same order but one: the IRP's completion, its park or its refusal, and the PDO's counts run on a copy of the transfer taken under the controller lock before the record's release, where they ran on locals the pass took at the same place. The URB is the argument of the IRP's current stack location and the PDO its `DriverContext[2]`, which `HcdIoSubmit` and `hcdPark` wrote before the claim, as the next IRP's launch already read them. No lock and no order of release changed.
- **Staging.** The same functions, compiled in the core's file, with the same locks: the staging lock through `HcdStageLock` on the same spin lock, the timers through the same `KeSetTimer` with the same periods, the interlocked increments, decrements and exchange through the contract's atomic operations, which this host gives with the same kernel calls.
- **A limit of this host's atomic add.** Windows 98's kernel exports only the interlocked increment, decrement and exchange (the x86 import list), so `RdcuSvcAtomicAdd` is made of single steps: one indivisible step for a delta of one, the only delta the moved code asks, and a run of steps for any other, which the contract's one-step statement does not allow.

## The guest reading

The test build (`qemu`) of staging's step: `x86\rdcuxhci.sys` SHA-256 `987cc474403c8c96ab455f55c0a381a212266524c582094cb106a292bccbf74a`, 536,590 bytes (it carries the completion pass too). QEMU, TCG. The guest ran on a qcow2 overlay of its base, which was only read.

Windows 98 SE: xHCI98's `vm/t26/win98-clean.qcow2`, the machine of `tests/guests/rdcu-9x/README.md` (four USB 2.0 ports, no SuperSpeed port), its CD read-only, driven by hand with `vm9x.py` and the guest batch files of `executor-move-io-fields.md`, each screen read from its screendump; a new 64 MiB file of random bytes on the medium.

| Item | Windows 98 SE |
|---|---|
| Install | the Add New Hardware wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys` |
| The driver loads, the controller and root hub start | `RDCUXHCI.SYS` 536,590 bytes; the controller's and the root hub's devnodes problem 0 |
| Keyboard | the HID wizard with the CD; token `K583027` typed with the USB keyboard arrived |
| Mouse | the HID wizard; `info mice` named the USB mouse active; the pointer moved |
| Stick at High Speed | the storage wizard; drive F:; 1 MiB written and compared, the stick's own file compared: pass |
| 64 MiB both ways | to the stick `fc /b` pass; back to `C:` pass |
| Injected failure | the trigger by `regedit /s`; the trace: `controller reset requested`, `qemu inject: fired=011C0004`, the No Op self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass (`RAND3.BIN`), a keyboard token (`K716249`), the mouse, every USB devnode problem 0; the key removed |
| Shut down and cold start | the devices again with no wizard; token `K290471`, the mouse, 1 MiB pass (`RAND2.BIN`) |
| Removal and Refresh | Device Manager: the controller removed with no restart asked (the trace: the root hub detached, the stop, the thread gone, the release down to the BAR, no DMA block left, staging's copy counters all 0); Refresh took the INF from `INF\OTHER` with no CD, then the storage and both HID wizards again (the CD for `hidclass.sys`); after, token `K864130`, the mouse, 1 MiB pass (`RAND4.BIN`), every USB devnode problem 0 |
| Unplug during a write | the stick unplugged 12 s into the long copy: the port change, the root hub's relations; "Error Reading Disk in Drive F:", then "Disk Write Error" after each dismissal; the stick's PDO's remove request came at about the fourth dismissal, about 2 minutes after the unplug (later than in the device layer's reading); after about twenty the copy ended ("Invalid unit") and the desktop was back. At the replug the stick was configured again and 1 MiB passed (`RAND5.BIN`). Issue 0002's hang did not occur in this reading |
| Read back on the host after the shut down | `RAND1` to `RAND5` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes |
| Trace | 653 and 988 lines over the two starts after the install, as in the device layer's reading; no line naming a failure, refusal or time-out with a counter other than zero |
| Reading | about 47 min |

The disk images were deleted when the run ended; its logs, screens and results are kept outside the repository.

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; each system a second time; the release flavour on a guest; Windows 98 SE at SuperSpeed (its machine has no USB 3 port).
- The test build's hold of staging (`RdcUsbQemuStageFault` bits 19:16) and a window map that fails: no script here sets them.
- The reading shows that the images load, serve devices, copy 64 MiB both ways, recover from one injected failure and survive an unplug during a write as before; it does not show that every moved path was taken.
