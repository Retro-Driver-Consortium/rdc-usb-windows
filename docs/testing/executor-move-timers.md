# The xHCI core's logical timers, and the waiter following the ladder

What was run and read for rdc-usb-core's record 0034, steps 1 to 3, on this host: the command watchdog on the core's logical timers, served by one kernel timer per controller (`RdcuSvcDeferAt`), and the synchronous waiter following the engine's abort ladder (issue 0012). The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-timeout-setting.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-6`) | This repository (branch `wt/move-6`) |
|---|---|---|
| Record 0034 (design), its conditions; questions 64 to 67 decided | `bbe5dbc`, `3f0813d` | - |
| Question 62 answered by the maintainers | `a941c2a` | `36a263b` |
| Step 1: the logical timers and the watchdog | `f37da1c` | `725cc69` |
| Step 2: the waiter following the ladder (issue 0012) | `c2a6bc6` | `14489c5`, this record (`a23bd62`) |
| Fixes: the rung's publication in the order of arms, the waiter's bound from before the doorbell | `ce18b42` | `20924cb`, this section (`802441c`) |
| Fixes: the waiter's bound in both phases, each wait's length read before it | `3228843` | `437f274`, this section (`29ca6d7`) |
| The waiter's guarantee stated: its overshoot bounded by one slice, the work and one scheduling delay | `c79c482` | this section |
| Step 3: staging's retry and hold poll, the frame sampler and the tolerance clock on the core's table (branch `wt/move-7`) | `8090c86`, record 0034 section 6 and question 96 (`2b62bdc`) | `7008cbe`, this section |
| Step 3's fix: the run serves due timers in deadline order; question 96 decided; rdc-usb-core's `dev` merged in; the pin moved | `4e77f7b`, `c6ffac8`, merge `31dcb64`, `6aeadcc` | this section |

## What changed

- **Step 1.** The watchdog is the core's logical timer `XHCI_TIMER_WATCHDOG`, its order of arms (`hcdArmIsOlder`) moved to the core. Here `rdcu_hcd_svc.c` gives one kernel timer and DPC per controller in place of the four timer slots: `RdcuSvcDeferAt` keeps the earliest request (an earlier one cancels and re-arms; a cancel that fails leaves the queued routine its count), the DPC consumes the request at its entry, calls the core's run with no lock held and re-arms from its own exit; the stop closes the core's table, then the delivery, and waits until nothing is armed, queued or running (the bookkeeping is the core's `XHCI_DEFER`, under `TimerLock`). `RdcuSvcClockMs` is the kernel's interrupt time divided to milliseconds in 16-bit steps: one import more on x86, `KeQueryInterruptTime` (present on 98 FE, 98 SE and ME and on NT 5 and later; `scripts' + BS + 'imports' + BS + 'rdcuxhci.sys-x86.allow`). The logical timers' lateness is published with the counter block, which grows from 326 to 366 words, appended.
- **Step 2.** The waiter (`hcdCommandWaitIsolated`) fixes an absolute bound at its submit and, once its nominal second phase is over, waits on while the rung the watchdog published for its command still moves, giving up only on a ladder that stopped or at the bound (`XhciTimerWaitGiveUp`); issue 0012 is closed.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (121 files; 56 regions, 49 of them adaptations), `ranges.py check` | 0 differences, 0 failures, after each step |
| `find_citations.py` over the changed core files | 0 citations |
| rdc-usb-core: every `xhci_*.c` compiled alone at `/W3 /WX` with no kit header, as a host unit and with the qemu flavour's defines | no warning |
| rdc-usb-core's candidate host suites (`test_cmd` with the table's stand-in) | "Host tests PASSED", after each step |
| rdc-usb-core `tests/host/test_xhci_timers.c` (MSVC 6.0 and Open Watcom 2): the table (arm, supersession, stale, refusals, wrap, early and late runs, re-entrant runs, arms from callbacks, lateness bins), the delivery (cancel TRUE and FALSE, the close, the drain's count) and, in step 2, the waiter's decision (late callbacks past the margin, missing, refused, stale, the bound) | 0 failures |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED, after each step |
| This repository's `arrival.py check` and `--self-test` | 0 differences (353 regions); 0 failures |
| The four images' imports | as before, but `KeQueryInterruptTime` on x86 (release and qemu), listed; the import check passes |

## The images

| Image | Before (`move-5`) | Step 1 | Step 2 |
|---|---|---|---|
| x86 release | 505,212 | 507,052 | 507,404 |
| x86 qemu | 601,246 | 603,150 | 603,534 |
| amd64 release | 559,616 | 561,664 | 561,664 |
| amd64 qemu | 1,091,072 | 1,094,656 | 1,095,168 |

Warning line counts unchanged (289, 291, 0, 8).

## The guest reading (step 1)

The test build of step 1: `x86' + BS + 'rdcuxhci.sys` SHA-256 `c69415c62ca2bda12430c3c3cb6af77773e8863047d2793809d72901ae7998b4`, 603,150 bytes; `rdcuxhci.inf` `929ead45117bc39ed4d62fa9126289808bcd6029727726f5be89fb8f8e50a1ed`. Windows 98 SE on the machine and with the method of `executor-move-transfer-path.md`, on a qcow2 overlay of its base, which was only read; a new 64 MiB file of random bytes on the medium. Step 2 changes only the waiter's decision past its nominal end, which a command that completes never reaches; it was not read on a guest of its own (QEMU's controller does not leave a command unanswered).

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:' + BS + 'RDCU`; the CD asked for `usbd.sys` |
| The driver loads | `RDCUXHCI.SYS` 603,150 bytes; "init complete", the No Op self-test matched (the watchdog armed for it on the core's timers); the controller and root hub problem 0 |
| Keyboard, mouse | token `K601340` arrived; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass; high speed in the trace |
| 64 MiB both ways | to the stick and back, `fc /b` pass |
| Injected failure | `controller reset requested`, `qemu inject: fired=011C0004`, the self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K592103`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | the shutdown's halt and suspend as before; no wizard; token `K193213`, the mouse, 1 MiB pass |
| Removal and Refresh | removed with no restart asked; the release (poller, interrupt, DPC, timers, DMA, BAR) the same as the reading before but for addresses, staging's counters 0, every DMA block freed; Refresh: the devices again, a second No Op self-test matched; token `K634923`, the mouse, 1 MiB pass |
| Unplug during a write | issue 0002: no remove request for the stick's PDO, the desktop frozen (this time before any dialog), the USB mouse still served; a replug enumerated by the driver, Windows not asking the root hub's relations again; a memory capture taken, the guest stopped from the host |
| Read back on the host | `RAND1` to `RAND4` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes; `RAND5` not written |
| Trace | 653 lines in the second start, as in the readings before (the counter block's size line `000005B8`, the larger block); 920 in the third, cut short by the hang, its lines after the unplug those of the reading before; no failure, refusal or time-out line with a counter other than zero; "commands the engine gave up on" 0 throughout |
| Reading | about 62 min |

## The rung's publication and the bound from before the doorbell

A reading of both branches found the rundown, the lock order, the wrap comparisons, the counter block's offsets and the import's availability sound, and two faults, fixed here:

- **The rung's publication could go back (rdc-usb-core).** A made arm published its rung after the arm returned, and with the publisher's clock plus the interval: an older arm's publisher, paused, could resume after a newer arm had published and write the older rung over it, and the waiter would then read a ladder stopped while it still moved. Now the arm itself publishes (`XhciAsyncTimerArm`), under the controller lock, through `XhciTimerRungPublish`, which keeps the rung held when it is newer in the watchdog's order of arms (epoch, generation, phase, attempt) or, for the same rung, by the table's arm number; the deadline published is the one the table armed, which the arm hands back (`XHCI_TIMER_ARMED`). `test_xhci_timers` interleaves two arms (the older one's publisher paused, the newer one published, the older resuming) and holds the newer rung and the waiter's decision on it; three mutants of `XhciTimerRungPublish` were each caught (the order check removed: 11 failures; the arm number's tie-break removed: 2; the deadline taken from the clock: 2), and `test_cmd`'s stand-in checks that the engine publishes, under the controller lock, what its arm was given.
- **The bound started after the submit (here).** `hcdCommandWaitIsolated` took the clock after `XhciCommandSubmit` returned, so a delay after the doorbell lengthened the wait. Now the clock is read just before the submit that rings the doorbell (`hcdCommandEx`, and `hcdCommandBusy` before each of its submits) and handed to the waiter, whose bound runs from it; each slice of its wait ends at the bound at the latest (at least 1 ms) instead of always 10 ms.

| Check, after the fixes | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (57 regions, 50 of them adaptations), `ranges.py check` | 0 differences, 0 failures |
| `find_citations.py` over the changed core files | no citation added |
| rdc-usb-core: every `xhci_*.c` compiled alone at `/W3 /WX`, as a host unit and with the qemu flavour's defines | no warning |
| rdc-usb-core's candidate host suites | "Host tests PASSED" (`test_cmd` 1,143 checks) |
| rdc-usb-core `scripts/test-usb.ps1`, `test_xhci_timers` among them (MSVC 6.0 and Open Watcom 2) | 0 failures |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED |
| This repository's `arrival.py check` and `--self-test` | 0 differences (362 regions); 0 failures |
| The text, import and settings checks | pass; the imports as at step 1 |

The images after the fixes: x86 release 507,612, x86 qemu 603,710, amd64 release 562,176, amd64 qemu 1,095,680 bytes; warning line counts unchanged (289, 291, 0, 8). No guest reading of the fixes: they change the order of two publications and the waiter's bound, neither of which a command QEMU answers reaches.

### The waiter's bound in both phases

The publication's fix was found sound, and two faults left in the waiter are fixed here:

- **The bound was looked at only in the second phase.** A submit returning after the bound with no verdict waited out the first phase's own timeout. Now `XhciTimerWaitGiveUp` is called at every look, in either phase; only the ladder's stall waits for the nominal wait to end.
- **A wait could begin after the bound.** The wait's length was read at the look, before the verdict's handling, the lock's release and the drain. Now it is read on the clock immediately before the wait (`XhciTimerWaitSlice`, rdc-usb-core), ending at the bound at the latest; once the bound is reached no wait begins and the next look gives up. The wait being relative, a scheduling delay between that read and the wait's start remains: a wait begins at most that delay after the bound and ends at most that delay past it, so the overshoot is bounded by one slice, the work before the wait and one scheduling delay, not zero (record 0034, section 4.6, and issue 0012 state it; the model's delay in rdc-usb-core `c79c482`).

rdc-usb-core's `test_xhci_timers` checks `XhciTimerWaitSlice` (far from the bound, near it, at it, past it, across the wrap) and runs a model of this waiter's loop on the modelled clock: a submit returning 1 s past the bound is given up at the first look, in the first phase, no wait begun; with 7 ms of work between each look and its wait and the ladder still moving, no wait begins at or after the bound and none ends past it, and the waiter gives up within the work's time of the bound; with a delay between the slice's read and the wait, swept from 0 to 12 ms with the work, every wait begins and ends within the delay of the bound and the give-up comes within one slice, the work and the delay, some waits beginning after the bound (the gap a relative wait leaves). Mutants each caught: the bound looked at only in the second phase (2 failures); the wait's length read at the look (3); `XhciTimerWaitSlice` not clamped to the time left (2); a 1 ms wait past the bound (5).

| Check, after these fixes | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (57 regions, 50 of them adaptations), `ranges.py check` | 0 differences, 0 failures |
| `find_citations.py` over the changed core files | no citation added |
| rdc-usb-core: the changed `xhci_*.c` compiled alone at `/W3 /WX`, four variants | no warning |
| rdc-usb-core's candidate host suites; `scripts/test-usb.ps1` (MSVC 6.0 and Open Watcom 2) | "Host tests PASSED"; 0 failures |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED |
| This repository's `arrival.py check` and `--self-test` | 0 differences (362 regions); 0 failures |
| The text, import and settings checks; this repository's host suites (`tests\run-host-tests.ps1`, 27 suites) | pass; the imports as at step 1; 0 failures |

The images: x86 release, x86 qemu, amd64 release and amd64 qemu, 507,628, 603,758, 562,176 and 1,095,680 bytes; warning line counts unchanged (289, 291, 0, 8). No guest reading.

## Step 3: the other deferred timers

### What changed

- **rdc-usb-core.** Staging's retry, the test build's hold poll, the frame sampler and the tolerance clock are timers 1 to 4 of the core's table (`xhci_ctltimers.c`), each with the period and rule of the kernel timer and DPC it replaces: the retry's period doubling from 10 ms to 1,000 ms, the hold polled every 20 ms up to 500 times, MFINDEX sampled every 500 ms with the poller's peek, the clock's backstop step first on each 100 ms tick and its count advanced only with an arm made. The table gains `XhciTimersShut` (timers shut on their own, the table open for the others; it returns those whose callbacks still run) and `XhciTimerCancel` (a kernel timer's cancel's answer). Their lateness fills the counter block's words for indexes 1 to 4; the block's size is unchanged.
- **Here.** The four kernel timers, their DPCs and armed flags go; the sampler and the clock are started by the core (`XhciFrameTimerStart`, `XhciTolClockStart`); the hold's letting go stays here (`HcdStageHoldLetGo`), the poll's rule the core's; staging's drain takes the retry's latest arm back on the table (`XhciStageRetryCancelLocked`). The release's timer drain is now two steps (rdc-usb-core's question 96, carried on with its recommended option): `HcdTimersDrain`, where the drain stood, shuts the watchdog, the sampler and the clock and waits out a callback of theirs still running; `HcdTimersEnd`, after staging's drain, closes the core's table and the delivery and waits as before. The order of the release's steps is the one before.
- **A fault of step 1, fixed.** A first start that failed before its own `HcdTimersOpen` (the BAR not mapped, the DMA or staging not opened) ran the release on a core table whose host was never set, and the table's lock was taken through a null handle. `HcdTimersInit` now opens and closes the table once, at AddDevice. The independent review of step 3 agreed this fix, and agreed rdc-usb-core's question 96 (the stop's two steps above), which is now decided under the maintainers' standing instruction.

### The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (57 regions, 50 of them adaptations), `ranges.py check` | 0 differences, 0 failures |
| `find_citations.py` over the changed core files | 0 citations |
| rdc-usb-core: every candidate `.c` compiled alone at `/W3 /WX` with no kit header, as a host unit and with the qemu flavour's defines; the changed files in four variants | no warning |
| rdc-usb-core's candidate host suites | "Host tests PASSED" |
| rdc-usb-core `scripts/test-usb.ps1` (MSVC 6.0 and Open Watcom 2), `test_xhci_timers` with step 3's cases: several timers due in one run served in index order, a periodic timer and its shut, a shut while the callback runs, the cancel | 44 runs, 0 failures; six mutants of the new table code (an arm ignoring the shut, the running mark never set, the claim not recorded, the cancel always 1, the cancel not disarming, the shut not disarming) each caught (3, 1, 1, 4, 2 and 1 failures) |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED (the NT 4.0 DDK's per-unit compiles among them) |
| This repository's `arrival.py check` and `--self-test` | 0 differences (385 regions); 0 failures |
| The text, import and settings checks; this repository's host suites (28) | pass; the imports as before; 0 failures |

The images, before (`dev` with rdc-usb-core `c79c482`) and after: x86 release 509,937 and 510,092; x86 qemu 606,163 and 606,238; amd64 release 564,224 and 564,736; amd64 qemu 1,100,288 and 1,100,800 bytes. Warning line counts unchanged (295, 297, 0, 8).

### The run's deadline order, and the core pinned again

rdc-usb-core's record 0034, section 4.3, has a late run serve each due timer once, in deadline order; as built, `XhciTimersRun` went through the timers in index order. Fixed in rdc-usb-core (`4e77f7b`): each pass serves the due timer of the earliest deadline next, compared modularly (each due deadline lies less than half the clock's range behind the run's clock, so the order holds across the wrap), the lower index on a tie, each timer at most once in a pass, so one armed again from a callback, even already due, is left for the next pass or run. `test_xhci_timers` now has three timers due in one run whose deadline order is not their index order, equal deadlines served by index whatever the order armed, deadlines either side of the wrap (`0xFFFFFFF8`, `0x10`, `0x20`) served in that order, and a timer armed again already due served once and asked for at once. Four mutants, each built with MSVC 6.0 and run, each caught: index order (3 failures), an unsigned comparison (1), a tie to the higher index (1), no once-per-pass mark (3). Then rdc-usb-core's `dev` (`5bb3de5`: records 0039 to 0041, the VxD helpers' waits, the EHCI mode, contract 0.4's kept transfers) was merged into its `wt/move-7`, both sides kept, and `src/wdm/core.commit` pins `6aeadcc`. Nothing here changed but the pin: `candidate/xhci98` changed only in `xhci_timers.c` and `xhci_timers.h`, and the contract header only by declarations the bus driver does not call.

| Check | Result |
|---|---|
| rdc-usb-core `scripts/test-usb.ps1` (MSVC 6.0 and Open Watcom 2) | 56 runs, 0 failures, 0 build warnings |
| rdc-usb-core `scripts/build.ps1` | every step to the VxD helpers' compile check passed (the self-tests, the text and rule checks, the host tests, the four toolchains' per-unit compiles and link, the contract's compile-only checks, identifier lengths, RDCUQUAL); its arrival and range checks then run one by one with the same arguments: `strip_compare.py` 154 files, 57 regions, 0 differences; the rename map; `ranges.py` over `hcd-ranges.json`, `ranges.json`, `vxdhost-ranges.json` and `vxd-ranges.json`, 0 failures; the WINUSB 1.4 arrivals and RDCUQUAL, 0 differences |
| This repository's `arrival.py check` against `6aeadcc` and `--self-test` | 0 differences (385 regions; 134 ranges moved, 3,146 field sites); 0 failures |
| The checks' self-tests, the text and settings checks (`scripts/build.ps1`, which then stopped at `src/vxd` for want of the Windows 98 DDK on this host, a kit `src/wdm` does not use) | 170 passed, 0 failed; pass; pass |
| `scripts/build-wdm.ps1`, the four images; the import check per flavour | built; every import in its list (x86 74 and 75, amd64 65 and 66) |
| This repository's host suites (`tests\run-host-tests.ps1`) | 28 suites, 0 failures |

The images: x86 release 510,156, x86 qemu 606,302, amd64 release 564,736, amd64 qemu 1,100,800 bytes; warning line counts unchanged (295, 297, 0, 8). The x86 test build's SHA-256 `538d654c9039f27ae7e718ed69cdd7e839df54ae53bd40839b20275db7aefa68`. No guest reading with these images.

### The guest reading

The test build: `x86\rdcuxhci.sys` SHA-256 `cfacdc9b98fadf2af84c9090c837d38e75c9753644a2b2a83b13c5cd3cb2dc38`, 606,238 bytes; `rdcuxhci.inf` `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1`. Windows 98 SE with the method of the step 1 reading, on a qcow2 overlay of its base, which was only read; a new 64 MiB file. One start more than before: staging on, with the test build's faults set (`RdcUsbDmaStaging` 1, `RdcUsbQemuStageFault` `0x00040300`: three window maps failed, the hold kept at the first IN copy-out). The host was heavily loaded; times are long.

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys` |
| The driver loads | `RDCUXHCI.SYS` 606,238 bytes; "init complete", the No Op self-test matched; the controller and root hub problem 0 |
| Keyboard, mouse | token `K958977` arrived; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass; high speed in the trace |
| 64 MiB both ways | to the stick and back, `fc /b` pass |
| Injected failure | `controller reset requested`, `qemu inject: fired=011C0004`, the self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K405741`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | the shutdown's halt and suspend as before; no wizard; token `K596991`, the mouse, 1 MiB pass |
| Removal and Refresh | removed with no restart asked; the release (poller, interrupt, DPC, timers, DMA, BAR) as in the step 1 reading but for addresses, staging's counters 0, every DMA block freed; Refresh: the devices again, a second No Op self-test matched; token `K321363`, the mouse, 1 MiB pass |
| Staging on, with the faults | "RdcUsbDmaStaging, effective=00000001"; the hold taken at the first IN, which was the keyboard's descriptor read at enumeration ("stage.hold: taken, state=00000004"), and let go after its polls ("stage.hold: let go, state=00000004", "admission closed=00000000"); the keyboard's devnode then had problem 0x0A (its start failed), the mouse, the stick and the controller problem 0; 1 MiB pass. No window was mapped (Windows 98 copies through a TransferBuffer or an MDL's system address: 720 and 341 copies), so no map failed and the retry timer was not armed |
| Removal and Refresh, staging on | the release in the same order; staging's counters at the stop as above, window maps 0, "dma.ledger: after the release, live/kept 00000000 00000000"; Refresh: the self-test matched, a second hold taken and let go at the keyboard's descriptor read with no fault, 1 MiB pass, token `K754625`, every devnode problem 0, the keyboard's included |
| Staging off again | "RdcUsbDmaStaging, effective=00000000"; the self-test matched; 1 MiB pass |
| Unplug during a write | issue 0002: no remove request for the stick's PDO in 10 minutes, "Error Reading Disk in Drive F:" shown again after Enter and Esc; a replug not enumerated this time. An earlier unplug that came after the copy had ended had its remove sent at once and was followed by a stop of Windows in IOS (`docs/issues/0002-w98se-hang-after-unplug-during-write.md`) |
| Read back on the host | `RAND1` to `RAND7` and the 64 MiB file equal to their sources; `BIG2.BIN` whole after the late unplug, 0 bytes after the one during the write |
| Trace | 651 lines in the second start (653 at step 1), 906 in the third, 1,064 in the staging start; no failure, refusal or time-out line with a counter other than zero; "commands the engine gave up on" 0 throughout |
| Reading | about 190 min |

The keyboard's failed start under the hold is what holding its first IN about 10 s at enumeration would give; no reading of the hold before this step exists to compare with, so whether it is new is not known.

A second reading, to arm staging's retry timer (staging on with `RdcUsbQemuStageFault` `0x00000302`: Windows 98 made to copy through a window, three window maps failed), was begun and stopped before its staging start, for want of time.

### The guest reading of staging's retry timer

A reading of its own, single, with the same images as the reading above (`x86\rdcuxhci.sys` SHA-256 `cfacdc9b98fadf2af84c9090c837d38e75c9753644a2b2a83b13c5cd3cb2dc38`, 606,238 bytes; `rdcuxhci.inf` `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1`; `RDCUHLPR.SYS` `2fa9c06c6d42f9c48c257967f4b7584d1a62f24fe5d566fc824abc3f9aea1371`), so before the run's deadline order (below); a single timer's arm and service do not depend on that order. Windows 98 SE on a fresh qcow2 overlay of the same base, only read; the machine of the step 1 reading, the keyboard, mouse and stick plugged by QMP on ports 1 to 3. The package installed, then `RdcUsbDmaStaging` 1 and `RdcUsbQemuStageFault` `0x00000302` (bit 1, the stick's copies through a window; three window maps failed) written and read back, and Windows restarted.

| Item | Windows 98 SE, staging on, `RdcUsbQemuStageFault` `0x00000302` |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys`; QEMU ended with no output on the wizard's last page (cause not known); the next start had the driver loaded, the No Op self-test matched, staging effective 0 |
| The driver loads, staging on | "RdcUsbDmaStaging, effective=00000001", "init complete", the No Op self-test matched |
| Keyboard, mouse | the HID wizard; token `K884659` arrived; `info mice` named the USB mouse |
| The window path | the keyboard's copies through a TransferBuffer; the stick's through an MDL's system address, which bit 1 sends through a window |
| Stick | drive F:; 1 MiB written and compared: pass; then 64 MiB to the stick, `fc /b` pass |
| Snapshot | every USB, HID, USBSTOR and SCSI devnode problem 0, the keyboard's included |
| Removal | removed with no restart asked; the release in the usual order (poller, interrupt, DPC, timers, DMA, BAR); "stage: window maps=0000097A", "stage: window map failures=00000003", "copies through a TransferBuffer=0000136B", "through an MDL's system address=0000097D", "dma.ledger: after the release, live/kept+00: 00000000 00000000" |
| Refresh | the wizards again (the removal took the devnodes); staging effective 1, the self-test matched; 1 MiB pass, token `K504641`, the pointer moved; the second start's map failures not read (no second release made) |
| Late unplug, staging on | a 256 MiB copy ended; the stick unplugged 30 s later: the root hub's relations queried and the stick's PDO sent its remove request at once; replugged, enumerated, 1 MiB pass; no stop of Windows |
| Unplug during a write, staging on | unplugged 25 s into a long copy: "Disk Write Error" on drive F:; the root hub's relations queried after Enter, reporting the keyboard and mouse only, but no remove request for the stick's PDO in 10 minutes, the message back after each Enter or Esc (issue 0002); a replug enumerated by the driver ("device enumerated at location=00000003"), then a black desktop and Close Program showing "Msgsrv32 [Not responding]"; stopped there |
| Read back on the host | the 1 MiB files and the 64 MiB file equal to their sources; the file of the mid-write unplug 0 bytes |
| Trace | 1,204 lines; no failure, refusal or time-out line but the three injected map failures |
| Reading | about 50 min |

What it shows of the retry timer: three window maps failed, and each failed map queues its record again and arms the retry (`hcdStageArmLocked`, rdc-usb-core's `xhci_staging.c`); the copies went on to complete (1 MiB and 64 MiB passed) with nothing else that would move a waiting record, and the stop's staging drain, which waits for the retry's count (`StageTimerSet`) to reach 0, ended. So the retry was armed and the drain ended; that it was served, rather than taken back by the drain's cancel, is inferred from the copies completing, not seen: no line of the trace names the retry's arm or run (the map failure's note goes to the log ring, not to port 0xE9), and timer 1's lateness words are in the counter block, which the Tree does not name yet.

Issue 0002 and the stop in IOS: issue 0002 came again with staging on, as before (no remove request after a mid-write unplug; the configuration manager then not answering); in the trace the driver reported the stick gone at the relations query, and nothing ties it to step 3's timers. The late unplug did not stop Windows this time, at the unplug or at the replug, so the stop in IOS and voltrack of the reading above is still seen once and not reproduced. Neither is shown to come from step 3; this reading does not change that.

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; any system twice; the release flavour on a guest.
- Step 3's images on Windows 2000, XP or 7; the release flavour; staging's retry timer served, seen in the trace (the reading above shows it armed and the drain ended); the images with the run's deadline order on any guest.
- A command left unanswered on a guest, the watchdog's ladder firing, and so step 2's extension of a wait; the logical timers' lateness counters' values on a guest (the Tree does not name the appended words yet).
