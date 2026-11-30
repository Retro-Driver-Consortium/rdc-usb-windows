# tests/guests/ss

The SuperSpeed and UAS reading: SuperSpeed on root ports with the two halves of a connector paired (`docs/roadmap.md`, task 4.1), and Windows' own UAS driver above this bus driver with the stream requests it sends (tasks 5.1 and 5.7), read in QEMU guests of Windows 2000 to 10 with the driver package installed from its INF. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"); what was read with it goes into `docs/testing/`.

The boots, the poller, the dialogs the host answers, the install and the record are the rdcuxhci reading's (`tests/guests/rdcu-nt/run_rdcu.py`), imported, not copied, with its profiles (`2000`, `xp`, `vista`, `vista64`, `7`, `764`, `81`, `8164`, `10`, `1064`) and its package and tool (`make-package.ps1`, `build-rdcudev.cmd`).

## What a run does

1. The overlay, the medium and the stick, as the rdcuxhci reading makes them; on the medium rdcu-nt's `RLEG.CMD` becomes `RLEG0.CMD` and this folder's `guest\SLEG.CMD` becomes `RLEG.CMD`, the name the poller runs. A second disk image for the UAS drive, FAT16 with one file of 1 MiB of random bytes, `UASDATA.BIN`, which the medium also holds.
2. The set-up start, as the rdcuxhci reading's.
3. Every start has QEMU's trace of the ports' link states (`-trace usb_xhci_port_link`) written to `trace-<start>.log` (`-D`). `qemu-xhci` has four USB 2.0 and four USB 3 ports (`p2=4,p3=4`) but in the one start named below. QEMU numbers a controller's USB 3 ports first (`hw/usb/hcd-xhci.c`): with `p3=4` a SuperSpeed device on bus port 4 is the trace's port 4, a USB 2.0 device on bus port 4 the trace's port 8.
4. The phases, one per start, chosen by marker files in `C:\RDCU`:
   - phase 1: rdcu-nt's phase 1, the install from `PKG\rdcuxhci.inf`;
   - phase 2: the controller and root hub; the stick plugged on bus port 4, which QEMU attaches at 5 Gbit/s: written and compared as the rdcuxhci reading does it, QEMU's `info usb` taken (`R WANT usbinfo`), the stick's entry with its location (`RDCUDEV show`); its volume flushed and 20 s let pass, then unplugged; a `usb-mouse`, which QEMU offers at USB 2.0 speeds only, plugged on the same bus port 4, so on the USB 2.0 half of that connector: `info usb` and its entry with its location; unplugged; a restart;
   - phase 3: the host starts this one with no USB 3 ports (`p3=0`): the stick on bus port 4 again, now at 480 Mbit/s, read the same way; then, where `uaspstor.sys` is in `System32\drivers` (Windows 8 and later), the guest asks for the UAS drive (`R WANT uasboot`) and restarts; elsewhere it says the UAS leg is not served and ends;
   - phase 4: a `usb-uas` on bus port 3 with a `scsi-hd` behind it, the second disk image, on QEMU's command line from power-on, and QEMU's trace of each transfer the controller starts (`-trace usb_xhci_xfer_start`, with its stream ID) and of each UAS command (`-trace usb_uas_command`): the device (`USB\VID_46F4&PID_0003`), its disk (`SCSI\DISK`), the `uaspstor` service, `info usb`; the drive found by `UASDATA.BIN`, `RAND.BIN` written to it as `UASR.BIN` and compared, `UASDATA.BIN` compared with the medium's copy; END.
5. After the run the host reads the stick's files back (as the rdcuxhci reading) and `UASR.BIN` from the UAS image, and adds to `result.json` the `info usb` texts and the UAS read-back.

`run_ss.py summary --work <folder>` reads each run's folder and writes `ss.txt` and `ss.json`: the install's exits; the stick at SuperSpeed and at High Speed (write, read, host read-back, and the speed and bus port in `info usb`); the mouse's speed and bus port; the location strings of the SuperSpeed stick, the mouse and the High-Speed stick, one for all three or each one; the ports and link states in each start's trace; whether the UAS leg was served; the UAS drive (the service its device runs on, write, read, host read-back, `info usb`); from phase 4's trace the transfers started with a stream ID above 0, the IDs and the endpoints; and for each start the count of the test build's own lines about port speeds and streams in the port 0xE9 log (flavour `qemu` only).

## A real device

`run_ss.py one --real rtl8157` passes a real device by QEMU's `usb-host` in place of the stick, by its vendor and product ids alone (`0BDA:8157`, a Realtek RTL8157; nothing else on the host is attached), on bus port 4. The guest side is `guest\NLEG.CMD` (on the medium as `RLEG.CMD`): phase 1 is the install as above; phase 2, with SuperSpeed ports, the device plugged, QEMU's `info usb`, its entry as `RDCUDEV show` lists it (status, problem, location; no driver for it is installed, so the reading is its enumeration), unplugged, then the mouse on the same bus port as above; phase 3, with no USB 3 ports, the device again at High Speed, unplugged, END. There is no stick, no write and no UAS start. `usb-host`'s `pcap=` captures the device's traffic to `usbhost-<start>.pcap`.

rdc-usb-class-drivers' design record 0017, section 5.1, sets the rules for a real device: one plug at a time, no loops, and the host's libusb lines decide. While the device is plugged the host reads QEMU's error output every 2 s; the line `libusb_kernel_driver_active: -12 [NOT_SUPPORTED]` is counted apart, and any other libusb line takes the device away, ends QEMU and stops the reading. `result.json` gets `real`, `libusb` and the `info usb` texts. The exit is 0 when the device came up at 5000 Mb/s on the SuperSpeed port, the guest listed it, END was seen and no other libusb line came; 2 when the reading ended, or was stopped, otherwise; 1 when it did not end. `selftest.py` reads `NLEG.CMD` and the verdict with altered inputs.

## Running it

```
python tests\guests\ss\run_ss.py one --guest <profile> --base <image> --package <make-package.ps1 folder> --tool <build-rdcudev.cmd folder> --work <work folder> [--port <N>] [--qemu <exe>] [--name <folder name>] [--elevate <way>] [--xhci-props <k=v,...>] [--qemu-arg <arg> ...]
python tests\guests\ss\run_ss.py summary --work <work folder>
python tests\guests\ss\selftest.py
```

`--port`, `--name`, `--elevate`, `--xhci-props` and `--qemu-arg` are `run_rdcu.py`'s; at the start with no USB 3 ports (phase 3) the model options that name a USB 3 port (`x-port-speed`, `x-port-lanes`, `x-link-fail`) are left out of `--xhci-props`. `<work>/<name>` must not exist; the run writes there what the rdcuxhci reading's run writes, the UAS image, and `trace-<start>.log` for each start. Nothing of it is tracked.

`selftest.py` runs on the host alone: the parsers fed known text (`info usb` as `hw/usb/bus.c` prints it, an `RDCUDEV show`, a trace), the plan of each start (USB 3 ports, the UAS drive) from the lines before it, the command line with and without the UAS drive, and every label `SLEG.CMD` calls or jumps to checked against the ones it defines. It prints each check and exits 1 when one fails.

## Dedicated UAS and TD Size legs

Add `--case paired|unpaired|hub|timeout|recover` to `one` with guest
`2000` (SP4), `xp` (SP3), `vista` (32-bit SP2), or `7` (32-bit SP1).
Use `--guest xp --case td-size` for the matched TD Size boots.
Use the unsigned qemu-flavour x86 controller package under `--package\x86`
and the existing `--tool\x86\RDCUDEV.EXE`. Give `paired` and `recover`
the x86 package's `RDCUAS.INF` (with its DriverVer stamped) and
`RDCUAS.SYS` together via `--uas-package`.
Build `RDCUIO.EXE` for `recover` and `td-size` into the same tool folder.

```
tests\guests\ss\build-rdcuio.cmd <MSVC 6.0 folder> <absolute tool folder>
```

- `paired`, `unpaired`, `hub` and `timeout` use a single serial-numbered
  UAS-only device and set `RdcUsbXhciStreamsOff=2`. The paired case requires
  the port disable, the move to the USB 2.0 companion, the same serial
  on a started RDC UAS devnode and a byte-for-byte disk read-back.
  The negative cases require a present, driverless NOXPORT devnode for the
  drive and the reason for refusing it. The unpaired case checks
  SuperSpeed on the port without a companion. The hub case arms
  `x-link-fail=4:0:ok` to expose any root-port disable and requires
  the SuperSpeed child route without that event. The timeout case
  uses `--timeout-switch x-sendback-timeout` by default. It needs a
  model that holds the send-back through the driver's timeout, then
  clears the hold on the driver's RxDetect write and re-enumerates the
  same device at SuperSpeed. The rig requires the disable, hold, re-arm
  and second SuperSpeed enumeration in order, with no fallback. The
  model at 5298ce6 leaves RxDetect blocked while held. Its monitor
  release moves the drive to High Speed, so that build cannot supply
  the timeout leg's driverless SuperSpeed devnode.
- `recover` uses `rh3` downstream port 1. Give the model's HMP command
  using `--recover-command`, for example
  `qom-set /machine/peripheral/rh3 x-link-drop 1:2000`.
  The guest reports its letter and volume serial after opening the file.
  The host waits for the UAS disk to be idle, arms a backing-disk read
  breakpoint and uses COM2 on loopback port `--port + 2` to start the
  read. It polls QEMU stdout for the suspension and asks the guest to
  confirm its read is pending before injecting the fault. The host
  holds the request until the downstream link returns to U0. The guest
  checks again that the read is pending at the drop and issues a second
  uncached read to exercise the link gate. Both reads must complete on the open handle. The guest
  compares the file, appends a sector, flushes, and reads the sector back.
  The verdict requires the same device and volume, deferred and resumed
  traffic on the same slot, and the appended sector in the disk image.
  The timed retrain can recover without a warm reset. The record reports
  whether it observed one.
- `td-size` reads the same High-Speed BOT stick in matched boots with
  `x-hciversion=0x0096` and `0x0100`. The guest sweeps page offsets with
  uncached reads. Each boot's verdict requires the version register read,
  completed multi-TRB I/O on the stick, and a non-final TD Size where the
  two forms differ below saturation. The decoder uses core design record
  0025, section 8.2. The guest zeros the machine-wide registry override
  before installation so the model's capability register selects the
  encoding. The trace reads the TD Size values written by the driver.

The Windows 98 SE and ME bases need a 9x guest script, IOS UAS package
setup, and equivalent devnode and open-handle probes. The NT profiles
above cover the staged parts of 5.4-R and 5.5-R. The matched XP boots
exercise the TD Size encoding portion of 18.6-R. The shutdown and DOS
hand-back on Windows 95 OSR2, 98 SE and ME need a shutdown and firmware
fixture. The Renesas ROM-less start on XP needs its own model and
expected-nonstart verdict.

The runner saves the verdicts and the checks behind them in
`result.json`. Exit 0 means the case passed, 2 means the guest reached
its end with a failing verdict, and 1 means the run did not reach its end.

## Files

| File | What it does |
|---|---|
| `run_ss.py` | The run (`one`), the summary (`summary`), and the parsers the summary uses |
| `selftest.py` | The host self-test |
| `ss_cases.py` | Device, topology, recovery and TD Size trace parsers for the dedicated legs |
| `build-rdcuio.cmd` | Builds the x86 uncached I/O probe into the rig tools folder |
| `guest\rdcuio.c` | The uncached I/O probe for the recovery and TD Size legs |
| `guest\SLEG.CMD` | The phases, on the medium as `RLEG.CMD` |
| `guest\NLEG.CMD` | The phases with a real device in place of the stick (`--real`), on the medium as `RLEG.CMD` |
