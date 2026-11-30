# E0: xHCI98 3.6.0.0 on the Phase 2 guests

Reading E0 of design record 0001 (section 10.3): xHCI98 3.6.0.0's own release on the Phase 2 guests, the baseline this project's driver is later compared with (E5). The items read are Phase 2's exit (`roadmap.md`): the controller's start, a HID keyboard and mouse, a Bulk-Only stick and a composite audio device on a root port, and Device Manager's disable, enable, remove and rescan leaving them working.

**Every reading here is an emulator reading, in QEMU, and each is single**: one run per guest, nothing repeated. Nothing here was read on a real machine. Where a step was not taken as Device Manager takes it, this record says what was taken instead.

## Summary

| Item | 98 SE (NUSB) | ME | 2000 SP4 | XP SP3 | Vista SP2 | 7 SP1 |
|---|---|---|---|---|---|---|
| Controller starts | Read working | Read working | Read working | Read working | Read working | Read working |
| Keyboard | Read working | Read working | Read working | Read working | Read working | Read working |
| Mouse | Read failing: its class install asked for a Windows 98 SE file not on the image; QEMU showed the PS/2 mouse active, not the USB one | Read working | Read working | Read working | Read working | Read working |
| Stick, written and read, hash compared | Read working | Read working | Read working | Read working | Read working | Read working |
| Composite audio device and its function | Read failing: the composite device started, its audio function problem 1 after its Windows 98 SE files were skipped | Read working | Read working | Read working | Read working | Read working |
| Disable | Read working | Read working | Read failing: refused while the keyboard and mouse were attached; accepted once they were unplugged | Read failing: as 2000 | Read failing: as 2000 | Read failing: as 2000 |
| Enable, the devices after it | Read failing: keyboard and mouse back, the stick not within 360 s | Read working | Read working | Read working | Read working | Read working |
| Remove | Read working | Read working | Read working | Read working | Read working | Read working |
| Scan, the devices after it | Read failing: the controller not back in the tree while dialogs asking for Windows 98 SE files stood open | Read working | Read working | Read working | Read failing: the driver installed again, Windows asked for a restart, the controller problem 1 and no device back until then; after a restart not read | Read failing: as Vista (the controller needing a restart by its devnode status; the question itself not seen) |

"Read working" means every reading listed for that item under "What was read" was seen; "read failing" names what was seen instead; "not read" says why. Systems not read at all are under "Not read".

## What was run

**The package.** xHCI98's release folder `releases/3.6.0.0` of the xHCI98 repository at commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5` (xHCI98 3.6.0.0), copied whole onto the guest's medium as `PKG`. Files of it, by SHA-256:

| File | SHA-256 |
|---|---|
| `98-me/xhci98.sys`, `nt-x86/xhci98.sys` (the same image) | `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f` |
| `nt-x86/xhcihlpr.sys` | `6a2a9e311c6cac9549dab10032d5679c25390d0c03859e7a8138115499a9d2dd` |
| `tools/xhciinst/XHCIINST.EXE` | `fabf145f17343f0b8a6a3f44e07c6b66001ff800adade690ff3f784fa3fc095b` |
| `tools/xhcitr/XHCITR.EXE` | `40087aae05cafce862e33e7b83eed84a155ccefedc3278a6524e168bc2b3697f` |
| `INSTALL.BAT` | `2883f6a500377cb20829df64edc8a772830741b6d1ea6c7e06eb07698e98d207` |

It was installed in the guest by `INSTALL.BAT /console /yes /nopause /log C:\E0\INSTALL.LOG`, the package's unattended console install, from the medium. On every guest XHCITR's report after the install said `Driver version: 3.6.0.0 running; the installed file is the same.` and `Build: release`.

**The scripts.** `tests/guests/` of this repository as it stands beside this record: `run_e0.py` (the run), `evaluate_e0.py` (the items above, from a run's folder), `qemuguest.py`, `screens.py`, and the guest's scripts in `tests/guests/guest/`. `tests/guests/README.md` says what a run does, step by step. Changes made to them while the runs went, none on a path a run took differently: the Vista run typed its set-up line before a pause after each shifted character was added to the host's typing; the ME, Vista and 7 runs ran before the answers to a 98 SE or ME message box alternated the phase's answer with Enter (the ME run answered its two boxes as the later code does; Vista and 7 meet none), and Vista and 7 before the Found New Hardware walker of 2000 and XP checked the wizard's title bar (they use neither); after all runs, the wording of one host log line (2000's box with a teal picture) and two unused entries of `run_e0.py`'s profiles. The reading of the items (`evaluate_e0.py`) was settled after the runs and read every run's folder as it stands.

**`E0CM.EXE`**, the device tool of the disable, enable, remove and scan (`tests/guests/guest/e0cm.c`), built by `tests/guests/build-e0cm.cmd` with MSVC 6.0 (`cl` 12.00.8804); the image the runs used has SHA-256 `0e0ec2eae514523fbde29afee3bcc3a089a1e42b4433f61ee4b21229e7babd7c`. A build of the same source differs from it only in the link time stamp (two bytes of the PE header).

**How a run goes** (`tests/guests/README.md`): an overlay of the guest image; a set-up start that puts a poller on the disk; then one phase per cold start, the guest's scripts reporting on COM1: phase 1 lists what the package finds and installs it; phase 2 reads the controller, plugs the four devices one at a time and reads each, then disables, enables, removes and scans for the controller and reads the devices after the enable and after the scan. The host plugs and unplugs the devices over QMP when the guest asks, and answers the dialogs it knows on the screen.

## On what

**Emulator.** QEMU 11.1.0, the version QEMU reports, 11.1.0 (commit e470268ff4), `qemu-system-x86_64`, TCG; its own firmware. Headless (`-display none`, VNC on the loopback only).

**Controller and devices.** `-device qemu-xhci,id=xh,p2=4,p3=0`: QEMU's xHCI model (PCI `1B36:000D`, subsystem `1AF4:1100`) with four USB 2.0 root ports and no SuperSpeed port, at PCI 00:03.0. The devices, each plugged on its own root port when the guest asked for it, and left plugged:

| Port | QEMU device | Ids | Speed (QEMU's `info usb`) |
|---|---|---|---|
| 1 | `usb-kbd`, bound to the display (`display=e0vga`) | `VID_0627&PID_0001` | 480 Mb/s |
| 2 | `usb-mouse` | `VID_0627&PID_0001` | 480 Mb/s |
| 3 | `usb-storage`, removable, serial `E0STICK0001`, on a FAT16 qcow2 image of 504 MiB holding `TESTDATA.BIN` (1 MiB of random bytes) | `VID_46F4&PID_0001` | 480 Mb/s |
| 4 | `usb-audio`, its output to `-audiodev none` | `VID_46F4&PID_0002` | 12 Mb/s |

The guests also have QEMU's PS/2 keyboard and mouse, which the host uses for its own keys.

**Guests.** Each is an installed system image from xHCI98's `vm` folder, named by its file, only read: each run made a qcow2 overlay of it in a working folder outside the repository. The system as the guest reports itself: from WMI's `Win32_OperatingSystem` on 2000 to 7, from `ver` and the registry's `CurrentVersion` on 98 SE and ME; language 1033 (English, United States) where WMI reports it. All are 32-bit.

| Profile | Image (xHCI98's `vm` folder) | The system says | QEMU settings | xHCI98 before the install |
|---|---|---|---|---|
| `98se` | `t26/win98-gold.qcow2`, an overlay of `t26/win98-clean.qcow2` (98 SE with NUSB 3.3, xHCI98's records) | "Microsoft Windows 98", "Windows 98 [Version 4.10.2222]", SubVersionNumber " A " (Second Edition) | `-machine pc -cpu pentium3 -m 256`, std VGA | An earlier xHCI98: the package's list showed the controller with driver `xhci98` and "Update"; its version was not read (xHCI98's own records describe this image as carrying a 2.0-era `XHCI98.SYS`). A second devnode of the same controller, at another PCI address, recorded from an earlier machine, with no driver |
| `me` | `t37me/winme-stock-base.qcow2` | "Windows Millennium Edition", version 4.90.3000 | `-machine pc -cpu pentium3 -m 256`, std VGA | None: the package's list showed the controller with no driver |
| `2000` | `t26/win2k-clean.qcow2` | "Microsoft Windows 2000 Professional", 5.0.2195, Service Pack 4 | `-machine pc,acpi=off -cpu pentium3,-apic -m 512`, Cirrus VGA | None |
| `xp` | `t28pre/winxp-base.qcow2` | "Microsoft Windows XP Professional", 5.1.2600, Service Pack 3 | `-machine pc -cpu pentium3 -smp 2 -m 1024`, std VGA | None |
| `vista` | `t28pre/vista-base.qcow2` | "Windows Vista Business", 6.0.6002, Service Pack 2 | `-machine pc -cpu qemu64 -smp 2 -m 2048`, std VGA | None |
| `7` | `t28pre/win7-base.qcow2` | "Microsoft Windows 7 Professional", 6.1.7601, Service Pack 1 | `-machine pc -cpu qemu64 -smp 2 -m 2048`, std VGA | None |

Every guest: `-nic none`, the guest image on the first IDE disk, the medium as the second (QEMU's `vvfat` over the staged folder, read-only), COM1 to a file, `-action reboot=shutdown`, `-rtc base=localtime` on 2000 to 7. The keyboard layout is the image's: US Dvorak on 2000 to 7, US QWERTY on 98 SE and ME. On Vista and 7 Windows said "This copy of Windows is not genuine" at the guest's clock (the host's), and 7 opened a "victim of software counterfeiting" box over the desktop during the scan's readings.

## What was read

How each item is read is in `tests/guests/README.md`, "How each device is read". In short:

- **Controller starts**: after the install and a cold start, the device tree (`E0CM tree`, the configuration manager's devnodes) holds the controller and the root hub started with problem 0, and XHCITR's own report (`XHCITR /report`) says the driver runs and the controller has started.
- **Keyboard**: a random token typed into Start, Run through the USB keyboard alone (QMP `input-send-event` to the display it is bound to) comes back on COM1; and the tree holds the HID keyboard started.
- **Mouse**: relative motion sent with `input-send-event`; QEMU's `info mice` says the USB mouse is the active one (`* Mouse #N: QEMU HID Mouse`), the screen changed where the pointer is, and the tree holds the HID mouse started. QEMU keeps a mouse active once it was polled, so the tree is what shows the guest's driver bound.
- **Stick**: the guest copies a 1 MiB file to the stick and compares it byte for byte (`fc /b`), and compares the stick's own `TESTDATA.BIN` with the medium's copy; after the run the host reads the written file out of the stick image's FAT and compares SHA-256 values.
- **Composite audio device**: the tree after the plug: the device and the function Windows made of it, each started with problem 0. Nothing was played.
- **Disable, enable, remove, scan**: `E0CM` on the controller, the result and the tree after each; after the enable and after the scan the stick, the keyboard and the mouse are read again as above, and the audio device in the tree.

### 98 SE (NUSB 3.3)

The image lacks Windows 98 Second Edition's own setup files (no CAB folder; xHCI98's records say the same of the image it is made from), and Windows asked for the Windows 98 Second Edition CD-ROM wherever a device's install needed one of them: `usbd.sys` during the package's install, `mouse.drv` for the HID mouse, `gm16.dls` for the audio function, among others. The host offered `C:\XHCI98`, `C:\WINDOWS\SYSTEM32\DRIVERS`, `C:\WINDOWS\SYSTEM` and the setup folder the registry names, then skipped the file (Skip File). What follows from a skipped file is Windows' class install, not the driver; it is reported as seen.

- **Controller.** The console install over the earlier xHCI98 raised Insert Disk and Copying Files for Windows 98 SE files (answered as above) and ended with exit 3; at the next start the tree held "xHCI98 USB 3 Controller (Red Hat QEMU xHCI)" and "xHCI98 USB 3 Root Hub", started, problem 0; XHCITR: "Driver version: 3.6.0.0 running", "Status: 0x19886ACE (started)", "OS Windows 98 SE: platform 1, version 4.10, build 2222 A", later "4 USB devices".
- **Keyboard.** The Add New Hardware wizard for "USB Human Interface Device" (`C:\WINDOWS\INF\HIDDEV.INF`), walked with Enter, its file prompts answered; the host typed only once no dialog stood (the token came about 300 s after the plug); the token arrived. Tree: "HID-compliant keyboard", started.
- **Mouse.** The wizard for the HID mouse asked for `mouse.drv`, skipped. QEMU's `info mice` showed the PS/2 mouse active (`* Mouse #2: QEMU PS/2 Mouse`), so the motion sent went to it, not to the USB mouse; the tree held "HID-compliant mouse" with problem 0. Read failing: the USB mouse was not seen moving the pointer.
- **Stick.** E: came about 400 s after the plug (wizard pages and file prompts on the way); `RAND1.BIN` written and compared, `TESTDATA.BIN` compared; hash equal on the host.
- **Audio.** "xHCI98 USB Composite Device", started, problem 0; under it "Audio Device" with problem 1 after its files were skipped.
- **Disable.** `CM_Disable_DevNode` CR 0: the controller problem 22, the stick's drive gone.
- **Enable.** `CM_Enable_DevNode` CR 0, the controller started. The devices were found again and their wizards came again, with the same file prompts; the stick's drive did not come within 360 s; the keyboard's token arrived (the host waited about 630 s for the dialogs to stop); QEMU showed the USB mouse active, the pointer moved and the HID mouse was in the tree.
- **Remove.** `CM_Query_Remove_SubTree` and `CM_Remove_SubTree` CR 0, the controller's key under `HKLM\Enum` deleted; the controller gone from the tree, the drive gone.
- **Scan.** `CM_Reenumerate_DevNode` CR 0. At the next snapshot the controller was not in the tree; on the screen an Insert Disk box for `gm16.dls` stood without the focus, so the host's keys did not reach it. The stick, the keyboard and the mouse did not come back; the composite device was not in the tree.

### ME

- **Controller.** The install ended with exit 4 (steps left: Windows installs the controller at the next start). At that start ME installed the controller by itself and asked "System Settings Change: ... restart your computer now?", answered Yes; after the restart the tree held "xHCI98 USB 3 Controller (Red Hat QEMU xHCI)" and "xHCI98 USB 3 Root Hub", both started with problem 0; XHCITR: "Status: 0x19886ACE (started)", "Problem code: 0", later "4 USB devices".
- **Keyboard.** Installed with no wizard; the token typed with the USB keyboard arrived. Tree: "USB Human Interface Device" and "HID-compliant keyboard", started.
- **Mouse.** QEMU: the USB mouse active; the screen changed in 207 pixels, box (320,240)-(630,458); tree: "HID-compliant mouse", started.
- **Stick.** "New Hardware Found: USB Mass Storage Device", installed with no question; E:, `RAND1.BIN` written and compared, `TESTDATA.BIN` compared; on the host `RAND1.BIN` from the image has the SHA-256 of `RAND.BIN`.
- **Audio.** "xHCI98 USB Composite Device" (`USB\XHCI98_COMPOSITE&VID_46F4&PID_0002`) and under it "USB Audio Device" (`...&MI_00`), both started; two Add New Hardware pages walked with Enter.
- **Disable, enable, remove, scan.** `CM_Disable_DevNode`: CR 0, the controller then problem 22, the stick's drive gone. `CM_Enable_DevNode`: the controller started; the stick written and compared (`RAND2.BIN`, hash equal on the host), the token typed with the keyboard arrived, the mouse moved and in the tree. Remove (`CM_Query_Remove_SubTree`, `CM_Remove_SubTree`, the key under `HKLM\Enum` deleted): the controller gone from the tree, the drive gone. Scan (`CM_Reenumerate_DevNode` on the root): the controller back, started, with no wizard; the stick written and compared (`RAND3.BIN`, hash equal), the keyboard's token arrived, the mouse in the tree, the composite device and its function started.

### 2000 SP4

- **Controller.** Install exit 3. At the next start: the tree held the controller and the root hub started, problem 0; XHCITR "Status: 0x0180200A (started)", "Problem code: 0".
- **Keyboard.** Installed with no dialog; the token arrived 15 s after the request. Tree: "HID Keyboard Device", started.
- **Mouse.** USB mouse active; 620 pixels changed, box (512,383)-(828,607); "HID-compliant mouse" started.
- **Stick.** E:, written and read, hash equal on the host.
- **Audio.** "xHCI98 USB Composite Device" and "USB Audio Device" started; no restart question came (`E0NORST.VBS`: "no restart question in 60 s").
- **Disable.** Refused: `DIF_PROPERTYCHANGE` with `DICS_DISABLE` failed with `0xE0000231` (`ERROR_NOT_DISABLEABLE`, "the device cannot be disabled"). The controller's devnode status after the four devices was `0180000A`, without `DN_DISABLEABLE` (`0x2000`), which it had (`0180200A`) before them. With the stick unplugged: refused the same way. With the keyboard and the mouse unplugged too: done, the controller problem 22 (disabled), the stick's drive gone. On 2000 unplugging the stick raised "Unsafe Removal of Device", which the host answered (OK).
- **Enable.** Done; the stick, keyboard and mouse plugged again: the stick written and compared (`RAND2.BIN`, hash equal), the token arrived, the mouse moved and in the tree.
- **Remove.** `DIF_REMOVE`: done, the controller gone from the tree.
- **Scan.** `CM_Reenumerate_DevNode`: Windows found the controller and opened the Found New Hardware wizard for it, walked by the host (Next on each page, Finish: five pages); the controller started; the stick written and compared (`RAND3.BIN`, hash equal), the token arrived, the mouse in the tree, the composite device and its function started.

### XP SP3

The set-up start set XP's unsigned-driver policy to Ignore, as the system default, through System Properties, Hardware, Driver Signing (the step xHCI98's own XP preparation takes), so no "has not passed Windows Logo testing" question came.

- **Controller.** During the install XP opened the Found New Hardware wizard for the root hub, as xHCI98's installer expects it to; the host walked it (No, not this time; Next; Finish). Install exit 3. At the next start: the controller and root hub started, problem 0; XHCITR "Status: 0x0180600A (started)", later "4 USB devices".
- **Keyboard.** Installed with no wizard; the token arrived 20 s after the request. Tree: "HID Keyboard Device", started.
- **Mouse.** USB mouse active; 8728 pixels changed, box (512,383)-(1020,591) (the pointer and a balloon); "HID-compliant mouse" started.
- **Stick.** D:, written and read, hash equal on the host.
- **Audio.** A Found New Hardware wizard came while the devices were plugged and was walked (three pages); "xHCI98 USB Composite Device" and "USB Audio Device" then started.
- **Disable.** As on 2000: refused with `ERROR_NOT_DISABLEABLE` with all four devices and with the stick unplugged; done once the keyboard and mouse were unplugged too, the controller then problem 22, the drive gone.
- **Enable.** The controller started; the three plugged again; stick (`RAND2.BIN`, hash equal), keyboard (token) and mouse (in the tree) read working.
- **Remove.** `DIF_REMOVE` done; the bus reported the controller again at once, a devnode with no driver, not started (status `01802000`).
- **Scan.** Found New Hardware wizards for the controller and then the root hub, walked by the host (four pages and three); the controller started; stick (`RAND3.BIN`, hash equal), keyboard (token) and mouse (in the tree) read working; the composite device and its function started.

### Vista SP2

- **Controller.** Install exit 3 after Windows' unsigned-driver question ("Windows can't verify the publisher of this driver software"), answered twice by the host ("Install this driver software anyway"). At the next start: the controller and root hub started, problem 0; XHCITR "Status: 0x0180600A (started)".
- **Keyboard.** The first typed line did not come back within 60 s; the second did (80 s after the request). Tree: "HID Keyboard Device", started.
- **Mouse.** USB mouse active; 288 pixels changed, box (400,300)-(647,475); "HID-compliant mouse" started.
- **Stick.** D:, written and read, hash equal on the host.
- **Audio.** "xHCI98 USB Composite Device" and "Audio Device", started.
- **Disable.** As on 2000: refused with `ERROR_NOT_DISABLEABLE` with all four devices and with the stick unplugged; done once the keyboard and mouse were unplugged too, the controller then problem 22.
- **Enable.** The controller started; stick (`RAND2.BIN`, hash equal), keyboard (the token arrived) and mouse (in the tree) read working.
- **Remove.** `DIF_REMOVE` done; the bus reported the controller again at once, with no driver and not started (status `01802000`); the drive gone.
- **Scan.** `CM_Reenumerate_DevNode` returned CR 0. Windows installed the controller again with no question ("xHCI98 USB 3 Controller: Device driver software installed successfully") and asked "You must restart your computer to apply these changes" (Restart Now, Restart Later; not answered). Until then the tree held the controller as "xHCI98 USB 3 Controller" with problem 1 and status `01806500`, which carries `DN_NEED_RESTART` (`0x100`), and nothing under it (WMI: ConfigManagerErrorCode 1); XHCITR: "0 USB host controllers". The stick's drive did not come within 420 s, the keyboard's token did not arrive, the composite device was not in the tree. The reading took no restart after the scan, so whether the devices come back after one was not read.

### 7 SP1

- **Controller.** As Vista: install exit 3 after two unsigned-driver questions answered; the controller and root hub started; XHCITR "Status: 0x0180600A (started)".
- **Keyboard.** The second typed line arrived (90 s after the request). Tree: "HID Keyboard Device", started ("USB Input Device" above it).
- **Mouse.** USB mouse active; 339 pixels changed, box (400,300)-(749,576); "HID-compliant mouse" started.
- **Stick.** D:, written and read, hash equal on the host.
- **Audio.** "xHCI98 USB Composite Device" and "Audio Device", started.
- **Disable.** As 2000 and Vista: refused, `ERROR_NOT_DISABLEABLE`, until the keyboard and mouse were unplugged; then done, problem 22.
- **Enable.** The controller started; stick, keyboard and mouse read working.
- **Remove.** `DIF_REMOVE` done; the bus reported the controller again at once, with no driver and not started (status `01802000`); the drive gone.
- **Scan.** As Vista: the balloon "xHCI98 USB 3 Controller: Device driver software installed successfully" was on the screen, and the tree then held the controller with problem 1, status `01806500` (`DN_NEED_RESTART`), and nothing under it; XHCITR: "0 USB host controllers". A restart question was not seen: the counterfeiting box stood in front of the desktop from then on, and what was under it was not read. The stick did not come back, nor the keyboard's token; the composite device was not in the tree. No restart was taken.

## Not read

- **98 SE without NUSB.** The test plan reads 98 SE with NUSB and without it. The only image without NUSB that xHCI98 holds is its q35 base, which does not start under this QEMU (it stops at the Windows 98 logo, as xHCI98's release matrix records for QEMU 11.1.0 on q35); its own runs use a QEMU build from usb4-emu. Not read.
- **`nec-usb-xhci`.** Design record 0001 names QEMU's `qemu-xhci` and `nec-usb-xhci`; only `qemu-xhci` was read.
- **Device Manager's window.** The disable, enable, remove and scan were made by `E0CM`, not through Device Manager. On 2000 to 7 it makes the class-installer calls Device Manager makes; on 98 SE and ME it calls the configuration manager, and Device Manager's own disable there also marks the device disabled in the hardware profile, which `E0CM` does not.
- **The devices' own disable, enable and remove.** Read on the controller only (E3 also names each device).
- **Playback** on the audio device, and **the driver's log through DebugView** (E4).
- **Repeats.** Each reading once.

## Readings before these

Runs before the ones recorded above, while the scripts were being written, are not part of this record: their scripts differed, and in some the host's keys reached the wrong window. One of them read 98 SE on `t26/win98-clean.qcow2` itself (NUSB 3.3, no earlier xHCI98): there the Add New Hardware wizard asked for the Windows 98 Second Edition CD for `hidclass.sys` and the keyboard and mouse were left without their class driver, so that image cannot be read without install media.

## How long a reading takes

Under TCG, one guest at a time per QEMU, up to four guests at once on the host: 98 SE 69 minutes (most of it the Add New Hardware dialogs and the host's waits for them), ME 33, 2000 23, XP 33, Vista 47, 7 40, from the overlay to the record, three or four cold starts each (`result.json`, "seconds").
