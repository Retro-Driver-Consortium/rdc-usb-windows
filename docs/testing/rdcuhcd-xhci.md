# RDCUHCD.VXD with xHCI on the interim core: Windows 95 OSR2 and the first release

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read of `RDCUHCD.VXD` once it builds rdc-usb-core's interim xHCI core, `src/xhci-interim/hcxhci.c` (design record 0003, section 15; roadmap task 18.2, its xHCI part, by the maintainers' answer to question 101), and of the rule of record 0003, section 14.11 (roadmap question 107). **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, on the machine `-machine pc,usb=off -cpu pentium -m 32 -icount shift=2` (`vmvxd.py --win95`); each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **`qemu-xhci`** (`1B36:000D`, four USB 2.0 and four USB 3.0 ports), on Windows 95 OSR2 without the USB supplement and on the first release (4.00.950): the VxD found the controller with no driver, mapped its 64 KB register window through `_MapPhysToLinear`, and the interim core started it ("8 ports, 64 slots, ctx 32, scratch 0, version 100"), polled. A keyboard enumerated at high speed, a hub at full speed with a mouse behind it, and a stick at SuperSpeed on a USB 3.0 port; the stick test wrote 64 KB (128 blocks) at the medium's last blocks and read them back equal. The stick's unplug was seen ("removed", "gone"); plugged again behind the hub it enumerated at full speed and the stick test there read back equal, and the host found those blocks in the image equal to the pattern. `System_Exit` logged the controller stopped; QEMU ended on Windows' own power-off.
- **`nec-usb-xhci`** (`1033:0194`, the same ports): the same on both guests: the keyboard, the hub with the mouse, the stick at SuperSpeed with the stick test equal in the guest and on the host, the unplug, `System_Exit`.
- **A controller the firmware left running** (R16): on the first release, with the keyboard plugged as QEMU started, SeaBIOS had the controller running when the core came ("running as found (command 00000001, status 00000008), halted", then "halted, 225 ms for the firmware before the reset", rdc-usb-core record 0013); the start went on and the keyboard enumerated. On OSR2 the same plug was made, and the core found the controller halted; whether SeaBIOS saw the keyboard there was not read.
- **An EHCI with a driver of its own** (R17, OSR2, the ICH9 set, a `Driver` value written to the EHCI's hardware key): the EHCI was left alone by the walk and its three UHCI companions with it, each logged "left alone: its EHCI 00:1d.7 has a driver"; no controller started.
- **No `controller gone`, `controller error`, `timed out` or failure line** in any start read here.
- **The build and the checks** passed (below). The image asks Windows for no service it did not ask before.

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/vxd-xhci`, the commits before this record |
| rdc-usb-core | a clone at `89881157a776eccbed19fb650da6a9d0164028a3`, the commit `src/vxd/core.commit` names (unchanged) |
| rdc-usb-class-drivers | a clone at `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names, for the full build |
| `RDCUHCD.VXD` | 72,349 bytes (58,013 before), SHA-256 `27f40c86365e2615b731621a091a20eaba856a83b62a6c4e0c6bc045bb200ca9`, by `scripts\build-vxd.ps1` and again, the same bytes, within `build.ps1`; 17 preload pages; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build.ps1 -CoreDir <the clone>\candidate\xhci98` (kits: MSVC 6.0, the Windows 2000 DDK, WDK 7.1, the Windows 98 SE DDK, the NT 4.0 DDK, Open Watcom 2, NASM) | "BUILD PASSED": the checks' self-tests (170 cases), the text check (568 files, ASCII with CRLF endings), the settings check (128 settings), each folder built, the import check (16 binaries within their lists; `RDCUHCD.VXD` 18 service calls, the same 17 services and the row of record 0003, section 14.8, as before: the interim core brings no call and no new `CD 20` the reader takes for one) |
| `tests\run-host-tests.ps1` | 24 suites, 0 failures |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; source part 2 files, 74 ranges, 20 edits, 0 failures; `rdcuent.asm` and `fixvxd.py` 0 differences |
| `scripts/arrival-wdm/arrival.py --self-test`, `check` | self-test 0 failures; 61 files, 0 differences |
| `scripts/arrival-nt/arrival.py check` | 16 files, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 100 files, 809 permitted regions, 0 differences; guard table 0 differences |

## The guests and the machines

Each guest on a fresh qcow2 overlay of its base image (the base only read), the base images those `rdcuhcd-ehci-ohci.md` names: OSR2 (`osr2`) and the first release (`first`). Two QEMU at once at most.

| `vmvxd.py --hc` | Controller |
|---|---|
| `xhci` | `qemu-xhci,p2=4,p3=4` at 00:03.0 (`1B36:000D`) |
| `nec` | `nec-usb-xhci,p2=4,p3=4` at 00:03.0 (`1033:0194`) |
| `ich9` | as `rdcuhcd-ehci-ohci.md`: `ich9-usb-ehci1` at 00:1D.7 with `ich9-usb-uhci1` to `uhci3` at 00:1D.0 to 1D.2 as its companions |

QEMU gives each of its four ports a USB 2.0 and a USB 3.0 port of the controller; the core numbers the USB 3.0 ones 1 to 4 and the USB 2.0 ones 5 to 8 (QEMU port 1, the keyboard, read as "xHCI port 5"; QEMU port 2, the stick, as "xHCI port 2"; QEMU port 3, the hub, as "xHCI port 7").

The install start (i1) with `--hc xhci`: Windows offered its wizard for the controller (OSR2: the Update Device Driver Wizard for "PCI Universal Serial Bus", Next, "Windows was unable to locate a driver", Finish; first release: "New Hardware Found: PCI Card", "Do not install a driver"), then `RDVXD.BAT` installed the VxD (the file, 72,349 bytes, `StaticVxD`, the nine settings at their defaults), and `regedit /s D:\RDSTK.REG` set `RdcUsbStickTestKB` 64 (and `RdcUsbOhciOutPackets` 32, which no OHCI here reads). Starts b1 (`--hc xhci`), b2 (`--hc nec`, Windows' wizard for the new controller answered as above) and, on OSR2 alone, c1 and c2 (`--hc ich9`, the four wizards answered Next and Finish at c1, then `regedit /s D:\RDEHDRV.REG`). Windows was shut down from Start, Shut Down each time, with the USB keyboard unplugged first, since keys sent to the display reach it rather than the PS/2 keyboard and the VxD gives Windows no input.

## What was read

### R14 and R15: `qemu-xhci` (b1) and `nec-usb-xhci` (b2)

| Check | OSR2 (4.00.1111, VMM 4.00) | First release (4.00.950, VMM 4.00) |
|---|---|---|
| Load | 32 devnodes read; the xHCI's devnode (`PCI\VEN_1B36&DEV_000D\BUS_00&DEV_03&FUNC_00`, status `00000620`, problem 28; at b2 `PCI\VEN_1033&DEV_0194...`, problem 1) "may be taken", no driver; `RdcUsbDisableControllers` answered 0, no bit forced | 29 devnodes read; the same |
| Start, b1 | `registers at physical febf0000 (65536 bytes) mapped at linear c0efa000`; `found xHCI at 00:03.0 (1b36:000d) irq 11 mem febf0000`; `halted, 220 ms for the firmware before the reset`; `8 ports, 64 slots, ctx 32, scratch 0, version 100`; PCI command `0107` as found and after the start; polled | The same (mapped at `c0efb000`; 229 ms) |
| Start, b2 | `found xHCI at 00:03.0 (1033:0194)`; 221 ms; the same parameters | `running as found (command 00000001, status 00000008), halted`, then 225 ms (R16, below) |
| Keyboard, QEMU port 1 | `0627:0001`, high speed, xHCI port 5, enumerated (both starts) | The same |
| Hub, QEMU port 3; mouse at 3.1 | the hub `0409:55aa`, full speed, xHCI port 7, 8 ports; the mouse `0627:0001` behind it, full speed, `xHCI port 7 hub port 1` (both starts) | The same |
| Stick, QEMU port 2 | `46f4:0001`, super speed, xHCI port 2, USB 3.00, bulk 1,024 bytes a packet; stick test: unit attention (sense 6, 29/00) once, then 128 blocks at LBA 1,032,064 of 1,032,192, seed `a5`: b1 written in 10 ms, read in 0 ms; b2 9 ms and 0 ms; read back equal | b1 9 ms, b2 8 ms; read in 0 ms; equal |
| Unplug | "device 3: removed", "gone" (both starts) | The same |
| The stick behind the hub (b1 only), `3.2` | full speed, `xHCI port 7 hub port 2`, bulk 64 bytes a packet; stick test seed `a6`: written in 9 ms, read in 0 ms; equal | 10 ms, 0 ms; equal |
| On the host (`vmvxd.py stickcheck`, after the shut down) | b1: the hub's stick test's blocks (seed `a6`, written over the SuperSpeed test's) equal to the pattern; b2: the SuperSpeed test's blocks (seed `a5`) equal | The same |
| Shut down | `System_Exit: the worker between passes; the controllers stopped`, the devices removed and gone; QEMU ended by Windows' power-off (both starts) | The same |
| Figures at `System_Exit`, b1 | 26,150 events; longest gap 23 ms; longest work stretch 8,746 us; 43 parks; 5 breaches (waits served inline at `System_Exit`); heap peak 32,800 bytes; 56 of 112 DMA pages (32 of them the stick test's buffers); stack bottom not written; 0 of 1,000 events with interrupts off | 26,092 events; 25 ms; 8,746 us; 44 parks; 5 breaches; heap peak 32,800; 56 of 112 pages |
| Figures at `System_Exit`, b2 | 13,079 events; 26 ms; 8,746 us; 40 parks; 4 breaches; heap peak 32,800; 56 of 112 pages | 13,491 events; 24 ms; 8,754 us; 41 parks; 4 breaches; heap peak 32,800; 56 of 112 pages |

The stick test's own result line names the speed "full" for the SuperSpeed stick (`rdcustk.c` names high, low and otherwise full); the enumeration lines of the same device say "super speed", USB 3.00, 1,024 bytes a packet. The stick test is kept as it is until the storage class arrives (roadmap question 106), and the label was not changed.

The heap's peak, 32,800 bytes of 65,536, is with one stick, a keyboard, a hub and a mouse at once (record 0003, section 15.4, question 15).

### R16: a controller the firmware left running (b2)

The keyboard was plugged on QEMU port 1 within a second of each start, before SeaBIOS's USB start. On the first release the core found the controller running and halted it, then waited: "xhci: running as found (command 00000001, status 00000008), halted", "xhci: halted, 225 ms for the firmware before the reset"; the reset and the start followed with no time-out, and the keyboard enumerated. On OSR2 the core found it halted ("halted, 221 ms for the firmware before the reset", no "running as found" line), and the keyboard enumerated. Whether Windows 95 calls SeaBIOS's timer handler after `Init_Complete` was not read: nothing here tells it apart from the wait's working without it.

### R17: an EHCI with a driver of its own (OSR2, c1 and c2)

| Start | What the VxD logged |
|---|---|
| c1 (`--hc ich9`, no driver anywhere) | the four functions "may be taken" (status `00000620`, problem 1); the EHCI and its three UHCI companions found and started, "6 ports, 3 companion controller(s)" |
| c2 (after `RDEHDRV.REG`: `Driver`=`USB\0099` on `PCI\VEN_8086&DEV_293A\BUS_00&DEV_1D&FUNC_07`, a driver key that does not exist) | 00:1d.7: status `00000620`, problem 28, driver `USB\0099`: left alone; the three UHCI: no driver, "may be taken" by the walk; then "UHCI 00:1d.0 left alone: its EHCI 00:1d.7 has a driver", and the same for 00:1d.1 and 00:1d.2; "UsbInit found no controller to start"; `System_Exit` logged, QEMU ended by Windows' power-off |

Windows started with the value in place and showed no wizard at c2.

## Not read

- **A real machine**: a real xHCI's PCI memory caching, a PAGESIZE above 4 KB, scratchpad buffers (QEMU's controllers ask none), the take-over through the USB Legacy Support capability (QEMU's controllers have none), interrupts (the image polls).
- **The Intel port switchover** (record 0003, section 15.7): QEMU models no switchable ports.
- **A SuperSpeed hub**: QEMU has none; the hub read is QEMU's full-speed hub on a USB 2.0 port.
- **An xHCI with a driver installed on Windows 95**, left alone by the walk: no such driver was installed; the rule is section 4's, read for UHCI in the earlier records.
- **Streams and UAS**: the VxD binds no class.
- **The `USB_ERR_DMAKEPT` path at `System_Exit`**: every controller's halt was seen at its stop.
- **The gaps of rdc-usb-core record 0011, section 4**, none of which these readings reach.
- **NT 3.1 to 4.0 and Windows 98 SE with this image**: not read; the NT driver is unchanged.
