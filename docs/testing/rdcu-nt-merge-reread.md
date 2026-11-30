# The NT 3.1 to 4.0 driver after the merges: boot start, interrupts, stop and start, several processors, with every controller type

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` as `dev` builds it after the merges of `wt/nt-2` (design record 0004: boot start, the unload routine, the control device, `rdculog`) and of rdc-usb-core's `wt/irq` (its design record 0012: the interrupt each core claims, a controller that reads all ones marked removed) into an image that also carries rdc-usb-core's interim xHCI core (its record 0011). This is the first reading in a guest of record 0012's interrupt handlers, and the first of the unload, the control device and the stop and start cycles with an xHCI controller. **All readings are emulator readings**, in QEMU; each line of the tables is one reading (single), the cycles within it counted.

The image read is the one the merges give: neither the stop of the controllers at shutdown nor the stay-loaded behaviour with no controller is in it, so the driver still leaves its controllers running at shutdown and still fails to load with no controller, as `rdcu-nt-lifecycle.md` read; both are read again here as they stand.

## Answer

- **Interrupts, record 0012's handlers:** with `RdcUsbUseInterrupts` 1 on NT 3.1 and NT 4.0, on UHCI, OHCI, EHCI, EHCI with three UHCI companions, `qemu-xhci` and `nec-usb-xhci`, the interrupt was connected at every load and start (230 connections in all the readings), no guest hung, none stopped, and the driver's clock check logged no clock off by more than a factor of two in any reading. The counts in the first 20 s are those of device traffic and no more: with no device 0 on every type (one stick plugged in during that load gave EHCI 10 and xHCI 15), with the keyboard, the hub, the mouse and the sticks UHCI 161 to 185, OHCI 144 to 152, EHCI 30, the ICH9 set UHCI 147 and EHCI 10, xHCI 167 to 175; no count ran away. On two processors with interrupts, 51 stops and starts each: UHCI 161, xHCI 157.
- **Boot start** from `rdcuusb.reg`'s values on NT 3.1, 3.5, 3.51 and 4.0 with all six controller types (24 readings): the driver loads with the system, finds its controller and the devices, its control device answers and a stick plugged in while eight requests wait completes them all, a restart with the devices attached and a shutdown pass, no STOP.
- **Stop and start, 20 cycles** of a demand-start install on NT 3.1 and NT 4.0 with all six types (12 readings, 252 stops and starts): every `net stop` and `net start` succeeded, every unload's memory line clean. **The unload's `StopAll` stops and releases an xHCI controller:** with `qemu-xhci` and `nec-usb-xhci` every unload gave back 22 contiguous blocks (7 with no device at start) and held none, and no pool block was left; the nonpaged pool after each stop stayed within 20 KB of its first value with no growth across the cycles.
- **Two processors** (NT 4.0's multiprocessor kernel, `NUMBER_OF_PROCESSORS` 2), UHCI and `qemu-xhci`, polled and with interrupts, 50 cycles each (4 readings, 204 stops and starts): all succeeded, every memory line clean, no STOP.
- **As before, and not changed by the merges:** at NT's last shutdown screen every controller is still running (UHCI `USBCMD` 00C1, OHCI `HcControl` BF, EHCI `USBCMD` 00010031 with `CONFIGFLAG` 1, xHCI `USBCMD` 00000001); with no controller the driver fails to load and NT 3.1 shows "At least one service or driver failed during system startup" after logon.
- QEMU's log of guest errors was empty in every reading but for its own CPU reset lines.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | `dev` at `2d3049a`: `src/nt` with `src/nt/core.commit` at rdc-usb-core `3daf9d1ba44433c23dd98f124872a3025c5aeb5d`; the guest scripts of `tests/guests/nt/lifecycle` with the change below |
| rdc-usb-core | `3daf9d1`, `dev` after the merges of its `wt/irq` and `wt/move-1`: `src/include`, `src/common`, `src/uhci`, `src/ohci`, `src/ehci` and `src/xhci-interim` |
| The image read | `RDCUUSB.SYS`, 148,400 bytes, SHA-256 `88a1cc84db16f6126aa3cc5e652aaa6f69e83c61dc8e86c9ed7fc08bebc5b504`, built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK) in `scripts/build.ps1`'s full build, no compiler or linker warning; 53 imports, within `scripts/imports/rdcuusb.sys-x86.allow` |
| `rdculog.exe` | 3,584 bytes, SHA-256 `59d32214b0c1381b1f440d4e46277071ab6115cd42b06c1b160244ded0ef0f42` |
| Test programs | `ctltest.exe` and `ntsvc.exe` as `rdcu-nt-lifecycle.md` names them, the same SHA-256 |
| `src/nt/rdcuusb.reg` | SHA-256 `31c1444f79b87e6a54cfef07574d3803c977255a518ea8cadf1b6dccc27ca274`: start type 0, group "SCSI miniport", its comment now carrying the maintainers' decision on the start type; the values are those `rdcu-nt-lifecycle.md` read |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, 3.5, 3.51, 4.0 SP1), each read through a fresh qcow2 overlay; the multiprocessor guest an overlay of the NT 4.0 SP1 disk `rdcu-nt-lifecycle.md` prepared, read through a fresh overlay of that; no installed disk written |

## How it was read

With `tests/guests/nt/lifecycle/lifecycle.py`, as `rdcu-nt-lifecycle.md` describes its `boot` and `cycles` readings, the machine as there; 12 guests at once. **Changed for this reading:** `lifecycle.py` takes `--hc xhci` (`qemu-xhci`) and `nxhci` (`nec-usb-xhci`) with QEMU's default 4 USB 2.0 and 4 USB 3.0 ports, the devices as `firstimage.py` places them (`rdcu-nt-xhci-interim.md`): `--ss-stick` a stick on QEMU port 1 (a USB 3.0 port, so at SuperSpeed), the keyboard on port 2 (high speed), a hub on port 3 with the mouse and a stick behind it (full speed), the hot stick on QEMU port 4 (at SuperSpeed); and at the end of a shutdown it reads an xHCI's `USBCMD` and `USBSTS` through the monitor as it reads the others' registers. Every reading's `RdcUsbDebugPort` was 0x3F8 and `RdcUsbDebugLevel` 2.

- **`irq`:** `cycles` with `--cycles 2`, `RdcUsbUseInterrupts` 1, the devices at start; **`irqn`:** the same with no device at start (`--nodev`, one cycle); the hot stick plugged in by the control device's step in both.
- **`boot`:** boot start from `rdcuusb.reg` (on NT 3.x its values written through the service controller and `ntsvc`), three boots, the control device's requests, restart and shutdown, the registers at the last screen.
- **`cycles`:** a demand-start install, 20 cycles of `net stop` and `net start` with the hot stick plugged in after each odd cycle and unplugged after each even one, then a last cycle.
- **Two processors:** `cycles` with 50 cycles on the multiprocessor overlay, `-smp 2,sockets=2`, polled and with interrupts.
- **No controller:** `boot` with `RdcUsbDisableControllers` 15 (every type left alone) on NT 3.1 and 4.0.

## Readings

### Interrupts (26)

| Reading | Controllers (irq) | Connected | Interrupts in the first 20 s | Cycles | STOP |
|---|---|---|---|---|---|
| irq-nt31-uhci | UHCI 00:03.0 irq 10 | 4 | UHCI 161 | 3 | none |
| irq-nt31-ohci | OHCI 00:03.0 irq 11 | 4 | OHCI 144 | 3 | none |
| irq-nt31-ehci | EHCI 00:03.0 irq 10 | 4 | EHCI 30 | 3 | none |
| irq-nt31-ehcic | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 16 | UHCI 147, UHCI 0, UHCI 0, EHCI 10 | 3 | none |
| irq-nt31-xhci | xHCI 00:03.0 irq 11 | 4 | xHCI 167 | 3 | none |
| irq-nt31-nxhci | xHCI 00:03.0 irq 11 | 4 | xHCI 167 | 3 | none |
| irq-nt40-uhci | UHCI 00:03.0 irq 15 | 4 | UHCI 185 | 3 | none |
| irq-nt40-ohci | OHCI 00:03.0 irq 12 | 4 | OHCI 152 | 3 | none |
| irq-nt40-ehci | EHCI 00:03.0 irq 15 | 4 | EHCI 30 | 3 | none |
| irq-nt40-ehcic | UHCI 00:1d.0 irq 116; UHCI 00:1d.1 irq 117; UHCI 00:1d.2 irq 118; EHCI 00:1d.7 irq 119 | 16 | UHCI 147, UHCI 0, UHCI 0, EHCI 10 | 3 | none |
| irq-nt40-xhci | xHCI 00:03.0 irq 12 | 4 | xHCI 175 | 3 | none |
| irq-nt40-nxhci | xHCI 00:03.0 irq 12 | 4 | xHCI 175 | 3 | none |
| irqn-nt31-uhci | UHCI 00:03.0 irq 10 | 3 | UHCI 0, UHCI 0 | 2 | none |
| irqn-nt31-ohci | OHCI 00:03.0 irq 11 | 3 | OHCI 0 | 2 | none |
| irqn-nt31-ehci | EHCI 00:03.0 irq 10 | 3 | EHCI 10, EHCI 10 | 2 | none |
| irqn-nt31-ehcic | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 12 | UHCI 0, UHCI 0, UHCI 0, EHCI 0 | 2 | none |
| irqn-nt31-xhci | xHCI 00:03.0 irq 11 | 3 | xHCI 0, xHCI 15 | 2 | none |
| irqn-nt31-nxhci | xHCI 00:03.0 irq 11 | 3 | xHCI 0, xHCI 15 | 2 | none |
| irqn-nt40-uhci | UHCI 00:03.0 irq 15 | 3 | UHCI 0 | 2 | none |
| irqn-nt40-ohci | OHCI 00:03.0 irq 12 | 3 | OHCI 0, OHCI 0 | 2 | none |
| irqn-nt40-ehci | EHCI 00:03.0 irq 15 | 3 | EHCI 0, EHCI 10 | 2 | none |
| irqn-nt40-ehcic | UHCI 00:1d.0 irq 116; UHCI 00:1d.1 irq 117; UHCI 00:1d.2 irq 118; EHCI 00:1d.7 irq 119 | 12 | UHCI 0, UHCI 0, UHCI 0, EHCI 0, UHCI 0, UHCI 0, UHCI 0, EHCI 0 | 2 | none |
| irqn-nt40-xhci | xHCI 00:03.0 irq 12 | 3 | xHCI 0, xHCI 15 | 2 | none |
| irqn-nt40-nxhci | xHCI 00:03.0 irq 12 | 3 | xHCI 0 | 2 | none |
| mp2-irq-uhci | UHCI 00:03.0 irq 15 | 52 | UHCI 161 | 51 | none |
| mp2-irq-xhci | xHCI 00:03.0 irq 12 | 52 | xHCI 157 | 51 | none |

"Interrupts in the first 20 s" is logged once per load that lived 20 s, in the order of the loads. In the `irqn` readings a count above 0 is a load in which the hot stick was already plugged in (read from the log: the stick's arrival comes before that load's count line); every load with no device counted 0. The `irq` counts match those of `rdcu-nt-lifecycle.md` for the image before record 0012 (UHCI 160 to 193, OHCI 148 to 165, EHCI 30 to 40, the ICH9 set UHCI 147 to 172 and EHCI 10): the changed handlers claim the same traffic and nothing more. "Crawling clock": the driver's clock check (`ntos.c`, `NtClockCheck`) compares NT's tick with the real time clock over 12 s and logs when they differ by more than a factor of two; it logged nothing in any of the 66 readings.

### Boot start, restart and shutdown (24)

| System | Controllers | Found at boot 2 (irq read from PCI) | Devices at start | `ctl 60`: waits completed by the stick | Service state, boots 2 and 3 | Restart with devices | Controllers at the end of the shutdown | STOP |
|---|---|---|---|---|---|---|---|---|
| NT 3.1 | UHCI | UHCI 00:03.0 irq 10 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 3.1 | OHCI | OHCI 00:03.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 3.1 | EHCI | EHCI 00:03.0 irq 10 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.1 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.1 | qemu-xhci | xHCI 00:03.0 irq 11 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 3.1 | nec-usb-xhci | xHCI 00:03.0 irq 11 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 3.5 | UHCI | UHCI 00:04.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 3.5 | OHCI | OHCI 00:04.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 3.5 | EHCI | EHCI 00:04.0 irq 11 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.5 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.5 | qemu-xhci | xHCI 00:04.0 irq 11 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 3.5 | nec-usb-xhci | xHCI 00:04.0 irq 11 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 3.51 | UHCI | UHCI 00:03.0 irq 10 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 3.51 | OHCI | OHCI 00:03.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 3.51 | EHCI | EHCI 00:03.0 irq 10 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.51 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.51 | qemu-xhci | xHCI 00:03.0 irq 11 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 3.51 | nec-usb-xhci | xHCI 00:03.0 irq 11 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 4.0 SP1 | UHCI | UHCI 00:03.0 irq 15 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 4.0 SP1 | OHCI | OHCI 00:03.0 irq 12 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 4.0 SP1 | EHCI | EHCI 00:03.0 irq 15 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 4.0 SP1 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 116; UHCI 00:1d.1 irq 117; UHCI 00:1d.2 irq 118; EHCI 00:1d.7 irq 119 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 4.0 SP1 | qemu-xhci | xHCI 00:03.0 irq 12 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |
| NT 4.0 SP1 | nec-usb-xhci | xHCI 00:03.0 irq 12 | 5 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | xHCI USBCMD 00000001 USBSTS 00000008 | none |

"Devices at start" counts what `rdculog /tree` listed in boot 2: on an xHCI the SuperSpeed stick, the keyboard at high speed, the hub and the mouse and stick behind it at full speed. The xHCI's `USBCMD` 00000001 at the end of the shutdown is Run/Stop set and its interrupt enable clear (these readings poll); `USBSTS` 00000008 is its Event Interrupt bit.

### No controller at boot (2)

| System | The driver at boot | Service after logon | Message after logon |
|---|---|---|---|
| NT 3.1 | "no USB host controller found", then "memory: 0 contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held" | stopped (state 1), exit code 31 | "At least one service or driver failed during system startup. Use Event Viewer to examine the event log for details." |
| NT 4.0 SP1 | the same | the same | not on the screens saved (the logon step closes NT 4.0's Welcome dialog with Enter first, as in `rdcu-nt-lifecycle.md`) |

### Stop and start, 20 cycles (12)

| System | Controller | Cycles | `net stop` ok / `net start` ok | States after stop, after start | Unload memory lines clean | Contiguous blocks given back each time | Pool before the first start, KB | Pool after each stop, KB, min-max (first, last) | STOP |
|---|---|---|---|---|---|---|---|---|---|
| NT 3.1 | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 812 | 824-836 (824, 832) | none |
| NT 3.1 | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 820 | 828-832 (828, 828) | none |
| NT 3.1 | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 820 | 828-836 (828, 828) | none |
| NT 3.1 | EHCI + 3 UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 820 | 832-844 (832, 836) | none |
| NT 3.1 | qemu-xhci | 21 | 21 / 21 | 1, 4 | 21 of 21 | 22 | 820 | 828-836 (828, 836) | none |
| NT 3.1 | nec-usb-xhci | 21 | 21 / 21 | 1, 4 | 21 of 21 | 22 | 820 | 832-844 (836, 844) | none |
| NT 4.0 SP1 | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 432 | 444-452 (448, 444) | none |
| NT 4.0 SP1 | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 436 | 436-444 (436, 444) | none |
| NT 4.0 SP1 | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 436 | 436-448 (444, 444) | none |
| NT 4.0 SP1 | EHCI + 3 UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 432 | 444-460 (452, 448) | none |
| NT 4.0 SP1 | qemu-xhci | 21 | 21 / 21 | 1, 4 | 21 of 21 | 22 | 432 | 444-460 (448, 460) | none |
| NT 4.0 SP1 | nec-usb-xhci | 21 | 21 / 21 | 1, 4 | 21 of 21 | 22 | 432 | 440-460 (448, 448) | none |

Cycles: 20, and the last stop and start (`cyc 0`) after `lc chk 2`; every start found the devices again (the hot stick too when it was in). "Unload memory lines clean": the driver's line at each unload said no contiguous block and no pool block still held. The pool is the Memory object's "Pool Nonpaged Bytes" counter, read by `ntsvc pool`, in whole KB.

### Two processors, 50 cycles (4)

| Reading | Controller | Cycles | `net stop` ok / `net start` ok | States after stop, after start | Unload memory lines clean | Contiguous blocks given back each time | Pool before the first start, KB | Pool after each stop, KB, min-max (first, last) | STOP |
|---|---|---|---|---|---|---|---|---|---|
| polled | UHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 28 | 424 | 444-460 (452, 444) | none |
| polled | qemu-xhci | 51 | 51 / 51 | 1, 4 | 51 of 51 | 22 | 424 | 448-468 (452, 456) | none |
| interrupts | UHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 28 | 424 | 444-456 (448, 456) | none |
| interrupts | qemu-xhci | 51 | 51 / 51 | 1, 4 | 51 of 51 | 22 | 428 | 456-476 (460, 472) | none |

`NUMBER_OF_PROCESSORS` was 2 in each (`lc inst`). With interrupts the controller's interrupt was connected at each of the 52 loads and starts.

### The control device

Read in every `boot`, `cycles`, `irq`, `irqn` and two-processor reading (64 readings, 128 runs of `ctltest 60` and `ctltest 0`); each completed with its `CTL DONE` line, and in every `boot` reading the eight waiting `WAIT_CHANGE` requests were completed by the stick plugged in. `rdculog` and `rdculog /tree` wrote the log and the tree in every `lc chk` step, the xHCI's devices among them. The request-by-request results were not set out again here; `rdcu-nt-lifecycle.md` has them for the image before the merges.

## Findings

1. **Record 0012's handlers work in a guest on every controller type, on one processor and two:** 26 readings with interrupts, 230 connections, no hang, no STOP, no crawling clock, no runaway count; a controller with no device raised no interrupt in 20 s, including both xHCI models. The interim xHCI core's handler claims on IMAN's IP with IE (record 0012) and counted 157 to 175 with the devices, near UHCI's and OHCI's figures for similar traffic.
2. **The unload stops and releases an xHCI controller** on NT 3.1 and 4.0 and on two processors: 22 contiguous blocks given back at each of 198 xHCI unloads with devices, 7 at each of 8 with only the hot stick, none held, no pool block left; the controller found and started again at each `net start`.
3. **No "controller gone" line** (record 0012's all-ones mark) in any reading: no controller was removed under the guest, so that path is not read here.
4. **Unchanged by the merges:** controllers running at the end of a shutdown, on every system and type (record 0004, section 5); the failed load with no controller and NT's message after logon.
5. QEMU's log of guest errors held only its CPU reset lines in every reading; 118 QEMU processes were started and each ended, quit by the script by its process id.

## Not read

- **The stop at shutdown and the stay-loaded behaviour with no controller**, which the merged image does not have.
- **NT 3.5 and 3.51 with interrupts, with the stop and start cycles, or with the control device's requests beyond the `boot` readings' steps:** one `boot` reading each per controller type.
- **Two processors with OHCI, EHCI, the ICH9 set or `nec-usb-xhci`;** more than two processors; NT 3.x on several processors.
- **The interrupt counts after the first 20 s** of a load, and with traffic heavier than enumeration and a stick's probe.
- **A controller removed under the guest** (record 0012's removal path in NT).
- **A real machine,** any.
- **Repeats:** each line once (single readings), the cycles within each counted.
