# The NT 3.1 to 4.0 driver with the class cores: a USB stick, a USB keyboard and a USB mouse on NT 4.0 and NT 3.51

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` with the changes of design record 0006 (proposed): rdc-usb-class-drivers' mass storage and HID cores built in, WINUSB 1.4's SCSI port and keyboard and pointer ports as the NT side. Every reading here is an emulator reading, in QEMU; nothing here was read on a real machine. How many times each was read is in the table. Roadmap task 15.5 is begun by it and not ticked.

The image has changed since these readings: it answers the storage core's UAS question with 0 whatever the registry holds, where the image read here took `RdcUsbStorageUseUas` from the registry with a default of 0; it stops the controllers at shutdown; and it stays loaded where it finds no controller. What was read of that image is in `docs/testing/rdcu-nt-class-shutdown.md`. Nothing below was read again for this note.

## Answer

- **A USB stick is a disk on NT 4.0 and NT 3.51, with UHCI and with EHCI.** Installed as a boot-start service from `src/nt/rdcuusb.reg`'s values, the driver made its SCSI port at boot, the disk driver found the stick, and the stick's FAT16 volume was drive D:. A 102,400 byte file on it was copied off and compared equal with the reference; a 204,923 byte file was written to it and compared equal; after a restart of the guest the file on the stick compared equal again; and after the guest had shut down, the file read out of the stick's image on the host was the file written, byte for byte.
- **A USB keyboard types.** A command typed on the USB keyboard alone, with upper case, an underscore, a colon and a greater-than sign (so Shift held with other keys), ran in the command prompt and wrote its line to a file.
- **A USB mouse moves the pointer.** Ten relative movements of (+20, +10) from the screen's top left corner moved the pointer to about (400, 208) on a 640 by 480 screen (Windows' own pointer acceleration doubling them); with no movement sent the screen did not change. On NT 4.0 a left click sent with the pointer in the bottom left corner took the input focus from the command prompt window (its title bar went inactive). It did not open the Start menu, which the reading had aimed at; that the click reached Windows is all that is read from it.
- **The keyboard and the mouse were behind a hub** on UHCI (QEMU's `usb-hub`, the mouse and the stick on its ports), and on root ports on EHCI.
- **The driver wrote `ConnectMultiplePorts` itself on NT 3.51**, where the install wrote only the driver's own key: its log says "kbdclass: ConnectMultiplePorts set to 1 (was 0)", and the USB keyboard typed in that same boot. On NT 4.0 the `.reg` file had written it and the driver wrote nothing.
- **Every empty disk slot holds a drive letter with no disk in it** (finding 1): on NT 4.0, D: to G: for the four slots and H: for the CD drive; a batch file that looked at E: stopped at Windows' box "There is no disk in the drive".
- **With the three disable settings the image is the HCD-only image and can be stopped** (one reading, NT 4.0, UHCI; the row below).
- **No STOP, no hang** in any reading. The driver's log holds no failed or short command of the disk driver in any of them.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-class`: `src/nt`, `scripts/build-nt.ps1` and `src/nt/rdcuusb.reg` as committed in `afc996c11a2a4451b471e686617c27a738f09ffb`; the guest scripts of `tests/guests/nt/class` as committed with this record |
| rdc-usb-core | its checkout at `3daf9d1ba44433c23dd98f124872a3025c5aeb5d`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | its checkout at `3aaa20805f0b243dbcd5dec085913f00b4aa4e64`, the commit `src/nt/class.commit` names: `src/storage` and `src/hid` |
| The image read | `RDCUUSB.SYS`, 201,724 bytes, SHA-256 `9542744e3c0627ed6c357a4b86af64f99bc88272eb3fa404327f9ae725d6df29`, built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), 21 units, no compiler or linker warning; 60 imports, within `scripts/imports/rdcuusb.sys-x86.allow`, each exported by NT 3.1, 3.5, 3.51 and 4.0 SP1 (`tests/guests/nt/checkexports.py`) |
| `rdculog.exe` | 3,584 bytes, SHA-256 `f0ca037e9e42a5d2c20637e50a14c47dfe211ee8fa3b9566b857007707640769` |
| Test programs | `ntsvc.exe` 5,632 bytes, SHA-256 `ae4b1f3c358f57070eac40c68c5c791bf287ec5ad204e0e68d983d740880e9e7`, and for the HCD-only row `ctltest.exe` 4,608 bytes, SHA-256 `50095ad6fd64fc00e094a86c817ff6595a8abdaaa3b470bb4f84c8cd3e448174`: the binaries `docs/testing/rdcu-nt-lifecycle.md` lists, not built again |
| `src/nt/rdcuusb.reg` | SHA-256 `5a3b25a43c4a3d742cb222058ac4f5cf4e217adddb555c859000ba3e551caea6`: start type 0, group "SCSI miniport", the twenty-two settings at their defaults (`RdcUsbStorageUseUas` 0), and `ConnectMultiplePorts` 1 for `Kbdclass` and `Mouclass` |
| Emulator | QEMU 11.1.0 (`qemu-system-i386`) |
| Guests | the installed disks of the earlier records (NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay; the installed disks were not written |
| The stick | a 64 MB raw image made by `tests/guests/nt/usbnt-baseline/stick.py`: an MBR with one FAT16 partition, label `RDCUCLS`, holding `KNOWN.BIN` (102,400 random bytes); a fresh copy for each reading. `WRITE.BIN`: 204,923 random bytes |

## How it was read

`tests/guests/nt/class/ntclass.py`, three boots a reading, on one processor, the driver polling (no interrupt: `RdcUsbUseInterrupts` 0, the default):

1. **Boot 1.** Logon with the PS/2 keyboard; `lc inst boot` (lifecycle's): the driver and `rdculog.exe` copied, the service installed, and on NT 4.0 `rdcuusb.reg` merged with `regedit`, on NT 3.51 its service values written through the service controller and its `Parameters` values one by one (the class drivers' `ConnectMultiplePorts` not among them); `RdcUsbDebugPort` 0x3F8, so that the driver's log is on COM1. Restart.
2. **Boot 2.** `cl chk 1 D W` (`cl.cmd`): the root of D: listed, `KNOWN.BIN` copied to C: and compared with the floppy's copy (`fc /b`), `WRITE.BIN` copied to D: and compared with the floppy's; `rdculog /tree` and the log. Then a line typed on the USB keyboard alone (QMP `input-send-event` to the display head the `usb-kbd` is bound to): `echo USBkbd_typed>a:\kbd.txt`, and the file waited for on the floppy. Then the pointer: QEMU's current pointer device read with `info mice` ("QEMU HID Mouse", the `usb-mouse`, was current each time), twelve movements of (-200, -200), a screendump, ten of (+20, +10), a screendump, the two compared pixel by pixel; a third screendump with nothing sent, compared with the second; on NT 4.0 twelve movements of (-200, +200) and a left click, the screen before and after compared. `cl chk 9 D` (the comparisons again). Restart from the Shutdown dialog.
3. **Boot 3.** `cl chk 2 D`: `WRITE.BIN` on D: compared with the floppy's again. On NT 4.0 an Explorer window opened, for the drives it shows. Shut down from the Shutdown dialog, QEMU quit once the screen had settled. Then `WRITE.BIN` read out of the stick's image on the host (`stick.py`'s reader) and compared with the file written.

The machines (`lifecycle.py`'s): **UHCI**, `piix3-usb-uhci` with a `usb-kbd` on root port 1 and a `usb-hub` on root port 2, a `usb-mouse` on hub port 1 and the stick (`usb-storage`, `removable=on`) on hub port 2, all at full speed; **EHCI**, `usb-ehci` alone with the keyboard, the mouse and the stick on root ports 1 to 3, at high speed. NT 3.51 ran with `-cpu pentium,-apic` and `-icount shift=auto,sleep=on`, as in the earlier records.

## The readings

"Equal": `fc /b` in the guest reported no differences. "Host equal": the file read from the stick's image after the guest had ended is the file written.

| System | Controller | Readings | Stick at boot | Copy off, equal | Write, equal | After restart, equal | Host equal | USB keyboard typed | Pointer moved | Click (NT 4.0) | Shutdown reached |
|---|---|---|---|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI (behind a hub) | 2 | D:, both | yes, both | yes, both | yes, both | yes, both | yes, both | yes, once (read in the second only) | focus taken, once | yes, both |
| NT 4.0 SP1 | EHCI | 2 | D:, both | yes, both | yes, both | yes, both | yes, both | yes, both | yes, once (read in the second only) | focus taken, once | yes, both |
| NT 3.51 | UHCI (behind a hub) | 1 (single) | D: | yes | yes | yes | yes | yes | yes | not read | yes |
| NT 3.51 | EHCI | 1 (single) | D: | yes | yes | yes | yes | yes | yes | not read | yes |

In the first reading on each NT 4.0 machine the script did not recognise QEMU's name for the USB mouse and sent no movement; the pointer was read in the second.

**The driver's log at boot** (NT 4.0, UHCI; the others alike, with their controller and speeds): "found UHCI at 00:03.0 (8086:7020) irq 15 io 0000c000"; "SCSI port 2 created, 4 slot(s)" (port 1 on NT 3.51); "keyboard port 0, pointer port 0"; the keyboard, the hub, the mouse ("mouse, 5 buttons, wheel") and the stick ("mass storage, subclass 06 protocol 50, 1 LUN(s), 64 KB per command" at full speed, "120 KB per command" at high speed on EHCI; "msc 3 lun 0: slot 0, type 0, 'QEMU     QEMU HARDDISK   '"); "a storage or input port exists: the driver stays loaded (no unload routine)"; "initialization complete"; then, as the disk driver and the class drivers started, "slot N: placeholder done (partition table read), 8 partition devices" for the four slots, "pointer class driver connected" and "keyboard class driver connected". The driver took keyboard port 0 and pointer port 0: it starts before `i8042prt`, as WINUSB 1.4 does.

**The pointer.** The two screendumps differed in 198 pixels (NT 4.0 with UHCI, NT 3.51 with EHCI) or 222 (NT 4.0 with EHCI, NT 3.51 with UHCI), each time inside the box from (0, 0) to (409, 218): the pointer's old place in the corner and its new one. The screendump with nothing sent differed from the one before it in no pixel.

**UAS.** Not read: QEMU's `usb-storage` is a Bulk-Only device with no UAS alternate, so the setting had nothing to switch. That `RdcUsbStorageUseUas` is 0 in the registry of an install is read from the `.reg` file and from the key exported on NT 4.0 (`PARAMS.REG`); that the storage core takes the Bulk-Only alternate of a device with both was read in rdc-usb-class-drivers' harness, not here.

## The HCD-only image

One reading (single), NT 4.0 SP1, UHCI with the devices above, by `tests/guests/nt/lifecycle/lifecycle.py cycles` with three stop and start cycles and `RdcUsbDisableStorage`, `RdcUsbDisableKeyboard` and `RdcUsbDisableMouse` set to 1 beside the `.reg` file's other values, the service installed for demand start. The driver's log said at each of its five starts "host controllers only: no class driver registered, no storage or input device created", and it was given its unload routine (the service controller reported the stop control, `controls-accepted` 1). `net stop` and `net start` each answered successfully in the three cycles and the final stop, a stick plugged in or pulled out between; after each of the four stops the driver's memory line read "28 contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held". The control device's requests (`lc ctl 60`, `lc ctl 0`) ended as in `docs/testing/rdcu-nt-lifecycle.md`. So with the three settings the class cores are neither registered nor in the way of the unload. The same image without the three settings was not asked to stop: a boot-start install cannot be (that record), and a demand-start install with the class devices has no unload routine, which was not read.

## Findings

1. **Drive letters of empty slots.** The SCSI port shows the disk driver `RdcUsbStorageMaxDisks` slots (4), each a removable disk whether a stick is in it or not, and Windows gives out its letters at start. On NT 4.0, Explorer showed "Removable Disk (D:)" to "(G:)" and the CD drive as H:; D: was the stick. The first two readings (kept apart, not in the table) stopped in `cl.cmd` as it first stood, which looked at every letter from D: to M: for the stick: at the first empty slot Windows showed "cmd.exe - No Disk: There is no disk in the drive. Please insert a disk into drive \Device\Harddisk2\Partition1." with Abort, Retry and Ignore, and waited. `cl.cmd` now looks at the stick's letter alone. WINUSB 1.4's `usbmon`, a user-mode program that is not carried, takes the letters of empty slots back; `docs/testing/usbnt-1.3-baseline.md` records no such box on NT 4.0 with it. Design record 0006, question 9; `docs/using/settings-nt.md` says what a user sees.
2. **The slots' other partition devices got no letter.** The driver's log says "8 partition devices" for each slot (`RdcUsbStorageMaxPartitions` 8), and Explorer showed one letter a slot. A stick with more than one partition was not read.
3. **The click** did not open the Start menu (above): the pointer was in the screen's corner pixel. Not followed further; a click on a known target is still to be read.

## Not read

Real machines. NT 3.1 and NT 3.5. OHCI and xHCI with the class cores, and EHCI with companion controllers. A stick plugged in or pulled out while Windows runs, a stick pulled with a volume mounted, a second stick, a stick with several partitions, a CD-ROM or a card reader, a CBI or a UAS device. Files larger than 204,923 bytes and the 1 MB transfers by page frames. The keyboard's indicators (`HidSetLeds`), its typematic rate set from Windows, Pause, Break and SysRq, a keyboard with a report protocol only. The mouse's right, middle, fourth and fifth buttons and its wheel; an absolute pointer (a tablet). Two keyboards. Interrupts (`RdcUsbUseInterrupts` 1) with the class cores. More than one processor. `RdcUsbDisableStorage`, `RdcUsbDisableKeyboard` and `RdcUsbDisableMouse` one at a time. `DriverEntry`'s failure paths (`NtScsiDestroy`, `NtInputDestroy`). Text-mode Setup.
