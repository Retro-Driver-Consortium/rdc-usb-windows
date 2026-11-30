# 0031 - Windows ME: the shut down stops at a black text screen, with and without a USB Tree level change before it

**State:** open; emulator; cause not established. No code cause linking the stop to the level change it was first seen after has been shown: `rdcuxhci.sys` reads its two log values only when its controller starts, so a value the USB Tree writes while the driver runs changes nothing in it until the next start (below, "What the code shows"); and a stop at the same screen was seen at the end of an install's start, with no USB Tree run in it and the controller not started by the driver. Where the processor is at the stop has not been read; the rig now records it (below, "What the next reading records").

## Seen

Every reading: Windows ME, a qcow2 overlay of xHCI98's ME image (`winme-stock-base.qcow2`, the base only read), QEMU 11.1.0 (commit `e470268ff4`; one exit matrix run did not record its version) the ME machine of `tests/guests/run_e0.py` (`-machine pc -cpu pentium3 -m 256`, TCG unless the run's environment asked otherwise; the driver log's leg records TCG), `qemu-xhci` with `p2=4,p3=0`, `rdcuxhci.sys` installed by `RDCUINST.EXE /yes`. Each start ends with the guest's `E0 POWEROFF` line and `rundll32.exe shell32.dll,SHExitWindowsEx 5`; the host ends QEMU 420 s after that line if the guest has not switched off (`tests/guests/run_e0.py`, `wait_off`). Each stopped start's last screen (`-end.png`) is black, 720 by 400 (a text mode); two of the four show a cursor at the top left.

**The driver log's leg** (`tests/guests/logs`, `docs/testing/driver-log-levels-debugview.md`), two runs, `rdcuxhci.sys` in its release flavour. What each start did before its `E0 POWEROFF`, and how that start ended:

| Start | Before `E0 POWEROFF` | Run 1 | Run 2 |
|---|---|---|---|
| 1 | The install: "installed, restart pending (rdcuxhci 0.1.0.0, problem code 2)", exit 3 | off 5 s after the line | off 5 s after |
| 2 | The first start with the driver: the stick plugged, written and read; `RDCUTREE /report`; `/set RdcUsbLogDebugView=1` (exit 3); `/setlevel rdcuxhci=0` (exit 0) | stopped: ended by the host after 421 s | stopped: ended after 420 s |
| 3 | The stick; `/report`; `/setlevel rdcuxhci=1` (exit 0) | off within 4 s of the box's answer | the same |
| 4 | The same, `/setlevel rdcuxhci=2` | off within 4 s | the same |
| 5 | The same, `/setlevel rdcuxhci=3` | off within 4 s | the same |
| 6 | The same, `/setlevel rdcuxhci=4` (exit 0) | stopped: ended after 420 s | off within 4 s |
| 7 | The stick; `/report`; `/set RdcUsbLogDebugView=0`: "Nothing was changed: every value already had the value given." (exit 0) | off within 4 s | the same |
| 8 | The stick; `/report`; `E0CM.EXE tree` | off 5 s after the line | the same |

The starts from 3 to 7 that switched off ended within 4 s of the host's answer to the Tree's box; their `E0 EXIT` and `E0 POWEROFF` lines are in the guest's serial logs (`serial-b3.log` to `serial-b7.log`), not in `host.log`, which records the box and then the end of QEMU. Run 1's start 6 instead ended after 420 s; its `E0 EXIT level-4 0` and `E0 POWEROFF` lines are also in `host.log`.

**The other ME readings** of this repository's rigs whose `host.log` times the shut down (the exit matrix, `tests/guests/matrix`, in five runs; the install log's and the device names' legs, one run each): of 18 starts timed so (one of them an exit matrix run's continuation start), 17 switched off within 30 s of `E0 POWEROFF` (16 within 6 s), and one stopped at the same black text screen and was ended after 420 s: the install's start of an exit matrix run, whose install answered "installed, restart pending (rdcuxhci 0.1.0.0, problem code 2)", exit 3, with no `USB\RDCUXHCI_ROOT_HUB` device in the installer's device listing after it. No USB Tree command ran in that start. A further start of that run, after the configuration manager's remove and rescan, ended at "Disk Write Error ... drive E:" instead, a different stop, not counted here. None of these runs used `/setlevel`.

`docs/testing/installer-decisions-68-76.md`, note 4: an ME start in which ME set up its own hardware, before anything of this project was installed, "did not switch off within 400 s"; its screen is not recorded there, so whether it is this stop is not known.

**What the stop loses.** The logging-setting changes below were absent at later starts: in both runs of the log's leg, start 3's report read level 2, not the 0 start 2 had set, and start 7's `/set RdcUsbLogDebugView=0` found the value already 0 (start 2 had set it to 1); in run 1, starts 7 and 8 read level 3, not the 4 start 6 had set. The starts after two of the stops (run 1's start 7; the exit matrix run's next start) opened with ScanDisk's "Improper shutdown detected"; after the others no screen was kept.

**The install and update by hand** (`tests/guests/byhand9x`, its first ME smoke, one run): `rdcuxhci.sys` of the package's `98-me` folder, installed through the Add New Hardware wizard by keys, the debug console lines of the build the package carries in `debugcon-<start>.log`. Starts 2 and 3 switched off 5 s after their `E0 POWEROFF`. Start 4, a cold start followed by plugging the USB keyboard and the stick, then writing and reading the stick, did not switch off and was ended by the host 424 s after its `E0 POWEROFF` line; its last screen (`b4-end.png`) is black, 640 by 480. The processor, read 60 s and 300 s after the line, three times each (`poweroff-regs-b4-60.txt`, `poweroff-regs-b4-300.txt`): protected mode, CPL 0, CS 0028, not halted, EIP at C000B5B7 to C000B63A in three readings and C00138C1 to C00138C2 in three. Which module those addresses belong to is not read. The driver's last debug console lines in start 4 are the power requests (`power minor, type, state` 00020006 and 00020104), `quiesce: halted`, `SuspendController: halted`, `save: declined` and `transfers cancelled=00000004`, with nothing after them; start 2, which switched off, ends with the same lines up to `save: declined`, with no `transfers cancelled` line. Start 3 ended with the driver's release (its controller had been removed in that start by the rig's keys, a fault of the rig, not of the driver). So the stop is reached after the driver has halted its controller, with the processor running in ring 0; whether the cancelled transfers or anything of the driver's plays a part is not known from one stop.

## What the code shows

- **The level change.** `RDCUTR32 /setlevel` (`src/tree/rdcutree.c`, `run_setlevel` and `lv_set`) reads the device tree through the configuration manager's `CM_*` routines, as `/report` does; writes `RdcUsbLogVerbosity` with `RegSetValueExA` into each controller's driver key (or the machine-wide value, where that is set); reads it back; shows its box; and exits. It opens no device, sends no IOCTL, stops or restarts nothing, and starts no thread but the one every mode starts (`watch_start`: a hidden window that counts `WM_DEVICECHANGE`, ended with the process).
- **The driver.** `rdcuxhci.sys` reads `RdcUsbLogVerbosity` and `RdcUsbLogDebugView` in `hcdReadLogSwitches` (`src/wdm/rdcu_hcd_ctl.c`), called only from the start's read of its values (`hcdReadValues`) and from a refused start's record (`hcdLogRefused`). Nothing in `src/wdm` watches the registry (no `ZwNotifyChangeKey`). A value written while the controller runs is not read until its next start, and no path of the driver acts on the write.
- **The level in force.** The starts that stopped ran at level 2 (start 2) and level 3 (start 6), as their reports say (`REP2D0.TXT`, `REP3D1.TXT`); starts 3 to 5, which switched off, ran at levels 2, 1 and 2. Start 6 ran at level 3 in both runs and set 4 in both: it stopped in run 1 and switched off in run 2.

So the readings tie the stop to no step of the level change, and the code gives the written values no way to reach the driver before the next start; the registry write itself, or another effect of the command at the shut down, is not ruled out. Each stopped start had written to the registry in that start (the install, or the Tree's values); so had starts 3 to 5, which switched off.

## Not known

Where ME stops: in a driver's or a VxD's shut down, in ME's own last steps, or in the emulated machine's power-off (ACPI S5); whether `rdcuxhci.sys` running is needed for it (the install's stop had the controller not started by the driver, problem code 2); whether it happens on ME with no driver of this project's installed (the settling start above is the one candidate); whether 98 SE does the same.

## What the next reading records

`tests/guests/run_e0.py`'s `wait_off`, which every leg built on it uses: on 98 SE and ME, a guest still running 60 s and 300 s after `E0 POWEROFF` has the processor's registers read three times, 2 s apart (QEMU's `info registers`), kept in `poweroff-regs-<start>-<seconds>.txt`, with one line each in `host.log` (CS, EIP, CR0's PE bit, CPL, HLT): protected mode at a VxD's address, real mode (PE 0), or halted. `qemuguest.py --self-test` reads the summary from three register texts (protected mode, real mode, none). Read at one stop so far: the install and update by hand, start 4 (above, "Seen").

## What would close it

The place of the stop read at a stopped start, and from it either a cause in this project's code, fixed and read again, or a record that the stop is ME's own or the emulated machine's, read with no driver of this project's loaded.
