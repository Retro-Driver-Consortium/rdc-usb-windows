# Issues 0016 and 0020: the gate and the timer's poll on Windows ME

Design record 0023, steps 2 and 3, as built (its section 12): the core's mutex made a gate a thread waits for and a DPC only tries, and a one-shot timer re-armed every 10 ms whose DPC polls every running controller through the gate when the worker has ended no pass for 100 ms. Read against `dev`'s image in the sequence of issues 0016 (`docs/issues/0016-me-usb-ehci-stick-read-not-queued.md`) and 0020 (`docs/issues/0020-me-hang-at-controller-disable-stick-mounted.md`), and issue 0021's start (`docs/issues/0021-me-kernel32-fault-at-start-with-ehci.md`) counted with the driver loaded and with no controller. Every reading here is an emulator reading, in QEMU under TCG; each trial and each start is a new overlay.

## Answer

- **Issue 0020 did not come with the fix.** `dev`'s image stopped at `E0CM.EXE`'s disable in 4 of 4 trials: no `controller stop` in 120 s, the worker making no pass for 195 s to 222 s to the end of the reading while the watch's DPC kept running, as `issue-0016-0020-dpc-watch.md` read. This branch's image stopped in 0 of 8: each disable stopped the controller, the enable started it again, the stick was written and read after it, and the four files written in the trial were equal on the host.
- **Issue 0016 was not seen in either image:** 0 of the 8 runs of the stick script after `RDSNAP.BAT` with `dev`'s image, 0 of 24 with this branch's (8 trials, runs b, c and d). The earlier records saw it in 4 of 19 and 3 of 13 such runs. So its rate with and without the fix is not compared here; that the fix stops it too is an inference from the cause the earlier records read, the same as issue 0020's (a completion not collected while ME holds the worker), not a reading.
- **How the fix ended the stop is not read.** The watch reports, its poll counts by source among them, only when the worker has made no pass for 5 s; with this branch's image it reported nothing in any trial. So either the worker was never held for 5 s, or it was released within 5 s; which, and whether the timer's poll ran in the trial at all, is not read.
- **Issue 0021 did not come:** 0 blue text screens in 28 starts, each the first start of a new overlay of a layer on which the driver had just been installed: 8 on `usb-ehci` with the driver loaded, 8 with no USB controller (the driver installed, not loaded), and the 12 trials' starts (the driver loaded). With none in either set, the count does not say whether the driver's being loaded is needed for the fault.

## What was built

| Image | Source | `rdcuehci.sys`, qemu flavour | SHA-256 |
|---|---|---|---|
| `dev` | this repository at `e683401a`, rdc-usb-core `4fc6603c` (`src/wdm/ehci/core.commit`) | 219,005 bytes | `52321229fd130b100007d9f9568075ce52625efc29eacb05751c95a1b1615615` |
| the fix | this repository at `a6ea620b`, the same core | 220,685 bytes | `73c648e35efafabe59f76d431637dfeac2676385ddc9f78271ff7e31f70a8804` |

`scripts\build-ehci.ps1` with the Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them: 0 compiler or linker warning lines in each flavour; the fix's release flavour 218,957 bytes. `check-imports.ps1` on the fix: the qemu image 73 imports, the release image 72, each in its list. `rdcuehci.inf` as built, the same in both packages (6,958 bytes, `7c2b8fbff9b02eefebf912ffaa309cedddc114019f9674b390102e33e5ac19ad`); `E0CM.EXE` as the earlier records' (49,152 bytes, `7edfa1c00f52c0466c75aadfce7626ea991f2d8d89b474834ab80dff572081cb`). Both qemu images carry the watch of `issue-0016-0020-dpc-watch.md`; the fix's adds to its report the polls made in a DPC, by the timer and by a release, and the gate's holder.

The host tests at `a6ea620b`: the suites with MSVC 6.0, 95 programs, 0 failing; `test_ehci` 1,970 checks, 0 failures; eight altered copies of the gate, each failing the suite. The suites for amd64 were not run.

## The guests

QEMU 11.1.0 (abbreviated commit `e470268ff4`), `qemu-system-i386 -machine pc -cpu pentium3 -m 256`, TCG, `usb-ehci` alone at 00:07.0; Windows ME 4.90.3000 from the base image of the earlier records, only read. Two layers, each a new overlay of the base with one package installed by the Add New Hardware wizard (installed at its third start, then shut down): one with `dev`'s image, one with the fix's.

**A trial**, on a new overlay of a layer: the start; the stick (`usb-storage`, high speed) plugged into root port 3, its first plug on that image; the stick script (`RDSTICK.BAT`) run a; `RDSNAP.BAT`; runs b and c (issue 0016's step: a run with no result in 180 s is a stop); `E0CM.EXE disable` of the controller (issue 0020's step: no `controller stop` in the driver's log in 120 s is a stop), `E0CM.EXE enable`, run d; shut down; the files written read back on the host. At a stop: the driver's log after 60 s more, a screendump, then QEMU quit.

**A start for issue 0021**, on a new overlay of the fix's layer: QEMU started and the screen read every 5 s for 300 s for the system's blue text screen; with `usb-ehci`, or with no USB controller.

## The readings

| Trials | Image | Runs a, b, c | The disable | After |
|---|---|---|---|---|
| d1 to d4 | `dev` | PASS | **stopped** (issue 0020): no `controller stop` in 120 s | not reached; QEMU quit |
| f1 to f8 | the fix | PASS | `controller stop`; enable: the controller started, the stick given back to its devnode | run d PASS; shut down; `RAND1.BIN` to `RAND4.BIN` equal on the host |

**The stops of `dev`'s image.** In each, the watch's first report came at the DPC's run 336 to 362 and its last at run 550 to 552, the worker's last wake and last pass the same time of the driver's clock and the pass count unchanged from the first report to the last: the worker was held to the end of the reading, its last pass 195 s to 222 s old at the last report, while the DPC ran. The driver's log has no line between the stick's `PnP: device 0 (46f4:0001) to Windows' USB drivers` and the watch's reports. The image logs at level 2, so no request's end is in it; the stops were not read further.

| Trial | First report: DPC run, the worker's age (ms) | Last report: DPC run, the worker's age (ms) | Passes |
|---|---|---|---|
| d1 | 336, 5,877 | 552, 222,051 | 23,403 |
| d2 | 358, 5,122 | 550, 197,293 | 25,118 |
| d3 | 362, 5,973 | 551, 195,137 | 25,357 |
| d4 | 337, 5,025 | 552, 220,196 | 23,710 |

**The fix's trials.** Each driver log holds the watch's first line (`the timer's DPC runs, every 1000 ms`) and no report; one `controller stop`, the stick removed and its devnode kept dormant, the controller started again, the stick given back to its stopped devnode, and at the shut down the controller stopped at S5.

**Issue 0021's starts.** 8 with `usb-ehci`, the driver's log saying it was loaded at each; 8 with no USB controller, no line in the driver's log at any. At each the screen at 300 s was in graphics mode, 640 by 480; one was looked at, the desktop. The 12 trials' starts each reached the desktop and the stick's steps.

## Not read

- Why ME holds the worker (question 580); whether the timer's poll ran in the fix's trials, and whether a completion it collected ended a hold.
- Issue 0016's stop with the fix, since the control did not show it; issue 0020's Device Manager form on the ICH9 set with the fix; Windows 98 SE, 2000 and XP with the fix (the gate and the timer run there too).
- The release flavour in a guest.
