# RDCUHCD.VXD, the Windows 95 VxD host: the first image read on Windows 98 SE, Windows 95 OSR2, and OSR2 with the USB supplement

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

The first reading of `RDCUHCD.VXD` (design record 0003, proposed), the static VxD that runs rdc-usb-core's UHCI and common code on that core's interim seam, polling only: installed from its INF, loaded at the next start, a USB keyboard and a stick enumerated on root ports and behind a hub, unplugged, Windows shut down and started again. Every reading here is an emulator reading, in QEMU, under TCG; each was read once (single readings). Nothing here was read on a real machine.

## Answer

**On Windows 98 SE and on Windows 95 OSR2 the INF installed the VxD, and at the next start it loaded, found QEMU's PIIX3 UHCI, started it, and enumerated a keyboard and a stick on the root ports; on 98 SE also a hub with both behind it. Windows kept running, and shut down cleanly: `System_Exit` was logged with the controller stopped, and QEMU ended on Windows' own power-off. The next cold start loaded it again.** The log on port `E9h` names the VMM as 4.0a on 98 SE and 4.00 on 95 OSR2. **On OSR2 with the OSR 2.1 USB supplement, where Windows had installed the supplement's driver on the controller, the VxD left the controller alone** (its devnode's `Driver` value `USB\0000`, problem 0), started no controller, and Windows' own stack went on serving it: a keyboard plugged in raised Windows' wizard for an "Unknown Device" (the supplement has no HID driver), and the VxD logged no device.

What a maintainer may want to see:

1. **Cancelling Windows' wizard for the controller turns its registers off under the VxD.** Both systems offer their Add New Hardware (98 SE) or Update Device Driver (95) wizard for the controller at every start, since no driver is installed on its devnode. While the wizard is open the VxD runs the controller undisturbed. When the wizard is cancelled, the controller's I/O registers read all ones from then on: the core's poll logs `uhci: controller error ffff` once each deferred run, about once a millisecond, until `System_Exit` (2,730 lines on 95 OSR2, start b1; the 98 SE counts are in the table). Devices already enumerated are not seen to go until then. This is the configuration manager's devnode doing what it does with a device it has no driver for; the static first image has no devnode of its own to keep it. It is the reading behind record 0003's question 2 (the Plug and Play form), and the core does not notice that the function stopped decoding (rdc-usb-core, `src/uhci/hcuhci.c` 812-818: a status of all ones is taken as a host system and process error and logged at every poll).
2. **Windows 95 needs a slowed clock in QEMU.** OSR2 stops at start with "While initializing device IOS: Windows protection error" on the 98 SE guests' machine (Pentium III, 256 MB). It starts with the machine its image was installed on: `-cpu pentium -m 32 -icount shift=2` (`tests/guests/rdcu-vxd/README.md`, `--win95`). This happened before the VxD was installed and is not the VxD's.
3. **The longest stretch of work between two parks is longer than the 2 ms budget**: 7.2 ms on 95 OSR2, 11.9 to 14.8 ms on 98 SE (the figures of each start below). The budget bounds waits, not the work between them (rdc-usb-core record 0007, section 4.4); the stretch includes the time interrupt handlers took while the worker ran.
4. **No interrupt was found off at event time**: of the first 1,000 global events of each start, none ran with interrupts disabled.

## What was read

The build: this repository at commit `15a1152` (branch `wt/vxd`), `scripts\build.ps1` (BUILD PASSED, 137 self-test cases), with rdc-usb-core's `src/include`, `src/common` and `src/uhci` as at `259f46bb0704986709d64923d87b3ba903085bc5` (built once against a checkout at `1fc980587c71db9e089e633151b55733bdcb27f8` and once at `8ab4bcadebf5450c28b2b1c019da0f3b7920096d`, whose folders are that commit's: the same image); Open Watcom 2 and NASM 3.02 as `docs/build-and-test.md` names them; the Windows 98 SE DDK's `VMM.INC`, `VTD.INC` and `CONFIGMG.INC` for the service numbers.

| File | Bytes | SHA-256 |
|---|---|---|
| `out\vxd\x86\RDCUHCD.VXD` | 37,633 | `cf1b9dc5556c070ec89d3144ed808991ea9dd3108fda1088bb2e2c82a552d747` |
| `out\vxd\x86\RDCUHCD.INF` | | `c285b91a0f6c578423dbe591a1fffa04555c3366fb78fc18a4730a1d373238a0` |

The guests: QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, `qemu-system-x86_64 -machine pc`, standard VGA, no network, the disk a qcow2 overlay on IDE 0 master, the medium (QEMU's `vvfat` over a folder, guest writes discarded) on IDE 0 slave, `-device piix3-usb-uhci` (two root ports), `isa-debugcon` on port `E9h` to a file, `-action reboot=shutdown`. 98 SE: `-cpu pentium3 -m 256`, its CD on IDE 1 master; 95: `-cpu pentium -m 32 -icount shift=2`. The keyboard `usb-kbd`, the stick `usb-storage` (a 1.5 MB FAT16 image), the hub `usb-hub`, each plugged over QMP after Windows had started. The scripts and every step are in `tests/guests/rdcu-vxd/` (its `README.md`); the exact command line of each start was kept with the run.

| Image | What it holds, as read | SHA-256 |
|---|---|---|
| 98 SE: the image of `docs/testing/rdcuxhci-first-reading-9x.md` (xHCI98's `vm/t26/win98-clean.qcow2`) | Windows 98 4.10.2222 A; NUSB 3.3; no `UHCD.SYS`, no `USBD.SYS` (that record) | `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee` |
| 95 OSR2: a Windows 95 OSR2 (4.00.1111) image installed for the RDC repositories (raw, 523,837,440 bytes), its README written later in the reading (Setup by batch file, the PCI bus added by hand, no USB controller while installing) | Windows 95 OSR2, VMM 4.00 by the VxD's log; no USB driver (the controller offered to the wizard as "PCI Universal Serial Bus") | `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50` |
| 95 OSR2 with the USB supplement: the same image with the OSR 2.1 USB supplement (`win95-osr2.1-usbsupp.exe`) installed with no USB controller present, as the folder's README states | At its first start with the UHCI, Windows found "Unknown Device" and then "USB Root Hub" and installed them with no question (the supplement's drivers); VMM 4.03 by the VxD's log | `f67ec1f5c4822c8a8a3866ff3a40e1d545515c5bf33bc2e4c21eec24804a62e6` |

## The table

Single readings. "b1" and so on are the cold starts after the install start, in order.

| Check | 98 SE | 95 OSR2 |
|---|---|---|
| R2. INF's `DefaultInstall` from the medium (`RDVXD.BAT`) | `RDCUHCD.VXD` (37,633 bytes) in `C:\WINDOWS\SYSTEM`; `StaticVxD="rdcuhcd.vxd"`, `Start=hex:00` under `Services\VxD\RDCUHCD`; the six `RdcUsb` values as four-byte binary under `Services\RdcUsb`, at their defaults; no restart asked | The same |
| R3. Load (b1) | `VMM 4.0a`; one PCI devnode of class `0C0300`, `PCI\VEN_8086&DEV_7020&SUBSYS_11001AF4&REV_01\BUS_00&DEV_03&FUNC_00`, status `08000620`, problem 1, no `Driver` value: "may be taken"; 52 devnodes read, none left alone; the pool of 128 pages at physical `0FE95000h` (b2: `0FE94000h`), the six settings read from the registry, `RdcUsbDisableControllers` answered 14; `found UHCI at 00:03.0 (8086:7020) irq 10 io 0000c000`, `uhci: 2 ports`; the desktop reached | `VMM 4.00`; the devnode `PCI\VEN_8086&DEV_7020\BUS_00&DEV_03&FUNC_00`, status `00000620`, problem 1, no `Driver` value: "may be taken"; 32 devnodes; pool at physical `01F60000h`; the rest as on 98 SE |
| R4. Root ports (b1) | Keyboard `0627:0001` on port 1 and stick `46f4:0001` on port 2, full speed: device, configuration, interface (`03/01/01`; `08/06/50`) and endpoint descriptors logged; the stick unplugged: "device 1: gone" | The same |
| R4. Behind a hub (b2) | Hub `0409:55aa` (8 ports) on port 1, the keyboard and the stick on its ports 1 and 2, each enumerated; the stick unplugged: gone | Not read |
| Wizard cancelled | Not read with this image (b3 was shut down by a stray power-button press of the host's script about 3 s after the load, so no device was plugged and no wizard cancelled). Read with a build of the same sources made by hand before the build script existed (37,633 bytes, SHA-256 `980d75f12226c2079d11023815654b8b4c4949c04c2ecac2c6c792cc5b7bbc1d`; the bytes differ from the image above in the link's paths): on two starts, no `controller error` line while the wizard was open, 1,136 lines within 15 s of cancelling it, about one a millisecond until `System_Exit` | b2: no `controller error` line before the cancel, 1,587 within 30 s after it, 3,194 by `System_Exit`; b1 the same (its wizard cancelled by an Escape meant for another window): 2,730 lines |
| R6. Shut down | b1, b2: `System_Exit: the worker between passes; the controllers stopped`, the devices detached, QEMU ended (power button); b3 the same, with no device | b1, b2: the same, QEMU ended (Start, Shut Down) |
| R6. Next cold start | b2 and b3 loaded it again | b2 loaded it again |
| Figures (b1) | 7,556 events; longest gap between events 33 ms; longest work stretch 11.9 ms; 30 parks; heap peak 10,256 of 65,536 bytes; 13 of 112 DMA pages; work stack bottom not written; 1 wait off the work stack (at `System_Exit`) | 25,782 events; longest gap 37 ms; longest work stretch 7.2 ms; 26 parks; the same heap and pages; stack bottom not written |

## R5: OSR2 with the USB supplement

Install start: Windows installed its own driver on the controller (above), the INF installed the VxD as on OSR2. Next cold start (b1), the log:

```
usbnt: vxd: RDCUHCD (draft, first image: UHCI on the interim seam, polling only), VMM 4.03
usbnt: vxd: controllers: 00:03.0 class 0c0300, devnode PCI\VEN_8086&DEV_7020\BUS_00&DEV_03&FUNC_00, status 00886ace problem 0, driver USB\0000: left alone
usbnt: vxd: controllers: 33 devnodes read, 1 PCI functions left alone
vxd: worker: UsbInit found no controller to start
```

The keyboard and the stick plugged on the root ports: Windows' wizard for an "Unknown Device" (its own stack's enumeration); no device line in the VxD's log, no `controller error`. Shut down from the Start menu: `System_Exit: the worker ended; the controllers stopped` (there was none to stop), QEMU ended. The time-out went on scheduling events with no worker to run (7,693 events): harmless, and a later step stops it.

## Not read

- **R5 on 98 SE** (Windows 98's own `UHCD.SYS` holding the controller): the 98 SE image has none. On 95 it was read once, on OSR2 with the supplement (above); with a device the supplement serves (none: it has no HID or storage class driver) it was not read. The OSR2 image with WINUSB 1.2 installed (`osr2u`, the folder's README) was started once by mistake and stopped at its wizard; nothing of it is a reading of this VxD.
- **Windows 95 first release and OSR 2.5** (an `osr25` image appeared during the reading and was not read).
- **Interrupts**, which the first image does not use; **OHCI, EHCI, xHCI**, which it does not carry.
- **Any use of the devices**: the image binds no class driver.
- **A real machine.**
