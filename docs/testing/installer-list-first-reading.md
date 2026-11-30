# The installer's own reading of a system, first read: RDCUINST /list on 98 SE, 2000 and 10

What `RDCUINST.EXE /list` finds and says on Windows 98 SE with NUSB 3.3, Windows 2000 SP4 and Windows 10 x86, in QEMU guests: the first run of this project's installer on any system, and the first reading by the installer itself of design record 0002's change sets 7 (the NUSB classifier), 8 (the USB stacks already on the system and the xHCI box) and 9 (a package without the UAS driver). `/list` reads the system and prints the plan and changes nothing: nothing was installed, and no install, update or uninstall has been read. Every reading here is an emulator reading, in QEMU under TCG, on QEMU's emulated controllers, and each was made once. Nothing was read on a real machine. The window (`RDCUWIZ.EXE`) was not run: what is read of the xHCI box is its label and first state as the engine gives them to the console and the log, not the Components page.

## Answer

1. **The package check takes a package without the UAS driver, and the run reaches the reading**, on all three systems. Each run said "This package has no UAS disk driver (rdcuuas.sys); continuing without it." and "This package has no Thunderbolt / USB4 driver (rdcucm.sys); continuing without it.", read the devices, printed its plan and ended with exit code 0, `uas 0` in the log. Before change set 9 the check refused such a package before any device was read (as its code reads; that refusal was not run).
2. **98 SE with NUSB 3.3: "supported and coherent; profile 3.3; storage whole, usb2 whole, usb11 absent"**. All 22 files of the classifier's table read as its NUSB 3.3 column has them: the sixteen binaries by their SHA-256 (the three that 3.6 adds absent), the six INFs each found once in `INF`, by name. The stick's two halves were counted on NUSB's drivers (`USBSTOR` on the USB device, `USBMPHLP` on the disk unit), its `UpperFilters` naming `USBNTMAP.SYS`, which is there; two EHCI controllers on `usbehci`; the `USB20U` entry present, a clue. The storage row said "NUSB 3.3 is installed and complete. Its storage drivers keep serving USB drives; nothing of NUSB is changed."
3. **The stack detection gave, per controller, what the detection readings' probe gave on the same machine** (table below): on 98 SE the UHCI and OHCI controllers served by Windows' own `uhcd` and `openhci` (98 SE's own bytes), both EHCI controllers by NUSB's `usbehci`, both xHCI controllers no driver (problem 28); on 2000 SP4 `uhcd`, `openhci` and `usbehci`, Windows' own, and both xHCI no driver (problem 1); on 10 `usbuhci`, `usbohci`, `usbehci` and, on both xHCI controllers, `USBXHCI`, all Windows' own.
4. **The xHCI box's first state followed the rule and, on these three machines, was the arrived default**: ticked on 98 SE and 2000 ("USB 3 controllers (xHCI): no driver runs them"), unticked on 10 ("USB 3 controllers (xHCI): Windows' own driver runs them"). The case where the rule changes the arrived default (every xHCI controller run by another driver on 2000 to 7) was not read.
5. **A controller left behind in the registry reads "not present"** on 98 SE: the image carries an `Enum` entry of a `qemu-xhci` at 00:04.0 from its earlier use, with no device node; the detection gave it no row and counted two xHCI controllers. The arrived plan still lists that entry among its devices, as "Install" with no problem code, as it arrived.

## What was read

| | |
|---|---|
| Program | `RDCUINST.EXE` (x86, MSVC 6.0), SHA-256 `da1d6b93205b7224d93c4c541b187cacb30ea8eb1c9cdc96fc96e233d71979c8`, built by `scripts/build-installer.ps1` from this branch's source as committed with this record (change set 9), against rdc-usb-core at `3daf9d1ba44433c23dd98f124872a3025c5aeb5d` |
| Package | `tests/guests/installer/make_pkg.py`: `tools\rdcuinst\RDCUINST.EXE`; `nt-x86\` and `98-me\` with `rdcuxhci.inf` (`c3cd1a59f546c910dcac867f1e5fcb2f7d72ffc7a64740539661d919887c7da3`) and `rdcuxhci.sys` (`84302d1a1cdeb8d9e0f480bafe50e44ca840870374b830c8d0099722b664c2f5`), flavour release, of the same tree's `scripts/build-wdm.ps1`, and in `nt-x86\` `rdcuhlpr.sys` (`da743c011e73391df6cf6f9dd8bf88a0eb0e11a7d84b6494761480e8db9295a3`). No UAS driver, connection manager, catalog or tools. Nothing signed: nothing was installed |
| Command | `RDCUINST.EXE /list /nopause /log <file>`, its output and its log sent to COM1 |
| Scripts | `tests/guests/installer/` as committed with this record, over `tests/guests/detect` and `tests/guests/rdcu-nt` |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG |
| Controllers | Those of `docs/testing/usb-stack-detection-facts.md`: `piix3-usb-uhci`, two `pci-ohci`, `usb-ehci`, `ich9-usb-ehci1` with its three UHCI companions, `qemu-xhci` (`p2=4,p3=4`) and `nec-usb-xhci`, at the same addresses. On 98 SE a `usb-storage` stick on the PIIX3 UHCI's port 1 |

| Guest | Image (only read; a new qcow2 overlay) | Machine | Starts |
|---|---|---|---|
| 98 SE 4.10.2222 A with NUSB 3.3 | xHCI98's `t26/win98-clean.qcow2` (`rdcuxhci-first-reading-9x.md` gives its SHA-256) | `-machine pc -cpu pentium3 -m 256` | 2: one that set the setup source path to 98 SE's own files on the medium, with no USB controller; one with the controllers and the stick, in which the Add New Hardware wizards installed 98 SE's and NUSB's drivers (answered by the host), then `RDDET.EXE`, then `IRUN9.BAT` |
| 2000 SP4 (5.0.2195) | xHCI98's `t26/win2k-clean.qcow2` (`rdcuxhci-first-reading-nt-family.md`) | `-machine pc,acpi=off -cpu pentium3,-apic -m 512` | 2: the poller's set-up start with no USB controller; one with the controllers, 181 s let pass, the two Found New Hardware wizards of the xHCI controllers cancelled by the host |
| 10 x86 22H2 (10.0.19045) | A Windows 10 Pro x86 base installed for these repositories on the i440FX machine, SHA-256 `9e3d91e22089196d542fd4f40f260a89210f97a2d5faf96e255a8c0e38a433ea` | `-machine pc -cpu qemu64 -smp 2 -m 3072`, VGA, IDE | 2: the set-up start (the poller as an elevated logon task) with no USB controller; one with the controllers, 421 s let pass |

## Per controller

What the log's `stack:` lines said. "Probe" is what `docs/testing/usb-stack-detection-facts.md` read with `RDDET.EXE` for the same controllers in the same state (its tables 1 and 2); Windows 10 was not read there.

| System | UHCI x4 | OHCI x2 | EHCI x2 | xHCI x2 | As the probe |
|---|---|---|---|---|---|
| 98 SE, NUSB 3.3 | served by `uhcd` (Windows' own), started | served by `openhci` (Windows' own), started | served by `usbehci` (NUSB's), started | no driver (problem 28) | Yes |
| 2000 SP4 | served by `uhcd` (Windows' own), started | served by `openhci` (Windows' own), started | served by `usbehci` (Windows' own), started | no driver (problem 1) | Yes, but the problem code: the probe read 28 on 2000, after its wizard had run to its end; here the wizards were cancelled |
| 10 x86 | served by `usbuhci` (Windows' own), started | served by `usbohci` (Windows' own), started | served by `usbehci` (Windows' own), started | served by `USBXHCI` (Windows' own), started | Not read by the probe |

The boxes, from the log, each system: UHCI 4 present, OHCI 2, EHCI 2, each "box unticked (no driver of this project's for the type yet: logged only)", with Windows' own counted for all but 98 SE's EHCI (NUSB's 2); xHCI 2 present, "no driver 2 ... box ticked" on 98 SE and 2000, "Windows' own 2 ... box unticked" on 10. "xHCI box: arrived 1, first state 1" (98 SE, 2000) and "arrived 0, first state 0" (10).

The plan's devices: on 98 SE and 2000 the two xHCI controllers, "INF rdcuxhci.inf; driver none; Install" (98 SE also the left-behind entry, answer 5); on 10 "none found. The drivers are still stored for devices plugged in later.", the USB drivers being out of the run there.

## The classifier's inputs on 98 SE

As the log has them. The binaries' SHA-256 values are the table's (`src/installer/rdcu_inst_nusb.c`): `USBSTOR.SYS`, `USBNTMAP.SYS`, `USBAUTH.SYS`, `USBU2A.SYS`, `USBMPHLP.PDR`, `NTMAP.SYS`, `USBPORT.SYS`, `USBEHCI.SYS` and `USBHUB20.SYS` NUSB's; `USBD.SYS`, `USBHUB.SYS`, `UHCD.SYS` and `OPENHCI.SYS` 98 SE's own; `USBCCGP.SYS`, `WDMSTUB.SYS` and `QV2KUX.SYS` absent. The INFs, each one copy, in `INF`: `USBSTOR.INF`, `USBNTMAP.INF`, `NTMAP.INF`, `USB2.INF` and `_USB2UN.INF` NUSB 3.3's; `USB.INF` with SHA-256 `3D9DAD93CD26FD4C2D87A6B95C5D5B2231DEB113A6A7AD21326F9BA8FD3622F0`, which is no profile's and which the table takes as 98 SE's own without holding its bytes (this value is the first reading of them, from an installed guest and not from the media). No renamed copy was found by text. Bindings: "storage on NUSB 1, on another 0, free 0; units on NUSB 1, on another 0; EHCI on usbehci 2; filters naming a missing file 0; unread 0; USB20U 1 (a clue)". The reading of the files and INFs took about 5 s of the guest's time and the whole run about 31 s.

## Not read

- **98 SE without NUSB, with NUSB 3.6, after NUSB's uninstall, and a partial or mixed NUSB**: not read by the installer. Only the supported and coherent outcome was; the others rest on the host suite (`test_nusb`).
- **The first state where the rule changes the arrived default** (another driver on every xHCI controller on 2000 to 7), a controller disabled or not working, two xHCI controllers of which one is served: not read. They rest on the host suite (`test_stk`).
- **The switches** (`/xhci`, `/noxhci`, the refused ones), an install, an update, an uninstall, the window and its Components page: not read.
- **A package that holds one of the UAS driver's files** (refused by change set 9's rule): not run; the host suite holds the rule (`test_parts`).
- **ME, XP, Vista, 7, 8.1, 64-bit Windows**: not read.
- **Each reading once.**
