# The core pins at rdc-usb-core 8988115: RDCUHCD.VXD past a function Windows serves, and the NT driver's smoke reading

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/wdm`, `src/nt` and `src/vxd` moved their `core.commit` to rdc-usb-core `89881157a776eccbed19fb650da6a9d0164028a3`, which brings that core's record 0014 (discovery passes over a function the host keeps from the core and still visits its device's other functions, `OS_PCI_ID_HIDDEN`) and record 0015 (the interim xHCI core's unproven stop, `USB_ERR_DMAKEPT`, `UsbShutdown` returning a status), and after `src/vxd` took up both (design record 0003, sections 4, 6.1 and 6.6). **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The sibling controller is found and driven.** On Windows 95 OSR2 with the OSR 2.1 USB supplement, with one multi-function PCI device whose function 0 is a UHCI that the supplement's driver serves, the VxD kept function 0 from the core ("left alone", its devnode's `Driver` value `USB\0000`), and the core's scan went on to the device's other functions: it found the UHCI at function 1, which had no driver, started it, and enumerated a keyboard and a stick on its root ports (start b1) and a hub with both behind it (start b2); the stick's unplug was seen. A mouse plugged on function 0's port in b1 was taken by Windows' own stack (its wizard for an "Unknown Device"; the supplement has no HID driver) and the VxD logged no device for it.
- **The same machine with the image at the old pin did not find it** (control c1): "UsbInit found no controller to start", function 1 "may be taken" but never found, as roadmap question 67 describes.
- **The EHCI whose companion Windows serves was left alone** (maintainers: "Confirm: never take it", roadmap question 80): its devnode had no driver ("may be taken" by the devnode walk), and the VxD then logged "EHCI 00:0a.7 left alone: its companion 00:0a.0 has a driver". EHCI is not built into this image, so this reading shows the rule's log line and admission, not a difference in what is driven.
- **The first release (4.00.950) reads as before:** the VxD loaded, found QEMU's PIIX3 UHCI at 00:03.0 with no Windows driver, and enumerated a keyboard and a stick on its root ports; the stick's unplug was seen.
- **`UsbShutdown`'s result** was `USB_OK` at every `System_Exit` read: no line of the `USB_ERR_DMAKEPT` path was logged, as expected, since this image builds no controller that sets the mark (only the interim xHCI core does, and the VxD does not start xHCI). That path is not read here.
- **NT 4.0 with the new pin** (one reading, UHCI): the stick a disk and its files compared equal before and after a restart and on the host, the USB keyboard typed, the USB mouse moved the pointer and its click reached the Start button, the controllers stopped at the restart and at the shutdown.
- **The build and the checks** passed: `scripts\build.ps1` "BUILD PASSED" with the import check (14 binaries within their lists), every arrival check at 0 differences, 20 host suites with 0 failures.

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/core-pin`: the pin move and the `src/vxd` change as committed before this record |
| rdc-usb-core | a checkout at `89881157a776eccbed19fb650da6a9d0164028a3`, the commit the three `core.commit` files name |
| rdc-usb-class-drivers | a checkout at `ada271b9e9dca5e0ba65d5416cb4d54ef0a67eba`, the commit `src/nt/class.commit` names (unchanged) |
| `RDCUHCD.VXD` | 38,053 bytes, SHA-256 `8c72590123f0849ae7b59579e9819e9eadf851381e131a2cbc4f6d22dd6d0063`, by `scripts\build-vxd.ps1` within `build.ps1`; the INF `c285b91a0f6c578423dbe591a1fffa04555c3366fb78fc18a4730a1d373238a0`, unchanged |
| The control's image | `RDCUHCD.VXD` 37,717 bytes, `f1b3ef6df2b1bb86a62ab7cd7b709d29bf597c9bf6ead273c95a6474546dc468`, the image built at rdc-usb-core `fdc97bd` that `rdcuhcd-win95-first-and-osr25.md` and `merge-wdm-vxd-reread.md` read |
| `rdcuusb.sys` read on NT 4.0 | 207,208 bytes, SHA-256 `e97db0c4a3bfef28bf2ac4ffa2b64ad10cd34fa23a0c3129b89508820f877aa7`, by `scripts\build-nt.ps1` from the same tree before `build.ps1` ran (the image `build.ps1` then made from the same source has the same size and another hash, the link stamping it); 21 units, 0 compiler or linker warning lines; `rdculog.exe` 3,584 bytes |
| Test program | `ntsvc.exe`, 5,632 bytes, `ae4b1f3c358f57070eac40c68c5c791bf287ec5ad204e0e68d983d740880e9e7`, the binary `rdcu-nt-lifecycle.md` lists |

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build.ps1` (kits: MSVC 6.0, the Windows 2000 DDK, WDK 7.1, the Windows 98 SE DDK, the NT 4.0 DDK, Open Watcom 2, NASM 3.02) | "BUILD PASSED": the checks' self-tests, the text check (513 files, ASCII with CRLF endings), the settings check (113 settings), each folder built, the import check for both flavours (14 binaries within their lists; `RDCUHCD.VXD` 16 service calls, `rdcuusb.sys` 67 imports) |
| `tests\run-host-tests.ps1` | 20 suites, 0 failures: `test_wizlay` 208 checks, `test_di` 297, `test_dijob` 89, `test_trpop` 207, `test_trctx` 21, `test_trpsw` 57, `test_tr` 2,030, `test_trreg` 672, `test_trred` 167, `test_trdiag` 196, `test_ej9x` 272, `test_mark` 240, `test_silent` 1,201, `test_silreg` 18, `test_x98` 47, `test_infours` 4, `test_nusb` 1,448, `test_stk` 182, `test_parts` 16, `test_urbx` 40 |
| `scripts/arrival-wdm/arrival.py --self-test`, `check` | self-test 0 failures; 56 files, 321,599 code tokens, 146 permitted regions in 24 files, 50 line rules, 0 differences; moves into rdc-usb-core: 7 sources, 1 moved whole, 67 ranges moved; field moves: 4 entries, 150 fields, 2,857 sites in 24 files |
| `scripts/arrival-nt/arrival.py check` | 12 files, 19,965 code tokens, 155 permitted regions in 7 files, 11 line rules, 21 rename rows, 0 differences |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; ranges check 0 failures |
| `scripts/arrival-installer/arrival.py check` | 99 files in 5 folders, 764,631 code tokens, 777 permitted regions, 3 line rules, 0 differences; guard table 0 differences |

## Windows 95: the guests and the machine

`tests/guests/rdcu-vxd/vmvxd.py --win95` (`-machine pc,usb=off -cpu pentium -m 32 -icount shift=2`, standard VGA, no network, `isa-debugcon` on port `E9h`), each guest on a fresh qcow2 overlay of its base image, the base only read:

| Guest | Base | Controllers |
|---|---|---|
| OSR2 with the USB supplement | the OSR2 image with the OSR 2.1 USB supplement, the one `rdcuhcd-first-image.md` names | `--hc mf`: one multi-function PCI device at slot `0Ah`: `piix3-usb-uhci` at function 0 (`8086:7020`, the multi-function bit set), `ich9-usb-uhci1` at function 1 (`8086:2934`), `ich9-usb-ehci1` at function 7 (`8086:293A`), not linked as companions in QEMU; `--hc mf0` (function 0 alone) at the install start |
| First release | the 4.00.950 image `rdcuhcd-win95-first-and-osr25.md` names | `piix3-usb-uhci` at its default place, 00:03.0, as in that record |

**How function 0 came to have Windows' driver and function 1 none.** The supplement's `USB.INF` matches every UHCI by its class (`PCI\CC_0C0300` in its `[Generic.Section]`), so with both functions present at once Windows would have installed its driver on both. So the install start (i1) had function 0 alone (`--hc mf0`): Windows found "Unknown Device" and installed the supplement's driver on it with no question; `RDVXD.BAT` installed the VxD (the file in the system folder, `StaticVxD` and `Start`, the six settings at their defaults); then `C:\WINDOWS\INF\USB.INF` was renamed to `USB.IN_` (no `DRVIDX.BIN` or `DRVDATA.BIN` was left in the folder); shut down from Start. At the next start (b1), with functions 1 and 7 added, Windows found no driver for either: its Update Device Driver Wizard for "PCI Universal Serial Bus" came up for each and was cancelled (Escape), at b1 and again at b2. Function 0 kept the driver it had (its devnode's `Driver` value `USB\0000`, problem 0). This is a machine made for the reading; the case it stands for is a chipset whose function 0 controller has a driver and whose other controller has none.

## What was read

| Check | OSR2 with the supplement, b1 (root ports of function 1) | OSR2 with the supplement, b2 (a hub on function 1) | First release, b1 (root ports) |
|---|---|---|---|
| Load | `VMM 4.03`; 36 devnodes read, 1 PCI function left alone | The same | `VMM 4.00`; 29 devnodes read, none left alone |
| Function 0 | 00:0a.0 class `0c0300`, `PCI\VEN_8086&DEV_7020\BUS_00&DEV_0A&FUNC_00`, status `00886ace`, problem 0, driver `USB\0000`: left alone | The same | (00:03.0, the only controller: status `00000620`, problem 28, no driver: may be taken) |
| Function 1 | 00:0a.1 class `0c0300`, `PCI\VEN_8086&DEV_2934\BUS_00&DEV_0A&FUNC_01`, status `00000620`, problem 1, no driver: may be taken | The same | |
| Function 7 | 00:0a.7 class `0c0320`, `PCI\VEN_8086&DEV_293A\BUS_00&DEV_0A&FUNC_07`, status `00000620`, problem 1, no driver: may be taken; then "EHCI 00:0a.7 left alone: its companion 00:0a.0 has a driver" | The same | |
| What the core found | `found UHCI at 00:0a.1 (8086:2934) irq 10 io 0000c020`; "UHCI at 00:0a.1 (8086:2934), I/O c020, 2 ports, polled"; nothing else | The same | `found UHCI at 00:03.0 (8086:7020) irq 10 io 0000c000`, 2 ports, polled |
| Devices | keyboard `0627:0001` on port 1 and stick `46f4:0001` on port 2 of function 1, full speed: device, configuration, interface (`03/01/01`; `08/06/50`) logged; the stick unplugged: "device 1: removed", "gone" | hub `0409:55aa` on port 1 of function 1, the keyboard and the stick behind it (devices 1 and 2); the stick unplugged: removed, gone | keyboard on port 1, stick on port 2; the stick unplugged: removed, gone |
| Function 0 still Windows' | a `usb-mouse` plugged on function 0's port 2: Windows' Update Device Driver Wizard for "Unknown Device" (the supplement's stack enumerated it; it has no HID driver); the VxD's device lines 11 before and 11 after | not read | |
| Shut down | `System_Exit: the worker between passes; the controllers stopped`; QEMU ended by Windows' own power-off; no `USB_ERR_DMAKEPT` line | The same | The same |
| `controller error` or `controller gone` lines | 0 | 0 | 0 |
| Figures at `System_Exit` | 27,463 events; longest gap 26 ms; longest work stretch 10,761 us; 28 parks; 0 breaches; heap peak 10,256; 13 of 112 DMA pages; stack bottom not written; 0 of 1,000 events with interrupts off | 14,190 events; longest gap 25 ms; longest work stretch 10,755 us; 122 parks; 0 breaches; heap peak 13,504; 18 pages; 0 of 1,000 with interrupts off | 17,724 events; longest gap 24 ms; longest work stretch 8,690 us; 27 parks; 1 breach; heap peak 10,256; 13 pages; 0 of 1,000 with interrupts off |

The longest work stretch on the OSR2 guest (about 10.8 ms, at the controller's start: it is the figure after 20 passes as well) is longer than the 7.2 ms the earlier records read on PIIX3 alone; it was not looked into. The first release's figures are close to those of `rdcuhcd-win95-first-and-osr25.md`.

### The control: the image at the old pin

The OSR2 guest's disk after b2, on a further overlay, with the VxD file replaced by the image the earlier records read (`f1b3ef6d...`, copied over `C:\WINDOWS\SYSTEM\RDCUHCD.VXD` in start c0, which ran the new image), and the same machine (`--hc mf`), start c1:

- The devnode walk logged the same three functions as at b1 and b2 (function 0 left alone, functions 1 and 7 "may be taken", 36 devnodes read, 1 PCI function left alone); the old image has no companion rule, so no line for the EHCI followed.
- Then "vxd: worker: UsbInit found no controller to start": no `found UHCI` line, the UHCI at function 1 not found. The old image answered every read of the kept function 0 with all ones, which the scan took for a device that is not there, and it read none of the device's other functions.
- `System_Exit: the worker ended; the controllers stopped`; QEMU ended by Windows' own power-off. The wizards for functions 1 and 7 were cancelled as at b1.

In c0, before the file was replaced, the new image found the UHCI at 00:0a.1 again, as at b1.

## Not read

- **The `USB_ERR_DMAKEPT` path** (Bus Master Enable cleared at `System_Exit`): no controller this image builds sets `DmaKept`, and a controller whose halt is not seen cannot be made in QEMU (rdc-usb-core record 0015, section 7).
- **A real ICH**, whose UHCI at function 0 and EHCI at function 7 are companions in hardware; QEMU's functions here were not linked as companions.
- **OSR 2.5 and the first release with a controller Windows serves**: those guests have no USB driver (`rdcuhcd-win95-first-and-osr25.md`).
- **NT 3.1 to 3.51, OHCI, EHCI and xHCI on the new pin**: one NT 4.0 UHCI reading only (below).

## NT 4.0: the smoke reading on the new pin

`tests/guests/nt/class/ntclass.py read --system nt40 --hc uhci --shell explorer --boot-wait 100`, one processor, the driver polling, the guest the NT 4.0 SP1 disk of the earlier records on a fresh qcow2 overlay, the stick a 64 MB FAT16 image of `usbnt-baseline/stick.py` holding `KNOWN.BIN`; the machine `piix3-usb-uhci` with a `usb-kbd` on root port 1 and a `usb-hub` on root port 2 with a `usb-mouse` and the stick behind it. Three boots, as `rdcu-nt-class-cores.md` describes.

| Check | Result |
|---|---|
| Install (boot 1) | `lc inst boot` done; restart |
| The controller and devices (boot 2) | `found UHCI at 00:03.0 (8086:7020) irq 15 io 0000c000`; `rdculog /tree`: changes 5, controllers 1, the keyboard, the hub, the mouse and the stick (`46f4:0001`) |
| The stick | D: (`RDCUCLS`): `KNOWN.BIN` copied off and `fc /b` "no differences"; `WRITE.BIN` (204,923 bytes) written and compared, "no differences"; after the restart compared again (boot 3); `LAST.BIN` written just before the shutdown; on the host, `WRITE.BIN` and `LAST.BIN` in the stick image the file written; the volume's flags after the shutdown 00 and `FFFF` |
| Keyboard | the line typed on the USB keyboard alone wrote `KBD.TXT`; Caps Lock twice: LED reports `00 02 00` |
| Mouse | ten movements of (+20, +10) changed the box (0, 0)-(409, 218); with nothing sent, 24 pixels changed in the box (38, 136)-(45, 138), not looked into; the left click on the Start button changed the screen |
| Shut down | "shutdown: controllers stopped" at the restart and at the shutdown; UHCI `USBCMD` read 0 at the restart and at the last screen |

`src/nt` itself was not changed: it already keeps every block when any `UsbReleaseController` returns other than `USB_OK`, which `USB_ERR_DMAKEPT` is (rdc-usb-core record 0015, section 6), and its log line prints the status as a number.
