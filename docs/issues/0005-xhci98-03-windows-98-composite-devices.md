# 0005 - Carried from xHCI98: composite devices on Windows 98 and the missing usbhub.sys

**State:** closed in xHCI98; does not apply here. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/03-usbhub-sys-composite-devices.md` (xHCI98's issue 3).

## What xHCI98 recorded

On Windows 98 SE on a machine whose only USB controller is xHCI, every composite device (a keyboard with media keys, a headset with buttons) stood at Code 2. Windows 98 binds a composite device's parent to its own `usbhub.sys`, which its Setup copies only when it finds a UHCI or OHCI controller, and NUSB does not carry it. xHCI98's early driver, a usbport miniport, installed that file.

## Whether it applies here

No. The driver in `src/wdm` splits composite devices itself, under its own entry "USB Composite Device (RDC)" (`src/wdm/rdcuxhci.inf`), and binds no `usbhub.sys`; this project carries no Windows file. The lesson is kept for the older systems: a file Windows copies only for some hardware may be missing on a machine without that hardware.
