# tests/guests/rig98

Scripted install-and-use readings on Windows 98 SE and Windows ME, one controller type a run: the package's driver put on the controller through the system's own Add New Hardware wizards by keys from the host, a restart, then a start with a USB keyboard and a stick, with attachment timing described under "A reading". The rig reads a token typed with the USB keyboard and checks the stick's enumeration. The drive reading writes and compares a file and reads it back from the stick image on the host. It is the scripted form of the hand-driven readings of `tests/guests/rdcu-9x/README.md` (`vm9x.py`, which this rig imports for the machine and the medium and does not edit). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). A run is built, not read, until a record in `docs/testing/` says what it showed.

## Controllers

| `--controller` | Machine | What the package puts on it |
|---|---|---|
| `ich9` | QEMU's ICH9 EHCI at 00:1d.7 with its three UHCI companions at 00:1d.0 to .2; the keyboard full speed (`usb_version=1`, a companion's), the stick high speed on the EHCI (attached after the keyboard check for the 98 SE enumeration-only leg) | `rdcuehci.inf` on the EHCI; the companions keep Windows' own driver |
| `xhci` | `qemu-xhci`, four USB 2.0 root ports | `rdcuxhci.inf` |
| `uhci` | one PIIX3 UHCI | nothing: Windows' own driver serves it; the reading shows the package's folder changes nothing |
| `ohci` | one `pci-ohci` | as `uhci` |

## The control reading

`--driver xhci98` (with `--controller xhci`) puts xHCI98's own driver on the controller in place of the package's: `--package` is xHCI98's release folder (its `98-me` holds `xhci98.inf` and `xhci98.sys`), the install row expects the INF's description, the driver file is `XHCI98.SYS`, and the driver's log is not read (xHCI98 writes none to port 0xE9). The other rows are the same. `../matrix/pairverdict.py` pairs the two records ("The control reading" in `../matrix/README.md`).

## The WINUSB control

`--driver winusb` (with `--controller ich9` or `xhci`) puts WINUSB's own Windows 9x driver on the controller in place of the package's, through the same Add New Hardware wizards: `--package` is the WINUSB snapshot's `bin/WIN9X` (`WINUSB.INF`, `WINUSB.VXD`, `WINUSB.PDR`, `WINUSBW.SYS`). The INF matches by class code, so the install row expects a class key whose `DriverDesc` holds `WINUSB`, the driver file is `WINUSBW.SYS` in `SYSTEM32\DRIVERS`, and the driver's log is not read (WINUSB writes to port 0xE9 only with its `/D` option). Use `--stick-rw drive` to ask for the stick's write and read-back (WINUSB serves storage itself on 98 SE). It is a control, like the xHCI98 one: a finding that is ours and not the emulator's or the rig's shows as a reading that passes with WINUSB and fails with the package's driver.

## A real device

`--real rtl8157` (with `--controller xhci` or `ich9`) passes a real device by QEMU's `usb-host`, by its vendor and product ids alone (`0BDA:8157`, a Realtek RTL8157; nothing else on the host is attached), in place of the stick. With `xhci`, every start then has `qemu-xhci,p2=4,p3=4`, so the controller is the same at the install as at the use start; the device is plugged on bus port 4 after the keyboard, and takes that connector's SuperSpeed port. With `ich9`, every start keeps the standard four-device controller (one EHCI and three UHCI companions); the keyboard uses a companion, and the real device is plugged on EHCI port 4 at high speed (480 Mb/s). No driver for it is installed: its Add New Hardware wizard is answered as a HID wizard is (98 SE) or with Enter (ME), and the reading is its enumeration. After the token, the device is unplugged; there is no stick, no write and no read-back. `usb-host`'s `pcap=` captures its traffic to `usbhost-use.pcap`. The rows `stick-enum` and `stick-rw` are replaced by `real-enum` (QEMU's `info usb` gives 5000 Mb/s on `xhci` or 480 Mb/s on `ich9`; on `xhci` the driver's device or slot record also says super speed in the qemu flavour; `Enum\USB` holds an instance of it) and `host-libusb`. Under rdc-usb-class-drivers' design record 0017, section 5.1, the host reads QEMU's output every 2 s while the device is plugged: the line `libusb_kernel_driver_active: -12 [NOT_SUPPORTED]` is counted apart, and any other libusb line takes the device away, ends QEMU and fails `host-libusb`.

## Files

| File | What it does |
|---|---|
| `run_rig98.py` | One reading: the overlay and medium (`vm9x.py new`), the install starts (the wizards answered by `rig98_plan.py`, then `RDSNAP.BAT`), the use start (device wizards, the registry snapshot, the USB keyboard token, the stick checks, and shut down), the read-back, the record and the exit code |
| `rig98_eval.py` | The pure functions the reading is judged by: the guest's lines, the registry exports `RDSNAP.BAT` sends, the driver's log on port 0xE9, the rows and the verdict |
| `rig98_plan.py` | Which wizard of a start gets which answer, the keys of each answer, the count of wizards the screens show, the devices on QEMU's command line |
| `test_rig98_eval.py` | Host self-test of the two modules above, with an altered copy per check proving it can fail (`python -I -B test_rig98_eval.py`; no guest) |
| `guest/RDEND.BAT` | `RD END` on COM1 |
| `guest/RDFAIL.BAT`, `guest/RDFON.REG`, `guest/RDFOFF.REG`, `guest/RDFRUN.REG` | The failed-start reading's steps: the late start fault on and off, the Tree's start at login, and the Tree's unified report files on COM1 |
| `test_rig98_failstart.py` | Host self-test of the failed-start reading's rows (`python -I -B test_rig98_failstart.py`; no guest) |

The other guest scripts are `rdcu-9x/guest`'s (`RDSNAP.BAT`, `RDSTICK.BAT`, `RDKBD.BAT`, `RDSEND.BAT`).

## A reading

```
python run_rig98.py one --guest 98se --controller ich9 --base IMAGE --cdrom CD.iso --package OUT\EHCI --work WORK --port 48950 [--flavour qemu|release] [--stick-rw drive|none]
```

`--package` holds the controller's INF and SYS, or has a `98-me` folder that does. `--flavour qemu` says the driver writes its log to port 0xE9; the release flavour writes none, so the log row is not read and the stick row falls back to the registry, which does not give the speed. `--stick-rw none` (the default for 98 SE, question 1398) is for a system that has no storage class driver, in the system or the package (98 SE has none of its own): the row is then information, not required; `drive` (the default for ME) requires it. 98 SE needs `--cdrom` (its HID and storage files); ME finds its own.

1. **Install starts.** No device on the controller. The wizards come in order; each is answered by its kind: Enter (and the copy prompts' folders in turn, the CD's `E:\WIN98` twice because the Insert Disk box before a prompt takes one turn), or, for the first page of a wizard for a device that is not a companion controller (told apart on 98 SE by its pixels measured from the window's title bar, `MARKS`), the keys of `DRIVER_STEPS` (the location `D:\RDCU`). ME has no marks: its wizards are told apart by their order, `install_plan`. A desktop of 98's own navy and the guest's own batch window are not taken for a dialog. A restart question ("System Settings Change", found by its title's pixels) is answered Yes (Enter) in an install start, and No (Alt+N) every time in the use start: QEMU ends at the restart (`-action reboot=shutdown`) and the next start, which has no wizard left, is the one `RDSNAP.BAT` reads. When the wizards end with the guest still running, they are given a minute with no dialog, then `RDSNAP.BAT` reads the registry. Another start is made while the install is not yet there (at most `--max-installs`).
2. **Use start.** The keyboard and stick normally start on QEMU's command line. On xHCI the rig plugs both after the desktop has been quiet (see `docs/testing/rig98-shakedown.md`). On 98 SE, `HID_STEPS` walks the HID wizard. The rig runs `RDSNAP.BAT use`, types `K123456` through the USB keyboard alone (Start, Run), runs `RDSTICK.BAT D stick RAND1.BIN` and `RDEND.BAT`, then shuts down.
   - On 98 SE with `--controller ich9 --stick-rw none` and the emulated stick, the keyboard starts alone on its UHCI companion. After the HID wizard and the token check, the rig plugs the stick into EHCI port 3. If the storage wizard opens, the rig sends Escape from its stable welcome page using the existing page marks. Once the desktop settles, the rig runs `RDSNAP.BAT use` and `RDEND.BAT`. This leg skips the guest write/read command. A device wizard that keeps the desktop blocked until the deadline leaves a screen and an incomplete reading.
3. **Read-back.** For a drive reading, `RAND1.BIN` read from the stick image and compared with `RAND.BIN` by SHA-256.

## The rows

| Row | What it rests on |
|---|---|
| `install` | the controller's `Enum\PCI` key names a USB class key (`USB\nnnn`) whose `DriverDesc` is the INF's description exactly. For `uhci` and `ohci` the row `system-driver` instead: a class key with a description that is not the package's |
| `driver-file` | the driver's file in `SYSTEM32\DRIVERS` |
| `driver-log` | the driver's log says it started N ports (qemu flavour, `ich9` and `xhci`) |
| `started` | the configuration manager's problem of the controller's devnode is 0 and its status has DN_STARTED |
| `companions` | each companion has a class key with a description that is not the package's (`ich9`) |
| `kbd` | the token arrived through the USB keyboard |
| `stick-enum` | qemu flavour on `xhci`: `Enum\USB` has the stick instance and the address, port and slot counters advance at high speed for descriptor `46F40001`. On `ich9`, the log's device record names the stick and its speed. Registry-only checks read the instance key for presence |
| `stick-rw` | `RDSTICK.BAT`'s write and read and the host's read-back. `--stick-rw none` makes this row optional |
| `ended` | the use start said `RD END` |

Exit: 0 every required row passed, 2 the reading ended and a row failed or was not read, 1 it did not end, 4 a file is missing. A run writes `<work>/<guest>/`: the overlay, medium, stick, `serial-<start>.log`, `debugcon-<start>.log`, `cmdline-<start>.txt`, `host.log`, `screens/`, `result.json`, `summary.txt` and `log-*.txt` (the guest's registry exports). Nothing of it is tracked.

## What it does not read

Windows 98 FE (no image), a hub, a composite device, Device Manager's disable and enable, and the wizards' own text. ME's wizards are told apart by their order in the start and 98 SE's by pixels measured on one image: another order, or a screen that differs, is not reported as such; the checks fail and the kept screens show where.

## The failed-start reading (design record 0261)

`--fail-start` (with `--controller xhci` or `--controller ich9`, `--flavour qemu` and `--tree <RDCUTR32.EXE>`, which goes on the medium as `RTREE.EXE`): once the install is read, `RDFAIL.BAT on` sets `RdcUsbQemuStartFailLate` to 1 (`RDFON.REG`) before the shut down, so the next start, `fail`, fails the controller's start. That start sends `RDSNAP.BAT fail` and the Tree's report (`RDFAIL.BAT tree`, `fail-report`), then sets the fault to 0 (`RDFOFF.REG`) and shuts down; the start after it, `clr`, sends `RDSNAP.BAT clr`, the report again (`clr-report`) and `RDEND.BAT`. `RDFAIL.BAT on` and `off` each send the machine-wide key back (`fault-on`, `fault-off`). The rows, besides `install`: `armed` and `disarmed` (the value read back as 1, then 0); `fail-code` (the devnode at Code 10, its status read and not started); `fail-record` (`RdcUsbStartFailure` in the controller's own class key, read whole by `rigcore/sfr.py`: the test build's fault, step 14, status C0000001, code 3, the package's version); `fail-tree` (the controller listed `not started (Code 10)` with the driver-log pointer in `The device tree`, and the record and test fault's detail in `USB host controllers`); `fail-door-log` (its log in `USB host controllers`, read through the door the driver keeps after the failed start); `started` (the `clr` start); `clear-record` (the cleared record); `clear-tree` (listed running with its root hub and a pointer to its log in `USB host controllers`). `RDFAIL.BAT on` also copies the Tree to `C:\RDC\RDCUTR32.EXE` and registers it with `/tray` in the `RDC USB Tree` Run value (`RDFRUN.REG`). Both `on` and `off` delete any `C:\RDCUDIAG.TXT` before the next login. After 90 seconds of quiet desktop on each boot, `RDFAIL.BAT nofile` sends one check result. The host records `login-nofile` for `fail` and `clear-login-nofile` for `clr`. `RDFAIL.BAT collect` sends the second file written by `/report`, `C:\RDC\DIAG.TXT` (`fail-collect`). The `diag-collect` row checks the head with `Made by: /report`, Code 10, resources, the record and log in `USB host controllers`, `Setup's log`, `The device tree` with its driver-log pointer, and the complete end line. The direct `/collect /auto` refusal is covered by the NT rig, which captures the Tree's redirected output and exit code. `test_rig98_failstart.py` checks these rows with host fixtures.

For the ICH9 EHCI reading on 98 SE, run from the repository root with the qemu package containing `rdcuehci.inf` and `rdcuehci.sys`.

```powershell
python -I -B tests\guests\rig98\run_rig98.py one --guest 98se --controller ich9 --base WIN98SE.qcow2 --cdrom WIN98SE.iso --package out\pkg\qemu --work WORK-98SE --port 48950 --flavour qemu --fail-start --tree RDCUTR32.EXE
```

The snapshots select `PCI\VEN_8086&DEV_293A` and its USB class key. The Tree lists `USB 2.0 Enhanced Host Controller (RDC)` as `not started (Code 10)`, with `Driver log (rdcuehci)`. The failed-start door exports the driver's shared text log. The cleared report checks the running EHCI's log, its driver-log pointer, and the root hub.

`--fail-core` requires `--controller ich9 --flavour qemu --tree` with
the RDC driver and a build that supports `RdcUsbQemuCoreFail`. It runs
the same failure and recovery starts as `--fail-start`, with
`guest/RDCON.REG` and `guest/RDCOFF.REG` arming and disarming the core
fault. The devnode must be not started, at Code 10 for a synchronous
failure or Code 33 after deferred take-over. For Code 33, the failed
start's debugcon log must show the deferred take-over and the controller
reported failed. The Tree's reports must match the devnode's problem
code and show the controller initialisation record (step 13, status
C0000182, code -13) and the log through the door. The cleared report
must show the running controller.

## The clear-BME reading

`--clear-bme` requires `--controller xhci --flavour qemu` with the RDC
driver. After the install is read, the rig imports `guest/RDBON.REG`
before shutdown. The use start keeps the normal rows and adds
`bme-cleared`. Port E9h must show the hook's Command read-back, the
core's `bme.clear.granted` note and a successful start with ports.
