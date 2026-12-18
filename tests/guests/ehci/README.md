# Windows 2000 and XP on QEMU's ICH9 EHCI set: rdcuehci.sys

A scripted reading of this project's EHCI driver, `rdcuehci.sys` installed from its INF, on Windows 2000 SP3 and Windows XP on QEMU's ICH9 set (`ich9-usb-ehci1` with its three `ich9-usb-uhci1` to `uhci3` companions): a full-speed keyboard on a companion's port, which Windows' own driver serves, and a high-speed stick on the EHCI, which the driver serves. The keyboard takes `usb_version=1` because QEMU's HID devices are high speed by default; `usb-storage` is a USB 2.0 device already and has no such property in the QEMU the reading uses. It is the reading design record 0052, section 9.3 asks for: on the systems where nothing should change, the EHCI as before and no UHCI or OHCI touched by this image. What it was first read with is in `docs/testing/rdcuehci-ich9-2000-xp.md`.

The method is reading E0's (`tests/guests/README.md`, `run_e0.py`): the same machine for each system, a medium made by QEMU's `vvfat` driver over a folder, a stick made from a folder by `qemu-img`, a qcow2 overlay of an installed image (the image is only read), QEMU headless with QMP, the guest reporting on COM1, port 0xE9 kept for the qemu flavour's log, the keyboard bound to the display so that keys sent to that console reach the USB keyboard alone, and the dialogs the host knows answered as they come (`tests/guests/screens.py`). The controller and the devices are the ones the earlier hand-driven readings used (`tests/guests/rdcu-9x/vm9x.py`, `--controller ich9`; design record 0015, section 9.2).

## Files

| File | What it does |
|---|---|
| `run_ehci.py` | One reading on one guest: the overlay, the medium (the guest scripts, `RDCUDEV.EXE`, the package's `nt-x86` folder as `PKG`, `RDATA\RAND.BIN` and `RDATA\TESTDATA.BIN`), the stick, two cold starts, the host's answers, the record and the verdict |
| `ehci_eval.py` | The pure functions the reading is judged by: the tree `RDCUDEV tree` prints, the devices `RDCUDEV show` prints, the driver's log on port 0xE9, the guest's check lines and the stick read back on the host; `evaluate` answers each check, `verdict` the exit code |
| `test_ehci_eval.py` | The host self-test of `ehci_eval.py`, of the formats it parses and of the guest scripts' labels, with an altered copy per check proving it can fail (`python -I -B test_ehci_eval.py`; no guest) |
| `guest\EHLEG.CMD` | The guest side: `install` has `RDCUDEV havedisk` install `PKG\RDCUEHCI.INF` on the EHCI and reports the tree, the controller, the root hub and the service; `read` reports the tree and the controllers, waits for a line typed through the USB keyboard alone, writes and reads the stick, and switches off |
| `guest\RFAIL.REG`, `guest\RFAILOFF.REG` | The qemu flavour sets the machine-wide late start fault to 1 and then 0 |
| `guest\EHKBD.CMD` | The line the host types through the USB keyboard: the token on COM1 and in `C:\EHCI\KBD.ON`, which `EHLEG.CMD` waits for |

## The machine

`-machine pc` (2000: `pc,acpi=off -cpu pentium3,-apic -m 512` and Cirrus VGA; XP: `-cpu pentium3 -smp 1 -m 1024` and standard VGA), TCG, no network, the disk overlay on IDE 0 master, the medium (QEMU's `vvfat`, `snapshot=on`, writes discarded) on IDE 0 slave, and the ICH9 set: the EHCI at 00:1d.7 and the three UHCI companions at 00:1d.0 to 00:1d.2, their ports routed from the EHCI's. From power-on at every start: `usb-kbd` full speed (`usb_version=1`) on port 1, which a companion's port owns, and `usb-storage` high speed (`EHSTICK0001`; QEMU's storage device is USB 2.0 already and takes no `usb_version`) on port 3, which the EHCI owns. `isa-debugcon` is on port 0xE9, COM1 goes to a file, and `-action reboot=shutdown` makes every restart end QEMU (the host starts again).

## A reading

```
python run_ehci.py one --guest xp --base IMAGE --package OUT\PKG\QEMU --tool TOOL --work WORK --port 48930
```

`--device uas` (design record 0079, section 6) puts QEMU's `usb-uas` on the EHCI's port 3 in place of the stick, its disk a `scsi-hd` on the stick's image, and `--uas-pkg DIR` names a folder with `RDCUAS.INF` and `RDCUAS.SYS` (rdc-usb-function-drivers' UAS front end), copied into the medium's `PKG`. In the read start the guest installs `PKG\RDCUAS.INF` with `RDCUDEV havedisk`, by the class id and, where the tool does not take it, on the instance whose serial the rig gave the device (`EHUAS0001`); a restart it asks for is one more cold start. The `stick` check then reads the UAS devnode: service `rdcuas`, problem 0, on the driver's root hub, and no `Prot_50` among its compatible ids (`RDCUDEV snap`). `--device stick`, the default, is the reading described below.

`--package` is a package folder with `nt-x86\rdcuehci.inf` and `rdcuehci.sys` (scripts\make-packages.ps1's `out\pkg\<flavour>`), or that family folder itself; `--tool` holds `RDCUDEV.EXE` (tests/guests/rdcu-nt's `build-rdcudev.cmd`, x86). `--flavour qemu` (the default) says the package writes its log to port 0xE9; with `--flavour release` the two log checks are not read. `--layout` overrides the host's keyboard layout (the images are Dvorak; the rig tries both when a typed line does not arrive).

1. **b1, install.** After the desktop, the Found New Hardware wizard for the controller is cancelled and the media's letter (`D:`, else `E:`) is found by typing `EHLEG.CMD <letter> install` into Start, Run. `RDCUDEV havedisk` installs `PKG\RDCUEHCI.INF` on `PCI\VEN_8086&DEV_293A`; the host answers the unsigned-driver question as the watcher knows them: 2000's "Digital Signature Not Found", and XP's "Hardware Installation" warning, which this rig's XP base shows at 640x480 and the watcher finds there by its warning triangle (Continue Anyway; `screens.Watcher`'s `any_size_logo`). A later wizard is walked with its defaults. After a minute the guest reports the tree, the controller, the root hub and the service, and switches off.
2. **b2, read.** Cold start with both devices present from power-on. The guest reports the tree and the controllers (`PCI\VEN_8086&DEV_293`), the driver's root hub, Windows' root hubs, `USB\VID_` and `USBSTOR\DISK`, the service, and the log door's export of the first controller (`RDCUDEV logx RDCUEHC0`). It then says `EH WANT kbd`; the host opens Start, Run through the USB keyboard alone and types `EHKBD.CMD <token>`, and the guest says whether the token arrived within 240 s. Then it waits up to 300 s for a drive whose root holds `TESTDATA.BIN`, copies `RAND.BIN` to it as `EHSTICK.BIN`, compares it byte for byte and compares `TESTDATA.BIN` with the medium's, and switches off. On the host the stick image is read back and `EHSTICK.BIN` compared with `RAND.BIN` by SHA-256.

A start that shows XP's boot screen again has restarted: the driver's install can restart the system. XP's screen saver, after ten minutes with no key, is the same flag on black, so the watcher sends a Shift first and takes the screen for a restart only when the flag is still there after it (issue 0033). The rig ends that start at once (`screens.xp_boot`) and tries the phase again from a cold start, up to three starts (b1, b1b, b1c; then the reading fails as not ended). `--starts N` (1 to 26, default 3) allows more: 2000's base shows the msgina box at most starts under load (question 235), and the final smoke leg runs it with `--starts 16`.

2000's base shows "The Logon User Interface DLL msgina.dll failed to load" at some starts (question 235); the host sends Enter at the first still screen and starts the phase again when a Restart ends QEMU. XP's Standard PC HAL stops at "It is now safe to turn off your computer", so QEMU is ended by the host once that message is read on the screen and the disk is still: `screens.poweroff_screen` compares a band of the screen with the message's own pixels, taken from the rig's captures of XP's last screen at 640x480 (four, from two smoke runs, the same pixel for pixel), so a still screen of other text (a halt or stop message) is not taken for it. No capture of 2000's last screen was kept, so the host does not end a 2000 guest: a 2000 start is seen off only when QEMU ends by itself with exit 0. A wait that times out is a start that did not switch off.

## The checks

`ehci_eval.evaluate` answers these, and `run_ehci.py` writes them to `result.json` and `summary.txt`:

| Check | What it rests on |
|---|---|
| `install` | `EH EXIT install-havedisk 0` (3, a restart needed, is the next start's) |
| `driver` | the controller `PCI\VEN_8086&DEV_293A` and `USB\RDCUEHCI_ROOT_HUB` present, problem 0, started; `rdcuehci` running |
| `ehci-log` | one controller start a boot (`of memory` where the image writes the window's kind), the core found the EHCI alone, and the driver started it alone at 6 ports; no UHCI or OHCI named, no start `of ports`, no function not found. Not read with `--flavour release` |
| `companions` | each of `PCI\VEN_8086&DEV_2934` to `2936` present, problem 0, started, with the service it had before the install and not `rdcuehci`; the baseline is the first complete snapshot, so a retry's snapshot of a system an earlier attempt changed is not it |
| `kbd` | the token typed through the USB keyboard arrived, and the keyboard's devnode is problem 0 on Windows' own `USB\ROOT_HUB` |
| `stick` | the guest's write and read passed, the host's read-back is equal, and the stick's devnode is problem 0 on the driver's root hub |
| `ended` | the read start said `EH END` and the machine was seen to switch off (QEMU ended by itself with exit 0, a crash not counting, or XP's safe-to-power-off message read on the screen). The script says `EH POWEROFF` before it asks, so that line alone is the request, not the switch-off: the host records whether each start was seen off, and a wait that times out is a fail |
| `logdoor` | in the read start, `RDCUDEV logx RDCUEHC0` (the log door, `IOCTL_RDCU_LOGX`, design record 0064) walked the first controller's combined export to its end line with at least one entry and `errors 0` |
| `tree-settings` | only with `--tree RDCUTR32.EXE`, which the rig puts on the medium (design record 0255, task 18.9): in the read start `RDCUTR32 /set /show` lists the "USB 2.0 and 1.1 (rdcuehci)" tab with each of its seven listed rows (not `RdcUsbLogVerbosity`, which the Logging level window sets), `RdcUsbVendorConfig` as the INF wrote it (1) and `RdcUsbForceBulkOnly` as 0; `RDCUTR32 /set RdcUsbVendorConfig=0 ehci:RdcUsbForceBulkOnly=1` (the shared name by its `ehci:` key) ends 0, 3 or 4; the list after it shows the two values set; the guest puts both back (exit 0, 3 or 4) and a third list shows the INF's values again. Each list ends 0, and each value is compared as the number the row shows (an absent or machine-wide reading is not taken). The rows are read with the Tree's wraps at 79 columns undone |
| `tree-registry` | only with `--tree`: after each of the three lists the guest reads the USB class's driver keys (`REG QUERY ... /s`) and the machine-wide key `Services\RdcUsb` with `REG.EXE`, apart from the Tree; every key whose `DriverDesc` is rdcuehci's controller's holds the two values as the list says (1 and 0, 0 and 1, 1 and 0; a `REG_DWORD` or four bytes of `REG_BINARY`), the same key each time, a `REG_DWORD` after each write, and the machine-wide key as seeded before the first list (`REG ADD`, the INF's 1 and 0). Then the fallback phase: `RdcUsbVendorConfig` deleted from the EHCI's driver key (named by `RDCUDEV show`'s `driver =` line) and 0 set machine-wide; the fourth list must show 0, and `/set RdcUsbVendorConfig=0` must write a `REG_DWORD` 0 into the driver key (`tree-reg4`, `tree-reg5`) |

Exit: 0 every check passed, 2 the reading ended and a check failed or was not read, 1 it did not end, 4 a file is missing or an argument is not taken. A run writes `<work>/<guest>/`: the overlay, the medium, the stick, `serial-<start>.log`, `debugcon-<start>.log`, `cmdline-<start>.txt`, `host.log`, `screens/`, `result.json` and `summary.txt`. Nothing of it is tracked.

## The failed-start reading (design record 0261)

```powershell
python -I -B tests\guests\ehci\run_ehci.py one --guest xp --base XP.qcow2 --package out\pkg\qemu --tool TOOL --work WORK-XP --port 48930 --flavour qemu --fail-start --tree RDCUTR32.EXE
```

Run from the repository root. The install start sends its usual readings, sets the machine-wide `RdcUsbQemuStartFailLate` to 1 with `RFAIL.REG`, and switches off. On the next cold start, `EHLEG.CMD failstart` sends `RDCUDEV show`'s controller state and whole driver-key record (`ctrl-failstart`). The host checks `PCI\VEN_8086&DEV_293A`, `USB 2.0 Enhanced Host Controller (RDC)`, service `rdcuehci`, problem 10 and the test-build record with step 14, status `C0000001` and detail 3. `RFAILOFF.REG` sets the fault to 0 and RDCUDEV disables and enables the controller. The script sends the dump again (`ctrl-failstart-cleared`) and the host checks problem 0, started, and the cleared record. The guest sends a read-back of the setting after each change.

With `--tree`, the guest sends both `/report` files (`report-failstart` and `report-failstart-cleared`). The failed report shows `not started (Code 10)`, `Driver log (rdcuehci)`, the record, and why XP cannot read the controller log. The second report lists the running controller with its root hub and log pointer. Each report must finish with exit 0 and the complete end line. This mode replaces the keyboard, stick and Tree settings checks with the failed-start checks. The final start must say `EH END failstart` and switch off.

## What it does not read

98 SE and ME on the same set (the hand-driven `rdcu-9x` readings, design record 0015, section 9.2, and the 9.3 legs that use them), the release flavour's log (it writes none), a hub or a composite device, and the Device Manager's own disable and enable.

## UHCI and OHCI standby

`run_sleep.py` reads issue 0097 on the power rig's XP SP3 ACPI base.
It uses one virtual CPU, QXL and `PIIX4_PM.disable_s3=0` on the QEMU pc
machine. Set `RDCU_QEMU_ACCEL=whpx` and run the power rig's XP QXL S3
control first. The base is opened through a new overlay for each controller.

The rig derives a test INF in a new scratch package directory. It adds
the PIIX3 UHCI (8086:7020) or PCI OHCI (106B:003F) and its RDC root hub
to the XP models section. The OHCI test INF sets
`RdcUsbOhciOutPackets=32` to stay within QEMU's OHCI OUT transfer limit
(design record 0246). Have Disk installs the qemu build. A BOT stick is on
that controller from the install start. In the read start, the guest
writes and compares a file on the stick, calls PSLEEP, compares the old
file after the QMP wake, and writes and compares a new file. The host
checks both files against the stick image and records the controller,
USB storage devnode, service and E9 start, suspend and resume evidence.
The result records any controller restart that the driver logged.

```
python -B run_sleep.py --selftest
python -B run_sleep.py --controller uhci --base IMAGE --source QEMU_BUILD --package NEW_SCRATCH_DIR --work WORK --port N --qemu QEMU.EXE --e0cm E0CM.EXE --e0help E0HELP.EXE --psleep PSLEEP.EXE --xp-qxl QXL_DIR --rdcudev RDCUDEV_BUILD
```

Use the same QXL and helper inputs as the power rig. For optional
pre-standby playback, build `guest\playusb.c` with Visual C++ 6.0 and
`winmm.lib`, and pass the executable as `--audio PLAYUSB.EXE`. The guest
plays and closes the wave output before asking for standby. The audio
reading also checks for nonzero samples in the QEMU WAV capture.
