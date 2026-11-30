# RDCUHCD.VXD on Windows 95 first release (4.00.950) and OSR 2.5

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

The reading of `RDCUHCD.VXD` (design record 0003) that [`merge-wdm-vxd-reread.md`](merge-wdm-vxd-reread.md) left unread: Windows 95 first release and Windows 95 OSR 2.5, with the same image, the same scripts (`tests/guests/rdcu-vxd`) and the same steps as the readings of Windows 98 SE, 95 OSR2, and OSR2 with the OSR 2.1 USB supplement. **Every reading here is an emulator reading**, in QEMU 11.1.0, TCG, on the machine `-machine pc,usb=off -cpu pentium -m 32 -icount shift=2` with standard VGA (`vmvxd.py --win95`, below); each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **On both guests the VxD loaded, found QEMU's PIIX3 UHCI, started it and enumerated what was plugged in, as on 95 OSR2.** The controller had no Windows driver on either (problem 28, "may be taken"), so the VxD drove it. A keyboard and a stick on the root ports, and a hub with both behind it, were enumerated and the stick's unplug was seen. Windows shut down with `System_Exit` logged and the controllers stopped; no `controller error` or `controller gone` line was logged in any of the four starts.
- **The case where Windows' own driver serves the controller could not be read on OSR 2.5**: the OSR 2.5 guest has no driver for this controller. Its wizard for the controller ended at "Windows was unable to locate a driver for this device", and no `UHCD.SYS`, `USBD.SYS`, `OPENHCI.SYS` or `USB.INF` is in its `C:\WIN95` or `WINDOWS\SYSTEM` (the folders were listed by file name; the CD's cabinet files were not unpacked). The earlier baseline reading of the OSR 2.5 guest says the same for UHCI PIIX3, PIIX4, OHCI, EHCI and the xHCI controllers (the controller stays "PCI Universal Serial Bus", problem 28). The leave-alone path was therefore not reached on OSR 2.5; it was read only on OSR2 with the supplement (`merge-wdm-vxd-reread.md`).
- **Nothing failed.** The one change to the scripts is the machine option `pc,usb=off` in `vmvxd.py --win95` (below); the guest scripts and `RDVXD.BAT` needed no change for the first release's dialogs, which were answered by hand.

## The image

`out\vxd\x86\RDCUHCD.VXD`, built from this repository at the head of `dev` that `wt/vxd-read` starts from, by `scripts\build-vxd.ps1` (rdc-usb-core at `fdc97bdcba3fe4500d354361dd5d56aad4db9045`; the toolchain as `docs/build-and-test.md` names it, with the DDK files for the service numbers).

| File | Bytes | SHA-256 |
|---|---|---|
| `out\vxd\x86\RDCUHCD.VXD` | 37,717 | `f1b3ef6df2b1bb86a62ab7cd7b709d29bf597c9bf6ead273c95a6474546dc468` |
| `out\vxd\x86\RDCUHCD.INF` | | `c285b91a0f6c578423dbe591a1fffa04555c3366fb78fc18a4730a1d373238a0` |

These are the hashes of the image `merge-wdm-vxd-reread.md` read: the same bytes.

## The guests

Two Windows 95 guests installed for the RDC repositories, each read on a qcow2 overlay of its base image (the base only read, never started), the base images being the ones the rdc-usb-dos baseline record names:

| Guest | What it is |
|---|---|
| First release | Windows 95 4.00.950 (`VER`: "Windows 95. [Version 4.00.950]"), the OEM first release; installed with its PCI bus added by hand; no USB controller while installing; no USB driver of any kind |
| OSR 2.5 | Windows 95 OSR 2.5 (the 4.03.1216 media; `VER` says 4.00.1111) with Internet Explorer 4 and its Active Desktop as its Setup installs them; no USB controller while installing |

The machine: `tests/guests/rdcu-vxd/vmvxd.py --win95` (`-machine pc,usb=off -cpu pentium -m 32 -icount shift=2`, standard VGA, no network, the overlay on IDE 0 master, the medium on IDE 0 slave, `isa-debugcon` on port `E9h`, `-action reboot=shutdown`, not `-no-shutdown`), `-device piix3-usb-uhci` (two root ports); the keyboard on port 1 and the stick on port 2, or a hub on port 1 with both behind it, each plugged over QMP after Windows had started. Two guests ran at once at most.

**One change to the script.** `--win95` gave the machine `-machine pc`; it now gives `-machine pc,usb=off`, as the guests were installed, so that the machine's own UHCI is not present beside the one attached.

## What was read

Install start `i1` (the INF's `DefaultInstall` by `RDVXD.BAT`, Windows shut down from Start, Shut Down), then cold starts `b1` (devices on the root ports) and `b2` (a hub with the keyboard and the stick behind it).

| Check | First release (4.00.950) | OSR 2.5 |
|---|---|---|
| Controller at the install start | Windows showed "New Hardware Found: PCI Card" with four choices ("Windows default driver" greyed out; "Driver from disk provided by hardware manufacturer" selected). Answered "Do not install a driver" (Windows will not prompt again): no wizard at any later start | "New Hardware Found: PCI Universal Serial Bus", then the Update Device Driver Wizard: Next; "Windows was unable to locate a driver for this device"; Finish. No wizard was open at either later start |
| Install (`RDVXD.BAT`, unchanged) | `RDCUHCD.VXD` 37,717 bytes in `C:\WINDOWS\SYSTEM`; `StaticVxD="rdcuhcd.vxd"`, `Start=hex:00`; the six `RdcUsb` values as four-byte binary at their defaults | The same |
| Shut down after the install | Start, Shut Down, Yes (`SHExitWindowsEx` is not in this release's `SHELL32.DLL`: RUNDLL said "Missing entry"); QEMU ended by Windows' own power-off | The same dialog and the same end |
| Load (b1) | `VMM 4.00`; the controller's devnode `PCI\VEN_8086&DEV_7020\BUS_00&DEV_03&FUNC_00`, status `00000620`, problem 28, no `Driver` value: "may be taken"; 29 devnodes read, none left alone; `RdcUsbDisableControllers` answered 14; `found UHCI at 00:03.0 (8086:7020) irq 10 io 0000c000`; 18 lines before the first figures | `VMM 4.00`; the same devnode and status, problem 28, "may be taken"; 32 devnodes read, none left alone; the rest the same |
| Controller | Found and driven | Found and driven (Windows had no driver of its own for it; nothing to leave alone) |
| Root ports (b1) | Keyboard `0627:0001` on port 1 and stick `46f4:0001` on port 2, full speed, USB 2.00: device, configuration, interface (`03/01/01`; `08/06/50`) and endpoint descriptors logged; the stick unplugged: "device 1: removed", "gone" | The same two devices; the same lines |
| Behind a hub (b2) | Hub `0409:55aa` on port 1 (class 09/00/00, USB 1.10), the keyboard and the stick behind it (devices 1 and 2) enumerated; the stick unplugged: device 2 removed, gone | The same |
| Shut down | b1 and b2: `System_Exit: the worker between passes; the controllers stopped`, the devices removed and gone, QEMU ended by Windows' power-off | The same |
| `controller error` or `controller gone` lines | 0 in b1 and b2 | 0 in b1 and b2 |
| Log lines in the start | b1 47, b2 56 | b1 47 |
| Figures at `System_Exit` (b1) | 11,617 events; longest gap 36 ms; longest work stretch 7,403 us; 26 parks; 1 inline-stall breach; heap peak 10,256 of 65,536 bytes; 13 of 112 DMA pages; stack bottom not written; 0 of 1,000 events looked at with interrupts off | 14,079 events; longest gap 31 ms; longest work stretch 7,225 us; 24 parks; 1 breach; heap peak 10,256; 13 pages; stack bottom not written; 0 of 1,000 with interrupts off |
| Figures at `System_Exit` (b2) | 10,866 events; longest gap 37 ms; longest work stretch 7,248 us; 164 parks; 4 breaches; heap peak 13,504; 18 pages; 0 of 1,000 with interrupts off | 14,224 events; longest gap 25 ms; longest work stretch 7,225 us; 190 parks; 4 breaches; heap peak 13,504; 18 pages; 0 of 1,000 with interrupts off |

Both guests, and the start figures, are alike those of 95 OSR2 in `merge-wdm-vxd-reread.md` (work stretch 7.2 ms, 25 to 26 parks at b1, heap peak 10,256, 13 pages); the VMM version in the log is 4.00 on both. The OSR 2.5 guest's VMM is reported as 4.00 by the log although its media are 4.03.1216 (its `VER` also says 4.00.1111); on OSR 2.1 with the supplement the same log said 4.03.

The stick was not mounted by anything (the image binds no class driver); no file was read or written on it.

## Not read

- **OSR 2.5 with a controller Windows serves.** The guest has no driver for the controller: no leave-alone reading was possible (above). The OSR 2.5 guest with the OSR 2.1 USB supplement was not made.
- **First release with a controller Windows serves**: it has no USB support at all.
- **The wizard cancelled with the controller's registers turned off** (`controller gone`, read on 95 OSR2 and 98 SE): neither guest left a wizard open at the later starts, so that path was not reached here.
- Interrupts, OHCI, EHCI and xHCI under the VxD; any use of the devices; a repeat of any reading; the release flavour; a real machine.
