# Troubleshooting

Each entry lists the symptoms and any known workaround. See the corresponding entry in `docs/issues/` for details.

## USB4 networking on Windows NT 3.1 to 4.0

Before you install a newer rdc-winwdm over 1.4 or earlier, remove the old one with its own uninstaller and restart. A newer one installs over 1.5 or later. See [adapter installation and removal](install-winwdm.md#usb4-networking-on-windows-nt).

## Windows 98 SE and ME

- **Windows 98 SE: the computer can hang after a USB stick is unplugged during a write.** Windows shows "Disk Write Error"; the desktop can then freeze or go black, and a stick plugged in again may not be seen. The hang can occur with NUSB 3.3's own USB 2.0 stack while this package's driver is not loaded. Workaround: none known. (issue 0002)
- **Windows 98 SE: unplugging a USB disk during a write, with RDC USB storage (`rdcumsc.sys`), can end in a fatal exception 0E in the I/O Supervisor and lose data on the disk.** Let copies finish, then select the disk in the USB Tree window and choose Action > Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id from `RDCUTR32 /devices`, and unplug once its drive letter is gone. See rdc-usb-function-drivers, `docs/issues/0004-98se-storage-pull-during-write.md`. See also the issue 0002 entry above.
- **Windows 98 SE: a USB audio device with a synchronous streaming endpoint can stop Windows after its first isochronous transfer.** With Windows' own `usbaudio.sys`, Windows stops with a fatal exception 00 (a divide error) in `USBAUDIO(01) + 00002ED4`. The same device can stop Windows sooner with Windows' own UHCI stack. This package includes no workaround. The usb-wdm-free driver `uac1wdm.sys` can play audio through this package's driver when installed for the device in place of `usbaudio.sys`. (issue 0019)
- **Windows 98 on a real machine: do not run DebugView.** `RdcUsbLogDebugView` sends the driver's log to DebugView. Workaround: do not run DebugView on Windows 98 on a real machine; the USB Tree reads the log without it. (issue 0003)
- **Windows 98 SE and ME: a USB 2 or USB 3 controller still shows Code 33 or Code 10, and the USB Tree says "left:" for it.** Windows gave the controller an address that does not work, and Setup's `RDCUPFW.VXD` could not keep the BIOS's address. You can set that address by hand. (issue 0122)
  1. In the USB Tree, open "PCI and bridge diagnostics" and note the address after "USB controller at", for example `D4829000`.
  2. In Device Manager, select the controller, click Properties, and open the Resources tab. Click "Set Configuration Manually" if it is there. Clear "Use automatic settings".
  3. Select "Memory Range" and click "Change Setting". The range shown starts at 0 and gives the length, for example `00000000 - 000003FF`. Type the same length from the noted address: `D4829000 - D48293FF`. Click OK.
  4. Click OK, and Yes at "Creating a Forced Configuration".

  Tick "Use automatic settings" again before you update the BIOS, change its settings or add memory.
- **Windows ME and Windows 98 SE: a start can stop before the desktop with a fatal exception 0E.** This can happen with the USB 2.0 driver `rdcuehci.sys`. Whether the driver causes it is not established. Start the computer again. If Windows starts in Safe mode, restart again. (issue 0021)
- **Windows 98 SE and ME: with `rdc-nvmewin` 3.4, an NVMe drive in a Thunderbolt or USB4 enclosure can show Code 10 after setup, and booting with it attached can crash.** Use `rdc-nvmewin` 3.5 or later. With that NVMe driver at version 3.4, do not attach such an enclosure at power-on. (issue 0077)
- **Windows ME: pulling a USB stick out during a large copy can hang the system after the "Unsafe Removal" message, or end in a blue screen.** The hang occurs during Windows ME's removal teardown and can also occur with Windows' own storage driver. No fix is planned in this project. Workaround: use Safely Remove Hardware, or wait for copies to finish, before unplugging. Windows 98 SE is not affected in the same way. (issue 0076)
- **Windows ME: a read from a USB disk can wait and not end.** With `rdcuehci.sys`, the command window stays empty and the system's clock keeps running. Workaround: none known. (issue 0016)
- **Windows ME: disabling the controller with a USB disk mounted can stop Windows.** This can happen when disabling `rdcuehci.sys` in Device Manager. Workaround: none known. (issue 0020)
- **Windows ME: the shut down after Windows refuses a standby can stop with a fatal exception 0E in VMM.** The fault can occur with `rdcuehci.sys` loaded or with none of this package's drivers loaded. Workaround: none known. (issue 0025)
- **Windows ME: the shut down can stop at a black text screen.** This can happen regardless of whether you change the USB Tree logging level. Switch the computer off at its button. (issue 0031)

## Windows 2000, XP and later

- **Windows 2000: a USB stick at SuperSpeed may not start again after a controller recovery.** Its device node stays at problem 31 ("not started"), no drive letter comes back, and the keyboard, mouse and tablet do come back. Restart Windows. (issue 0001)
- **Windows 2000: unplugging a USB audio device while it streams can leave the program that is playing or recording through it not returning, and the device's removal unfinished.** This can happen with usb-wdm-free's `uac2wdm.sys`, including when Windows 2000's own EHCI stack is in use. Workaround: none known. (issue 0026)
- **Windows XP: unplugging a USB Audio 2.0 device while it streams may end in a stop (0x8E).** This concerns devices using usb-wdm-free's `uac2wdm.sys`. Its cause is unknown. Workaround: none known. (issue 0026)
- **Windows 8.1 and 10: after the controller is removed in Device Manager, Windows' own USB 3 driver takes it again.** At the next rescan or start Windows selects `USBXHCI`, and USB devices keep working if that driver starts. If Device Manager shows Problem 10 for the controller, the devices on it are unavailable. To put this package's driver back, run the installer again with the USB drivers ticked (`/xhci` on its command line). (issue 0030)

- **Windows 2000: empty `RDCUUAS` or `LEGACY_RDCUHLPR` parent entries can remain after uninstall.** Workaround: none needed. (issue 0078)

- **Windows 7: Setup stops at its first check with "The devices kept changing, or could not be read, for a minute".** A device on a root port that disconnects and connects again several times a second keeps Windows from settling. The driver leaves such a port alone after a few reconnects (`RdcUsbUsb2FlapGuard`, [settings](settings.md)). If the check still stops, uninstall the USB controller in Device Manager, let Windows install it again, and rerun Setup. You can also run Setup with `/allowunsteady`. (issue 0050)

### Setup refused to start, or chose the wrong drivers

Check that compatibility mode is off for Setup. In Explorer, right-click `SETUP.EXE`, or the installer you started directly, choose Properties, open the Compatibility tab and clear "Run this program in compatibility mode for". Then run the installer again. Do this if Setup says "Turn off compatibility mode for Setup and run it again." or offers drivers for an older version of Windows.

## Every system

No entry here applies to every system. The "Known limitations" section of the release notes lists the limits that do: [Release notes](release-notes.md).

## Getting the log

The installer writes a log of every run that installs, updates, uninstalls or sets a value. Without `/log <path>` it is `RDCUINST.LOG` at the root of the drive Windows is on, `C:\RDCUINST.LOG` on most machines; `/log <path>` puts it in that file and nowhere else. Where it goes when that file cannot be written, and what it holds: [The install log](install-log.md). To report a problem with an install, send this file.

The USB 3 and the USB 2.0 controller drivers' logs are read through the USB Tree, each controller's under its "Driver log" item.

A controller that Device Manager shows at Code 10 ("This device cannot start") is in the USB Tree as `not started (Code 10)`. Select its "Driver log" item to see why its last start failed: the step (no resources, no interrupt, the BIOS hand-off, the controller's halt or reset, its version, and so on), the status, and the register window and interrupt Windows gave it.

The driver keeps this in the controller's driver key, `RdcUsbStartFailure`, so it can be read after a restart and where Windows has removed the driver from the controller.

To report such a problem, use File > Save Report (Ctrl+S) or run `RDCUTR32 /report <file>` from a command line. The one report holds every USB host controller's state, resources and record, `RDCUINST.LOG` and the device tree. If the affected controller serves your keyboard and mouse, use a PS/2 keyboard or a keyboard on another controller.

Setup's log is copied in full as written, up to 256 KB. For a longer log, the file includes its last 256 KB. Read the report before sharing it. See [The USB Tree](usb-tree.md), "The report".

Each driver's level is `RdcUsbLogVerbosity`, `0` to `2`, `1` when the value is absent: [Settings](settings.md), "The driver's log" and "The USB 2.0 controller driver's settings". `rdcuehci.sys` also writes its log to the kernel debugger. `RdcUsbLogDebugView` sends the log to DebugView as well; on Windows 98 on a real machine, do not run DebugView (issue 0003).
