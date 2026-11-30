# The NT 3.1 to 4.0 driver with the class cores: interrupts, two processors, a shutdown during a copy, no USB controller, the last screen

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` with rdc-usb-class-drivers' storage and HID cores, the controllers' stop at shutdown and the idle driver with no controller (design records 0004 and 0006; `rdcu-nt-class-cores.md`, `rdcu-nt-class-shutdown.md`) in the readings those records left open: interrupts on with the class cores, NT 4.0 on two processors, NT 3.5 and 3.51 with interrupts, a shutdown during a copy to the stick, a machine with no USB controller at all, and the USB keyboard at Windows' last screen. **Every reading here is an emulator reading**, in QEMU; nothing was read on a real machine. Each row of the tables is one reading (single) unless it says otherwise. Roadmap tasks 15.2 and 15.5 are not ticked by it.

**Most readings were at the earlier pins** (rdc-usb-core `3daf9d1`, rdc-usb-class-drivers `3aaa208`). The pins moved on `dev` while the readings ran (rdc-usb-core `fdc97bd`, rdc-usb-class-drivers `ada271b`; the interim xHCI core now halts the controller and waits 220 ms before its reset); the image at the new pins was read in the two xHCI readings of "At the new pins" only.

## Answer

- **Interrupts with the class cores** (`RdcUsbUseInterrupts` 1), one processor: on NT 4.0 SP1 and NT 3.1 with UHCI, OHCI (`RdcUsbOhciOutPackets` 32), EHCI and the interim xHCI core, and on NT 3.5 and NT 3.51 with UHCI and EHCI, the class reading passes as it does polled: the stick read, written and compared, again after a restart and on the host; a stick plugged in, pulled and plugged in again; the keyboard typing, pulled and replaced; the indicators; the pointer, and on NT 4.0 the click; the file written just before the shutdown complete; the controllers stopped at the restart and at the last screen. The interrupt was connected at every load, with no STOP, hang or crawling clock. In the first 20 s the driver counted 130 to 632 interrupts with the devices (two to four times the controllers-only counts of `rdcu-nt-merge-reread.md`: the class cores' traffic) and 0 with no device, on every type, on NT 4.0 and NT 3.1; no count ran away (QEMU counted 275 to 5,020 on the line over a whole boot without the big copy).
- **Two processors** (NT 4.0 SP1, multiprocessor kernel): the class reading with a 64 MB file copied from the stick and back (compared in the guest and on the host, the volume consistent) and 20 stop and start cycles with the class cores left out, each on UHCI, OHCI, EHCI and xHCI, polled and with interrupts: 16 readings passed. The guest itself stopped in 9 of the 25 readings started (STOP 0x0A in `ntoskrnl.exe` with `Fastfat.sys` on the stack, or 0x1E in `win32k.sys`, each with the same parameters every time), six of them in the first boot before the driver was ever loaded; the failed readings were run again.
- **A shutdown during a copy to the stick** (NT 4.0 SP1 and NT 3.51, UHCI and EHCI, polled; six readings): **data loss**. Shutdown completed (on NT 3.51 with UHCI the guest asked for a reset after the "Shutdown in Progress" box, the last screen not seen), the stick's FAT16 volume was consistent and marked clean, and the copied file had its full 64 MB size with the data stopping at a 64 KB boundary (9 to 67 MB in) and zeros or other data after it; nothing on the screen said so. NT 4.0 closed the command prompt with no question; NT 3.51 with UHCI showed its End Task box for the copy. Read on the earlier-pins image (`a91f58f4...`). **The same loss with no USB transfer at all:** the copy to a second IDE disk, the driver loaded with no USB device, gave the same full-size file with zeros after its first part on NT 4.0 and NT 3.51 (three of four control readings; in the fourth, NT 3.51 on an unthrottled IDE disk, the copy reached its end first), and a stick whose free clusters were filled with A5 held zeros there after the shutdown: Windows ends the copy at logoff and writes zeros over the rest of the file. The loss is Windows' own, not the driver's (finding 5).
- **No USB controller in the machine** (`-machine usb=off`, no USB device), boot start, NT 4.0 SP1 and NT 3.1: the driver stays loaded and idle ("no USB host controller found", "the driver stays loaded and idle"), no message after logon, the service running, `rdculog` answers "changes 0, controllers 0", restart and shutdown pass.
- **The keyboard at the last screen after the shutdown's stop:** dead with the USB keyboard (Enter changed nothing in 20 s, 60 s on NT 3.51) and alive with the PS/2 keyboard (Enter pressed Restart), on NT 3.1, 3.5, 3.51 and 4.0 SP1; with the image that has no stop, the USB keyboard's Enter pressed Restart. The driver is told of the shutdown once, and nothing in these systems tells it of a later moment (finding 6).
- **At the new pins** (rdc-usb-core `fdc97bd`, rdc-usb-class-drivers `ada271b`): the class reading on `qemu-xhci` on NT 4.0 SP1 with interrupts and NT 3.1 polled passes; the core halted the controller the firmware had left running and waited 225 to 234 ms before its reset.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-read`: `src/nt` as on `dev` (no change to it here); the guest scripts of `tests/guests/nt/class` and `tests/guests/nt/lifecycle` as committed in `9953a94` and carried by this record's commit |
| The image read, earlier pins | `RDCUUSB.SYS` built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK) against checkouts of rdc-usb-core `3daf9d1ba44433c23dd98f124872a3025c5aeb5d` and rdc-usb-class-drivers `3aaa20805f0b243dbcd5dec085913f00b4aa4e64`: 205,920 bytes, SHA-256 `a91f58f4af0d3c848fecfbe201a54d3938e7e48278d0a8d1e3f2777aa086ce09`, no compiler or linker warning; `rdculog.exe` SHA-256 `6881510816b9ccac26dd09485cf75a8e399ba7f0a7a620b248ae80cfc776084c`. The same source and size as the image of `rdcu-nt-class-shutdown.md`; its SHA-256 differs from that record's (another build of the same commits) |
| The image read, new pins | `RDCUUSB.SYS` built the same way against rdc-usb-core `fdc97bdcba3fe4500d354361dd5d56aad4db9045` and rdc-usb-class-drivers `ada271b9e9dca5e0ba65d5416cb4d54ef0a67eba`, the commits `src/nt/core.commit` and `src/nt/class.commit` name after the merge of `dev` into `wt/nt-read`: 206,560 bytes, SHA-256 `01df8b1a7abf31126e5ac5b0040d6a6707d1f986047d7cd85ec36716ce4be7e5`, no warning; 67 imports, within `scripts/imports/rdcuusb.sys-x86.allow` (`scripts/check-imports.ps1`); `rdculog.exe` SHA-256 `5514a33b0c4fd59a0970f5a1e7099007156d3a99c0792f6d169e447d4f789d21` |
| Two more images, for the last screen only | the class-cores image without the stop at shutdown, 201,724 bytes, the image `rdcu-nt-class-cores.md` read; and the earlier-pins image with one more log line in `DispatchShutdown` ("shutdown notice %u (diagnostic build)"), 205,988 bytes, SHA-256 `f7da086eb88daa8ea39a1a1fa0b6a7fd4cc4b33e1872761ccad3e1a1c9ae5913`, built from a working tree with that one line added and not committed |
| Test programs | `ntsvc.exe` and `ctltest.exe`, the binaries `rdcu-nt-lifecycle.md` lists |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 3.5, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay; the two-processor guest a fresh overlay of the multiprocessor overlay `rdcu-nt-lifecycle.md` prepared (NT 4.0 SP1, its own multiprocessor kernel and HAL), with `-smp 2,sockets=2,cores=1,threads=1`; no installed disk written |
| The sticks | the 64 MB and 32 MB FAT16 images of `rdcu-nt-class-shutdown.md`; for the 64 MB copy and the shutdown during a copy a 200 MB FAT16 image with 4 KB clusters (`ntclass.py bigstick`) holding `KNOWN.BIN` and `BIG.BIN`, 67,108,864 random bytes; fresh copies for each reading |

## How it was read

`tests/guests/nt/class/ntclass.py` and `tests/guests/nt/lifecycle/lifecycle.py` as `rdcu-nt-class-shutdown.md` and `rdcu-nt-merge-reread.md` describe them, with the options this record adds (`tests/guests/nt/README.md`). The machines and devices are those records'; on OHCI `RdcUsbOhciOutPackets` 32; NT 3.51 with `-cpu pentium,-apic` and `-icount shift=auto,sleep=on`, its waits three times as long. Every reading's `RdcUsbDebugPort` was 0x3F8 and `RdcUsbDebugLevel` 2. Three guests at most at once.

- **Class reading with interrupts** (`irq-*`): `ntclass.py read --hot --bios --lastkeys` with `RdcUsbUseInterrupts` 1, three boots as in `rdcu-nt-class-shutdown.md`: the stick, the hot stick plugged in, pulled and plugged in again, the keyboard pulled and another plugged in, the indicators, the pointer and on NT 4.0 the click, restart, the file written just before the shutdown, the registers at the restart and at the last screen. Before each shutdown QEMU's `info irq` is written to the session log: QEMU's own count of the interrupts raised on each line since the machine started.
- **Idle with interrupts** (`irqidle-*`): `lifecycle.py boot --nodev` with `RdcUsbUseInterrupts` 1: the driver at boot start with no USB device, its count in the first 20 s.
- **Two processors, class reading** (`mp2-*`): `ntclass.py read --hot --big --smp 2`, polled and with interrupts: as above, and in boot 3 `BIG.BIN` (64 MB) copied from the stick to C: and back to the stick as `BIG2.BIN`, compared in the guest with `fc /b`, then on the host `BIG2.BIN` read out of the stick's image and compared with `BIG.BIN`, and the volume checked (`fat_check`).
- **Two processors, 20 cycles** (`mp2cyc-*`): `lifecycle.py cycles --smp 2 --cycles 20`, polled and with interrupts, with `RdcUsbDisableStorage`, `RdcUsbDisableKeyboard` and `RdcUsbDisableMouse` all 1 (the controllers and hubs only, the class cores left out), as the cycles of `rdcu-nt-merge-reread.md`.
- **Shutdown during a copy** (`cut-*`): `ntclass.py cut`: boot-start install, restart; `BIG.BIN` copied from the stick to C:; then `copy c:\big.bin d:\cut.bin & echo ended>a:\cutend.txt` typed and not waited for, and the Shutdown dialog answered 9 or 13 s after the copy was started (`--cut-after` 1 or 5 s after the typing; the table says which); a screen kept every 5 s for 900 s or until QEMU stops; the registers. On the host: the volume checked (`fat_check`), `CUT.BIN` compared with `BIG.BIN`, and whether `A:\CUTEND.TXT` exists (only if the copy ended).
- **No USB controller** (`nousb-*`): `lifecycle.py boot --failing --hc none`: `-machine pc,usb=off` and no USB device; QEMU's monitor answered `info usb` with "USB support not enabled", and `info pci` listed the host bridge, the ISA bridge, the IDE controller and the display, no USB controller. The driver from `rdcuusb.reg`'s values at boot start with its default settings.
- **The last screen** (`--lastkeys`, in every `irq-*` reading and in the `old-*` and `diag-*` readings): at the last screen of boot 3's shutdown, Enter on the USB keyboard, the screen and QEMU's status read 20 s later (60 s on NT 3.51); then Enter on the PS/2 keyboard, the status read until the guest asks for its reset (the box's Restart button has the focus). `old-*`: the image without the stop (`rdcu-nt-class-cores.md`'s). `diag-*`: the image with the diagnostic line, which logs every shutdown notice the driver gets.

## Readings

### Interrupts with the class cores, one processor (12)

`RdcUsbUseInterrupts` 1. In every row: the stick D: copy, write and after the restart "eq"; the hot stick E: read and written, again after the pull and plug, "eq"; on the host `WRITE.BIN` from both sticks and `LAST.BIN` the file written, the volume's flags 00 and FFFF; the USB keyboard and the second keyboard typed; the indicator reports 00 02 00; the pointer moved (on NT 4.0 the Start menu opened at the click); the driver's log at both shutdowns "shutdown: stopping" and "shutdown: controllers stopped" with nothing held; no STOP, no hang, no clock line. "eq": `fc /b` in the guest found no differences.

| System | Controller (irq) | Connected | Interrupts in the first 20 s, boot 2; boot 3 | QEMU's count of the line, boot 2; boot 3 | Registers at restart and last screen | Last screen: USB Enter; PS/2 Enter |
|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI (15) | yes | 632; 632 | 2,936; 1,307 | 00200000 (`USBCMD` 0000, `USBSTS` 0020) | nothing in 20 s; restart after 0 s |
| NT 4.0 SP1 | OHCI (12) | yes | 576; 576 | 2,861; 1,217 | `HcControl` 00000000, `HcInterruptEnable` 00000012 | the same |
| NT 4.0 SP1 | EHCI (15) | yes | 453; 453 | 1,181; 534 | `USBCMD` 00010000, `USBSTS` 0000100C, `CONFIGFLAG` 0 | the same |
| NT 4.0 SP1 | xHCI (12) | yes | 465; 465 | 1,985; 546 | `USBCMD` 00000000, `USBSTS` 00000001 | the same |
| NT 3.51 | UHCI (10) | yes | 409; 522 | 5,020; 2,164 | 00200000 | nothing in 60 s; restart after 0 s |
| NT 3.51 | EHCI (10) | yes | 350; 350 | 1,076; 452 | `USBCMD` 00010040, `USBSTS` 0000100C, `CONFIGFLAG` 0 | the same |
| NT 3.5 | UHCI (11) | yes | 463; 463 | 2,312; 954 | 00200000 | nothing in 20 s; restart after 0 s |
| NT 3.5 | EHCI (11) | yes | 290; 290 | 1,015; 419 | `USBCMD` 00010000, `USBSTS` 0000100C, `CONFIGFLAG` 0 | the same |
| NT 3.1 | UHCI (10) | yes | 303 (and 435); 303 | 2,775; 1,306 | 00200000 | nothing in 20 s; restart after 4 s |
| NT 3.1 | OHCI (11) | yes | 254 (and 355); 254 | 2,556; 940 | `HcControl` 00000000, `HcInterruptEnable` 00000012 | the same |
| NT 3.1 | EHCI (10) | yes | 130 (and 231); 130 | 794; 275 | `USBCMD` 00010000, `USBSTS` 0000100C, `CONFIGFLAG` 0 | the same |
| NT 3.1 | xHCI (11) | yes | 142 (and 372); 142 | 1,574; 287 | `USBCMD` 00000000, `USBSTS` 00000001 | the same |

"Interrupts in the first 20 s" is the driver's own count, logged once per load. On NT 3.1 boot 2's serial log holds a second load: the restart at the end of boot 2 is done on the same QEMU to read the loader, and NT 3.1, which shows no loader menu, boots on into the same log; the count in brackets is that load's. "QEMU's count of the line" is the monitor's `info irq` for the controller's line from the machine's start to just before the shutdown; it counts every interrupt raised on the line, the driver's own count only the first 20 s.

The counts are two to four times those of `rdcu-nt-merge-reread.md` (UHCI 161 to 185, OHCI 144 to 152, EHCI 30, xHCI 167 to 175), read with the controllers and hubs only: the difference is the class cores' traffic, the keyboard's and mouse's interrupt endpoints polled and the stick's commands. No count ran away: over a whole boot of several minutes QEMU counted 275 to 5,020 interrupts on the line.

### Idle with interrupts, no device (8)

| System | Controller | Interrupts in the first 20 s | Service state; `rdculog /tree` | Restart; shutdown |
|---|---|---|---|---|
| NT 4.0 SP1 | UHCI, OHCI, EHCI, xHCI | 0 at each of two loads, each type | 4; 0 devices | both reached |
| NT 3.1 | UHCI, OHCI, EHCI, xHCI | 0, each type | 4; not read (below) | not reached: the script stopped at a message box (below) |

On NT 3.1 the four readings stopped in `lc chk 1` at `ntsvc pool` (the performance counter read after the service's state): NT 3.1 showed "NTSVC.EXE - No Disk: There is no disk in the drive. Please insert a disk into drive D:", a box for an empty USB disk place; nothing after it in the step ran, and the script's later steps and the restart found the box still there. Not a hang of the driver: the box is NT's own. It is the empty slots' drive letters of `rdcu-nt-class-cores.md`, here hit by a program that reads performance data. The idle counts were read before it.

### Shutdown during a copy to the stick (6)

The driver polling; `BIG.BIN` (67,108,864 bytes) copied from C: to the stick as `CUT.BIN`. Each row single; the first two rows are the first trials, before the script wrote `A:\CUTEND.TXT`.

| System | Controller | Dialog answered after the copy began | What the screen showed | The copy had ended | Volume on the host | `CUT.BIN` on the host |
|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI (first trial) | 13 s | the command prompt closed at once, no question; the empty desktop about 250 s; the last screen | not known | consistent, clean | 67,108,864 bytes; the first 9,371,648 `BIG.BIN`'s, the rest zeros |
| NT 4.0 SP1 | EHCI (first trial) | 13 s | the same; the empty desktop about 10 s; the last screen | not known | consistent, clean | 67,108,864 bytes; the first 67,043,329 `BIG.BIN`'s, the last 65,535 zeros |
| NT 4.0 SP1 | UHCI | 13 s | the command prompt closed by 15 s, no question; the empty desktop to 150 s; the last screen at 155 s | no | consistent, clean | 67,108,864 bytes; the first 11,337,728 `BIG.BIN`'s, then different |
| NT 4.0 SP1 | EHCI | 9 s | the same; the last screen at 25 s | no | consistent, clean | 67,108,864 bytes; the first 23,199,744 `BIG.BIN`'s, then different |
| NT 3.51 | UHCI | 13 s | at 25 s "cmd - copy c:\big.bin d:\cut.bin: This Windows application cannot respond to the End Task request" with Wait, End Task and Cancel, not answered; at 110 s "Shutdown in Progress: Please wait while the system writes unsaved data to the disk"; at 115 s the guest asked for a reset (QEMU stopped); the last screen not seen | no | consistent, clean | 67,108,864 bytes; the first 10,027,008 `BIG.BIN`'s, then different |
| NT 3.51 | EHCI | 9 s | Program Manager, no question; the last screen at 25 s | no | consistent, clean | 67,108,864 bytes; the first 19,267,584 `BIG.BIN`'s, then different |

"Consistent, clean": `fat_check` found the two FATs the same, each file's cluster chain as long as its size needs (`KNOWN.BIN` 25 clusters, `BIG.BIN` and `CUT.BIN` 16,384 each), no cluster in two chains and none marked used outside a file (32,793 used, 32,793 in chains), and the volume's flags boot sector byte 37 = 00 and FAT entry 1 = FFFF. In every reading the driver's log held one "shutdown: stopping", "slot 0: a mounted volume flushed (0)", "1 mounted volume(s) seen on the USB disks, the disks flushed" and one "shutdown: controllers stopped", and no other line between the copy's start and the stop; the registers at the end were the stopped ones of the table above. In the first trials the bytes after the matching part were read as zeros; in the four later readings only the first difference was read. Every matching length is a whole number of 64 KB blocks (143, 173, 354, 153 and 294 blocks; 67,043,329 is 1,023 blocks and one byte, the next byte of `BIG.BIN` being 0).

**This is data loss.** The file on the stick has its full size and a consistent chain, and from some point on holds zeros where `BIG.BIN`'s data should be; nothing on the screen said so, and the copy's own error, if it had one, was not shown. Read on the earlier-pins image (`a91f58f4...`), polled.

### The control: the same shutdown with no USB transfer (5)

The same `ntclass.py cut`, the earlier-pins image installed and running with a UHCI controller and no USB device, the stick's 200 MB image attached as the second IDE disk (primary slave, `--target ide`), where NT gave it the letter D: (`cl chk 1` listed `RDCUBIG` there and the driver "controllers 1", "running"); the dialog answered 9 s after the copy began. Since an unthrottled IDE disk in QEMU is much faster than the USB sticks, two of the readings held the disk to 1,500,000 bytes a second with QEMU's throttling (`--ide-bps`), near the EHCI stick's rate. And once more to a USB stick (NT 4.0, UHCI, the dialog at 13 s) whose free clusters had been filled with the byte A5 on the host before the reading (`ntclass.py fillfree`), so that a cluster Windows leaves alone reads A5 and one it writes with zeros reads 0. A new random `BIG.BIN` (67,108,864 bytes) was made for these five readings.

| System | Disk | Copy ended | Volume on the host | `CUT.BIN` on the host | What the screen showed |
|---|---|---|---|---|---|
| NT 4.0 SP1 | IDE, unthrottled | no | consistent, clean | 67,108,864 bytes; the first 40,763,392 `BIG.BIN`'s, then 26,345,472 bytes of zeros | the last screen at 10 s |
| NT 4.0 SP1 | IDE, 1.5 MB/s | no | consistent, clean | 67,108,864 bytes; the first 18,415,616 `BIG.BIN`'s, then 48,693,248 bytes of zeros | at 25 s the End Task box for `cmd.exe - copy`, not answered; at 40 s "Shutdown in Progress"; at 45 s the guest asked for a reset (QEMU stopped) |
| NT 3.51 | IDE, unthrottled | no `CUTEND.TXT` | consistent, clean | 67,108,864 bytes, all `BIG.BIN`'s: the copy had written the whole file | "Shutdown in Progress" at 20 s; the last screen at 25 s |
| NT 3.51 | IDE, 1.5 MB/s | no | consistent, clean | 67,108,864 bytes; the first 22,347,776 `BIG.BIN`'s, then 44,761,088 bytes of zeros | the last screen at 40 s |
| NT 4.0 SP1 | USB stick on UHCI, free clusters A5 | no | consistent, clean | 67,108,864 bytes; the first 9,175,040 `BIG.BIN`'s, then 57,933,824 bytes of zeros, none A5 | the empty desktop to about 255 s; the last screen at 270 s |

Every matching length is again a whole number of 64 KB blocks. The driver's log in each held its one stop, as above; on the IDE readings it had no disk to flush. So with no USB transfer the file is cut short in the same way, and Windows writes the part not copied with zeros: the stick's A5 clusters were overwritten with zeros, over about 250 s at the stick's speed, the time the empty desktop took in the USB readings. The guest's reset after an unanswered End Task box came on IDE as on USB (NT 3.51 with UHCI above); it is not the driver's.

### No USB controller in the machine (2)

| System | The driver's log at boot | Screen after logon | Service | `rdculog /tree` | Restart; shutdown |
|---|---|---|---|---|---|
| NT 4.0 SP1 | "no USB host controller found"; "memory: 0 contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held"; "the driver stays loaded and idle" | the desktop, no message box (two screens 10 s apart) | state 4 (running), exit code 0, controls accepted 1 | "changes 0, controllers 0" | both reached; idle again after the restart |
| NT 3.1 | the same | Program Manager, no message box | the same | the same | both reached |

No SCSI port and no keyboard or pointer port were created, so there is no empty USB disk place, and `ntsvc pool` read the pool without NT 3.1's "No Disk" box.

### The keyboard at the last screen (17 readings)

| Image | Readings | USB keyboard: Enter at the last screen | PS/2 keyboard: Enter |
|---|---|---|---|
| the image read (controllers stopped at shutdown), earlier pins | the 12 `irq-*` rows above, and `diag-*` on NT 4.0, 3.51 and 3.1 with UHCI | nothing: QEMU's status still running and no pixel changed after 20 s (60 s on NT 3.51) | the guest asked for its reset after 0 to 4 s: the box's Restart pressed |
| the image without the stop (`rdcu-nt-class-cores.md`'s) | `old-*` on NT 4.0 and NT 3.51 with UHCI | the guest asked for its reset: Restart pressed by the USB keyboard (QEMU stopped at the reset before the script's key-up, which QEMU refused with "VM not running") | not read (the guest had gone) |

At the last screen the UHCI controller read `USBCMD` 0000 with the stop and 00C1 (running) without it. The diagnostic image logged "shutdown notice 1 (diagnostic build)" exactly once per shutdown, on NT 4.0, NT 3.51 and NT 3.1, both at the restart of boot 2 and at the shutdown of boot 3; pressing Restart at the last screen brought no second notice. So the one shutdown notice is the only moment these systems tell the driver of, and after it there is none at which a stop could come later.

### At the new pins (2)

The image at rdc-usb-core `fdc97bd` and rdc-usb-class-drivers `ada271b` (`01df8b1a...`), `ntclass.py read --hot --bios --lastkeys` as the class reading above, on `qemu-xhci`.

| System | Mode | Stick, hot stick, host files, keyboards, indicators, pointer | The xHCI at each start | Interrupts in the first 20 s, boot 2; boot 3 | Registers at restart and last screen | Last screen: USB Enter; PS/2 Enter |
|---|---|---|---|---|---|---|
| NT 4.0 SP1 | interrupts (irq 12) | as every row of the first table; the Start menu opened | "running as found (command 00000001, status 00000008), halted"; "halted, 234 ms for the firmware before the reset" | 308; 465 | `USBCMD` 00000000, `USBSTS` 00000001 | nothing in 20 s; restart after 0 s |
| NT 3.1 | polled | the same, no click | the same; 225 ms | - | `USBCMD` 00000000, `USBSTS` 00000009 | nothing in 20 s; restart after 4 s |

The controller left running by the firmware (SeaBIOS drives it before NT starts) was halted and the core waited its 220 ms or more before the reset, at every start of both readings (boots 2 and 3, and the second load of NT 3.1's boot 2). No STOP, no hang.

### Two processors (11 passing readings, 9 STOPs of the guest)

NT 4.0 SP1's multiprocessor kernel, `-smp 2,sockets=2`; "processors 2" read in each reading (`NUMBER_OF_PROCESSORS`, `lc inst`). The rows are the readings that ran to their end; the STOPs are set out below them.

**Class reading with the 64 MB copy.** In every row: the stick, the hot stick, the host files, both keyboards, the indicator reports 00 02 00, the pointer moved and the Start menu opened, as in the first table; `BIG.BIN` copied from the stick to C: and back as `BIG2.BIN`, `fc /b` in the guest "no differences encountered", `BIG2.BIN` read from the stick's image on the host equal to `BIG.BIN`, the volume consistent; the driver's log at both shutdowns "shutdown: controllers stopped" with nothing held.

| Mode | Controller (irq) | 64 MB from the stick; to the stick and compared | Interrupts in the first 20 s, boot 2; boot 3 | QEMU's count of the line, boot 2; boot 3 | Registers at restart and last screen |
|---|---|---|---|---|---|
| polled | UHCI (15) | 204 s; 418 s | - | - | 00200000 |
| polled | OHCI (12) | 22 s; 468 s | - | - | `HcControl` 00000000, `HcInterruptEnable` 00000000 |
| polled | EHCI (15) | 58 s; 112 s | - | - | `USBCMD` 00010000, `USBSTS` 00001008, `CONFIGFLAG` 0 |
| polled | xHCI (12) | 24 s; 42 s | - | - | `USBCMD` 00000000, `USBSTS` 00000009 |
| interrupts | UHCI (15) | 104 s; 204 s | 665; 682 | 3,123; 56,550 | 00200000 |
| interrupts | OHCI (12) | 46 s; 195 s | 599; 532 | 2,855; 44,689 | `HcControl` 00000000, `HcInterruptEnable` 00000012 |
| interrupts | EHCI (15) | 34 s; 70 s | 493; 480 | 1,199; 11,353 | `USBCMD` 00010000, `USBSTS` 0000100C, `CONFIGFLAG` 0 |
| interrupts | xHCI (12) | 28 s; 56 s | 451; 371 | 1,718; 8,229 | `USBCMD` 00000000, `USBSTS` 00000001 |

The times include the guest's own `copy` and `fc`; several guests ran at once, so they are not a measure of throughput. QEMU's count in boot 3 includes the 128 MB moved over the stick.

**20 stop and start cycles**, `RdcUsbDisableStorage`, `RdcUsbDisableKeyboard` and `RdcUsbDisableMouse` 1 (controllers and hubs only), as `rdcu-nt-merge-reread.md`'s table.

| Mode | Controller | Cycles | `net stop` ok / `net start` ok | States after stop, after start | Unload memory lines clean | Contiguous blocks given back each time | Pool after each stop, KB, min-max (first, last) | Interrupts in the first 20 s | STOP |
|---|---|---|---|---|---|---|---|---|---|
| polled | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 444-456 (448, 448) | - | none |
| polled | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 436-444 (436, 444) | - | none |
| polled | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 440-444 (440, 444) | - | none |
| polled | xHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 22 | 444-464 (444, 452) | - | none |
| interrupts | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 448-452 (452, 452) | 155 | none |
| interrupts | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 440-444 (444, 440) | 151 | none |
| interrupts | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 440-448 (444, 444) | 40 | none |
| interrupts | xHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 22 | 448-468 (456, 460) | 166 | none |

With interrupts the controller's interrupt was connected at each of the 22 loads and starts. The interrupt counts (one load lived 20 s, the first) are those of `rdcu-nt-merge-reread.md`'s controllers-only readings.

**The STOPs.** 25 readings were started on the two-processor guest; 9 ended in a STOP, always one of two:

| STOP | Readings | When |
|---|---|---|
| 0x0000000A IRQL_NOT_LESS_OR_EQUAL (00000000, 00000002, 00000000, 80116EBE), in `ntoskrnl.exe`, `Fastfat.sys` on the stack | 4 | boot 1 before the driver was ever loaded, twice (at the logon; during `lc inst boot`); with the driver loaded, in boot 2 during `cl chk 1` (UHCI, interrupts) and in boot 3 during `cl chk 2` (xHCI, interrupts) |
| 0x0000001E KMODE_EXCEPTION_NOT_HANDLED (C0000005, A000DF46, 00000000, 00000004), in `win32k.sys` | 5 | boot 1 before the driver was ever loaded, four times; with the driver loaded, in boot 2 during `cl chk 1` (UHCI, polled) |

Each parameter set was the same every time. In boot 1 the driver is not yet installed (`lc inst boot` installs it for the next boot), and `RDCUUSB.SYS` is not in the module list of those STOP screens. So both STOPs come without the driver; that the three with it loaded have another cause was not shown, and nothing points to one. No kernel debugger was used. Each such reading was run again until it ran to its end (a third time for polled UHCI and OHCI); the rows above are those runs. `rdcu-nt-merge-reread.md` read 204 cycles on this guest with no STOP; what has changed since was not found.

## Findings

1. **Interrupts with the class cores work** on NT 3.1, 3.5, 3.51 and 4.0 SP1 with every controller type read (UHCI and EHCI on all four, OHCI and the interim xHCI on NT 3.1 and 4.0): the class readings pass as they do polled, the interrupt is connected at every load, no count runs away, and with no device no controller raised an interrupt in the first 20 s.
2. **The OHCI controller's interrupt enable register keeps two bits after the stop with interrupts on:** `HcInterruptEnable` 00000012 (WritebackDoneHead and UnrecoverableError, bits 1 and 4) with `HcControl` 00000000, on NT 3.1 and 4.0, at the restart and at the last screen; polled it read 0 (`rdcu-nt-class-shutdown.md`). The master enable, bit 31, is clear, so the controller raises no interrupt from them; the core's stop does not clear the per-source enables. A matter for rdc-usb-core; harmless as read.
3. **EHCI's doorbell bit left set on NT 3.51:** `USBCMD` 00010040 at the restart and at the last screen (bit 6, Interrupt on Async Advance Doorbell), where the other systems read 00010000: the stop halted the controller while an advance of the asynchronous schedule was asked for and not yet answered. This is the case of rdc-usb-core's part of the NT driver's finding 7 (an EHCI doorbell that goes unanswered); seen here once.
4. **EHCI's port change bit after the stop with interrupts on:** `USBSTS` 0000100C, where polled it read 00001008 (bit 2, Port Change Detect, set as well). Not followed further.
5. **A shutdown during a copy to the stick loses data silently, and it is Windows' behaviour, not the driver's.** In all six readings the copied file kept its full size and a consistent cluster chain, the volume was consistent and marked clean, and the file's data stopped at a 64 KB boundary and was not `BIG.BIN`'s after it (zeros, where read); in the four readings that could tell, the copy had not ended. NT 4.0, and NT 3.51 with EHCI, closed the copy with no question; NT 3.51 with UHCI showed its End Task box for the copy, which the reading left unanswered, and went on by itself 85 s later. What the evidence says of the cause: the driver's log has its one stop after "a mounted volume flushed (0)", with no refused request logged; the file system's metadata (the FAT, the directory entry's size) reached the stick whole and the volume was marked clean; and the time from the dialog to the last screen grew with the part of the file not copied (NT 4.0 with UHCI: 55.8 MB left, the last screen at 155 s, near the 156 s the stick took to read 64 MB; with EHCI 43.9 MB left, 25 s; in the first EHCI trial 64 KB left, about 10 s). That fits Windows ending the copy at the logoff, the file already at its full length, and then writing the rest of the file through the driver while its controllers still ran, before the shutdown notice; it does not fit writes refused by the driver after its stop. The control settles it: copied to an IDE disk with no USB transfer, NT 4.0 and NT 3.51 left the same full-size file with zeros after the part copied, and on a stick whose free clusters held A5 the rest of the file read zeros, so Windows writes them. The loss is Windows' own when a copy is ended at logoff, on any disk; these readings do not show the shutdown flush's order (design record 0006, section 11.3, finding 3) as its cause, and they do not rule out that order losing a write in other timings. A draft line for `docs/using/settings-nt.md` is there, marked as a draft.
6. **At the last screen after the stop the USB keyboard is dead; the PS/2 keyboard works.** Without the stop the USB keyboard's Enter pressed Restart. The shutdown notice comes once per shutdown and nothing later is told to the driver. NT 3.1, 3.5, 3.51 and 4.0 SP1 export `IoRegisterShutdownNotification` and `IoUnregisterShutdownNotification` and no last-chance notice (read from the kernels' exports with `scripts/gap/pe.py`); `KeRegisterBugCheckCallback` exists from NT 3.5 and `HalReturnToFirmware` in each HAL, neither of them a shutdown notice. The NT 4.0 DDK's `ntddk.h` declares `IRP_MJ_SHUTDOWN` with no parameters; the kit as held has no help files, so nothing is quoted from its documentation. The alternatives, briefly: a setting that leaves the controllers running at shutdown (the disks still flushed), which gives the earlier image's behaviour, a live USB keyboard at the last screen; or stopping only the controllers with no keyboard or mouse behind them. Neither is built here.
7. **NT 3.1's "No Disk" box from a performance-data read:** `ntsvc pool` (the performance counters) on NT 3.1 with the driver's empty USB disk places raised "There is no disk in the drive. Please insert a disk into drive D:" and waited for an answer; with no SCSI port (no controller) it did not.

8. **Two processors work with the class cores, polled and with interrupts, on all four types:** the class reading with a 64 MB file copied each way and compared in the guest and on the host, and 20 stop and start cycles with every memory line clean and no pool growth. **The two-processor guest itself stops:** 9 of 25 readings ended in STOP 0x0A or 0x1E, six of them before the driver had ever been loaded, each signature the same with and without it (the two-processor table). The STOPs are the guest's, or QEMU's with two processors; they are not shown to be the driver's.
9. **The new pins' interim xHCI core halts a controller the firmware left running and waits before its reset** (234 and 225 ms logged), and the class reading passes on it on NT 4.0 with interrupts and NT 3.1 polled.

## Not read

- **Real machines,** any.
- **OHCI and the interim xHCI on NT 3.5 and 3.51 with interrupts;** EHCI with companions and `nec-usb-xhci` with the class cores.
- **The interrupt counts after the first 20 s** of a load, beyond QEMU's whole-boot count.
- **A shutdown during a copy with interrupts on,** on NT 3.1 or 3.5, or with OHCI or xHCI; during a copy from the stick, or a write by a program other than `copy`; a stick pulled during a write; the control on NT 3.1 and 3.5.
- **The new pins** beyond the two xHCI readings: every other row was read at the earlier pins.
- **More than two processors;** NT 3.x on several processors.
- **The alternatives at the last screen:** described, not built or read.
- **Repeats:** each row once (single), the cycles within a reading counted.
