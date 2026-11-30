# RDCUHCD.VXD with EHCI and OHCI: Windows 95 OSR2, the first release, and OSR2 with the USB supplement

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read of `RDCUHCD.VXD` once it builds rdc-usb-core's OHCI and EHCI cores (design record 0003, section 14; roadmap task 18.2, its EHCI and OHCI part, brought forward by the maintainers' answer to question 101; the setting of question 100). **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, on the machine `-machine pc,usb=off -cpu pentium -m 32 -icount shift=2` (`vmvxd.py --win95`); each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **EHCI with UHCI companions** (QEMU's ICH9 set, an `ich9-usb-ehci1` with `ich9-usb-uhci1` to `uhci3` linked as its companions), on Windows 95 OSR2 without the USB supplement and on the first release (4.00.950): the VxD found and started the EHCI and the three UHCI, mapped the EHCI's registers through `_MapPhysToLinear`, and logged "6 ports, 3 companion controller(s)". A stick on the EHCI's port 2 enumerated at high speed on the EHCI, and the stick test wrote 64 KB (128 blocks) at the medium's last blocks and read them back equal. A full-speed keyboard on port 1 of the same ports was handed to the companion and enumerated on the UHCI. A hub on port 3 enumerated on the second companion, a stick behind it at full speed, and the stick test there read back equal; the host found that stick's blocks in the image equal to the pattern. The high-speed stick's unplug was seen ("removed", "gone"). `System_Exit` logged the controllers stopped; QEMU ended on Windows' own power-off.
- **A standalone EHCI** (`usb-ehci`, no companion), OSR2: the stick at high speed, the stick test equal in the guest and, read on the host, the image's blocks equal to the pattern; a high-speed keyboard enumerated; a full-speed device could not be plugged on it (QEMU refused the attach: "speed mismatch").
- **OHCI** (`pci-ohci`), the first release, with `RdcUsbOhciOutPackets` 32 (QEMU's OHCI, rdc-usb-core record 0009): a keyboard and the stick at full speed on the root ports; the stick test equal in the guest and on the host; a hub with a mouse behind it; the stick's unplug seen.
- **Windows serves the companions** (OSR2 with the OSR 2.1 USB supplement, the same ICH9 set, the supplement's driver installed on the three UHCI): by default the three UHCI were "left alone" (`Driver` values `USB\0000` to `USB\0002`, status `00886ace`, problem 0) and the EHCI with them ("EHCI 00:1d.7 left alone: its companion 00:1d.0 has a driver"); no controller started. With `RdcUsbEhciTakeServed` 1 the VxD refused: "RdcUsbEhciTakeServed is set, but the driver of companion 00:1d.0 is loaded (status 00886ace): EHCI 00:1d.7 left alone". With the three companions then disabled in the hardware profile (their `Driver` values kept, status `00000620`, problem 22) the VxD took the whole device: each companion "taken with EHCI 00:1d.7 ... no driver loaded", then "EHCI 00:1d.7 and its companions taken whole"; the four controllers started, the keyboard went to a companion, the stick at high speed on the EHCI, the stick test equal in the guest and on the host.
- **Not seen: Windows' own stack serving the companions' ports.** In both starts with the supplement's driver loaded, the devices plugged on the ICH9 ports (a stick, a full-speed keyboard) stayed at address 0 in QEMU's `info usb`, no wizard came up, and the VxD logged no device. Why was not looked into; the EHCI's `CONFIGFLAG` was not read (the VxD reads nothing of a function it keeps), so whether the firmware left the ports routed to the EHCI is not known. The VxD started no controller in those starts.
- **No `controller gone` or `controller error` line**, and no failure line, in any start read here. Windows' wizard for each new controller was answered (Next, Finish; on the first release "Do not install a driver") rather than cancelled, and the registers kept decoding (`PCI command 0107` as found and after the start).
- **The build and the checks** passed (below).

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/vxd-ehci`, the commits before this record |
| rdc-usb-core | a clone at `89881157a776eccbed19fb650da6a9d0164028a3`, the commit `src/vxd/core.commit` names (unchanged) |
| rdc-usb-class-drivers | a clone at `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names, for the full build |
| `RDCUHCD.VXD` | 58,013 bytes (38,053 before), SHA-256 `1bea2bcb23bc052d7efeef49811060c056fd8846fcf1f1a9ac783045f35b6d0f`, by `scripts\build-vxd.ps1` and again, the same bytes, within `build.ps1`; 13 preload pages; the INF `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |

The image read at the first starts b1 of the OSR2 and first-release guests was an earlier build of the same branch (`5f67e8b8...`, 58,013 bytes), whose stick test never ran: it looked its device up by the attach number before enumeration had given it one. The fix is the commit after it (`rdcustk.c`); the new image was copied over `C:\WINDOWS\SYSTEM\RDCUHCD.VXD` in starts c1, and every start after c1 ran it. The b1 starts are not counted below, but for this: on both guests the controllers started, a keyboard plugged with QEMU's default (high speed) enumerated on the EHCI, the stick at high speed, and `System_Exit` logged the controllers stopped.

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build.ps1 -CoreDir <the clone>\candidate\xhci98` (kits: MSVC 6.0, the Windows 2000 DDK, WDK 7.1, the Windows 98 SE DDK, the NT 4.0 DDK, Open Watcom 2, NASM) | "BUILD PASSED": the checks' self-tests, the text check (546 files, ASCII with CRLF endings), the settings check (119 settings), each folder built, the import check for both flavours (16 binaries within their lists; `RDCUHCD.VXD` 18 service calls: the 17 services and the row of record 0003, section 14.8) |
| `tests\run-host-tests.ps1` | 22 suites, 0 failures |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; source part 2 files, 74 ranges, 20 edits, 0 failures; `rdcuent.asm` and `fixvxd.py` 0 differences |
| `scripts/arrival-wdm/arrival.py --self-test`, `check` | self-test 0 failures; 56 files, 0 differences |
| `scripts/arrival-nt/arrival.py check` | 16 files, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 99 files, 0 differences; guard table 0 differences |

The import check's reader reports one `CD 20` in the image that is not a call: in rdc-usb-core's `hcohci.c`, `EdSetEndpoint` as `wcc386` compiles it, `or ch,20h` followed by two `mov`s, read as device 028Bh, service 138Bh. The list carries it as a row marked "NOT A CALL" (record 0003, section 14.8, question 12).

## The guests and the machines

Each guest on a fresh qcow2 overlay of its base image (the base only read), the base images being those `rdcuhcd-first-image.md`, `rdcuhcd-win95-first-and-osr25.md` and `rdcuhcd-hidden-function-discovery.md` name: OSR2 (`osr2`), the first release (`first`), OSR2 with the USB supplement (`osr2s`). Two QEMU at once at most.

| `vmvxd.py --hc` | Controllers |
|---|---|
| `ich9` | `ich9-usb-ehci1` at 00:1D.7 (`8086:293A`, 6 ports) with `ich9-usb-uhci1` to `uhci3` at 00:1D.0 to 1D.2 (`8086:2934` to `2936`, 2 ports each) linked as its companions (`masterbus`, `firstport` 0, 2, 4) |
| `ehci` | `usb-ehci` at 00:03.0 (`8086:24CD`, 6 ports, no companion) |
| `ohci` | `pci-ohci` at 00:03.0 (`106B:003F`, 3 ports) |

The install start (i1) with the ICH9 set: Windows offered a wizard for each of the four controllers (OSR2: the Update Device Driver Wizard, Next, "Windows was unable to locate a driver", Finish; first release: "New Hardware Found", "Do not install a driver"), then `RDVXD.BAT` installed the VxD (the file, `StaticVxD`, the nine settings at their defaults), and `regedit /s D:\RDSTK.REG` set `RdcUsbStickTestKB` 64 and `RdcUsbOhciOutPackets` 32. On the supplement's guest Windows found "Standard Universal PCI to USB Host Controller" for each UHCI and installed the supplement's driver from its own `Inf` folder (Next, Finish), then "Unknown Device" (the root hubs) with no question; the EHCI's wizard ended at "unable to locate a driver"; the stick test was not set until c2. The later starts with `--hc ehci` and `--hc ohci` were on the same overlays (OSR2 and the first release), each with Windows' wizard for the new controller, answered as above.

## What was read

### R9: ICH9 EHCI with UHCI companions (start b2 of each guest)

| Check | OSR2 (4.00.1111, VMM 4.00) | First release (4.00.950, VMM 4.00) |
|---|---|---|
| Load | 37 devnodes read; the four functions "may be taken" (status `00000620`, problem 28, no driver); none left alone | 32 devnodes read; the same four, the same |
| Start | `found UHCI at 00:1d.0 ... 00:1d.2`, `registers at physical febf1000 (4096 bytes) mapped at linear c0efa000`, `found EHCI at 00:1d.7`, `ehci: 6 ports, 3 companion controller(s)`; each UHCI "a companion, polled", the EHCI "registers febf1000, 6 ports, polled" | The same (mapped at `c0efb000`) |
| Keyboard, full speed (`usb_version` 1), EHCI port 1 | `full speed, UHCI port 1`: handed to the companion and enumerated (`0627:0001`, `03/01/01`) | The same |
| Stick, EHCI port 2 | `high speed, EHCI port 2` (`46f4:0001`, `08/06/50`, bulk 512 bytes a packet); stick test: unit attention (sense 6, 29/00) once, then 128 blocks at LBA 1,032,064 of 1,032,192, seed `a5`: written in 8 ms, read in 1 ms; read back equal | The same; written in 22 ms, read in 27 ms; read back equal |
| Unplug | "device 1: removed", "gone" | The same |
| Hub, EHCI port 3 | `0409:55aa`, full speed, on the second companion (`UHCI port 1`), 8 ports; the stick behind it at full speed (`UHCI port 1 hub port 1`); stick test seed `a6`: written in 230 ms, read in 233 ms; equal | The same; 228 ms and 219 ms; equal |
| On the host (`vmvxd.py stickcheck`, after the shut down) | The last test's blocks (seed `a6`, the hub's stick, written over the high-speed test's) equal to the pattern | The same |
| Shut down | `System_Exit: the worker between passes; the controllers stopped`, the devices removed and gone; QEMU ended by Windows' power-off | The same |
| Figures at `System_Exit` | 7,535 events; longest gap 23 ms; longest work stretch 9,075 us; 219 parks; 7 breaches (waits served inline at `System_Exit`); heap peak 31,056 bytes; 56 of 112 DMA pages (32 of them the stick test's buffers); stack bottom not written; 0 of 1,000 events with interrupts off | 7,520 events; 22 ms; 9,075 us; 174 parks; 7 breaches; heap peak 31,056; 56 of 112 pages |

The hub is QEMU's `usb-hub`, a full-speed hub: a hub behind the EHCI at high speed, and so the EHCI's split transactions, are not read here (QEMU has no high-speed hub).

### R10: a standalone EHCI (OSR2, start b3)

| Check | Result |
|---|---|
| Start | `found EHCI at 00:03.0 (8086:24cd) irq 10 mem febf1000`, `ehci: 6 ports, 0 companion controller(s)`, polled |
| Stick, port 1 | high speed; stick test seed `a5`: written in 37 ms, read in 1 ms; equal; on the host, the image's blocks equal to the pattern |
| Keyboard, port 2 | QEMU's default, high speed: enumerated on the EHCI |
| A full-speed mouse, port 3 | QEMU refused the attach ("speed mismatch ... (full speed) to bus eh.0 ... (high speed)"): the core's answer to a full-speed device on an EHCI with no companion is not read |
| Unplug, shut down | the stick removed and gone; `System_Exit` with the controllers stopped; 16,954 events, longest work stretch 8,980 us, 0 breaches, 39 of 112 pages |

### R11: OHCI (first release, start b3)

| Check | Result |
|---|---|
| Start | `found OHCI at 00:03.0 (106b:003f) irq 11 mem febf1000`; `setting RdcUsbOhciOutPackets = 32 (the registry)`, `ohci: OUT transfers in parts of at most 32 packets`; `ohci: 3 ports, revision 10`, polled |
| Keyboard, port 1; stick, port 2 | full speed, both enumerated; stick test seed `a5`: written in 392 ms, read in 15 ms; equal; on the host equal |
| Unplug | the stick removed and gone |
| Hub, port 3, a mouse behind it | the hub (8 ports) and the mouse (`03/01/02`) enumerated |
| Shut down | `System_Exit` with the controllers stopped; 11,703 events, longest work stretch 8,792 us, 6 breaches at `System_Exit`, 37 of 112 pages |

### R12: OSR2 with the USB supplement, the ICH9 set (VMM 4.03)

| Start | The setting | What the VxD logged | Devices |
|---|---|---|---|
| b1 | `RdcUsbEhciTakeServed` 0 | 00:1d.0 to 1d.2: status `00886ace`, problem 0, drivers `USB\0000`, `USB\0001`, `USB\0002`: left alone; 00:1d.7: no driver, may be taken; then "EHCI 00:1d.7 left alone: its companion 00:1d.0 has a driver"; "UsbInit found no controller to start" | A stick on port 2 and a full-speed keyboard on port 3: address 0 in `info usb`, no wizard, no device line in the VxD's log |
| b2 | 1 (`RDTAKE.REG`) | The same walk; then "RdcUsbEhciTakeServed is set, but the driver of companion 00:1d.0 is loaded (status 00886ace): EHCI 00:1d.7 left alone"; no controller started | The keyboard, plugged right after QEMU started: address 0, as at b1 |
| b3 | 1; the three companions disabled in the first hardware profile (`RDCMPOFF.REG`, `CSConfigFlags` 1), applied in c2 | 00:1d.0 to 1d.2: status `00000620`, problem 22, their `Driver` values kept: left alone by the walk; then each "taken with EHCI 00:1d.7 (RdcUsbEhciTakeServed): its devnode has a driver key, status 00000620, no driver loaded", and "EHCI 00:1d.7 and its companions taken whole"; the four controllers started, PCI command `0107` as found and after the start | The keyboard (full speed) on a companion, the stick at high speed on the EHCI; stick test seed `a5`: written in 50 ms, read in 14 ms; equal; on the host equal. `System_Exit` with the controllers stopped; 1 breach |

Status `00886ace` has `DN_DRIVER_LOADED` (2) and `DN_STARTED` (8) set; `00000620` neither.

## Not read

- **A real machine**: whether the pages `_MapPhysToLinear` maps the registers with are uncached (record 0003, section 14.3); a real ICH or a chipset's OHCI; interrupt routing (the image polls).
- **Windows' own stack serving the ports of an EHCI's companions** while the VxD leaves the EHCI alone (R12, b1 and b2: the devices were not enumerated by anyone; not looked into).
- **The Configuration Manager's later use of the resources of a companion taken while disabled** (record 0003, section 14.5); and the whole device taken after an installer removed Windows' driver (no installer yet).
- **A hub at high speed behind an EHCI**, and split transactions: QEMU's hub is full-speed.
- **A full- or low-speed device on an EHCI with no companion**: QEMU does not attach one.
- **A wizard cancelled with an OHCI or EHCI under the VxD**: every wizard was answered, none cancelled.
- **The `USB_ERR_DMAKEPT` path at `System_Exit`**: no controller of this image set `DmaKept` (the pin `8988115`'s EHCI core does not; rdc-usb-core's later record 0016 makes the EHCI core set it, which a later pin would bring).
- **NT 3.1 to 4.0 and Windows 98 SE with this image**: not read; the NT driver is unchanged.
