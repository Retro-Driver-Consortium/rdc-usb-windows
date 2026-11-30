# WINUSB 1.4 (its NT line, as it stood at 1.3) on Windows NT 3.1, 3.5, 3.51 and 4.0: the baseline

What WINUSB 1.4 (its NT line, as it stood at 1.3), as its author released it, does on the Windows NT 3.1, 3.5, 3.51 and 4.0 guests of [`nt31-msvc6-nt4ddk-load.md`](nt31-msvc6-nt4ddk-load.md), with each of QEMU's USB host controllers: the reading the NT 3.1 to 4.0 work of this repository (`roadmap.md`, Phases 15, 17, 18 and 19) is to be compared with. All readings here are emulator readings, in QEMU; how many times each was read is stated with it. Nothing here was read on a real machine. Nothing was patched: what failed is recorded as it was seen.

## Answer

**On UHCI, EHCI (alone and with UHCI companions) and both xHCI devices: yes, on all four systems.** WINUSB 1.4's release, installed with its own `usbinst`, loaded at boot on NT 3.1, 3.5, 3.51 and 4.0 SP1 (service state "running"), found the controller, drove the USB keyboard and mouse (behind a hub, except on EHCI alone), gave the stick a drive letter, and a file copied off it, a file written to it and an 8 MB copy on it all compared equal, in the guest and on the host; the written file was read back equal after a restart; a second stick plugged in through the monitor got a letter and was read, and its letter went when it was unplugged; a USB audio device was enumerated; the restart and the shutdown ran to their end; `usbinst /remove` removed it. Polling, the default, was used; with `/irq` the UHCI and xHCI drivers connected their interrupt on all four systems and the same checks passed, except once (below).

**On OHCI: no, on all four systems, the same way.** The keyboard and mouse worked and the stick could be read, but the first large write to it stopped QEMU's OHCI emulation: QEMU logged "ohci: Too many endpoint descriptors in loop", WINUSB 1.4's log "ohci: unrecoverable error", and no write reached the stick from then on. Read on NT 3.1 (twice), 3.5, 3.51 and 4.0; diagnosed on NT 3.1 and 4.0 ("Failures, with their evidence", 1).

**On NT 4.0 with xHCI and `UseInterrupts = 1`, once in three readings,** keyboard input stopped altogether (USB and PS/2) after logon and the stick check did not start; the other two readings passed every check.

**The USB keyboard and mouse as the only input devices: not shown.** Without the PS/2 controller (`-machine pc,i8042=off`) none of the four systems got past NTDETECT, before WINUSB 1.4 loads.

All readings are QEMU emulator readings; most are single (the table says which are not).

## What was installed

**The binaries.** `USBNT-1.3.zip`, from that repository's releases page (https://github.com/ages2001/USBNT, WINUSB 1.4 (its NT line, as it stood at 1.3), commit `bf571d257a2d3527edfa154f171f9290072ec799`), SHA-256 `4998fa5f1f60523a3df27f442e3f7af83cd3fa5f85d95f9ee2c6f4880a6afdc6`. It was kept outside the repository and run only inside the guests. The files used, from its top folder, each with the SHA-256 its own `MANIFEST.json` gives for it (read and found equal):

| File | SHA-256 |
|---|---|
| `usbnt.sys` | `7820509ad09798f9df4c8dad700c7e4aa850dbb16051043ae60b7f4159359283` |
| `usbinst.exe` | `d86e7480af738e351c5f5d93bcd7e6900c768acd3d01ad07451aea73d028902e` |
| `usbmon.exe` | `f08c64194c5fb2d7592178c6c61205bfa17480169288fd80d5273a56e3a370ee` |
| `usbtree.exe` | `048ba5b1f960f79e77acda56aed1c311bea9afa8456977d3e6089bbf6468cfac` |
| `usbeject.exe` | `b75458b77300e3399a6e08e96155277ce8f74463a158f5a9d5fb409500560d34` |
| `usbcam.exe` | `8ca7bd1d8c8fed6d85a20c344c345310369e835f7a5428cf254cd778142f818f` |
| `usbntcap.dll` | `db2b540954d0f940c8eb6de07731c15e510074a4d039373dc35dc38637f2d0ed` |

The release's `usbnt.sys` and its driver disk's `OEMDISK/NT/USBNT.SYS` are the same file. No build was made: the release binaries were used. As read from their PE headers, all are marked subsystem 3.10, OS version 3.10, section and file alignment 0x1000. The driver's log names itself "USB driver 1.3 for Windows NT 3.1-4.0".

**How.** As WINUSB 1.4's `README.md` gives it ("Installation"): the files copied to `C:\USBNT` from a floppy and `C:\USBNT\usbinst /install` run from a command prompt as Administrator, then a shutdown (`tests/guests/nt/usbnt-baseline/inst.cmd`). On each system `usbinst` reported the same steps (its output kept from each guest): the driver copied to `System32\drivers`, the tools to `System32`; `usbntcap.dll` registered as Video for Windows driver `msvideo`; the service `usbnt` registered, boot start (start type 0), group `SCSI miniport`, image `\SystemRoot\System32\drivers\usbnt.sys`; `i8042prt` disabled ("usbnt drives the PS/2 keyboard and mouse"); `ConnectMultiplePorts` set for kbdclass and mouclass; `usbmon.exe` appended to Winlogon's `Userinit`; a WINUSB 1.4 program group. No parameter was set (the NT 3.1, 3.51 and 4.0 installs were given `/set DebugPort=0x3F8` from a batch file, which split it at the `=`: `usbinst` reported "ignored /set DebugPort" and wrote nothing), so the driver ran with its defaults (`README.md`, "Configuration"): `UseInterrupts` 0 (polling), `DebugLevel` 2, `DebugPort` 0 (`DbgPrint` and its own log buffer), `MaxDisks` 4. Each system was installed on a layer over its installed disk (NT 3.5 twice, below); every run below starts from a fresh overlay of that layer.

On NT 3.5 the first installation was not kept: it was shut down from the Shutdown dialog and QEMU was quit 30 seconds later without the end of the shutdown having been seen, and a later boot of it had neither the service nor the tools. It was installed again on a fresh layer, the end of the shutdown waited for ("It is now safe to turn off your computer"); every NT 3.5 reading below is of that installation. NT 3.5's logon dialog was empty at its first logon; the scripts give the user name every time.

## The guests and the machine

The four guests are the installed disks of the load-test record (NT 3.1 from its floppies, NT 3.5 with its CD on an NCR 53C810 SCSI adapter, NT 3.51, NT 4.0 SP1 from its CD), unchanged: each run used a qcow2 overlay on a copy-on-write layer that holds the installation, never the disk itself.

QEMU 11.1.0 (`qemu-system-i386 --version`: the version QEMU reports, 11.1.0 (commit e470268ff4)), the options of `tests/guests/nt/ntvm.py`: `-machine pc` (i440FX), one processor, 64 MB, `-vga std`, `-net none`, `-rtc base=localtime`, the disk on IDE 0, the floppy drive with the check floppy, `-action reboot=shutdown -no-shutdown`; NT 3.1, 3.5 and 4.0 `-cpu pentium`, NT 3.51 `-cpu pentium,-apic -icount shift=auto,sleep=on`. NT 3.5 had its CD on the NCR 53C810 as it was installed; NT 3.51 its CD on IDE 2 ("Failures, with their evidence", 3); NT 3.1 and 4.0 QEMU's empty default CD drive.

The USB part, from `tests/guests/nt/usbnt-baseline/baseline.py` (`HCS`, `usb_args`):

| Machine | Controllers (QEMU devices) | Root ports, as WINUSB 1.4 reported them |
|---|---|---|
| UHCI | `piix3-usb-uhci` | 2 |
| OHCI | `pci-ohci` | 3 |
| EHCI | `usb-ehci`, alone | 6, "0 companion controller(s)" |
| EHCI with companions | `ich9-usb-ehci1` with `ich9-usb-uhci1`, `-uhci2`, `-uhci3` (masterbus, first ports 0, 2, 4) | EHCI 6, "3 companion controller(s)"; each UHCI 2 |
| xHCI | `qemu-xhci` | 8 |
| NEC xHCI | `nec-usb-xhci` | 8 |

WINUSB 1.4 (its NT line, as it stood at 1.3) claims xHCI on NT 3.1 to 4.0 (its `README.md`), so both xHCI devices were read.

Devices at boot: on root port 1 a `usb-storage` stick (`removable=on`), a 64 MB image with one FAT16 partition made by `stick.py` holding `README.TXT`, `KNOWN.BIN` (256 KB of random bytes) and `BIG.BIN` (8 MB); on root port 2 a `usb-hub` with `usb-kbd` on its port 1, `usb-mouse` on its port 2 and `usb-audio` (with `-audiodev none`) on its port 4. On EHCI alone QEMU attaches no full-speed device, so there was no hub and no audio device there: the keyboard and mouse (high speed in QEMU's default `usb_version=2`) were on root ports 2 and 3. With the companions, EHCI took the stick at high speed and handed the full-speed hub to a companion UHCI. On both xHCI devices the stick came up at super speed and the hub at full speed on a USB 2 port.

The PS/2 keyboard and mouse stayed. Without the 8042 (`-machine pc,i8042=off`), NTDETECT of NT 3.1 and of NT 3.5 stopped at "NTDETECT V1.0 Checking Hardware ...", before any driver loads (read once each, on the UHCI machine; screens kept): QEMU's pc machine cannot run these systems with a USB keyboard and mouse as the only input devices. NT 3.51 and NT 4.0 stopped there the same way (read once each). So that what the USB keyboard types is told apart from the PS/2 keyboard, the USB keyboard was bound to a second display head (`secondary-vga`, `display=vga1`) and given its keys by QMP `input-send-event` to that head only; the monitor's `sendkey` reaches the PS/2 keyboard. The pointer test made the USB mouse QEMU's current mouse (`info mice` listed it as current already, `mouse_set` kept it) and moved it with `mouse_move`.

## What was read, and how

`baseline.py check`, per system and machine (`tests/guests/nt/usbnt-baseline/`; the steps in its own text):

- **Boot 1.** The logon screen waited for; logon as Administrator with the PS/2 keyboard. **Pointer:** a screendump, `mouse_move 80 60` on the USB mouse, a screendump; "moved" when the pointer moved between them (the screendumps kept). **Keyboard:** `echo USB KEYS TYPED > A:\K1.TXT` typed on the USB keyboard only, into a command prompt; "typed" when the file arrived on the floppy. **Driver and controllers:** `usbinst /status` (service state as the service controller reports it) and `usbtree /dump A:\T1.TXT`, which writes the device tree and the driver's own log (its latest 32 KB, `IOCTL_USBNT_GET_LOG`): the debug output was captured that way, not from a kernel debugger or the serial port. **Stick** (`check.cmd`): the letters D: to M: tried, the stick's found by `KNOWN.BIN`; `KNOWN.BIN` copied to C: and compared with the floppy's copy by `fc /b`; `WRITE.BIN` (256 KB) written to the stick from the floppy and compared by `fc /b`; `BIG.BIN` copied on the stick to `BIGCOPY.BIN`. **Hot plug:** a second stick (32 MB, FAT16, `HOT.TXT`) added through the monitor (`drive_add`, `device_add`) on hub port 3 (EHCI alone: root port 4); 40 s later `hot.cmd` lists the letters and types `HOT.TXT` from the drive that holds it, and a dump; `device_del`; 30 s later the same again. **Restart:** Ctrl+Alt+Del, Shutdown, and "Restart when shutdown is complete" checked (NT 3.1) or "Shutdown and Restart" chosen (NT 3.5 and later); with `-action reboot=shutdown` the guest's reset stops QEMU, which counts as the restart having been reached.
- **Between the boots:** QEMU stopped, the stick image read on the host by `stick.py`: `WRITE.BIN` and `BIGCOPY.BIN` compared with the files the image was made from.
- **Boot 2.** QEMU started again on the same disk and stick: logon, `check 2` (`KNOWN.BIN` again, `WRITE.BIN` compared with the floppy's), a dump, Shutdown; "It is now safe to turn off your computer" waited for. The stick image read on the host again.
- **Removal** (`baseline.py remove`, the UHCI machine): `usbinst /remove`, restart, logon (the PS/2 keyboard, now through `i8042prt` again), `usbinst /status` from `C:\USBNT`, whether `System32\drivers\usbnt.sys` is there, and `check 3` (no stick letter expected).
- **Interrupts** (`baseline.py check --irq`): a boot 0 that runs `C:\USBNT\usbinst /install /irq` (the README's option, which writes `UseInterrupts = 1`) and restarts; then boots 1 and 2 as above.

`summary.py` reads each run's files into one line; the table below is condensed from its lines, checked against the files and screendumps.

### Per system and machine

One reading each unless the row says otherwise. "Equal" means compared equal: by `fc /b` in the guest and, for what was written, on the host from the stick image. "n/a": the machine has no such device. Letters: the stick's, then the hot-plugged stick's (D: on NT 3.5 and 3.51 is the CD drive). "Behind the hub": the keyboard and mouse that typed and moved the pointer were on the hub's ports. Restart: the guest's reset reached. Shutdown: see the note below the table.

| System | Machine | Driver at boot | Controllers (WINUSB 1.4's log) | Interrupt | USB mouse | USB keyboard | Stick: letter, copy off | Write, 8 MB copy | After restart | Hub | Audio | Hot plug in / out | Restart | Shutdown |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| NT 3.1 | UHCI | running | UHCI 8086:7020, 2 ports | polled | moved | typed | D:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | E: read / gone | yes | yes |
| NT 3.1 | OHCI (read twice) | running | OHCI 106B:003F, 3 ports | polled | moved | typed | D:, equal | **failed** (Failures, 1) | not read | keyboard, mouse behind it | enumerated | **did not finish** | not read | not read |
| NT 3.1 | EHCI alone | running | EHCI 8086:24CD, 6 ports, 0 companions | polled | moved | typed | D:, equal | equal, equal | equal | n/a | n/a | E: read / gone | yes | yes |
| NT 3.1 | EHCI with companions | running | EHCI 8086:293A, 3 companions; UHCI 8086:2934, 2935, 2936 | polled | moved | typed | D:, equal | equal, equal | equal | keyboard, mouse behind it (hub on a companion) | enumerated | E: read / gone | yes | yes |
| NT 3.1 | qemu-xhci | running | xHCI 1B36:000D, 8 ports | polled | moved | typed | D:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | E: read / gone | yes | yes |
| NT 3.1 | nec-usb-xhci | running | xHCI 1033:0194, 8 ports | polled | moved | typed | D:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | E: read / gone | yes | yes |
| NT 3.1 | UHCI, `/irq` | running | as above | irq 10 connected | moved | typed | D:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | E: read / gone | yes | yes |
| NT 3.1 | qemu-xhci, `/irq` | running | as above | irq 11 connected | moved | typed | D:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | E: read / gone | yes | yes |
| NT 3.5 | UHCI (read twice) | running | UHCI 8086:7020, 2 ports | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | yes (second reading) |
| NT 3.5 | OHCI | running | OHCI 106B:003F | polled | moved | typed | E:, equal | **failed** (Failures, 1) | not read | not read | not read | not read | not read | not read |
| NT 3.5 | EHCI alone | running | EHCI, 0 companions | polled | moved | typed | E:, equal | equal, equal | equal | n/a | n/a | F: read / gone | yes | not read |
| NT 3.5 | EHCI with companions | running | EHCI, 3 companions; 3 UHCI | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.5 | qemu-xhci | running | xHCI 1B36:000D | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.5 | nec-usb-xhci | running | xHCI 1033:0194 | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.5 | UHCI, `/irq` | running | as above | irq 11 connected | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.5 | qemu-xhci, `/irq` | running | as above | irq 11 connected | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.51 | UHCI | running | UHCI 8086:7020, 2 ports | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.51 | OHCI | running | not read (no dump) | polled | moved | typed | E:, equal | reported equal in the guest; **not on the stick** (Failures, 1) | not read | not read | not read | not read | not read | not read |
| NT 3.51 | EHCI alone | running | EHCI, 0 companions | polled | moved | typed | E:, equal | equal, equal | equal | n/a | n/a | F: read / gone | yes | not read |
| NT 3.51 | EHCI with companions | running | EHCI, 3 companions; 3 UHCI | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | yes |
| NT 3.51 | qemu-xhci | running | xHCI 1B36:000D | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.51 | nec-usb-xhci | running | xHCI 1033:0194 | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | yes |
| NT 3.51 | UHCI, `/irq` | running | as above | irq 10 connected | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 3.51 | qemu-xhci, `/irq` | running | as above | irq 11 connected | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 4.0 | UHCI | running | UHCI 8086:7020, 2 ports | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | yes |
| NT 4.0 | OHCI | running | OHCI 106B:003F | polled | moved | typed | E:, equal | **failed** (Failures, 1) | not read | not read | not read | **did not finish** | **did not end in 300 s** | not read |
| NT 4.0 | EHCI alone | running | EHCI, 0 companions | polled | moved | typed | E:, equal | equal, equal | equal | n/a | n/a | F: read / gone | yes | not read |
| NT 4.0 | EHCI with companions | running | EHCI, 3 companions; 3 UHCI | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 4.0 | qemu-xhci | running | xHCI 1B36:000D | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 4.0 | nec-usb-xhci | running | xHCI 1033:0194 | polled | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | yes |
| NT 4.0 | UHCI, `/irq` | running | as above | irq 15 connected | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | not read |
| NT 4.0 | qemu-xhci, `/irq`, first of three readings | running (from `IRQ.TXT`, before the restart) | not read | not read | moved | **did not arrive; PS/2 keys stopped too** (Failures, 2) | not read | not read | not read | not read | not read | not read | not read | not read |
| NT 4.0 | qemu-xhci, `/irq`, second and third readings | running | as above | irq 12 connected | moved | typed | E:, equal | equal, equal | equal | keyboard, mouse behind it | enumerated | F: read / gone | yes | yes (third reading) |

**Shutdown.** NT 3.5 and later keep the last choice of their Shutdown dialog; until the scripts made the choice every time, boot 2's "shutdown" on those systems followed boot 1's restart and was a second restart, which ran to its end. The shutdown itself was read on every NT 3.1 run (whose dialog has a check box, off each time it opens; in the first two, UHCI and qemu-xhci, the script waited for a reset a shutdown does not make, and its last screendump shows the end) and on NT 3.5 (UHCI, second reading), NT 3.51 (EHCI with companions; `nec-usb-xhci`) and NT 4.0 (`nec-usb-xhci`; qemu-xhci with `/irq`, third reading): each ended at "It is now safe to turn off your computer".

### Removal, read once on each system (UHCI)

`usbinst /remove` reported on all four: usbmon removed from the logon, the Video for Windows driver removed, "i8042prt enabled again for the PS/2 keyboard and mouse.", "The usbnt service was removed.", the tools and `usbnt.sys` deleted (`usbmon.exe` "is deleted at the restart"), `HKLM\Software\UsbNt` removed, "Restart Windows NT." After the restart: the logon with the PS/2 keyboard (through `i8042prt` again) worked; `usbinst /status` from `C:\USBNT` gave "The usbnt service is not installed."; `System32\drivers\usbnt.sys` was absent; the stick got no letter.

### What WINUSB 1.4's log said

From `usbtree /dump`, alike on every system but for the PCI addresses and IRQs: "usbnt: USB driver 1.3 for Windows NT 3.1-4.0"; on NT 3.1 "PCI configuration through ports 0CF8/0CFC"; the controller with its PCI id, IRQ and registers; "acpi: 5 tables", "aml: ... named objects from the ACPI tables"; "SCSI port 0 created, 4 slot(s)"; "keyboard port 0, pointer port 0"; "ps2: controller ccb 71, keyboard yes, mouse yes"; "timer resolution: left to usbmon"; each device with its speed and port (the stick at super speed on both xHCI devices, high speed on EHCI, full speed elsewhere; the hub "with 8 ports"; "mouse, 5 buttons, wheel"; "USB Audio 1.0 "QEMU USB Audio", playback", 2 channels, 16 bit, 48000 Hz); "initialization complete"; "pointer class driver connected", "keyboard class driver connected". With `/irq`, "UHCI: irq N connected" or "xHCI: irq N connected", and no "polling" fallback. Without it there is no such line: the driver connects an interrupt only when `UseInterrupts` is set (WINUSB 1.4's `src/ntmain.c`), and polls otherwise. Once, on NT 3.1 with UHCI, in the middle of the 8 MB copy: "disk 0: command 2a lba 19428 count 128 (65536 bytes) failed: srb 04 scsi 00 sense 0/00/00, 0 bytes done"; the copy compared equal on the host.

## Failures, with their evidence

1. **OHCI: QEMU's OHCI emulation stops at the first large write, and no write reached the stick where that was read (NT 3.1, NT 4.0).** Read on NT 3.1 (twice), NT 3.5, NT 3.51 and NT 4.0, the same way each time; diagnosed on NT 3.1 and NT 4.0 from what follows. Nothing was patched.
   - Before the write all was as on the other controllers: the driver running, "found OHCI at 00:03.0 (106b:003f) irq 11 mem febf1000", "ohci: 3 ports, revision 10", the stick, hub, keyboard, mouse and audio device enumerated at full speed; the pointer moved and the USB keyboard typed; `KNOWN.BIN` was copied off the stick and compared equal.
   - Then QEMU's log of guest errors (`-d guest_errors`) took one line, "ohci: Too many endpoint descriptors in loop", and WINUSB 1.4's log "ohci: unrecoverable error" (its `hcohci.c` reports the controller's Unrecoverable Error status). QEMU gives that message when it walks more endpoint descriptors on one list than its limit, as in a list that loops back on itself; whether WINUSB 1.4's list had grown that long or looped was not read.
   - NT 3.1, first reading: from then on every write to the stick failed in WINUSB 1.4's log ("disk 0: command 2a lba ... failed: srb 04 scsi 00 sense 0/00/00, 0 bytes done", 55 such lines by the first dump), and `usbtree` showed the stick as "D: no medium or unknown file system"; yet `copy` reported "1 file(s) copied." and `fc /b` "no differences encountered" for `WRITE.BIN` (read back from NT's cache). On the host the stick image held neither `WRITE.BIN` nor `BIGCOPY.BIN`. `usbtree /dump` took several minutes; `hot.cmd` did not finish. Second reading: the same QEMU message, and `check 1` not finished in 15 minutes.
   - NT 4.0: the `copy` of `WRITE.BIN` to the stick never returned (the command prompt still at it 15 minutes later); `usbtree /dump` wrote nothing; the restart did not end within 300 s (a blank desktop); the stick image held no new file.
   - NT 3.5: the same QEMU message, and the copy of `WRITE.BIN` to the stick not finished in 15 minutes; the run was stopped there.
   - NT 3.51: the same QEMU message; `copy` reported both copies done and `fc /b` "no differences encountered" for `WRITE.BIN`, as on NT 3.1; `usbtree /dump` wrote nothing in 270 s, and the run was stopped there, without a shutdown. The stick image then held neither `WRITE.BIN` nor `BIGCOPY.BIN`; since the guest was not shut down, that alone does not show the writes failed.
   Whether a real OHCI controller accepts what QEMU's emulation refuses was not read: this is an emulator reading, and the limit is QEMU's.
2. **NT 4.0, qemu-xhci, `UseInterrupts = 1`: all keyboard input stopped, in one of three readings.** In the first reading (`usbinst /install /irq`, a restart, then boot 1) the logon and the opening of the command prompt with the PS/2 keyboard worked and the USB mouse moved the pointer; the line typed on the USB keyboard did not arrive, and nothing typed afterwards on the PS/2 keyboard arrived either (`check 1` never started; "ver" typed later did not appear). The guest had not stopped: its clock went on, slowly: the clock in its taskbar advanced 3 minutes while 17 minutes passed on the host. Over about 25 s QEMU's `info irq` counted IRQ 0 +373, IRQ 8 +14159, IRQ 11 +48, and IRQ 1 (the 8042's) not once, after keys had been typed: as when nobody reads the 8042's output. No STOP screen. This run had no dump, so which IRQ the xHCI had there was not read (12 in the other two). The second and third readings, from fresh overlays the same way, passed every check. Why was not read.
3. **Not WINUSB 1.4's, but in the way of the readings:**
   - Without the 8042 no system got past NTDETECT (above).
   - NT 3.51 with QEMU's empty default CD drive: a batch file's `if exist D:\KNOWN.BIN` stopped at the box "There is no disk in the drive. Please insert a disk into drive D:." until it was answered; read with WINUSB 1.4 and, after its removal, without it. The NT 3.51 readings in the table were made with its CD in that drive. NT 3.1 and 4.0 did not stop on the empty drive.
   - NT 3.5 without its CD adapter showed "At least one service or driver failed during system startup" at logon, before WINUSB 1.4 was installed; with the CD on the NCR 53C810, as installed, it did not.

## Not read, and why

- **Real machines:** none. Everything is an emulator reading in QEMU 11.1.0.
- **The USB keyboard and mouse as the only input devices:** NTDETECT stops without the 8042 on QEMU's pc machine (above), and QEMU 11.1.0 has no option that takes away only the PS/2 keyboard. The keyboard and mouse were read with the PS/2 devices there, the USB keyboard's keys sent to it alone.
- **Audio:** the device was enumerated only. Sound needs the same author's AUDIONT, which was not installed; nothing was played or recorded. USB MIDI, cameras and card readers were not read.
- **Hot plug of the keyboard, mouse, hub or audio device:** only a stick was plugged in and pulled out. It was pulled out without `usbeject` or `usbtree`'s safe removal, which were not read.
- **usbmon:** started at each logon (Winlogon's `Userinit`); its window, the wheel and the back and forward buttons were not read. That the hot-plugged stick got a letter is all that was read of its drive letters.
- **WINUSB 1.4's output on a serial port** (`DebugPort`) **and NT's event log:** not read. The driver's own log, read through `usbtree /dump`, is what was read.
- **OHCI past its first failure;** the shutdown on most NT 3.5, 3.51 and 4.0 machines (the note under the table).
- **UAS, several partitions, sticks larger than 64 MB, FAT32 or NTFS, low-speed devices, a high-speed hub, chained hubs:** not read.
- **The text-mode setup driver disk** (`USBNTNT.IMG`): not read.
- **Service packs:** NT 3.1, 3.5 and 3.51 as released and NT 4.0 SP1, as installed for the load test; WINUSB 1.4's own documents report NT 3.1 SP0, NT 3.51 and NT 4.0 SP6.
- **Multiprocessor kernels:** every guest had one processor.
- **Repeats:** NT 3.1 OHCI twice, NT 3.5 UHCI twice, NT 4.0 qemu-xhci with interrupts three times; everything else once.
- **Why the OHCI list goes past QEMU's limit, and why NT 4.0's input stopped with interrupts:** not read; nothing was patched or rebuilt.

## The scripts

`tests/guests/nt/usbnt-baseline/`: `stick.py` (the stick images), `inst.cmd`, `check.cmd`, `hot.cmd`, `remove.cmd`, `irq.cmd` (run in the guest from a floppy), `baseline.py` (drives a guest: install, check, remove), `summary.py`. They reuse `ntvm.py` and `floppy.py`; `ntvm.py` now also takes a qcow2 overlay (by its `.qcow2` name), a machine string and further QEMU arguments. Paths come from the arguments; the release, the installed disks and the work folder are the user's own and are named nowhere in them.
