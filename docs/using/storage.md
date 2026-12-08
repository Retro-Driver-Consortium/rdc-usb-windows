# USB storage

The Windows 95 and Windows NT 3.1 to 4.0 routes described here run on rdc-winwdm 1.2 from 0.1.4.0, with the limits listed in [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md#limits-inherited-from-rdc-winwdm-12).

`rdcumsc.sys`, rdc-usb-function-drivers' storage front end, gives USB mass storage devices (USB sticks, card reader slots and USB floppy drives, and on NT 3.1 to 4.0 also CD or DVD drives) as drives on Windows 95 and Windows NT 3.1 to 4.0, where rdc-winwdm loads it (`WINWDM.386` on Windows 95, `WDMHOST.SYS` on NT). It serves devices that use Bulk-Only, CBI or UAS. It is installed from this package's `95` and `nt3-4` folders, where it sits beside the controller drivers ([Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)); the installation file `rdcumscw.inf` binds the bare class 08 id, and on Windows 95 the port driver file `rdcumsio.pdr` carries each unit to the I/O Supervisor.

On Windows 95 each disk unit is a drive of the I/O Supervisor, with the drive letter the I/O Supervisor gives it; a CD or DVD unit is installed with no driver in this release, so it gives no drive there. On NT 3.1 to 4.0 each unit is a disk or CD-ROM drive of Windows NT's own disk and CD drivers, through a virtual SCSI port; four units at most, and their letters are given at boot.

## UAS drives

The maintainers approved the wording inventoried at the revision named in roadmap question 30.

This project's USB 3 and USB 2.0 controller drivers, `rdcuxhci.sys` and `rdcuehci.sys`, choose UAS or Bulk-Only for each drive. The controller's `RdcUsbForceBulkOnly` is the transport switch: `0` allows UAS wherever usable, and `1` forces Bulk-Only on a drive that offers both; a UAS-only drive stays on UAS either way ([USB 3 settings](settings.md); [USB 2.0 settings](settings-ehci.md)). The installation writes `0` on Windows 95 and NT 3.1 to 4.0 too.

On Windows 98, 98 SE, ME and 2000 through 7, `rdcuas.sys` is this project's UAS driver. The package carries the UAS files only when the installer build carries the UAS part (`INST_CARRIES_UAS`, task 11.30). On Windows 8, 8.1 and 10, UAS disks use Windows' own UAS driver. On Windows 95 and NT 3.1 to 4.0, `rdcumsc.sys` serves UAS through its UAS path, following the bus's choice: it reads the function's compatible ids and tries UAS when they include `USB\Class_08&SubClass_06&Prot_62`. It has no transport switch of its own. A UAS drive uses the storage driver's existing upper side too: `rdcumsio.pdr` on Windows 95, and the virtual SCSI port on NT 3.1 to 4.0.

Under another vendor's USB stack or Windows' own, a UAS drive that also offers Bulk-Only can use Windows' own `usbstor.sys` when that stack presents the drive as Bulk-Only.

## Settings

`RdcUsbStorageMaxTransferKB` is the largest amount of data the driver asks for in one command, in KB. 0, the default, lets the driver choose by the device's speed; a command carries at most 64 KB of data, whatever the value. `rdcumscw.inf` writes it at its default (0), never over a value already there. It is read from the device's driver key when the device starts, as a `REG_DWORD` or a four-byte `REG_BINARY`; a value of another form, or none, reads as the default. Unplug the device and plug it in again for a change to take effect.

On Windows 95 and NT 3.1 to 4.0, the UAS path also reads these values from each drive's storage driver key (the device's driver software key, not the controller's key or a machine-wide key):

| Value | What it sets | Default |
|---|---|---|
| `RdcUsbUasNoAtaPassThrough` | `1` answers ATA pass-through and SMART requests as not supported and never sends them to the drive; `0` sends them | `0` |
| `RdcUsbUasFastReset` | `1` resets a drive whose commands keep timing out at the second time-out, instead of repeatedly asking it to drop the command; `0` keeps asking | `0` |

`rdcumscw.inf` writes both at `0`, never over a value already there: on Windows 95 as four-byte `REG_BINARY` (`00 00 00 00`), and on NT 3.1 to 4.0 as `REG_DWORD`. The driver accepts either form; a missing value or one of another form reads as the default. They apply to the UAS path and are read at each start of the drive. Unplug the drive and plug it in again after changing either value.

`RdcUsbStorageMaxDisks`, the number of units NT 3.1 to 4.0 can show (4 by default), is not written by any installation file of this repository, and that side of the driver reads no stored value and takes the default.
