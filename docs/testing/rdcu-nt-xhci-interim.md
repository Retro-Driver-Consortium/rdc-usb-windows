# The NT 3.1 to 4.0 image with the interim xHCI core

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

`rdcuusb.sys` built with rdc-usb-core's interim xHCI core (`src/xhci-interim/hcxhci.c`, WINUSB 1.4's xHCI file; its design record 0011) beside the UHCI, OHCI and EHCI cores, at the core's commit that merges that core and record 0010's changes (the EHCI doorbell and port reset waits that sleep after their first millisecond, and the OHCI hand-over from an SMM driver in the corrected order). It was read on the four NT guests with `qemu-xhci` and with `nec-usb-xhci`, twice each; with UHCI, OHCI and EHCI once each on NT 4.0 and NT 3.1, to show that the core's changed OHCI and EHCI code did not change what those readings show; and once with an xHCI, an EHCI and a UHCI together on NT 4.0. Every reading here is an emulator reading, in QEMU 11.1.0; nothing was read on a real machine.

## Answer

**On all four systems, with both xHCI models, in both rounds, the image loads, finds and starts the xHCI controller, enumerates every device at start at its speed (a stick at SuperSpeed on a USB 3.0 root port, the keyboard at high speed, the hub at full speed with the mouse and a stick behind it), sees a stick hot-plugged at SuperSpeed and its removal, and sees the keyboard unplugged.** No STOP, no error line in the driver's log, QEMU's log of guest errors empty, the service running at the end; `net stop` refused, as before (no unload routine).

**UHCI, OHCI and EHCI read as before:** on NT 4.0 and NT 3.1 the driver's log is line for line the log of the earlier readings of the same system and controller (`rdcu-nt-trimmed-image.md`, round 2, and its last part for UHCI), the first line included. QEMU models no SMM driver, so the OHCI's changed hand-over path is not one these guests take; what this shows is that nothing else changed.

**With an xHCI, an EHCI and a UHCI together** on NT 4.0: all three found and started, the xHCI's devices and the mouse on each of the other two enumerated, the hot plug and the unplugs on the xHCI seen.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | `dev` at `be1e243` (`src/nt`, `scripts/build-nt.ps1`, the guest script), built by `scripts/build.ps1`: BUILD PASSED |
| rdc-usb-core | `4a98f1b1e491d4ac07426e286049097d0705a2bd` (`src/nt/core.commit`); its `src/` is that of `41a6d82`, the commit after the merges of records 0010 and 0011 and record 0011's answers |
| Compiler, linker, kit | MSVC 6.0 and the NT 4.0 DDK, as `rdcu-nt-first-image.md`; `scripts/build-nt.ps1`: 14 files compiled (13 C files, `hcxhci.c` the new one, and the resource), one image, no compiler or linker warning |
| The image read | `RDCUUSB.SYS`, 140,716 bytes (the image before, with three cores, 126,036), SHA-256 `8364b6d92bfc79bbdda45bcb0cce7a86020954491a1dcf7cc1c7595015296a4a`, PE time stamp `0x6b01a7ba` |
| Imports | 39, within `scripts/imports/rdcuusb.sys-x86.allow` (`check-imports.ps1`): the 38 of before and `ntoskrnl.exe!MmFreeContiguousMemory`, which `OsDmaFree` imports now that the interim core's `XhciRelease` reaches it. All 39 are exported by NT 3.1, 3.5, 3.51 and 4.0 SP1: `tests/guests/nt/checkexports.py` against each system's `NTOSKRNL.EXE` and `HAL.DLL`, expanded with 7-Zip from `I386\` of each install image, as before |
| Checks | `scripts/arrival-nt/arrival.py check` (8 files, 0 differences), `check-imports.ps1`, `check-settings.ps1` (no new setting), `check-text.ps1`: pass |
| Guest scripts | `tests/guests/nt/firstimage/firstimage.py` `adb4cd98154abfcfb3e4b798dc63813fc927c802f54e9e03991c46abc0a5e117` (with `--hc xhci`, `nxhci`, `--ss-stick` and `--mice`), `run.cmd` `8073330050189738c3e96b45fc71285b69a773098b159dc117f14da9e74b927b`, `ntsvc.exe` `b93cb4aed9e28d143947d0cfb7abaa92c8b5b991d379a167930614a57c7aa0e0`, as before |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4) |
| Guests | the installed disks of `nt31-msvc6-nt4ddk-load.md` (NT 3.1, 3.5, 3.51, 4.0 SP1), each read through a fresh qcow2 overlay per reading; the installed disks were not written |

## How it was read

As `rdcu-nt-trimmed-image.md`, "How it was read": the service `rdcuusb` installed and started with `net start` after logon (demand start), `RdcUsbDebugPort` 0x3F8 and `RdcUsbDebugLevel` 2, every other setting at its default (polling; `RdcUsbUseInterrupts` 0); the log read from COM1; a stick plugged in and out by `device_add` and `device_del`, then the keyboard unplugged; `net stop`. NT 4.0 with `--shell explorer`, NT 3.5 with its CD on the NCR 53C810, NT 3.51 with its waits three times as long. Up to eight guests ran at once.

**The xHCI machines** (`firstimage.py --hc xhci` or `nxhci`): `qemu-xhci` (1b36:000d) or `nec-usb-xhci` (1033:0194), each with QEMU's default 4 USB 2.0 and 4 USB 3.0 ports, 8 root ports as the core counts them, USB 3.0 first. At start: a `usb-storage` on QEMU port 1, which as a SuperSpeed device takes root port 1; `usb-kbd` on port 2 (root port 6, high speed); `usb-hub` on port 3 (root port 7, full speed: QEMU's hub is a full-speed hub, and QEMU has no USB 2.0 or 3.0 hub) with `usb-mouse` and a second `usb-storage` on its ports 1 and 2. Hot-plugged: a `usb-storage` on QEMU port 4, root port 4, at SuperSpeed.

**The three controllers together** (`--hc xhci,ehci,uhci --mice`): `qemu-xhci` with the devices above, `usb-ehci` alone and `piix3-usb-uhci`, each of the last two with a `usb-mouse` on root port 1.

## Readings

### xHCI, per system and model, both rounds

Each row was read twice, round 1 and round 2, from fresh overlays: the two rounds read the same, the driver's log line for line and `R1.TXT` and `R2.TXT` line for line, so one row stands for both. Two trial readings before round 1 (NT 4.0 with `qemu-xhci`, NT 3.1 with `nec-usb-xhci`, an image of the same source built by `build-nt.ps1` alone) read the same and are not counted.

| System | Controller | Loads | Controller found | Devices at start (speed, root port) | Hot plug | Unplug seen | `net stop` | STOP |
|---|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | `qemu-xhci` | started, state 4 | "found xHCI at 00:03.0 (1b36:000d) irq 12 mem febf0000"; "xhci: 8 ports, 64 slots, ctx 32, scratch 0, version 100" | stick super 1; kbd high 6; hub full 7 (8 ports); mouse full 7.1; stick full 7.2 | stick, super, root port 4, addr 6 | stick and keyboard | refused | none |
| NT 4.0 SP1 | `nec-usb-xhci` | started, state 4 | 00:03.0 (1033:0194) irq 12, the same ports line | the same | the same | stick and keyboard | refused | none |
| NT 3.51 | `qemu-xhci` | started, state 4 | 00:03.0 (1b36:000d) irq 11, the same ports line | the same | the same | stick and keyboard | refused | none |
| NT 3.51 | `nec-usb-xhci` | started, state 4 | 00:03.0 (1033:0194) irq 11 | the same | the same | stick and keyboard | refused | none |
| NT 3.5 | `qemu-xhci` | started, state 4 | 00:04.0 (1b36:000d) irq 11 | the same | the same | stick and keyboard | refused | none |
| NT 3.5 | `nec-usb-xhci` | started, state 4 | 00:04.0 (1033:0194) irq 11 | the same | the same | stick and keyboard | refused | none |
| NT 3.1 | `qemu-xhci` | started, state 4 | 00:03.0 (1b36:000d) irq 11; "PCI configuration through ports 0CF8/0CFC" | the same | the same | stick and keyboard | refused | none |
| NT 3.1 | `nec-usb-xhci` | started, state 4 | 00:03.0 (1033:0194) irq 11; PCI through ports | the same | the same | stick and keyboard | refused | none |

The controller line reports no scratchpad buffer (QEMU's xHCI asks for none) and HCI version 1.00. No line of the BIOS handoff was logged: the core found no USB Legacy Support capability owned by the BIOS (SeaBIOS under QEMU), so the handoff itself was not read. Each device but the hub logs "no driver for this device (no class driver in this build)", as on the other controllers.

### UHCI, OHCI and EHCI, once each

| System | Controller | What the driver did | Against the earlier reading |
|---|---|---|---|
| NT 4.0 SP1 | UHCI | started, state 4; kbd, hub (8 ports), mouse, stick at start; the hot-plugged stick at hub port 3 and its removal, the keyboard's removal | line for line `rdcu-nt-trimmed-image.md`'s last part, NT 4.0 UHCI |
| NT 4.0 SP1 | OHCI | the same on 3 ports, revision 10 | line for line its round 2, NT 4.0 OHCI |
| NT 4.0 SP1 | EHCI | started; kbd, mouse, stick at high speed on root ports 1 to 3; the stick on root port 4 and its removal, the keyboard's removal | line for line its round 2, NT 4.0 EHCI |
| NT 3.1 | UHCI | as NT 4.0's, through ports 0CF8/0CFC | line for line its last part, NT 3.1 UHCI |
| NT 3.1 | OHCI | as NT 4.0's | line for line its round 2, NT 3.1 OHCI |
| NT 3.1 | EHCI | as NT 4.0's | line for line its round 2, NT 3.1 EHCI |

### xHCI, EHCI and UHCI together, once

NT 4.0 SP1: "found xHCI at 00:03.0 (1b36:000d) irq 12", "found EHCI at 00:04.0 (8086:24cd) irq 19", "found UHCI at 00:05.0 (8086:7020) irq 23"; each started (8, 6 and 2 ports); the xHCI's five devices as above, the EHCI's mouse at high speed and the UHCI's at full speed, each on root port 1; the SuperSpeed hot plug and its removal and the keyboard's removal on the xHCI seen. The interrupt lines 19 and 23 were not connected (polling), as before.

In every reading the service was running at the end, every guest at its command prompt when QEMU was quit, and QEMU's log of guest errors (`-d guest_errors`) held nothing.

## Not read

- **A physical controller**, interrupt mode on xHCI (`RdcUsbUseInterrupts` 1), an xHCI that asks for scratchpad buffers, a USB Legacy Support capability owned by the BIOS, a register window above 4 GB, SuperSpeedPlus, an Intel chipset with port routing, and every known gap of record 0011, section 4 (listed in `src/nt/README.md`).
- **Any transfer beyond enumeration and the hub's**: the image binds no device, so the sticks were not read or written, and nothing reaches a bulk endpoint, a stream or a large control transfer.
- **`RdcUsbDisableControllers` 8** (leave the xHCI alone), and the other settings with an effect.
- **`OsDmaFree` being called**: `XhciRelease` runs only when a controller is released, which this driver never does while it runs (no unload routine).
- **The OHCI hand-over from an SMM driver**: QEMU has none.
- **EHCI with companion controllers**, the service started at boot, a restart with it running: as before, not read.
- **Repeats:** UHCI, OHCI, EHCI and the three controllers together once each (single readings).
