# 0044 - Carried from xHCI98: Windows 2000 installed from the F6 floppy stops at the first GUI-mode boot without usbd.sys and the HID helpers

**State:** fixed in xHCI98 (its 2.4.0.0) by a second F6 entry; applies here as recorded (not a driver defect). Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/16-w2k-f6-first-gui-boot-usbd.md` (xHCI98's issue 16).

## What xHCI98 recorded

Windows 2000 (SP4, QEMU only) installed from the F6 floppy on a machine whose USB is on an xHCI controller stopped at the first GUI-mode boot with STOP c000026c naming `hidusb.SYS` (or `usbstor.SYS`): text mode laid down `hidusb.sys` and `usbstor.sys` without their imports `usbd.sys`, `hidclass.sys` and `hidparse.sys`, because `TXTSETUP.SIF` lists those three only under Microsoft's own host controller sections. Fixed by a second F6 entry, "files from CD", which copies the three files from disk `d2`, the floppy once the user has put the files on it from their own CD.

## Whether it applies here

- Not as a driver defect; the answer is the F6 floppy, carried as `src/wdm/txtsetup.oem`'s `RDCUXW2K` entry (the three files from the user's CD, `usbd`/`hidclass`/`hidparse` at Start 3).
- Read here: `docs/testing/phase8-f6-and-test-signing.md` records the Windows 2000 SP4 install to the desktop through `RDCUXW2K` without the first-GUI stop.

## Controller types

Setup's file copy, keyed to Microsoft's own host controllers, is controller-independent: on Windows 2000 text mode this project drives the xHCI and EHCI controllers and Windows' own drivers are the ones that get the copies; the UHCI and OHCI cores are bound only on NT 3.1 to 4.0 and Windows 95 (`docs/design/0052-uhci-ohci-wdm-older-systems.md`), so they are only potential scope for a replacement stack. The carried `RDCUXW2K` entry matches xHCI only; it does not establish an EHCI F6 remedy.

## Held here

Not reproduced by a host test; the guest reading is `docs/testing/phase8-f6-and-test-signing.md`.
