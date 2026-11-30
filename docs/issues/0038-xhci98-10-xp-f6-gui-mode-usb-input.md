# 0038 - Carried from xHCI98: Windows XP installed from the F6 floppy, the USB keyboard dead in GUI-mode Setup

**State:** a known limitation in xHCI98, worked around on 32-bit XP by its F6 floppy's "files from CD" entry; applies here as recorded (not a driver defect). Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/10-xp-f6-gui-mode-usb-input.md` (xHCI98's issue 10).

## What xHCI98 recorded

On Windows XP SP3 x86 (and XP x64), in QEMU only, when the system is installed from the F6 floppy on a machine whose only keyboard is USB on an xHCI controller, text-mode Setup works, but at GUI-mode Setup's "Installing Devices" the three unsigned-driver dialogs cannot be answered from the USB keyboard or mouse, so on a machine with no PS/2 keyboard Setup stays there. The cause is Setup's own file list: `TXTSETUP.SIF` copies `hidclass.sys`, `hidparse.sys` and `usbd.sys` only in Microsoft's own host controller sections (`[files.usbohci]`, `[files.usbuhci]`, `[files.usbehci]`), so with a non-Microsoft controller nothing copies them and `hidusb.sys` cannot load. xHCI98 answered 32-bit XP from 3.4.3.0 with a second F6 entry that copies the three files from disk `d2`, the F6 floppy once the user has put the files on it from their own CD; XP x64 keeps the limitation.

## Whether it applies here

- Not as a driver defect: nothing in `src/wdm` copies or omits the three files. The gap is Windows Setup's file list, and the answer is the F6 floppy.
- The answer is carried: `src/wdm/txtsetup.oem`'s `RDCUXW2K` entry copies `usbd.sys`, `hidclass.sys` and `hidparse.sys` from disk `d2`, the F6 floppy once the user has put the files on it from their own CD, as xHCI98's entry does, and is the default. `src/wdm/txtsetup-amd64.oem` has no such entry, so XP x64 keeps the limitation, as xHCI98 3.6.0.0 does.
- Read here: `docs/testing/phase8-f6-and-test-signing.md` records the XP reading that answers the three dialogs from the USB keyboard alone through `RDCUXW2K`.

## Controller types

The cause is Setup's file copy, keyed to Microsoft's own host controllers, so it is controller-independent: on XP this project drives the xHCI and EHCI controllers and Windows' own drivers are the ones that get the copies; the UHCI and OHCI cores are bound only on NT 3.1 to 4.0 and Windows 95 (`docs/design/0052-uhci-ohci-wdm-older-systems.md`), so they are only potential scope for a replacement stack. The carried `RDCUXW2K` entry matches xHCI only; it does not establish an EHCI F6 remedy. xHCI98 recorded it for xHCI only.

## Held here

Not reproduced by a host test; the guest reading is `docs/testing/phase8-f6-and-test-signing.md`.
