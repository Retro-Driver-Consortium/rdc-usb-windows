# What usbstor.sys reports as a USB disk's serial number on 2000 and XP

The reading of design record 0058's step 1 (question 1198, option (a)): whether `usbstor.sys` puts a USB stick's serial number string into the `SerialNumberOffset` of the `STORAGE_DEVICE_DESCRIPTOR` it answers to `IOCTL_STORAGE_QUERY_PROPERTY` (`StorageDeviceProperty`, `PropertyStandardQuery`). Emulator readings, QEMU, one run per system.

## How it was read

- **The rig**: a copy of `tests/guests/rdcu-nt` as it stands at this record's commit, changed only outside the repository: its phase 2 and phase 3 (`guest/RLEG.CMD`) run a small reading program after the stick's write and read checks, on the system disk and on the stick's drive (phase 2) or on the stick's drive (phase 3), and send what it printed to COM1; `run_rdcu.py` copies that program onto the medium. The program opens `\\.\<letter>:`, asks `IOCTL_STORAGE_GET_DEVICE_NUMBER`, then `IOCTL_STORAGE_QUERY_PROPERTY` for the header's `Size` and for that many bytes, on the volume and on `\\.\PhysicalDrive<n>`, and prints every field, each string at its offset and the answer in hexadecimal. Neither the program nor the rig's copy is tracked.
- **The driver**: `rdcuxhci.sys`, qemu flavour, from an earlier build of this repository (x86 `rdcuxhci.sys` SHA-256 `6a803fe549869831d17f04e8ffebecf04b31cb22e4ab23b237f7a72613b7d904`), installed by the rig's phase 1; this record's change has no code. What `usbstor.sys` reports is its own; the controller driver under it is the one the record is for.
- **The stick**: QEMU's `usb-storage` with `serial=RDCUSTICK001`, plugged by the rig on `qemu-xhci`: at SuperSpeed in phase 2, at High Speed in phase 3 (`p3=0`).
- **The systems**: Windows XP Professional SP3 (5.1.2600) and Windows 2000 Professional SP4 (5.0.2195), as their own reports (`os.txt`) name them, on the second machine.

## What was read

| | XP SP3 | 2000 SP4 |
|---|---|---|
| The rig | END seen, exit 0, 1181 s | END seen, exit 0, 917 s |
| The stick's write and read checks, SuperSpeed and High Speed | PASS, PASS, PASS, PASS | PASS, PASS, PASS, PASS |
| The stick's descriptor (volume and `PhysicalDrive2`, both speeds) | `Size` 103, `BusType` 7, `RemovableMedia` 1, vendor `QEMU    `, product `QEMU HARDDISK   `, revision `2.5+`, `SerialNumberOffset` 0 | the same |
| The IDE system disk's descriptor (control) | `BusType` 3, `SerialNumberOffset` 104, a string of 31 bytes | the same |
| The stick's USB device | `USB\VID_46F4&PID_0001\RDCUSTICK001` | the same |
| The stick's disk | `USBSTOR\DISK&VEN_QEMU&PROD_QEMU_HARDDISK&REV_2.5+\RDCUSTICK001&0` | the same |

So on both systems `usbstor.sys` reported no serial number in the descriptor, four times out of four on each, though the stick has one and it names both devices' instances. Option (a) of question 1198 cannot rest on the descriptor on these systems. Not read: a stick with no serial number, other service packs, Server 2003.
