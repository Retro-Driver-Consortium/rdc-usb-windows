# The NT 3.1 to 4.0 driver with the class cores, second reading: four controller types, hot plug, indicators, a click, shutdown, and no controller

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after the changes that followed `docs/testing/rdcu-nt-class-cores.md`: UAS answered 0 by the host (design record 0006, question 7), the controllers stopped at shutdown with the disks flushed first (roadmap question 60), and the driver loaded and idle where it finds no controller (roadmap question 61). Every reading here is an emulator reading, in QEMU; nothing here was read on a real machine. Each row of the tables is one reading (single) unless it says otherwise. Roadmap tasks 15.5 and 15.2 are not ticked by it.

## Answer

- **The class cores work on all four controller types.** On NT 4.0 SP1, NT 3.51 and NT 3.1 with UHCI, OHCI, EHCI and the interim xHCI core, and on NT 3.5 with UHCI, a stick present at boot is drive D:, a file is copied off it and compares equal, a file is written and compares equal, again after a restart, and the file read from the stick's image on the host after the shutdown is the file written; a line typed on the USB keyboard runs; the USB mouse moves the pointer. On OHCI the readings ran with `RdcUsbOhciOutPackets` 32, the test setting rdc-usb-core's harness uses in QEMU.
- **A stick plugged in while Windows runs is drive E:** (the second slot's letter), read and written; pulled out, the driver's log says "device removed" and "medium changed, 1 mounted volume(s) marked for verification"; plugged in again, the file written before compares equal, and on the host the file in that stick's image is the file written. Every reading of the tables.
- **The keyboard pulled and another plugged in types.** Every reading.
- **The keyboard's indicators reach the device.** With Caps Lock pressed twice on the USB keyboard, QEMU's capture of the keyboard's traffic holds three output reports (SET_REPORT), 00, 02 and 00: the report at the start, Caps Lock on (HID LED bit 1), and off. Every reading.
- **A click works.** On NT 4.0 the pointer was brought onto the Start button by twelve steps of (+2, -1) from the screen's bottom left corner and the left button clicked: the Start menu opened (the screen kept; about 49,400 pixels changed, in the menu's place). The four NT 4.0 readings.
- **At shutdown and at restart the controllers are stopped** (roadmap question 60): read through QEMU's monitor at the moment the guest asks for the reset of a restart, and at the last screen of a shutdown, on NT 4.0, NT 3.51 and NT 3.1 with the four types and on NT 3.5 with UHCI: UHCI `USBCMD` 0000 with `USBSTS` 0020 (halted); OHCI `HcControl` 00000000 (the reset state) with no interrupt enabled; EHCI `USBCMD` 00010000 (run bit clear), `USBSTS` 00001008 (halted) and `CONFIGFLAG` 0; xHCI `USBCMD` 00000000 and `USBSTS` 00000009 (halted). Before, the same places read 00C1, BF, 00010031 with `CONFIGFLAG` 1, and 1 (`docs/testing/rdcu-nt-merge-reread.md`). The driver's log at each: "shutdown: stopping", "a mounted volume flushed (0)" for each USB volume, "the disks flushed", the devices removed, "0 still held; 0 pool blocks (0 bytes) still held", "shutdown: controllers stopped". Every shutdown reached Windows' last screen; no STOP, no hang.
- **A file written just before the shutdown is complete.** `WRITE.BIN` copied to the stick as `LAST.BIN` as the last command before the Shutdown dialog was, on the host, the file written, byte for byte, in every reading; and the stick's FAT16 volume was marked clean (boot sector byte 37 = 00, FAT entry 1 = FFFF).
- **After a warm reset the firmware drives the USB keyboard.** With the reset done on the same QEMU, NT 4.0's loader, which reads its keys through the firmware, was counting down ("Seconds until highlighted choice will be started automatically: 29"); the Down key sent on the USB keyboard alone stopped the count (the line gone). The four NT 4.0 readings, the four NT 3.51 readings and the NT 3.5 reading. QEMU's reset also resets its controller models, so this does not show that the driver's stop was needed for it (below). NT 3.1's loader showed no menu and nothing was read there.
- **With no controller the driver stays loaded and idle** (roadmap question 61): on NT 4.0 SP1 and NT 3.1, a boot-start install with every controller type left alone by `RdcUsbDisableControllers` 15 showed no message after logon, the service was running, and `rdculog` and `rdculog /tree` answered (one reading each).

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-class`: `src/nt` and `src/nt/rdcuusb.reg` as committed in `a126719`; the guest scripts of `tests/guests/nt/class` as committed in `d74d1de` |
| rdc-usb-core | a checkout at `3daf9d1ba44433c23dd98f124872a3025c5aeb5d`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | a checkout at `3aaa20805f0b243dbcd5dec085913f00b4aa4e64`, the commit `src/nt/class.commit` names |
| The image read | `RDCUUSB.SYS`, 205,920 bytes, SHA-256 `7e2304e92269d90cf39d5440f9ec0a6df5049de811530af0c8155beed9929795`, built by the whole `scripts/build.ps1`, which ended BUILD PASSED; no compiler or linker warning; 67 imports, within `scripts/imports/rdcuusb.sys-x86.allow`, each exported by NT 3.1, 3.5, 3.51 and 4.0 SP1 (`tests/guests/nt/checkexports.py`) |
| `rdculog.exe` | 3,584 bytes, SHA-256 `f6f47ce71d2b2d580a7789f3ec06f25d7e471d7e750ffc44d60ef6df5e73ec7d` |
| Test programs | `ntsvc.exe` and `ctltest.exe`, the binaries `docs/testing/rdcu-nt-lifecycle.md` lists |
| `src/nt/rdcuusb.reg` | SHA-256 `b6d3303b40ad14f669e37fd4e59c5aa6441240ca43bf0cebb7ba999332d9de7c` |
| Emulator | QEMU 11.1.0 (`qemu-system-i386`), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 3.5, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay; the installed disks were not written |
| The sticks | the 64 MB FAT16 image of the first record (label `RDCUCLS`, `KNOWN.BIN`) and, for the hot plug, a 32 MB one made the same way (label `RDCUHOT`, `KNOWN.BIN`); fresh copies for each reading. `WRITE.BIN`: 204,923 random bytes |

## How it was read

`tests/guests/nt/class/ntclass.py read` with `--hot` and `--bios`, three boots a reading, one processor, the driver polling (`RdcUsbUseInterrupts` 0):

1. **Boot 1.** The driver installed as a boot-start service from `rdcuusb.reg`'s values, as in the first record; restart.
2. **Boot 2.** `cl chk 1 D W` (the stick: `KNOWN.BIN` compared, `WRITE.BIN` written and compared). A line typed on the USB keyboard. Caps Lock pressed twice on the USB keyboard. The pointer: moved from the top left corner, the screen compared; on NT 4.0 moved onto the Start button and clicked. The hot stick: `device_add`, a wait, `cl chk 5 E W`; a wait of 40 s (three times that on NT 3.51); `device_del`; `cl log 6` (the driver's log, no drive touched); `device_add` again; `cl chk 7 E`. The keyboard: `device_del`, `cl log 8`, another `usb-kbd` added, a second line typed on it. `cl chk 9 D`. Restart from the Shutdown dialog. QEMU stops at the guest's reset request (`-action reboot=shutdown`): there the controllers' registers are read through the monitor, at the addresses the driver's log gave. Then the reset is done on the same QEMU (`set-action reboot=reset`, `system_reset`, `cont`), the text screen read until the loader's count shows, the Down key sent on the USB keyboard, the text screen read again; QEMU quit.
3. **Boot 3** (a fresh QEMU, the hot stick not attached). `cl chk 2 D`; on NT 4.0 an Explorer window; `cl last 3 D` (`WRITE.BIN` copied to the stick as `LAST.BIN`); the Shutdown dialog at once; when the screen has settled, the registers again; QEMU quit. On the host: `WRITE.BIN` from both sticks' images, `LAST.BIN` and the volume's flags from the first.

The indicator reports are read from the file QEMU writes for the `usb-kbd`'s `pcap` property: each record whose setup packet is SET_REPORT of an output report, with its data.

The machines: UHCI, OHCI (`pci-ohci`) and EHCI as `lifecycle.py` has them (a hub on UHCI and OHCI, the keyboard on root port 1, the mouse and the stick behind the hub, the hot stick on hub port 3; on EHCI root ports 1 to 3 and the hot stick on port 4); xHCI, `qemu-xhci`, with the keyboard, the mouse and the stick on ports QEMU chose (the stick at SuperSpeed: "1024 KB per command"), no hub, the hot stick on a port QEMU chose (it came up with "64 KB per command"). NT 3.51 ran with `-cpu pentium,-apic` and `-icount shift=auto,sleep=on`, its waits three times as long; NT 3.5 with its CD on the NCR 53C810.

The idle driver: `tests/guests/nt/lifecycle/lifecycle.py boot --failing`, which installs the driver as a boot-start service with `RdcUsbDisableControllers` 15 (every type left alone), restarts, keeps the screen after logon, and runs `lc chk 1` (the service's state, `rdculog /tree`, the log). A machine with no USB controller at all was not read; the setting is what was read.

## The readings: the class cores, hot plug, shutdown

"eq": `fc /b` in the guest found no differences. Host: the files read from the stick images after the guest had ended. Registers: at the restart and at the last screen, the same values both times unless noted.

| System | Controller | Stick D: copy, write, after restart | Hot stick E: read, write; again after pull and plug | Host: `WRITE.BIN`, hot `WRITE.BIN`, `LAST.BIN`; volume flags | USB keyboard; second keyboard | Indicator reports | Pointer moved; click | Registers at restart and last screen | Loader took the USB key |
|---|---|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI | eq, eq, eq | eq, eq; eq | all three the file written; 00, FFFF | typed; typed | 00 02 00 | yes; Start menu opened | `USBCMD`/`USBSTS` read as 00200000 (command 0000, status 0020) | yes |
| NT 4.0 SP1 | OHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; Start menu opened | `HcControl` 00000000, `HcInterruptEnable` 00000000 | yes |
| NT 4.0 SP1 | EHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; Start menu opened | `USBCMD` 00010000, `USBSTS` 00001008, `CONFIGFLAG` 00000000 | yes |
| NT 4.0 SP1 | xHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; Start menu opened | `USBCMD` 00000000, `USBSTS` 00000009 | yes |
| NT 3.1 | UHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00200000 | no menu, not read |
| NT 3.1 | OHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00000000, 00000000 | no menu, not read |
| NT 3.1 | EHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00010000, 00001008, 00000000 | no menu, not read |
| NT 3.1 | xHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00000000, 00000009 | no menu, not read |
| NT 3.5 | UHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00200000 | yes |
| NT 3.51 | UHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00200000 | yes |
| NT 3.51 | OHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00000000, 00000000 | yes |
| NT 3.51 | EHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00010000, 00001008, 00000000 | yes |
| NT 3.51 | xHCI | eq, eq, eq | eq, eq; eq | all three; 00, FFFF | typed; typed | 00 02 00 | yes; not read | 00000000, 00000009 | yes |

Thirteen readings, each a single one. Every one of them reached Windows' last screen ("It is now safe to turn off your computer", the screens kept and compared), and in every one the driver's log at both shutdowns ended "shutdown: controllers stopped" with nothing held.

**The pointer.** The two screendumps differed in 198 or 222 pixels, each time inside the box from (0, 0) to (409, 218). The screendump with nothing sent differed from the one before it in no pixel in eight readings (the four of NT 4.0, NT 3.5, and three others); in two of the NT 3.1 readings and three of the NT 3.51 readings it differed in 24 pixels in a box 8 wide and 3 high at the command prompt's text cursor, which blinks.

The UHCI values are what the monitor's `i /w` printed for the port, a 32-bit value whose low half is `USBCMD` and whose high half is `USBSTS`.

**The driver's log at a shutdown** (NT 4.0, UHCI, boot 3; the others alike): "shutdown: stopping"; "shutdown: slot 0: a mounted volume flushed (0)"; "slot 0: medium changed, 1 mounted volume(s) marked for verification"; "slot 0: ready for removal"; "shutdown: 1 mounted volume(s) seen on the USB disks, the disks flushed"; "device 0: removed" to "device 3: removed"; "slot 0: device removed"; "memory: 25 contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held"; "shutdown: controllers stopped". At boot 2's restart, with the hot stick attached, two volumes were flushed.

**On NT 3.1 and NT 3.51** the driver wrote `kbdclass`'s `ConnectMultiplePorts` itself at its first start, as in the first record; the SCSI port was port 0 on NT 3.1.

## The idle driver

NT 4.0 SP1 and NT 3.1, one reading each, a UHCI controller with the usual devices in the machine and `RdcUsbDisableControllers` 15.

| System | Screen after logon | Service | `rdculog /tree` | The driver's log | Restart and shutdown |
|---|---|---|---|---|---|
| NT 4.0 SP1 | the desktop, no message box (three screens kept, 10 s apart) | state 4 (running), exit code 0, `controls-accepted` 1 (it can be stopped) | "changes 0, controllers 0" | "no USB host controller found"; "memory: 0 contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held"; "the driver stays loaded and idle" | both reached, the driver idle again after the restart |
| NT 3.1 | Program Manager, no message box | the same | the same | the same, after "PCI configuration through ports 0CF8/0CFC" | both reached |

The image before this change failed to load in this state (exit code 31), and NT 3.1, 3.5 and 3.51 showed "At least one service or driver failed during system startup" (`docs/testing/rdcu-nt-lifecycle.md`). The idle driver was not stopped with `net stop` in these readings (a boot-start install reports no stop control to the service controller's `net stop`, that record; here `controls-accepted` read 1, which was not followed further).

## What these readings do not show

- **That the stop is what makes the firmware's USB work after a warm reset.** QEMU resets its controller models at a machine reset whatever state the guest left them in, and the earlier image, which left them running, was not read through a reset on the same QEMU. What is read: the state the driver leaves, and that the firmware then drives the USB keyboard. A real machine is where a controller left running could be seen to matter.
- **A stop under load.** The file written before the shutdown had ended its copy (`copy` had returned) when the Shutdown dialog was opened; a shutdown during a copy was not read.
- **`ConnectMultiplePorts`, the drive letters of empty slots and the other findings of the first record:** unchanged, not read again.

## Findings

1. **After the shutdown's stop the USB keyboard and mouse are dead at Windows' last screen.** NT's "It is now safe to turn off your computer" box, with its Restart button, was answered in these readings by QEMU ending; on a machine with only a USB keyboard nothing can press Restart there. It follows from roadmap question 60's decision and is stated in `docs/using/settings-nt.md`.
2. **The monitor's `i /w` on the UHCI port** prints a 32-bit value under the name `portl`, where the earlier record shows a 16-bit one; the two registers are both in it. Not followed further.

## Not read

Real machines. Interrupts with the class cores. More than one processor. NT 3.5 beyond the one row. A machine with no USB controller at all. A stick pulled during a write. A stick with several partitions, a CD-ROM, a card reader, a CBI or UAS device. The keyboard's typematic rate, Pause, Break and SysRq; Num Lock and Scroll Lock (Caps Lock alone was pressed); the mouse's other buttons and wheel; a tablet. The shutdown with no control device (no notice) and with the worker thread's reference missing. A demand-start install with class devices. The pins moved to the cores' later commits: the move of `src/nt/core.commit` and `class.commit` was not made (it was refused to this work), so the interim xHCI core read here is the one at `3daf9d1`, without rdc-usb-core's record 0013.
