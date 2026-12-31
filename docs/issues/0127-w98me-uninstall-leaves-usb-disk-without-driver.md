# 0127 - Windows 98 SE and Me: a USB disk behind another driver's controller has no driver after the uninstall

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Fixed.

## What was seen

Windows 98 SE from Windows 9x QuickInstall 1.1.0, an EHCI controller on another driver (`USBEHCI.SYS`), this package 0.2.3.0 with the USB Mass Storage box ticked: a flash drive ran on `rdcumsc.sys`. After the uninstall and the restart it had Code 2 and no drive letter, and no wizard came, although another storage driver was there. Read in one emulator guest.

## Cause

The uninstall removes the device entries of its own controllers, of UAS disks and of serial adapters, but took no USB storage device into that list. It deleted `rdcumsc.inf` and `rdcumsc.sys` and left the entry bound to them. Windows looks for another driver only for a device that has no entry.

## What was done

On 98 SE and Me the uninstall removes every entry on `rdcumsc.sys`, plugged in or not, with its disk or CD entries, before the files go. Entries on other storage drivers stay ([design record 0295](../design/0295-silent-install-on-9x-first-install.md), section 3; `un9x_consider`, `inst_remove_rank_9x`; host suite `test_x98_inst`).

## Read in a guest

Windows 98 SE from QuickInstall 1.1.0 with its driver library, EHCI, the box ticked, one emulator reading: a new flash drive on `rdcumsc.sys`; after the uninstall and the restart it was back on the library's `USBSTOR.SYS` with its drive letter.
