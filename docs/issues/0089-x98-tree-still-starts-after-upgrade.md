# 0089 - xHCI98's Tree still starts at login after the upgrade, beside this project's

**State.** Open: fixed in the branch, read on Windows 7 SP1 x64 (below); the turned-off entry legs owed. The cause is established from the user's Setup log (below). The finish's check failed falsely. The rollback then put xHCI98's Tree value and uninstall entry back before the devices, and then could not put the devices back. The maintainers decided roadmap questions 2255 to 2258. What deleted xHCI98's INF before the rollback is not established.

## What was seen

A user report, Windows 7 x64, after the upgrade from xHCI98 to this package. msconfig's Startup tab listed two ticked entries:

- `"C:\RDCUSB\RDCUTR64.EXE" /tray`, this project's Tree.
- `"C:\XHCI98\XHCITR64.EXE" /tray`, xHCI98's Tree, shown as `xhci98 - USB host controller driver for xHCI`.

The Startup Item column shows each file's ProductName, not the Run value's name.

## The user's Setup log

The run was 0.1.5.0's window, `RDCUWZ64.EXE`, on Windows 7 SP1 x64. The xHCI98 it read was 3.5.0.0, not 3.6.0.0. Three controllers were on `xhci98`: an Intel 7 Series, a Renesas uPD720201 and an ASMedia ASM1042. A SanDisk UAS drive (0781:55A9) was on `xhciuas`.

- Stage 1 moved the two UAS parents to rdcuas; the present one's install owed a restart. It moved the three controllers to rdcuxhci, closed xHCI98's Tree, deleted the Tree's Run value and xHCI98's uninstall entry, and committed. The run ended with exit 3.
- At the first start, the finish's check failed with "UAS parent ... 0781&PID_55A9 ... did not read back on rdcuas". The line names neither the binding nor the state. The log lists the drive after the ASM1042's root hub, but which controller it was on is not established. Were it on the ASM1042, whose streams both this project's core and xHCI98 turn off, rdcuas would serve it over its Bulk-Only path.
- The rollback undid in reverse order, so it put back the uninstall entry and the Tree's Run value first. It then failed on the first controller, the ASM1042: "rollback material: the INF is missing: oem3.inf". At the later starts the file was first unreadable, then held another INF: "the section is missing: Xhci.Dev6", which is the section of xHCI98 3.5.0.0's controller INF.
- After three attempts the journal stayed in `rollback failed`. Every device was still on this package's drivers. xHCI98's Tree and uninstall entry were registered again, so both Trees started at login, as the report shows.

## What xHCI98 registers

These come from xHCI98 3.6.0.0 (`044021d01`). The value name is the same in every release from 3.0.0.0.

- It has one start at login only: the HKLM value `Software\Microsoft\Windows\CurrentVersion\Run`, `xHCI98 USB Tree`. Its installer writes it (`xhciinst/inst_eng.c`, the `INST_TRAY_RUN_SET` branch; names in `xhciinst/inst_core.h`). On x64 the installer is a 64-bit program, so the value is in the native view. It writes no HKCU Run value, no RunOnce value, no Startup folder entry, no scheduled task and no service for the Tree.
- The Tree only reads that value (`xhcitr/xhcitr.c`, `login_machine`). Its own "Start at login" option is a per-user DWORD under `HKCU\Software\xHCI98\XHCITR`.
- xHCI98 reads and writes nothing of msconfig's store or of `StartupApproved`. Its own uninstall deletes only the live Run value (`tray_run_delete`).

## Causes

1. **A rollback after a false check failure (the reported case).** See the log above. **Fixed:**
   - A rollback now puts back every device first and xHCI98's registrations last. If it stops short, it takes the registrations out again (Q2256).
   - The UAS check accepts a drive that is no longer on xhciuas and logs its binding, status and problem code (Q2258).
   - A UAS drive never rolls the upgrade back. One still on xhciuas, or on rdcuas and not started, is reinstalled by Windows after xHCI98's removals, and the result names it (the maintainers' decision refining Q2258, below).
   - Design record 0056, sections 10 and 11.
2. **xHCI98's INF deleted between stage 1 and the finish.** Not established. In the log, no step of this package removed it. In the 0.1.3.0 gate's Windows 7 x64 reading, xHCI98's INFs stayed until the finish's removals. No private copy is kept (Q2257). The result now says that xHCI98 cannot be put back and that the devices stay on this package's drivers. The user's SetupAPI logs (`setupapi.app.log`, `setupapi.dev.log`) are asked for.
3. **The entry turned off before Setup ran.** msconfig on 2000 to 7 moves a turned-off Run value into its own store, under `HKLM\SOFTWARE\Microsoft\Shared Tools\MSConfig\startupreg\xHCI98 USB Tree`. On 98 SE and ME it moves the value into `Run-`. On 8 and 10, Task Manager records the state in `Explorer\StartupApproved\Run`. Setup read only `Run`. **Fixed** (Q2255, below).
4. **xHCI98's installer run again after the upgrade.** That writes the value again. Not this package's.

## Not established

- Which controller the UAS drive was on at the first start. The log lists it after the ASM1042's root hub, but that does not show its parent.
- Why the drive did not read back started on rdcuas within the check's 60 s. Its binding, its status and its problem code were not logged then. The fixed check logs them.
- What deleted xHCI98's `oem3.inf` between stage 1 and the first start. The user's `setupapi.dev.log` and `setupapi.app.log` have not been read.

## What the user sees, and how to recover

With this branch, a rollback that cannot put the devices back leaves xHCI98's Tree value and uninstall entry removed. Only this package's Tree starts, and the USB devices keep working on this package's drivers. The result and the next Setup run say what is left. When the material is gone, the result says that xHCI98 cannot be put back from its INF. A machine already in the state the report shows can be cleaned in two ways. Setup's offer to try again makes the fixed finishing program take the registrations out again at its next attempt. By hand, delete the HKLM Run value `xHCI98 USB Tree` and the key `Uninstall\xhci98`, which match the drivers in use.

## A UAS drive reinstalled by Windows

The maintainers' decision, which refines Q2258. The question as put: "Upgrade from xHCI98: if a UAS drive fails to move to rdcuas (still on xhciuas, or failed to start), what should Setup's finishing step do?" The answer: "We roll back only the drive, let windows install a new driver for that again?" The maintainers confirmed this reading: a UAS drive problem never rolls back the controllers or the upgrade, and rollback stays for controller failures only; a UAS parent that at the finish's check is still on xhciuas, or is on rdcuas and failed to start, has its device node removed, and its parent hub or port is then re-enumerated so that Windows installs a driver for it afresh; xHCI98's xhciuas service and INF are removed before that re-enumeration, so that Windows cannot pick xhciuas again; the drive's binding, status and problem code are logged before and after; the finish's result names the drive and says "reinstalled by Windows", or, if it still has no working driver, says to unplug and replug it, with no rollback; and the device node's removal is journalled.

- The finish's check never fails on a UAS drive. One still on xhciuas, on rdcuas and not started, or not read, is logged with its binding, status and problem code, and kept in the journal's store; the removals reinstall it if it then reads as on xhciuas, or on rdcuas and not started.
- The finish's removals remove its device node first, then remove xHCI98's device entries, its xhciuas service and its INFs, and only then re-enumerate the drive's parent, so that Windows installs rdcuas, or USBSTOR where the drive offers Bulk-Only.
- The result says "UAS drive <id> reinstalled by Windows", or that it has no working driver and is to be unplugged and plugged in again.

Design record 0056, section 11.

## The turned-off copies (cause 3)

The maintainers' decision on roadmap question 2255: "Fix msconfig case now".

- Stage 1, step 9: after the Run value, Setup deletes the start-up approval (NT) and msconfig's copy (NT, kept whole as a key). On 98 SE and ME it deletes the `Run-` value. Each is a journal entry, so the rollback puts back exactly what was there. An absent one is skipped.
- The finish and the leftover offer remove each copy that names xHCI98's Tree, `XHCITR.EXE` or `XHCITR64.EXE`, whether or not that file is there. They remove the approval once no Run value of that name stays.
- The check for an installed xHCI98 counts a turned-off copy as a leftover, never as evidence. A copy that cannot be read is logged and decides nothing.

The window, the console and the silent runs all behave this way, on 98 SE and ME and on NT, x86 and x64. Design record 0002, sections 6.13 and 6.14; design record 0056, sections 9 and 10.

## Readings

Emulator readings, each single, on Windows 7 SP1 x64 with xHCI98 3.6.0.0 and the published 0.1.5.0 package. The window ran `/unattended /upgrade`. The legs are `tests/guests/upgrade/x98`'s.

- `7x64-present` (job `x98msc-r1`): PASS on every check. The finish logged "check passed", then removed xHCI98's INFs. No `xHCI98 USB Tree` value and no `XHCITR` process remained. A plain upgrade does not leave xHCI98's Tree.
- `7x64-present-nostreams` (job `x98msc-r2`): every controller streamless (`RdcUsbXhciStreamsOff` `2` machine-wide), the StoreJet UAS fixture attached across the restart. The finish's check passed and every removal ended, and `x98-tree-gone` passed. The leg fails its `rebound` and `uas-bound` checks, which expect rdcuas. Streamless, this project's hub reported the drive as a second instance, its serial with `&BOT` and Bulk-Only compatible IDs. Windows' own `USBSTOR` served it, and the data read back whole. The rdcuas instance was not present, so the check took it as absent. Not reproduced: a UAS parent present and not started at the finish.

Emulator readings of the fixed branch and the forced failure, each single, Windows 7 SP1 x64 with xHCI98 3.6.0.0, on the second machine:

- `7x64-present-rbfail` on the published 0.1.5.0 package (job `x98msc-r4`, candidate `be181cab98f722b7`): the defect reproduced. The finish's check failed on the critical device entry naming `xhcicm` ("a filter list names one of xHCI98's filters"); the rollback put back `Software\Microsoft\Windows\CurrentVersion\Run|xHCI98 USB Tree` first, then failed on the controller ("apply failed: PCI\VEN_1B36&DEV_000D..."), and the Tree value stayed registered at every start after (`x98-tree-gone` and `rollback-registrations-out` FAIL).
- `7x64-present-rbfail` on this branch at `1fd0db0b1` (job `x98msc-r3`): the same check failure and controller restore failure at every start; the Tree value never put back (`x98-tree-gone` PASS). That run predates the uninstall entry's reading, so `rollback-registrations-out` is not read.
- `7x64-present` on this branch at `ae9a7696c` (job `x98msc-r5`, candidate `611955d1eab66fb6`): PASS on every required check; the finish logged the UAS parent "passed: binding rdcuas, state 1".
- `7x64-present-nostreams` at `ae9a7696c` (job `x98msc-r5`): the drive bound to USBSTOR under its `&BOT` identity with a disk on `disk`, Bulk-Only transport, at A0 and A1; the finish's check passed and the Tree was gone. That runner judged the USBSTOR disk as missing; the evaluator now reads it (`uas-bound` PASS on replay).
- `7x64-present-uasredo` at `44b2ec892` (job `x98msc-r7`): PASS on every required check. After stage 1 the drive's key named a filter service that does not exist; at the finish the check logged "UAS parent USB\VID_46F4&PID_0003\X98UAS01 not working on rdcuas: binding rdcuas, state 0, status 0x01806400, problem 19" and passed with no rollback; the removals removed the drive's node, removed xHCI98's entries and INFs, re-enumerated `USB\RDCUXHCI_ROOT_HUB\4&1E07C8A8&0&0`, and the drive came back on rdcuas, started; the result read "done; ...; UAS drive USB\VID_46F4&PID_0003\X98UAS01 reinstalled by Windows". The controllers stayed on this package's drivers, the drive read and wrote, and the Tree and uninstall entry were gone.
- `7x64-present` at `44b2ec892` (job `x98msc-r7`): PASS on every required check.
- `7x64-present-nostreams` at `44b2ec892` (job `x98msc-r7`): every required check passed (the drive on USBSTOR under its Bulk-Only identity); the bridge answered incomplete only because the Tree's eject reading, which the leg does not judge, was unread. The bridge now leaves an unread check the leg does not require out of its answer.

Rounds of all four legs (`7x64-present`, `-nostreams`, `-rbfail`, `-uasredo`) on the later heads of this branch, Windows 7 SP1 x64, each leg single, on the second machine:

- At `81ae742cd` (job `x98msc-r11`), `9b47efa12` (job `x98msc-r17`), `3b7440c60` (job `x98msc-r18`), `6037a4ef8` (job `x98msc-r19`) and `b2ea76442` (job `x98msc-r20`): PASS on every required check of every leg.
- At `144001f3e` (job `x98msc-r21`, candidate `2bc638660980cf62`): PASS on every required check of every leg. `-rbfail` ended "stopped after 3 attempts; state rollback failed; xHCI98's Tree and uninstall entry removed", the Tree value and uninstall entry out at every start after (`rollback-registrations-out` PASS). `-uasredo` logged the drive not working on rdcuas, its node removed, its parent re-enumerated with `0x00000000`, and the drive reinstalled by Windows; the result named it (`uas-reinstalled` PASS).

The host suites are `tests/host/test_upg.c`, `tests/host/test_left.c`, `tests/host/test_x98.c` and `tests/host/test_jrn.c`.

The plain upgrade, the forced check and restore failure, and the drive on Bulk-Only are read above. Still owed on Windows 7 SP1 x64, reading Run in every view, msconfig's store and the process list after each stage: the upgrade with the entry turned off first.

A Windows 10 x64 leg with the entry turned off in Task Manager is also owed.
