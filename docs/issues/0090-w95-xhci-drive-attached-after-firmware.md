# 0090 - Windows 95 xHCI does not enumerate a drive attached after firmware startup

**State.** Open. Seen in QEMU on Windows 95 first release and OSR2. The cause is undetermined.

## What was read

The task 18.7 storage layout test kit used the 0.1.5.0 x86 `rdcuxhci.sys` (SHA-256 prefix `613fd9e5`), rdc-winwdm 1.2 and QEMU's xHCI model with its StoreJet UAS device on port 3.

- On Windows 95 first release, `fd160-uas-95rtm-lp1` attached the device after SeaBIOS POST and before Windows loaded the controller driver. The root hub started and answered `BusRelations 00000000, 0 device(s)`. The device trace contained only `usb_uas_reset dev 0`. A single additional first-release run, `fd160-uas-95rtm-h1`, attached it before the root hub driver was installed and also found no child.
- The OSR2 runs `fd160-uas-95osr2-h1r` and `-h2r` attached the device after the root hub started. The root hub reported no children, and the drive never appeared before the rig stopped.
- OSR2 found and served the drive when it was attached at power-on. The trace then began with the firmware's Bulk-Only commands. Removing the device was visible as a re-enumeration and an empty root hub.

The readings did not distinguish the QEMU model's attach state from the controller driver's connect handling. The NT runs attached the drive at power-on, so they do not compare this case.
