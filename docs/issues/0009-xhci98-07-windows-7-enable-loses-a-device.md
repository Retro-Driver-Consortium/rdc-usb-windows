# 0009 - Carried from xHCI98: a controller enable on Windows 7 losing a device

**State:** closed in xHCI98 before its first published release; does not apply here as recorded. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/07-win7-x86-enable-arrest-usbport-done-dpc.md` (xHCI98's issue 7).

## What xHCI98 recorded

On Windows Vista and 7 in the emulator, x86 and x64, a disable and enable of the controller now and then came back without one device: usbport accepted a completion and never delivered it. The miniport completed transfers from contexts usbport does not expect, which lost a wake-up in usbport's own deferred-call handling. xHCI98 then completed transfers only from the calls usbport makes for that purpose.

## Whether it applies here

Not as recorded: it lay in how a miniport hands completions to usbport, and the driver in `src/wdm` replaces usbport. The lesson stands wherever this project hands work to a component of the operating system: call it only from the contexts that component expects.
