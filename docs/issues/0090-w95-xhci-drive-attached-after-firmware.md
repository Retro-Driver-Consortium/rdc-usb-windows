# 0090 - Windows 95 xHCI does not enumerate a drive attached after firmware startup

**State.** Closed: the test rig, no fault of the driver. Emulator readings on Windows 95 first release and OSR2.

## What was read

The task 18.7 storage layout test kit used the 0.1.5.0 x86 `rdcuxhci.sys` (SHA-256 prefix `613fd9e5`), rdc-winwdm 1.2 and QEMU's xHCI model with its StoreJet UAS device on port 3.

- On Windows 95 first release, `fd160-uas-95rtm-lp1` attached the device after SeaBIOS POST and before Windows loaded the controller driver. The root hub started and answered `BusRelations 00000000, 0 device(s)`. The device trace contained only `usb_uas_reset dev 0`. A single additional first-release run, `fd160-uas-95rtm-h1`, attached it before the root hub driver was installed and also found no child.
- The OSR2 runs `fd160-uas-95osr2-h1r` and `-h2r` attached the device after the root hub started. The root hub reported no children, and the drive never appeared before the rig stopped.
- OSR2 found and served the drive when it was attached at power-on. The trace then began with the firmware's Bulk-Only commands. Removing the device was visible as a re-enumeration and an empty root hub.

The readings did not distinguish the QEMU model's attach state from the controller driver's connect handling. The NT runs attached the drive at power-on, so they do not compare this case.

## The cause

QEMU does not put a UAS device that is added to a running guest on its port by itself. It waits until the property `attached` of the device is set, so that the disks behind it can be added first (`hw/usb/dev-uas.c`: `auto_attach` is 0 for a hot-added device). The rig of the runs above only added the device. A bare QEMU without a guest shows it: after `device_add` of the StoreJet model `attached` reads false; after setting it, the device is on port 3 at 5000 Mb/s. The same model given on the command line is attached at once.

So the drive was there in the runs with the drive at power-on, and Windows had no drive to see in any other run. The device trace with nothing but `usb_uas_reset` agrees with that.

## Read again with the device attached

Windows 95 OSR2, QEMU 11.1.0's `usb-uas` on the xHCI controller, a drive Windows had not seen before. "Served" is a file of the drive read in the same start.

| rdc-usb-windows | rdc-winwdm | 15 s after power-on | At the desktop |
|---|---|---|---|
| 0.1.5.0, as above | 1.2 | served, 2 of 2 | served, 2 of 2 |
| 0.2.3.0 | 1.9 | served, 2 of 2 | served, 2 of 2 |

With 0.2.3.0 on rdc-winwdm 1.9 more devices were attached at moments from power-on to 60 s after it, and at the desktop: before, while and after Windows loads the controller driver, and while the shell starts. Each was served in the same start: a Bulk-Only stick 15 of 15, a USB tablet 19 of 19, a UAS drive 8 of 8, the four of the table included.
