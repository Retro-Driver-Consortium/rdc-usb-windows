# rdcuehci.sys, the first image: build, checks and the first reading on Windows ME

The first image of `rdcuehci.sys` (design record 0015; roadmap task 24.4), host controllers only: built, checked, and read on Windows ME in QEMU on `ich9-usb-ehci1` with its three UHCI companions and on `usb-ehci` alone. Every reading here is an emulator reading, in QEMU, under TCG, and each is single.

## Answer

**On Windows ME the INF installed, the driver loaded, took the controller and started it, on both controller models.** The Add New Hardware wizard, pointed at the driver's folder, found "USB 2.0 Enhanced Host Controller (RDC)" in `RDCUEHCI.INF` and installed it; after the restart Windows asked for, the driver's log showed the controller found by the core's discovery alone (00:1d.7, 8086:293a on the ICH9 set; 00:07.0, 8086:24cd for `usb-ehci`), its companion count read from `HCSPARAMS` (3 and 0), and the controller started with 6 ports. The root hub's devnode, `USB\RDCUEHCI_ROOT_HUB`, was bound to the driver again with no wizard, problem 0.

- **High-speed stick:** `usb-storage` on root port 3 enumerated by the core at high speed on both models ("device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1"), then logged as having no driver in this build, as the first image is meant to.
- **Full-speed keyboard and mouse on the ICH9 set:** `usb-kbd` and `usb-mouse` made full-speed only (`usb_version=1`) on root ports 1 and 2 were handed to the companions and ran on ME's own `uhcd.sys` and HID drivers: a token typed with the USB keyboard alone reached COM1 three times (before the controller's disable, while it was disabled, after its enable), QEMU reported the USB mouse as the active mouse, and the configuration manager gave their USB and HID devnodes problem 0.
- **Stop and start:** the controller disabled and enabled through the configuration manager on both models: the driver's stop ran, the core detached the stick and halted the controller, and the enable started it again and enumerated the stick again. The keyboard kept working throughout on the ICH9 set.
- **The BIOS handoff:** QEMU's EHCI controllers carry no legacy support capability, so the core's handoff (`EhciHandoff`) found nothing to do and logged nothing; it is not read here (a machine whose firmware owns the controller reads it, task 24.9).

What a maintainer may want to see:

1. **QEMU's HID devices attach at high speed to an EHCI port unless made full-speed only.** `usb-kbd` plugged as it is attached at 480 Mb/s and was enumerated by the core, not handed to a companion; `usb_version=1` makes it a full-speed device, which was handed over. A full-speed device on `usb-ehci` alone is refused by QEMU itself ("speed mismatch trying to attach usb device ... (full speed) to bus ... (high speed)"), so a full-speed device on an EHCI with no companions (logged and not served, record 0015, section 4) cannot be read on QEMU.
2. **Windows ME moved the register window at the enable.** The controller's memory resource was `FEBF1000` at the boot and `10010000` after the disable and enable, on both models; the driver read the new one from the start's resource and the core found the controller there.
3. **One start of the `usb-ehci` guest did not reach the disable.** Keys were typed while ME was still busy after the logon, and the screen was left black in text mode with nothing new in the driver's log; QEMU was stopped by hand, the next start came up in safe mode (where the driver does not load), and after a shut down the start after that ran the disable and enable as above. What the keys reached is not established; the driver's log has no line of the stop in that start.

## What was read

The build: this repository at commit `f62e142` (`wt/ehci1`), built in its own worktree with `scripts\build-ehci.ps1 -CoreDir <rdc-usb-core> -Ddk <Windows 2000 DDK>`, the core a detached worktree of rdc-usb-core at `ff006f817e1d980ae860318822c56687e2487492`, the commit `src\wdm\ehci\core.commit` names, with no change in it; the Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them. The guests read the qemu flavour of that build. The commit after it (`23225a6`) changes only the order the settings are read in (question 173's answer), and the images were built again from it:

| File | SHA-256 |
|---|---|
| `out\ehci\x86\qemu\rdcuehci.sys` read in the guests (`f62e142`, 76,030 bytes) | `803d9f10620709d238ceee0076c94dd41ba59cd233c90c93a78586dccb0a4351` |
| `out\ehci\x86\qemu\rdcuehci.sys` at `23225a6` (76,030 bytes, not read in a guest) | `77c9d5ff7d4f255ac632d05ab9a1c223b41b5ca1b5bc5655c069c85a6236393c` |
| `out\ehci\x86\release\rdcuehci.sys` at `23225a6` (75,772 bytes, not read in a guest) | `c8252c3f42bb0a01296af2f7d4f36d7e80e3e96622c2ed5ca96dd1ba5da7c2d4` |
| `rdcuehci.inf` as staged (`DriverVer=...,0.1.0.0`) | `c070b20742bef4d4a618610a34e34b4d9185e49d4e1b4198574087057dfefdcf` |

The checks, at `23225a6`: both flavours built with 0 compiler or linker warnings; the INF's line rules held (the `NTx86.6.0` models section present and empty, `PCI\CC_0C0320` the one PCI id); `check-imports.ps1` passed for both flavours (release 43 imports, qemu 45, each in `rdcuehci.sys-x86.allow`, every row registered by Windows 98 first edition per `gap-analysis/wdm9x.csv` and exported by Windows 2000's first release, read from its `NTOSKRNL.EXE` and `HAL.DLL`); `check-settings.ps1` passed (129 settings), after two changes to the check itself, both in this branch: an empty models section is read as no way of installing, and `src/wdm/ehci`'s core headers are read from the core's `src/include` as `src/nt`'s are; `check-text.ps1` passed; `tests/run-host-tests.ps1` passed, `test_ehci` with 319 checks and 0 failures, every other suite as before; the checks' self-tests (`tests/test-checks.ps1`) passed, all 171 cases. The full build (`build-all.cmd`) was not run.

The guests: QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu; the build names its commit only abbreviated, `e470268ff4`, and the full commit could not be looked up from this host), TCG, by `tests/guests/rdcu-9x/vm9x.py` with its new `--controller` option: `-machine pc -cpu pentium3 -m 256`, standard VGA, no network, a qcow2 overlay on IDE 0 master, the medium (`vvfat`, writes discarded) on IDE 0 slave, `isa-debugcon` on port E9h; the controller `ich9-usb-ehci1` at 00:1d.7 with `ich9-usb-uhci1` to `3` at 00:1d.0 to .2 as its companions (`masterbus`, first ports 0, 2 and 4), or `usb-ehci` at 00:07.0 alone. The image: xHCI98's `vm/t37me/winme-stock-base.qcow2` (Windows ME 4.90.3000, its own USB stack, no EHCI driver; SHA-256 `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` as `rdcuxhci-first-reading-9x.md` gives it), only read, through a new overlay for each controller model, both deleted after.

The steps, each guest: the first start installed the companions' and other new hardware ME found and asked for a restart; the second raised the Add New Hardware wizard for "PCI Universal Serial Bus", answered as `tests/guests/rdcu-9x/README.md` gives it for ME (`D:\RDCU`), which found the INF and installed it and asked for a restart; the third start loaded the driver. Then, ICH9 set: the stick plugged on port 3; the keyboard (first as QEMU makes it, then full-speed only) on port 1 and the full-speed mouse on port 2; the keyboard token; QEMU's `info mice`; `RDSNAP.BAT` (the configuration manager's devnodes and the USB class's driver keys, to COM1); `E0CM.EXE disable` and `enable` on `PCI\VEN_8086&DEV_293A`, the keyboard token after each. `usb-ehci`: the stick on port 3, the full-speed keyboard refused by QEMU, `E0CM.EXE disable` and `enable` on `PCI\VEN_8086&DEV_24CD`.

The driver's log on the ICH9 set, its third start, as written to port E9h (the lines carry the core's prefix):

```
usbnt: rdcuehci.sys loaded: EHCI host controllers only (first image, design record 0015)
usbnt: controller start: registers at febf1000, 4096 bytes
usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem febf1000
usbnt: ehci: 6 ports, 3 companion controller(s)
usbnt: discovery over 1 started controller(s): 0; host controllers only, no device is served to Windows in this build
usbnt: 00:1d.7 (8086:293a): started, 6 ports
usbnt: device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB HARDDRIVE
usbnt: device 0: no driver for this device (no class driver in this build)
usbnt: device 1: 0627:0001 class 00, high speed, EHCI port 1 depth 0, addr 2
usbnt: device 1: QEMU QEMU USB Keyboard
usbnt: device 1: no driver for this device (no class driver in this build)
usbnt: device 1: removed
usbnt: controller stop: registers at febf1000
usbnt: device 0: removed
usbnt: no EHCI controller started: the core is stopped
usbnt: controller start: registers at 10010000, 4096 bytes
usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem 10010000
usbnt: ehci: 6 ports, 3 companion controller(s)
usbnt: discovery over 1 started controller(s): 0; host controllers only, no device is served to Windows in this build
usbnt: 00:1d.7 (8086:293a): started, 6 ports
usbnt: device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB HARDDRIVE
usbnt: device 0: no driver for this device (no class driver in this build)
```

Device 1 is the keyboard as QEMU first made it (high speed), unplugged before the full-speed keyboard and mouse were plugged; the full-speed devices leave no line, since the core hands them to the companion before any enumeration.

The configuration manager's devnodes on the ICH9 set with the driver serving (`RDSNAP.BAT`), each with problem 0: the four PCI functions 8086:2934, 2935, 2936 and 293A; the three companions' `USB\ROOT_HUB`; `USB\RDCUEHCI_ROOT_HUB`; the keyboard's and the mouse's `USB\VID_0627&PID_0001` and their `HID` children. The EHCI's driver key holds `NTMPDriver` `rdcuehci.sys` and the four settings at their defaults (`RdcUsbDebugLevel` 2, `RdcUsbVendorConfig` 1, `RdcUsbDisableControllers` 0, `RdcUsbUsb3Hubs` 1); the companions' `uhcd.sys`; the root hub's "USB 2.0 Root Hub (RDC)".

The `usb-ehci` guest's log showed the same lines for its controller (00:07.0, 8086:24cd, irq 10, "0 companion controller(s)"), the stick at high speed, and the stop and the start at `10010000`.

## Since: the review's fixes, read again

An independent review of `ed484be` agreed with questions 187 to 189 and asked for five fixes, all made in the next commit on `wt/ehci1`:

1. **The worker joined on its handle.** `DriverEntry` keeps the handle `PsCreateSystemThread` gives and the unload waits on it (`ZwWaitForSingleObject`, then `ZwClose`); no reference is taken that could fail and leave the worker running unjoined. The imports change by that: `ObReferenceObjectByHandle` and `ObfDereferenceObject` go, `ZwWaitForSingleObject` comes (registered by `ntkern.vxd` on 98 first edition; in the Windows 2000 DDK's `ntoskrnl.lib` and NT 4.0 SP1's export table, not read again from 2000's first release).
2. **A stopping controller stays reachable until its fence.** The table of reachable controllers (`rdcu_ehci_pure.c`) marks a stopping controller's row leaving, not free: its configuration space is not kept from the core while the core stops it, ends its transfers and fences its DMA (`UsbShutdown`, `UsbReleaseController`, `OsPciBusMasterOff`), so the fence reads the real Command register; only then is the row swept out and the controller hidden, and discovery runs over the rest (`RdcuEhciRestart`). `test_ehci` holds the order through the restart's callbacks: at the stop the leaving controller is reachable, at the discovery it is hidden, and no discovery runs when none is left.
3. **The SMBus function of the AMD async park fix.** rdc-usb-core's `EhciSmbusRev` (at `ff006f8`) scans for 1002:4385 to decide whether a 1002:4396 needs the fix; the host now answers that one function's identity, revision and header type as they are, every other byte FFh, and no write reaches it (`RdcuEhciQuirkRead`; question 190 proposes a host service in the core). Its class is SMBus, so discovery still takes nothing but EHCI. No guest has that function; the read is held by `test_ehci` alone.
4. Design record 0015's status says of XP's first release only what F12 read, and names XP SP3's text-mode Setup, which loads `usbehci`.
5. QEMU is named by its repository and version, above.

The checks at that commit: both flavours built with 0 warnings (release 76,428 bytes, SHA-256 `d2400d1a41c2577df449b3b5fdf0f1cecabfc1267c9fcc33ab9e38181bf430d2`; qemu 76,718 bytes, `9b3886f351af40ea7b42308a55b34971858a21c5eb81aba23c00c17b669bc7d8`); `check-imports.ps1` passed for both images (release 42 imports, qemu 44); `check-text.ps1` passed; `tests/run-host-tests.ps1` passed, `test_ehci` with 344 checks and 0 failures, every other suite as before; `tests/test-checks.ps1` passed, all 171 cases.

The ME reading on the ICH9 set again, with that qemu image, on a new overlay of the same image, deleted after, as above: the INF installed through the wizard and the driver started the controller after the restart (6 ports, 3 companions); the stick was enumerated at high speed; the full-speed keyboard's tokens reached COM1 before the disable, while the controller was disabled and after its enable (3 of 3), and QEMU reported the USB mouse active before and after; the disable logged "controller stop" and the stick's removal, the enable a start at `10010000` and the stick again. The driver's log is the same as the first reading's but for the keyboard first plugged at high speed, which this reading left out. `usb-ehci` alone was not read again. Emulator reading, single.

## Not read

- Windows 98 SE with no EHCI stack and Windows 2000 SP3 (record 0015, section 9.2: not yet installed), and XP's first release (not yet obtained).
- The release flavour in a guest.
- A device on a companion before the driver's first start, unplugged and plugged back at that start (question 169), and the two start orders (task 24.6).
- The BIOS handoff on a controller the firmware owns (a machine, task 24.9).
- Device Manager's own pages and Remove; the unload.
