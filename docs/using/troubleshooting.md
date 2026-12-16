# Troubleshooting

Known problems a user can meet, by system, with the workaround where one is known. Each entry names its issue in `docs/issues/`, where the observations and the current state are. "None known" means no workaround is recorded; it does not mean the problem cannot be worked around. Where an issue says its cause is not established, no cause is given here. The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## USB4 networking on Windows 95 and NT 3.1 to 4.0

Before moving to rdc-winwdm v1.4, remove v1.3 first with its own uninstaller. See [adapter installation and removal](install-winwdm.md#usb4-networking-on-windows-nt).

## Windows 98 SE and ME

- **Windows 98 SE: the computer can hang after a USB stick is unplugged during a write.** Windows shows "Disk Write Error"; the desktop can then freeze or go black, and a stick plugged in again may not be seen. The issue records the hang with NUSB 3.3's own USB 2.0 stack and with this driver not loaded. The cause is not established. Workaround: none known. (issue 0002)
- **Windows 98 SE: unplugging a USB disk during a write, with RDC USB storage (`rdcumsc.sys`), can end in a fatal exception 0E in the I/O Supervisor and lose data on the disk.** Let copies finish, then select the disk in the USB Tree window and choose Action > Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id from `RDCUTR32 /devices`, and unplug once its drive letter is gone. A fix is planned for the next function-driver release. See rdc-usb-function-drivers, `docs/issues/0004-98se-storage-pull-during-write.md`. (Draft placement; the text is the approved 0.1.7.0 known limit. See also the issue 0002 entry above.)
- **Windows 98 SE: a USB audio device with a synchronous streaming endpoint can stop Windows after its first isochronous transfer.** With Windows' own `usbaudio.sys`, Windows stops with a fatal exception 00 (a divide error) in `USBAUDIO(01) + 00002ED4`. The issue records that Windows' own UHCI stack stops sooner, so the fault is not this driver's. Workaround: none carried by this project. The issue records that usb-wdm-free's `uac1wdm.sys`, installed for the device in place of `usbaudio.sys`, played through this driver. (issue 0019)
- **Windows 98 on a real machine: do not run DebugView.** `RdcUsbLogDebugView` sends the driver's log to DebugView. Workaround: do not run DebugView on Windows 98 on a real machine; the USB Tree reads the log without it. (issue 0003)
- **Windows ME, and Windows 98 SE: a start can stop before the desktop with a fatal exception 0E.** Seen with the USB 2.0 driver `rdcuehci.sys`; whether the driver causes it is not established. Workaround: start the computer again; the issue records that a next start came up in Safe mode and the start after it reached the desktop. (issue 0021)
- **Windows 98 SE and ME: a UAS drive can freeze the system under heavy benchmark loads such as CrystalDiskMark.** Seen with an ASMedia `174C:5106` bridge on an Intel 400-series controller. Workaround: set `RdcUsbForceBulkOnly` to `1` to use Bulk-Only mode for that drive ([Settings](settings.md)). Fix planned for 0.1.3.0. (issue 0075)
- **Windows 98 SE and ME: an NVMe drive in a Thunderbolt or USB4 enclosure is set up, but the NVMe driver (`rdc-nvmewin` 3.4) cannot start it (Code 10), and booting with it attached can crash.** Workaround: none known; do not attach such an enclosure at power-on. Support is planned in `rdc-nvmewin` 3.6. (issue 0077)
- **Windows ME: pulling a USB stick out during a large copy can hang the system after the "Unsafe Removal" message.** The readings point to Windows ME's own removal path rather than this project's drivers, and no fix is planned. Workaround: use Safely Remove Hardware, or wait for copies to finish, before unplugging. Windows 98 SE is not affected in the same way. (issue 0076)
- **Windows ME: a read from a USB disk can wait and not end.** With `rdcuehci.sys`, the command window stays empty and the system's clock keeps running. The cause is not established. Workaround: none known. (issue 0016)
- **Windows ME: disabling the controller with a USB disk mounted can stop Windows.** Seen with `rdcuehci.sys`, in Device Manager. The cause is not established. Workaround: none known. (issue 0020)
- **Windows ME: the shut down after Windows refuses a standby can stop with a fatal exception 0E in VMM.** The issue records the fault with no driver of this project loaded as well. Workaround: none known. (issue 0025)
- **Windows ME: the shut down can stop at a black text screen.** Seen with and without a USB Tree logging-level change before it. The cause is not established. Workaround: switch the computer off at its button. (issue 0031)

## Windows 2000, XP and later

- **Windows 2000: a USB stick at SuperSpeed may not start again after a controller recovery.** Its device node stays at problem 31 ("not started"), no drive letter comes back, and the keyboard, mouse and tablet do come back. Workaround: restart Windows; the issue records the stick working after a restart. (issue 0001)
- **Windows 2000: unplugging a USB audio device while it streams can leave the program that is playing or recording through it not returning, and the device's removal unfinished.** The issue records this with usb-wdm-free's `uac2wdm.sys`; the same outward state comes with Windows 2000's own EHCI stack in place of this driver, and the cause is not established. Workaround: none known. (issue 0026)
- **Windows XP: one stop (0x8E) was reported at an unplug of a USB audio device while it streamed.** Its cause is not established. Workaround: none known. (issue 0026)
- **Windows 8.1 and 10: after the controller is removed in Device Manager, Windows' own USB 3 driver takes it again.** At the next rescan or start it is on `USBXHCI`. In the readings of 8.1 and 10 x64, on a `qemu-xhci` controller, it then showed problem 10 and the devices on it failed; the same controller already showed problem 10 on `USBXHCI` before this package was installed, so the problem 10 belongs to the emulated controller. On hardware Windows' own driver would be expected to run the controller, so USB keeps working, on Windows' driver, though that was not read. Windows 8 carries the same Windows driver and the same is expected there, not read. The driver search that picks `USBXHCI` for the re-detected controller is not in the readings' setup log, so why it is chosen over this package's driver is not established; this package makes no change to its INF for it. Workaround: run the installer again with the USB drivers ticked (`/xhci` on its command line); the issue records this putting this project's driver back. (issue 0030)

- **Windows 2000: after the uninstall, a staged driver file (`oem*.inf`) and two device entries can remain.** They are harmless; Device Manager may show them as unused entries. Workaround: none needed. Fixed in 0.1.3.0. (issue 0078)

- **Windows 7: Setup stops at its first check with "The devices kept changing, or could not be read, for a minute".** A device on a root port that disconnects and connects again several times a second keeps Windows from settling. From 0.1.3.0 the driver leaves such a port alone after a few reconnects (`RdcUsbUsb2FlapGuard`, [settings](settings.md)). On an earlier version, or if the check still stops: in Device Manager uninstall the USB controller and let Windows install it again, then run Setup again; or run Setup with `/allowunsteady`. (issue 0050)

### Setup refused to start, or chose the wrong drivers

Check that compatibility mode is off for Setup. In Explorer, right-click `SETUP.EXE`, or the installer you started directly, choose Properties, open the Compatibility tab and clear "Run this program in compatibility mode for". Then run the installer again. Do this if Setup says "Turn off compatibility mode for Setup and run it again." or offers drivers for an older version of Windows.

## Every system

No entry here applies to every system. The "Known limitations" section of the release notes lists the limits that do: [Release notes](release-notes.md).

## Getting the log

The installer writes a log of every run that installs, updates, uninstalls or sets a value. Without `/log <path>` it is `RDCUINST.LOG` at the root of the drive Windows is on, `C:\RDCUINST.LOG` on most machines; `/log <path>` puts it in that file and nowhere else. Where it goes when that file cannot be written, and what it holds: [The install log](install-log.md). To report a problem with an install, send this file.

The USB 3 and the USB 2.0 controller drivers' logs are read through the USB Tree, each controller's under its "Driver log" item.

A controller that Device Manager shows at Code 10 ("This device cannot start") is in the USB Tree as `not started (Code 10)`. Select its "Driver log" item to see why its last start failed: the step (no resources, no interrupt, the BIOS hand-off, the controller's halt or reset, its version, and so on), the status, and the register window and interrupt Windows gave it. The driver keeps this in the controller's driver key, `RdcUsbStartFailure`, so it can be read after a restart and where Windows has removed the driver from the controller. To report such a problem, use File > Save Report (Ctrl+S) or run `RDCUTR32 /report <file>` from a command line. The one report holds every USB host controller's state, resources and record, `RDCUINST.LOG` and the device tree. If the affected controller serves your keyboard and mouse, use a PS/2 keyboard or a keyboard on another controller. Setup's log is copied in full as written, up to 256 KB. For a longer log, the file includes its last 256 KB. Read the report before sharing it. See [The USB Tree](usb-tree.md), "The report".

Each driver's level is `RdcUsbLogVerbosity`, `0` to `2`, `1` when the value is absent: [Settings](settings.md), "The driver's log" and "The USB 2.0 controller driver's settings". `rdcuehci.sys` also writes its log to the kernel debugger. `RdcUsbLogDebugView` sends the log to DebugView as well; on Windows 98 on a real machine, do not run DebugView (issue 0003).
