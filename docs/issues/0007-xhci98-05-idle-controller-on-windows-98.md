# 0007 - Carried from xHCI98: a device plugged into an idle controller seen by nothing

**State:** closed in xHCI98; does not apply here as recorded. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/05-idle-suspend-and-disableselectivesuspend.md` (xHCI98's issue 5).

## What xHCI98 recorded

Under usbport (NUSB's and SweetLow's on Windows 98 SE, and Windows' own on XP and 32-bit Windows 7), the controller was suspended about half a second after the bus went quiet; a halted xHCI controller raises no port event, so a device plugged in then was never seen. xHCI98 first turned usbport's machine-wide selective suspend switch off, then asked usbport not to suspend through a flag its miniport registers.

## Whether it applies here

Not as recorded: the driver in `src/wdm` replaces usbport, and no usbport suspends its controller. What remains of it is a setting: selective suspend of idle devices is off unless `RdcUsbSelectiveSuspend` turns it on (`docs/using/settings.md`), as in xHCI98 3.6.0.0, whose release notes list it among the known limitations.
