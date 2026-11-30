# Issues 0016 and 0020: the worker watched from a timer's DPC on Windows ME

Roadmap question 580's first step: a report in `rdcuehci.sys`'s qemu flavour, from a timer's DPC, of the time since the worker thread's last progress, read in the stops of issues 0016 (`docs/issues/0016-me-usb-ehci-stick-read-not-queued.md`) and 0020 (`docs/issues/0020-me-hang-at-controller-disable-stick-mounted.md`). The stops, the guests and the steps are those of `issue-0016-0020-after-0022.md`. Every reading here is an emulator reading, in QEMU under TCG; the counts are of separate starts, each on a new overlay.

## Answer

- **The DPC keeps running in the stop.** Both issues were seen again: issue 0016's stop in 3 of 8 starts on `usb-ehci` (e5, e6, e7), issue 0020's at 2 of the 5 `E0CM.EXE` disables those starts reached (e3, e4). In each of the five the DPC ran to the end of the reading, 309 s to 398 s of reports, with no gap: 60 to 77 report lines a stop, each 5 runs and 5.2 s after the one before, and no line of a gap over 2 s.
- **The worker made no progress for as long as it was watched.** In every report of a stop its last wake and its last ended pass are at the same time of the driver's clock, and the pass count does not change: the worker ended a pass, went back to its 10 ms wait, and was not seen to come out of it. The end of the reading was QEMU being quit.
- So what question 580 asked is read: a timer's DPC runs while ME does not run the worker. The gate it puts before the work on the completion path is open (design record 0023).
- **Not read by this:** why ME holds the worker, which thread runs or what it holds (as question 580 says); whether a device's interrupt is delivered in the stop, or a DPC queued from its handler runs; whether a completion collected by a DPC ends the stop.
- Issue 0020's Device Manager form on the ICH9 set was not seen: 0 stops at 9 disables (2 of 6 in the earlier record). Its tenth start there, i3, ended in issue 0021's fault, below.

## What was built

This repository at `be307d0` (`wt/q580`: `dev` `6ab30d8` with the watch, `src/wdm/ehci/rdcu_ehci_pnp.c`, and its five rows of the import list), `scripts\build-ehci.ps1 -CoreDir <rdc-usb-core>`, the core a detached worktree at `e5884efead15b013e20e94f3b7219b78c3628567` (the commit `src\wdm\ehci\core.commit` names); the Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them; 0 compiler or linker warning lines in both flavours. `check-imports.ps1`: the release image 53 imports, the qemu image 60, each in its list. The image read is the one below; the sources built a second time gave an image of the same size that differs in 12 bytes.

| File | Bytes | SHA-256 |
|---|---|---|
| `rdcuehci.sys`, qemu flavour | 135,469 | `af21032cdf28ae94dba72c98ffb67bcdca2c94bbdf053c0b79ea1cf85d957368` |
| `rdcuehci.inf` on the media, `RdcUsbDebugLevel` 4, the one line changed | 5,071 | `b6006e31c05b380c13c87fa8728cf2c264f1d657a15c5acc7bae60baadb77513` |
| `E0CM.EXE`, as the earlier record's | 49,152 | `7edfa1c00f52c0466c75aadfce7626ea991f2d8d89b474834ab80dff572081cb` |

**The watch.** A periodic timer (1000 ms) whose DPC reads the driver's clock (`OsTimeMs`) and two stamps the worker writes, when its wait returns and when it ends a pass. When either is more than 5 s old it logs, at most once in 5 s, its own run count, both ages and the count of passes; and it logs any run that comes more than 2 s after the one before. It takes no lock of the driver's but the clock's and the log's, and changes nothing the worker or the device layer does. The release image has none of it. A line:

    usbnt: watch: dpc run 268 at 280711 ms: the worker's last wake 5603 ms ago, its last pass 5603 ms ago (pass 19312)

## The guests

As in `issue-0016-0020-after-0022.md`: QEMU 11.1.0 (abbreviated commit `e470268ff4`), `qemu-system-i386`, TCG, `tests/guests/rdcu-9x/vm9x.py`, Windows ME 4.90.3000 from the same base image, only read; two new install layers with this image, on `usb-ehci` alone and on the ICH9 set with its three UHCI companions, each trial a new overlay of its layer with the stick's first plug. A guest was started only with the host's processors below 78 percent over three samples, at most four at once. The trials and their stops are that record's: a script run with no result in 180 s, or a disable with no `controller stop` in 120 s. At a stop: QEMU's trace for 4 s, five register samples a second apart, the watch's lines after 45 s more and after 120 s more, with a register sample at each, a screendump, then QEMU quit.

## The readings

| Trial | Controller | Before the disable | The disable | After |
|---|---|---|---|---|
| e1, e2, e8 | `usb-ehci` | a: no `C:\RDC`; b, c: PASS | `E0CM`: controller stop, `CR 0` | enable; d: PASS; `RAND1` to `RAND4` equal on the host; shut down |
| e3, e4 | `usb-ehci` | a; b, c: PASS | **`E0CM`: stopped** (issue 0020) | `RAND1`, `RAND2` on the stick; `RAND3` not |
| e5, e6, e7 | `usb-ehci` | a; **b: hung before its first line** (issue 0016) | not reached | `RAND1` not on the stick |
| i1, i2, i4 to i10 | ICH9 set | a: PASS | Device Manager: controller stop | `E0CM` enable `CR 0`, the controller not started (the profile's box still ticked); shut down; `RAND1` equal |
| i3 | ICH9 set | a fault at the start (issue 0021): "Error: 0E : 0177 : BFF775DD" | not reached | no desktop; QEMU quit |

Issue 0016's stop came in 3 of the 13 runs of the script after `RDSNAP.BAT`. A run whose script or disable ended normally logged no report: the 12 starts that did not stop or fault hold the line of the DPC's first run and no other line of the watch.

| Stop | The worker's last wake and last pass (driver's clock, ms) | Passes | First report: DPC run, clock | Last report | Reports |
|---|---|---|---|---|---|
| e3, `E0CM` | 359,364 | 25,624 | 348, 364,527 | 643, 673,580 | 60 |
| e4, `E0CM` | 356,769 | 25,342 | 346, 362,440 | 641, 671,479 | 60 |
| e5, run b | 275,108 | 19,312 | 268, 280,711 | 648, 678,798 | 77 |
| e6, run b | 273,158 | 19,294 | 266, 278,623 | 646, 676,710 | 77 |
| e7, run b | 275,232 | 19,447 | 268, 280,711 | 648, 678,811 | 77 |

Successive reports of a stop are 5 runs and 5,218 to 5,246 ms apart, the period of 1000 ms as ME's timer gave it (1,044 to 1,049 ms a run), the same as before the stop by the first report's run count and clock.

**The driver's log** at each of the five is the earlier record's: the stick's last bulk requests completed, then a 31-byte request on endpoint 02h queued and not ended; then ME's cancel of it (`cancel irp ... wire 1`) after the watch's second report; nothing else but the watch. **QEMU's trace:** the queue heads walked, no packet; `usb_ehci_irq` with `sts 0xc009` and `mask 0x0`. **The registers:** not halted at any of the 35 samples, the interrupt flag set at some and clear at others, `EIP` in the system's ring-0 code at all but a few. The guests' memory was not saved and searched again; that the last request was completed at the controller is the earlier record's reading, and here an inference from the same log and trace.

**i3, a fault at the start.** The screen was the fault's text while the worker was held: its last wake and pass at 3,432 ms, 158 passes; the DPC reported from its 9th run to its 94th (18 reports, the last at 98,440 ms), no gap. Then, the trial's keys having been sent to the fault's screen, the reports ended and the worker enumerated the stick that was plugged in, so the worker ran again. This is not a stop of issues 0016 or 0020: it shows a worker held by ME while a text screen waits, the DPC running, and released after it. The start ended at a black screen with no desktop. Issue 0021 is not looked into here.

## The unload

The watch as first built cancelled its timer and counted its DPC's runs in progress, which proves nothing of a DPC another processor has dequeued or that has not returned (design record 0023, section 5.1). It was changed: the timer is one-shot, armed again by each run, and on 98 SE and ME the unload waits for a last run; on 2000 and XP the image is not unloaded. The readings above are of the first form; in the stops it and this one run the same report.

Two builds, on `dev` `8d9c4ef` merged into the branch, rdc-usb-core `86e0fd7` (`src\wdm\ehci\core.commit`), both flavours with 0 warning lines: "before", `9e907fd`, the watch changed and the worker waited for by its handle as on `dev`; "after", with the worker's end of issue 0023 (`WorkerEnd9x`). `RdcUsbDebugLevel` 2, as built (`rdcuehci.inf`, SHA-256 `9261a5ee57bbc4e39dfefe318dc9cfbe747e598b63922dc90e6c36a83f33dce2`).

| Build, qemu flavour | Bytes | SHA-256 |
|---|---|---|
| before | 138,765 | `65cc7a9ee44b512a9c2a555cdda6c47d9185ec29f542254ff6bd93c2dedf391a` |
| after | 138,941 | `32b3dbf6a94e6272b3b9460bef5f9f355d84215a9c5bd46d60260675d682333b` |

QEMU as above, `usb-ehci` alone, no device plugged, each guest an overlay with the driver installed by the wizard and started cold; 98 SE on `w98se-nonusb.qcow2` (`ehci-base-images.md`), ME on the base above. The removal was `E0CM.EXE remove` (`CM_Query_Remove_SubTree`, `CM_Remove_SubTree`, the key deleted) and `rescan`, and on 98 SE Device Manager's Remove and Refresh as well. Emulator readings, single but where a count is given.

| System, build | Removal | Log | Seen |
|---|---|---|---|
| 98 SE, before | `E0CM` | "watch: ended after 127 dpc runs", no "unloaded" | "A fatal exception 0E has occurred at 0028:C0031AC7", issue 0023's address |
| 98 SE, after | `E0CM` | "watch: ended after 130 dpc runs", "unloaded: 4 contiguous block(s) given back, 0 devnode(s) left" | `CM_Remove_SubTree CR 0`; the rescan found the controller, its wizard up; it was not completed in that guest |
| 98 SE, after | Device Manager's Remove | the two lines (178 runs) | no fault; Refresh, the wizard, the driver installed and loaded again; its second Remove: the two lines (68 runs), no fault |
| ME, before | `E0CM` | "watch: ended after 126 dpc runs", no "unloaded" | "Error: 0E : 0028 : C003137B" |
| ME, after | `E0CM`, three times | the two lines at each (126, 141 and 140 runs) | no fault; each rescan loaded and started the driver again; shut down |
| ME, the branch after `dev` `bed7ab6` was merged (139,133 bytes, SHA-256 `dd4a49d6bd5167d9ffa103221a26859e33746297e16b83341cbbe128dc593ef1`) | `E0CM`, three times | the two lines at each (128, 139 and 140 runs) | no fault; each rescan loaded and started the driver again; shut down |

Not read in the qemu flavour: the unload on 2000 and XP (the qemu image is kept loaded there, which is argued from the DDK); the ICH9 set; a machine. The release image's unload is read below.

## The release image: unload and removal on 2000 SP4, XP SP3 and 98 SE

Emulator readings, QEMU 11.1.0 under TCG on `usb-ehci` alone with no device plugged, each guest a new overlay of a read-only base, deleted after. The release flavour writes no log, so what is read is Windows' own report and the absence of a fault; the driver's own "unloaded" line is the qemu flavour's and is not seen here.

| File | Bytes | SHA-256 |
|---|---|---|
| `rdcuehci.sys`, release, this branch | 137,741 | `e174b7f9f9d1e12d68278545f1b728dc4653eebdbeeae3f75896f5278effc38e` |
| `rdcuehci.sys`, qemu flavour, the same sources, not run in these readings | 139,309 | `6c46844d216943083a699c439162888ae55b3514efe3d54f8ea2df87e1cd4e61` |
| `rdcuehci.sys`, release, `dev` `4c9e008` (the comparison below) | 137,533 | `02148605b4fa9cee46885e8940b2d20dfdbdab221f18329f06f606229142beee` |
| `rdcuehci.inf` | 5,071 | `9261a5ee57bbc4e39dfefe318dc9cfbe747e598b63922dc90e6c36a83f33dce2` |
| `RDCUDEV.EXE` (`tests/guests/rdcu-nt/guest/rdcudev.c`) | 61,440 | `5b69d9aab8475d3d9ede57011ebd19a5de474ef05a6e5f2ed96ef5ac8b85e705` |
| `E0CM.EXE` | 49,152 | `7edfa1c00f52c0466c75aadfce7626ea991f2d8d89b474834ab80dff572081cb` |

Both flavours of this branch were built before `dev` `4c9e008` was merged into it, with rdc-usb-core `46435a5` (`src/wdm/ehci/core.commit`), 0 compiler or linker warning lines each (`scripts/build-ehci.ps1`). The merge changed no source of the image (`src/wdm/ehci/README.md` only). The comparison image is `dev` `4c9e008` built the same way. A later build of this branch's sources is the same size and differs in bytes, as the first record of this watch says of a second build; the image read is the one hashed above.

| System | Base image (SHA-256) | Install | Read | Result |
|---|---|---|---|---|
| 2000 SP4 | xHCI98's `win2k-clean.qcow2` (`6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df`) | `RDCUDEV havedisk` from the medium, no restart | 3 disable and enable cycles, then `RDCUDEV remove` and `net stop rdcuehci` | Each disable and enable: `done`, the service still running after the disable (the image not unloaded). After the removal, `net stop` returned and the service was stopped (state 1): one unload, no fault. Single |
| 2000 SP4, the same, 4 more new overlays | the same | the same | `RDCUDEV remove`, then `net stop rdcuehci` | **no marker after `net stop` reached COM1** in 3 overlays in 40 s and in 1 in 100 s; the system was still running (clock and desktop). The same procedure with the `dev` release image: no marker in 100 s (one overlay), and once in an earlier reading of it. Read as a `net stop` that did not return, this was a test artifact: the line typed into the Run box was cut short, and `net stop` itself returned when sent alone (issue 0029) |
| XP SP3 | xHCI98's `winxp-base.qcow2` (`533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d`) | `RDCUDEV havedisk`; the "has not passed Windows Logo testing" box answered Continue Anyway | 3 disable and enable cycles | After each disable the service was stopped (state 1, win32 exit 31: the image unloaded); after each enable running (state 4) and the controller started, problem 0. No fault; a Found New Hardware wizard stood on the screen after the third (not looked into) |
| 98 SE | `w98se-nonusb.qcow2` (`4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`) | the wizard, `D:\RDCU`, a restart, a cold start | `E0CM remove` three times, each followed by `E0CM rescan` | Each: `CM_Query_Remove_SubTree CR 0`, `CM_Remove_SubTree CR 0`, the key deleted; no fault. Each rescan raised the wizard for the controller; the first two were completed (the driver installed, no restart question), the third left at its first page. Single |

The 2000 SP4 base has no `usbhub20.sys`: at its first start with the EHCI present Windows' own `usbehci` raises "usbhub20.sys device driver could not be loaded" (0xc0000034), and a restart on it, at several overlays, stopped at "STOP: c000026c" with the same file; the driver was therefore put in place by `RDCUDEV havedisk` at the desktop of the first start, before any restart. The 2000 SP3 base was tried and was still at its "msgina.dll failed to load" message after four restarts were asked for. Not read: the 3 unload cycles asked for on 2000 (one unload was read, the other attempts hung in `net stop` as above, on both images); Device Manager's Remove on 98 SE; the release flavour with a device plugged; a machine. What this branch changes in the release image is the worker's end on 98 SE and ME (`WorkerEnd9x`): the 98 SE removals above are the readings of it, and its unload is not seen in a log there; on 2000 and XP the unload is `dev`'s code, and no additional unload failure was seen in those readings, which do not show that nothing was made worse.

Kept: the serial captures of the 2000 SP4, XP SP3 and 98 SE readings, their command lines and the screendumps cited, in the guest work folder; the other overlays deleted.

## Checks

`check-text.ps1`: no finding. No host test builds `rdcu_ehci_pnp.c`. After the merge of `dev` `4c9e008`, `tests\run-host-tests.ps1 -Rebuild` with rdc-usb-core at `src\wdm\core.commit`'s `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`: exit 0, 48 suites, each "0 failures" (after the merge of `dev` `bed7ab6`, at core `6e13f16`: exit 0, 42 suites; with the EHCI pin `86e0fd7` instead, four suites that need the xHCI files do not build). `check-imports.ps1`: the release image of this branch, 53 imports, each in its list (the qemu image's 58 were checked at the build before the merge of `dev` `bed7ab6` and not again); `check-platform.ps1` and `check-settings.ps1`: no finding. The release image's emulator readings are recorded above. The watch's DPC was changed afterwards to read the worker's two stamps before the clock (qemu flavour; 139,309 bytes, SHA-256 `68d64e0653154cb3ce0b3ad4abf94cbf5f4c488dfe00f69fe2d0337037c06913`, built, 0 warning lines, not run): host-only; not visible in a guest, since the order matters only with more than one processor and the ME guests read here have one. The stops were read on ME alone; the watch's unload on 98 SE and ME is above.

Kept, with the run disks deleted: each trial's driver log, serial capture, QEMU command line and output with its trace, the register samples, the watch's lines and the screendumps, in the guest work folder.
