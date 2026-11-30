# 0006 - Carried from xHCI98: Windows XP re-creating a device during its enumeration

**State:** closed in xHCI98; does not apply here as recorded. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/04-xp-restore-device-ep0-remove.md` (xHCI98's issue 4).

## What xHCI98 recorded

On Windows XP in the emulator, XP's hub driver reset a newly attached storage device's port after reading its device descriptor, created the device again through a second usbport device handle, and only then removed the first handle's default control pipe. xHCI98's miniport, asked to remove that pipe, unbound the live one, and the device failed. Unplugging and plugging it in again worked.

## Whether it applies here

Not as recorded: it lay between usbport, Windows' hub driver and a miniport. The driver in `src/wdm` replaces usbport and Windows' hub driver, and creates and removes device handles itself. The lesson stands for any code here that removes an object by its kind rather than by its identity: check which object is being removed.
