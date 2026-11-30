# RDCUHCD.VXD at rdc-usb-core 18a3075 (contract 0.3): Windows 95 OSR2 and Windows 98 SE, ICH9 EHCI with UHCI companions and qemu-xhci

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/vxd/core.commit` moved from rdc-usb-core `b3b7c8e` to `18a307584e86feb108110165d55b63cde943c61d` (design record 0003, section 17): the core's periodic tree and budget (`src/common/usbsched.c`, its records 0021 and 0022), Clear TT Buffer (its record 0023), bus mastering turned on by each start after the halt and the reset (its record 0018, section 8), the halt under the lock (section 7.2), the interim xHCI core's kept rings (its record 0019) and contract 0.3 (its record 0025), with no line of `src/vxd` changed but `core.commit`'s. **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The image builds, links and runs at the new pin with no change to the host.** `usbsched.c` is compiled with the rest of the core's `src/common`; the image asks Windows for the same 18 service calls. On Windows 95 OSR2 and Windows 98 SE, with `qemu-xhci` and with the ICH9 EHCI and its three UHCI companions, the controllers were found and started, a keyboard, a hub with a mouse behind it and a stick enumerated, the stick test wrote 64 KB at the stick's last blocks and read it back equal in the guest, and the host found those blocks in the image equal to the pattern; the stick's and the keyboard's unplug were seen. 4 starts with devices, 4 passed.
- **Bus mastering**: each controller read `PCI command 0107` as found (SeaBIOS leaves bus mastering on) and `0107` after the start; nothing of the host wrote the command register but the fence at `System_Exit`.
- **Windows 95 OSR2: both `System_Exit`s clean**: the controllers stopped, no `USB_ERR_DMAKEPT`, no kept or failed controller logged. The hub and the mouse, still plugged, were logged removed by the stop, with one wait served inline (`vxd: a wait off the work stack: served inline`), as earlier images logged for devices still plugged at `System_Exit`.
- **Windows 98 SE: as at `b3b7c8e`.** Cancelling Windows' Add New Hardware wizard turned the controllers' decoding off (`rdcuhcd-first-image.md`), after every device reading: on `qemu-xhci` the hub and mouse were seen to go and `xhci: command 10 timed out` (twice) and `command 15 timed out` were logged; on the ICH9 `uhci: controller gone (status ffff)` three times. Both `System_Exit`s logged the stop not seeing a halt, `UsbShutdown` answering `USB_ERR_DMAKEPT`, and the fence through `OsPciBusMasterOff`: `bus mastering off: PCI command 0100, now 0100`. The same lines as `rdcuhcd-core-b3b7c8e.md` read.
- **Memory**: on the ICH9, heap peak 37,472 bytes and 60 of 112 DMA pages at `System_Exit` (32,560 and 57 at `b3b7c8e`); on `qemu-xhci`, 32,976 and 56 (32,816 and 56). The 64 KB heap and the 112 pages hold with room.
- **Not read:** a periodic pipe refused with `USB_ERR_NOBW` (the image opens only hubs' status pipes, which the cores place whatever the load), a split transaction and Clear TT Buffer (QEMU reaches no transaction translator, rdc-usb-core's question 48), a removed EHCI or xHCI and its fence, a fatal controller error, a start that leaves a controller running unhalted (none of these can be made in QEMU), and the Windows 95 first release.
- **Seen, not new:** the stick test's line names a SuperSpeed stick "full speed" (`rdcustk.c` names only high, low and full; the device's own line says "super speed"); the same at `b3b7c8e`. Not changed: the test goes when the storage class arrives (record 0003, section 14.10, question 10; roadmap question 106).

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/vxd-pin4`, the commit before this record |
| rdc-usb-core | a plain clone at `18a307584e86feb108110165d55b63cde943c61d`, deleted after |
| `RDCUHCD.VXD` | 91,949 bytes (83,181 at `b3b7c8e`), SHA-256 `9c14414469cae9e08b9609963a699de38e75c2594983e679a72b1ced3d7b827d`, 21 preload pages (19), by `scripts\build-vxd.ps1`; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build-vxd.ps1 -CoreDir <the clone>` (Open Watcom 2, NASM, the Windows 98 SE DDK's tables) | the image linked, no warning in `build.log`; `usbsched.c` compiled with the core's other common units; `vxdsvc.py` self-test 0 failures, 547 service numbers |
| `scripts\check-imports.ps1`, flavours release and qemu | `RDCUHCD.VXD` 18 service calls, each in its list (unchanged) |
| `scripts\check-text.ps1` | 584 files, ASCII with CRLF endings |
| `scripts\check-settings.ps1` | 128 settings |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; ranges check 0 failures |

`scripts\build.ps1` as a whole was not run: `src/nt` and `src/wdm` pin other commits of the core, each moved by its own work. The host tests were not run; no suite reads `src/vxd`.

## The guests and the machines

`tests/guests/rdcu-vxd/vmvxd.py`, each guest on a fresh qcow2 overlay of its base image, the base only read: Windows 95 OSR2 (`osr2`, the image `rdcuhcd-xhci.md` names) with `--win95`, and Windows 98 SE (the image `rdcuhcd-first-image.md` names). The install start (i1, `--hc xhci`): Windows' wizard for the controller answered (OSR2: Next, Finish; 98 SE: Escape), `RDVXD.BAT` (the file, the nine settings at their defaults), `regedit /s` on the file `RDSTK.REG`, imported from the guest's staging disk (`RdcUsbStickTestKB` 64, read back in the next start's log). Start b1 with `--hc xhci`, b2 with `--hc ich9`. Devices: on `qemu-xhci` the keyboard on QEMU port 1, the stick on port 2 (SuperSpeed), a hub on port 3 with a mouse at 3.1; on the ICH9 a full-speed keyboard (`--usb1`) on EHCI port 1, the stick on port 2 (high speed), a hub on port 3 with a full-speed mouse at 3.1. Then the stick and the keyboard unplugged, Windows' wizards answered (OSR2 b2: Next and Finish for each controller; OSR2 b1 showed none; 98 SE: Escape for each), and Windows shut down (OSR2 from Start, Shut Down; 98 SE `SHExitWindowsEx 1`). On 98 SE's install start the first Run line was typed before the Run box opened and its letters opened desktop items; they were closed and the line typed again.

## What was read

| Check | OSR2, b1 `qemu-xhci` | OSR2, b2 ICH9 | 98 SE, b1 `qemu-xhci` | 98 SE, b2 ICH9 |
|---|---|---|---|---|
| Load | VMM 4.00; 32 devnodes, none left alone | VMM 4.00; 37 devnodes, none left alone | VMM 4.0a; 52 devnodes, none left alone | VMM 4.0a; 54 devnodes, none left alone |
| Start | xHCI 1b36:000d, "halted, 223 ms for the firmware before the reset", 8 ports, polled; PCI command 0107 before and after | EHCI 8086:293a, 6 ports, 3 companions; three UHCI, 2 ports each, polled; PCI command 0107 before and after | as OSR2 (221 ms) | as OSR2 |
| Marks after the start | none | none | none | none |
| Keyboard | high speed, xHCI port 5 | full speed, UHCI port 1 | high speed, xHCI port 5 | full speed, UHCI port 1 |
| Stick | super speed, xHCI port 2; 128 blocks at LBA 1,032,064, written 8 ms, read 0 ms, equal; host equal | high speed, EHCI port 2; written 23 ms, read 1 ms, equal; host equal | super speed; written 16 ms, read 0 ms, equal; host equal | high speed; written 41 ms, read 62 ms, equal; host equal |
| Hub and mouse | hub 0409:55aa full speed, xHCI port 7; mouse behind it | hub on UHCI port 1, mouse behind it | as OSR2 | as OSR2 |
| Unplug | stick and keyboard "removed", "gone" | the same | the same | the same |
| After the wizards were answered | nothing logged | nothing logged | hub and mouse "removed"; `xhci: command 10 timed out` (twice) and `command 15 timed out` | `uhci: controller gone (status ffff)` three times; hub and mouse "removed" |
| `System_Exit` | the controllers stopped; hub and mouse removed by the stop; no kept line | the same | `did not halt at the stop`; fenced: `bus mastering off: PCI command 0100, now 0100`; `USB_ERR_DMAKEPT` logged | the same, for the EHCI |
| Figures at `System_Exit` | 34,702 events; longest gap 31 ms; 4 breaches; heap peak 32,976; 56 of 112 DMA pages | 42,221 events; 24 ms; 4 breaches; heap peak 37,472; 60 pages | 11,119 events; 81 ms; 0 breaches; heap peak 32,976; 56 pages | 14,484 events; 381 ms; 0 breaches; heap peak 37,472; 60 pages |

The longest gap of 381 ms on 98 SE b2 falls after the wizards were cancelled (the figures logged after the cancel still read 105 ms); it was not looked into.
