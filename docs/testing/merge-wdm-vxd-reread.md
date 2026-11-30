# rdcuxhci.sys and RDCUHCD.VXD after the merges: Windows 98 SE, Windows 7 x64, Windows 95 OSR2

Code removed: the Windows 95 host covered by this record, `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read of the images `dev` builds after the merges of `wt/move-1`, `wt/nt-2` and `wt/vxd` and the core pins' move to rdc-usb-core `3daf9d1ba44433c23dd98f124872a3025c5aeb5d` (that core's merges of `wt/irq`, record 0012, and `wt/move-1`): the test build (`qemu` flavour) of `rdcuxhci.sys` on Windows 98 SE and Windows 7 SP1 x64, and `RDCUHCD.VXD` on Windows 98 SE, Windows 95 OSR2, and OSR2 with the OSR 2.1 USB supplement. **Every reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each was read once (single readings). Nothing here was read on a real machine.

## Answer

- **`rdcuxhci.sys` on Windows 98 SE:** installed from its INF, loaded after the restart, controller and root hub problem 0; a USB keyboard, mouse and High-Speed stick served; the stick written and read and the file read back on the host equal to its source; the test build's trace held no error.
- **`rdcuxhci.sys` on Windows 7 x64:** the whole unattended reading of `tests/guests/rdcu-nt/run_rdcu.py` (profile `764`) passed every phase: install, controller and root hub started, keyboard, mouse, tablet, a stick at SuperSpeed and, after the restart, at High Speed, both read back equal on the host, the restart, the uninstall.
- **`RDCUHCD.VXD` on 98 SE and 95 OSR2:** installed, loaded, the UHCI found and started, a keyboard and a stick on the root ports and behind a hub enumerated, the stick's unplug seen; shut down with `System_Exit` logged (95 OSR2's second start excepted, below).
- **A controller Windows serves is simply not found.** On OSR2 with the supplement the VxD logged the controller "left alone" (its devnode's `Driver` value `USB\0000`, problem 0), discovery found no controller ("UsbInit found no controller to start"), and no "removed", "gone" or "controller error" line was written; Windows' own stack went on serving the controller (its wizard for an "Unknown Device" when the keyboard was plugged in).
- **What changed against the first reading** (`rdcuhcd-first-image.md`): when Windows' wizard for a controller with no driver is cancelled, its registers read all ones, and where the first image logged `uhci: controller error ffff` about once a millisecond until `System_Exit` (1,136 to 3,194 lines), this image logs `uhci: controller gone (status ffff)` once and the devices still enumerated are removed (rdc-usb-core record 0012: a controller that reads all ones marked removed). Read on 98 SE and 95 OSR2, one start each. No `controller error` line in any start.
- **The xHCI placeholder:** `RdcUsbDisableControllers` answered 14 (OHCI, EHCI and xHCI left alone) in every start; the guests have no xHCI controller, so the placeholder `XhciOps` is linked and never reached.

## The images

| File | Bytes | SHA-256 |
|---|---|---|
| `out\wdm\x86\qemu\rdcuxhci.sys` | 534,974 | `04912073872a07310274a6ea0408b10766d4af54f133c70b4acb2d8bc52742e5` |
| `out\wdm\x86\qemu\rdcuxhci.inf` (the 98 SE medium) | 47,981 | `c6074ca7870a507adfe65d6632299ff7d2cc81062b2629b573f9ad4e1e479221` |
| `out\wdm\amd64\qemu\rdcuxhci.sys` as built | | `fc9912465ebd1262a6373527b7a81614183cba4c7d8b2892eb21f03a9168883d` |
| the same, as signed in the package | 992,696 | `df01261aaed7b6dd6d2bc7bfdb21572329b431559080a6f62b344d9453ff1c70` |
| the amd64 package's `rdcuxhci.inf` and `rdcuxhci.cat` | 11,869; 2,240 | `fd19042a12c7ae8de947052cfa21a6c997f10f4a330a62de8644d788831cda30`; `fc1a6ccb56f074aa6e8674bad8a04486d5b15aa0607b63dbb2979983ffb33692` |
| `out\vxd\x86\RDCUHCD.VXD` | 37,717 | `f1b3ef6df2b1bb86a62ab7cd7b709d29bf597c9bf6ead273c95a6474546dc468` |
| `out\vxd\x86\RDCUHCD.INF` | | `c285b91a0f6c578423dbe591a1fffa04555c3366fb78fc18a4730a1d373238a0` |

Built by `scripts\build.ps1` at `dev`'s head of the merges (BUILD PASSED). The images were copied out of `out\` into the reading folders and read there. The amd64 package was made by `tests/guests/rdcu-nt/make-package.ps1`, which signs the amd64 image and both catalogs with a throwaway self-signed certificate made in the current user's store and deletes it with its key at once (none of its kind was left in the store afterwards); `RDCUDEV.EXE` by `build-rdcudev.cmd`.

Each guest ran on a qcow2 overlay of its base; the bases were only read: for 98 SE the image `rdcuxhci-first-reading-9x.md` and `rdcuhcd-first-image.md` read (xHCI98's `vm/t26/win98-clean.qcow2`, Windows 98 4.10.2222 A with NUSB 3.3); for 7 x64 xHCI98's `vm/t28pre/win7-x64-base.qcow2`; for Windows 95 the `osr2` and `osr2s` images of `rdcuhcd-first-image.md` (SHA-256 there).

## rdcuxhci.sys on Windows 98 SE

The machine of `tests/guests/rdcu-9x/README.md` (`-machine pc -cpu pentium3 -m 256`, `qemu-xhci` with four USB 2.0 ports and no SuperSpeed port), its CD attached read-only; driven by hand step by step as that README says, each screen read from its screendump.

| Item | Read |
|---|---|
| Install | The Add New Hardware wizard for "PCI Universal Serial Bus" found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys` and took it from `E:\WIN98`; it asked for a restart, answered Yes (a cold start, `-action reboot=shutdown`) |
| The driver loads | `SYSTEM32\DRIVERS\RDCUXHCI.SYS` 534,974 bytes; the configuration manager's devnodes of the controller (`PCI\VEN_1B36&DEV_000D`) and of the root hub (`USB\RDCUXHCI_ROOT_HUB`), both `NTMPDriver` `rdcuxhci.sys`, problem 0 |
| Keyboard | The HID wizard (with the CD); the token typed through the USB keyboard alone arrived on COM1 (`K482915`) |
| Mouse | The HID wizard again; QEMU's `info mice` named the USB mouse as the active pointer; the pointer moved under it |
| Stick at High Speed | The storage wizard (`USBSTOR.INF`); drive F:; a 1 MiB file written and compared with `fc /b`, and the stick's own file compared: both PASS; after the shut down, read back on the host: `RAND1.BIN` equal to the source (SHA-256 `a68fabe1e895335c9d7caa746f3e858886d1e356263bb149b72053847fd3348f`) |
| Shut down | `SHExitWindowsEx 1`; QEMU ended by Windows' own power-off |
| The test build's trace (port 0xE9) | 0 lines at the install's start, 457 over the start after it, all prefixed `rdcuxhci: `; the 20 that name a failure or a refusal are counters at zero; no error line |

## rdcuxhci.sys on Windows 7 SP1 x64

`run_rdcu.py --guest 764` (`-machine pc -cpu qemu64 -smp 2 -m 2048`, `qemu-xhci` with four USB 2.0 and four USB 3 ports, none USB 3 at the restart's start), in test-signing mode set at the set-up start; the phases ran unattended, 1,839 s, and ended at the last.

| Item | Read |
|---|---|
| Set-up | `certutil` Root and TrustedPublisher exit 0; `bcdedit /set testsigning on` exit 0 |
| Install | `rdcudev update` exit 0 |
| After a cold start | Controller "USB 3 Controller (RDC)" and root hub "USB 3 Root Hub (RDC)" problem 0 (started), provider "Retro Driver Consortium"; service `rdcuxhci` running (state 4), start 3 |
| Keyboard | The token through the USB keyboard alone arrived (`K225219`, after 90 s) |
| Mouse, tablet | `info mice` named the USB mouse, then the tablet, as the active pointer; 288 pixels of the screen changed where each moved |
| Stick at SuperSpeed | Drive D: after 10 s; write and read PASS |
| Restart | The controller and root hub started again, the service running |
| Stick at High Speed (no USB 3 ports) | Drive D: after 5 s; write and read PASS; flushed before its unplug |
| Read back on the host | `RAND1.BIN` (SuperSpeed) and `RAND2.BIN` (High Speed) equal to the source (`de7dd63c37cdd4e20b4d029c14d8a75c00a0bbd50120b2441e9e22e1906db633`) |
| Uninstall (`remove`) | `rdcudev uninstall` exit 0; the controller then "Universal Serial Bus (USB) Controller", problem 28 (7 has no driver of its own for it); after the clean-up the service `rdcuxhci` is gone (error 1060) |
| The test build's trace | 234, 629 and 419 lines over the three starts with the driver, all the driver's; every line that names a refusal or a failure is a counter at zero |

The run's six QEMU processes (`pids.txt`) were gone afterwards.

## RDCUHCD.VXD

`tests/guests/rdcu-vxd/vmvxd.py`, the machines of `rdcuhcd-first-image.md`: 98 SE `-cpu pentium3 -m 256`; 95 `-cpu pentium -m 32 -icount shift=2`; `piix3-usb-uhci` (two root ports), `isa-debugcon` on port 0xE9. Install start `i1` (on OSR2 with the supplement `i2`, below), then cold starts `b1` and `b2`.

| Check | 98 SE | 95 OSR2 | 95 OSR2 with the USB supplement |
|---|---|---|---|
| Install (`RDVXD.BAT`) | `RDCUHCD.VXD` 37,717 bytes in `C:\WINDOWS\SYSTEM`; `StaticVxD="rdcuhcd.vxd"`, `Start=hex:00`; the six `RdcUsb` values as four-byte binary under `Services\RdcUsb`, at their defaults | The same | The same, at `i2`: at `i1` Windows was still installing its own drivers for the controller (the supplement's) and the install's keys went elsewhere; nothing of the VxD's was installed then |
| Load (b1) | `VMM 4.0a`; the PIIX3 UHCI's devnode, problem 1, no `Driver` value: "may be taken"; 52 devnodes, none left alone; `RdcUsbDisableControllers` answered 14; `found UHCI at 00:03.0 (8086:7020) irq 10 io 0000c000` | `VMM 4.00`; the same devnode, problem 1, "may be taken"; 32 devnodes; the rest as 98 SE | `VMM 4.03`; the devnode status `00886ace`, problem 0, driver `USB\0000`: "left alone"; 33 devnodes, 1 PCI function left alone; "UsbInit found no controller to start" |
| Root ports (b1) | Keyboard `0627:0001` on port 1, stick `46f4:0001` on port 2, full speed, enumerated; the stick unplugged: "device 1: removed", "gone" | The same | The keyboard and the stick plugged: Windows' wizard for an "Unknown Device" (its own stack); no device line in the VxD's log, no `removed`, `gone` or `controller error` line |
| Wizard cancelled (b1) | One line `uhci: controller gone (status ffff)`, then the keyboard removed and gone; 0 `controller error` lines; shut down normally | The same | Not applicable: Windows has a driver on the controller |
| Behind a hub (b2) | Hub `0409:55aa` on port 1, the keyboard and the stick behind it, enumerated; the stick unplugged: gone | The same | Not read |
| Shut down | b1, b2: `System_Exit: the worker between passes; the controllers stopped`, the devices detached, QEMU ended (power button) | b1: the same, QEMU ended (Start, Shut Down). b2: not read: with the controller's wizard left open the host's Start, Shut Down keys landed in it; QEMU ended by its process id | b1: `System_Exit: the worker ended; the controllers stopped` (none to stop), QEMU ended |
| Next cold start | b2 loaded it again | b2 loaded it again | Not read |
| Figures at `System_Exit` | b1: 68,856 events, longest gap 751 ms, longest work stretch 13.0 ms, 27 parks, heap peak 10,256 bytes, 13 of 112 DMA pages; b2: 73,890 events, longest gap 51 ms, longest work stretch 14.2 ms, 236 parks, 4 inline-stall breaches, heap peak 13,504, 18 pages | b1: 55,021 events, longest gap 25 ms, longest work stretch 7.2 ms, 26 parks, heap peak 10,256, 13 pages | 57,553 events with no worker to run, as in the first reading |

Every start: no interrupt found off at event time (0 of the first 1,000 events); work stack bottom not written. The 751 ms gap of 98 SE's b1 came while two other guests and a Windows 7 guest ran on the same host; the other starts' longest gaps were 24 to 51 ms.

Every QEMU these readings started ended by Windows' power-off or, in the one case above, by its process id; no other QEMU process was touched.

## Not read

- The release flavour of either driver on a guest; a repeat of any reading; the other systems of either driver.
- On 98 SE, `rdcuxhci.sys` with a stick at SuperSpeed, a restart after the devices, and the removal.
- On OSR2 with the supplement, a second start, and a device the supplement serves (it has no HID or storage class driver).
- An xHCI controller under the VxD (the placeholder is linked, not reached); interrupts; OHCI and EHCI.
- Windows 95 first release and OSR 2.5.
- A real machine.
