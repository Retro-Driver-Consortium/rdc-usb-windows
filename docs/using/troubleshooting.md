# Troubleshooting

Known problems a user can meet, by system, with the workaround where one is known. Each entry names its issue in `docs/issues/`, where the observations and the current state are. "None known" means no workaround is recorded; it does not mean the problem cannot be worked around. Where an issue says its cause is not established, no cause is given here. The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## Windows 98 SE and ME

- **Windows 98 SE: the computer can hang after a USB stick is unplugged during a write.** Windows shows "Disk Write Error"; the desktop can then freeze or go black, and a stick plugged in again may not be seen. The issue records the hang with NUSB 3.3's own USB 2.0 stack and with this driver not loaded. The cause is not established. Workaround: none known. (issue 0002)
- **Windows 98 SE: a USB audio device with a synchronous streaming endpoint can stop Windows after its first isochronous transfer.** With Windows' own `usbaudio.sys`, Windows stops with a fatal exception 00 (a divide error) in `USBAUDIO(01) + 00002ED4`. The issue records that Windows' own UHCI stack stops sooner, so the fault is not this driver's. Workaround: none carried by this project. The issue records that usb-wdm-free's `uac1wdm.sys`, installed for the device in place of `usbaudio.sys`, played through this driver. (issue 0019)
- **Windows 98 on a real machine: do not run DebugView.** `RdcUsbLogDebugView` sends the driver's log to DebugView. Workaround: do not run DebugView on Windows 98 on a real machine; the USB Tree reads the log without it. (issue 0003)
- **Windows ME, and Windows 98 SE: a start can stop before the desktop with a fatal exception 0E.** Seen with the USB 2.0 driver `rdcuehci.sys`; whether the driver causes it is not established. Workaround: start the computer again; the issue records that a next start came up in Safe mode and the start after it reached the desktop. (issue 0021)
- **Windows ME: a read from a USB disk can wait and not end.** With `rdcuehci.sys`, the command window stays empty and the system's clock keeps running. The cause is not established. Workaround: none known. (issue 0016)
- **Windows ME: disabling the controller with a USB disk mounted can stop Windows.** Seen with `rdcuehci.sys`, in Device Manager. The cause is not established. Workaround: none known. (issue 0020)
- **Windows ME: the shut down after Windows refuses a standby can stop with a fatal exception 0E in VMM.** The issue records the fault with no driver of this project loaded as well. Workaround: none known. (issue 0025)
- **Windows ME: the shut down can stop at a black text screen.** Seen with and without a USB Tree logging-level change before it. The cause is not established. Workaround: switch the computer off at its button. (issue 0031)

## Windows 2000, XP and later

- **Windows 2000: a USB stick at SuperSpeed may not start again after a controller recovery.** Its device node stays at problem 31 ("not started"), no drive letter comes back, and the keyboard, mouse and tablet do come back. Workaround: restart Windows; the issue records the stick working after a restart. (issue 0001)
- **Windows 2000: unplugging a USB audio device while it streams can leave the program that is playing or recording through it not returning, and the device's removal unfinished.** The issue records this with usb-wdm-free's `uac2wdm.sys`; the same outward state comes with Windows 2000's own EHCI stack in place of this driver, and the cause is not established. Workaround: none known. (issue 0026)
- **Windows XP: one stop (0x8E) was reported at an unplug of a USB audio device while it streamed.** Its cause is not established. Workaround: none known. (issue 0026)
- **Windows 10: after the controller is removed in Device Manager, Windows' own USB 3 driver takes it again.** At the next rescan or start it is on `USBXHCI`. In the issue's readings, on a `qemu-xhci` controller with no USB 3 ports, it then showed problem 10 and the devices on it failed; on hardware Windows' own driver would be expected to run the controller instead, though that was not read. Windows 8 and 8.1 carry the same Windows driver and the same is expected there, not read. Workaround: run the installer again with the USB drivers ticked (`/xhci` on its command line); the issue records this putting this project's driver back. (issue 0030)

## Every system

No entry here applies to every system. The "Known limitations" section of the release notes lists the limits that do: [Release notes](release-notes.md).

## Getting the log

The installer writes a log of every run that installs, updates, uninstalls or sets a value. Without `/log <path>` it is `RDCUINST.LOG` at the root of the drive Windows is on, `C:\RDCUINST.LOG` on most machines; `/log <path>` puts it in that file and nowhere else. Where it goes when that file cannot be written, and what it holds: [The install log](install-log.md). To report a problem with an install, send this file.

The USB 3 and the USB 2.0 controller drivers' logs are read through the USB Tree, each controller's under its "Driver log" item. Each driver's level is `RdcUsbLogVerbosity`, `0` to `2`, `1` when the value is absent: [Settings](settings.md), "The driver's log" and "The USB 2.0 controller driver's settings". `rdcuehci.sys` also writes its log to the kernel debugger. `RdcUsbLogDebugView` sends the log to DebugView as well; on Windows 98 on a real machine, do not run DebugView (issue 0003).
