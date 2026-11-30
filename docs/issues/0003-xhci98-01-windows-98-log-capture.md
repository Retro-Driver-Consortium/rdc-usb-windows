# 0003 - Carried from xHCI98: getting the driver's log off Windows 98 on a real machine

**State:** closed in xHCI98; applies here in part (below). Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/01-windows-98-log-capture.md` (xHCI98's issue 1).

## What xHCI98 recorded

On Windows 98 SE on real machines, DebugView crashed the system when a USB device was plugged in while xHCI98's early driver (a usbport miniport) was loaded, and the miniport owned no device of its own through which a program could read its log. xHCI98 kept a bounded ring of log lines in the driver and read it from user mode through a request usbport passes on to its miniport. Seen on Windows 98 SE on real hardware only; Windows 2000 and the emulator were not affected.

## Whether it applies here

- The read path through usbport does not: the driver that arrived in `src/wdm` is xHCI98's later host controller driver, which replaces usbport and opens a device of its own (`src/wdm/rdcu_hcd_door.c`), through which the USB Tree reads the log and the snapshot.
- The warning does: xHCI98 3.6.0.0's release notes still tell the user not to run DebugView on Windows 98 on a real machine, although its later driver prints only from its own thread. `RdcUsbLogDebugView` (`docs/using/settings.md`) sends the log to DebugView, so the same warning belongs in this project's release notes (`docs/using/release-notes.md`, "Known limitations").
- Whether DebugView is safe on Windows 98 with this project's driver is not read.
