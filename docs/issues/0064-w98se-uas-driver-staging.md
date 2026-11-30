# 0064 - Windows 98 SE, Setup may leave a UAS disk without a driver or drive letter

**State:** Open. Reported on real Windows 98 SE hardware with 0.1.1.0. A fix is planned for the next release.

## Seen

On Windows 98 SE, Setup may fail to stage the UAS driver. A UAS disk can then need installation from Device Manager, or bind without getting a drive letter. When Setup's helper fails to install the disk, its manual instructions point the hardware wizard at the install root instead of `USBDRV\uas\98-me`.

## Cause

The cause of the staging failure is under investigation. Windows 98 SE gives the disk a drive letter through the UAS IOS bridge (`rdcuasio.inf` and `RDCUASIO.PDR` in `USBDRV\uas\98-me`). Setup stages that bridge only after its UAS step succeeds or it finds a current UAS install (`fn_install_row` and `pdr_install` in `src/installer/rdcu_inst_eng.c`). The manual instructions in `steps_9x` use the install root for the UAS device.

## Workaround

1. In Device Manager, use Update Driver for the UAS device and point it at `C:\RDCUSB\USBDRV\uas\98-me` for `rdcuas.inf`. Restart Windows.
2. When Windows finds the disk child device (`RDCUUAS\IosDisk`, named "USB Attached SCSI disk (RDC)" in `rdcuasio.inf`), point the hardware wizard or Update Driver at the same folder. The child may appear under Other devices with a yellow mark. This installs `RDCUASIO.PDR` into `C:\WINDOWS\SYSTEM\IOSUBSYS`. Use the wizard or Update Driver because `rdcuasio.inf` has no `DefaultInstall` section for right-click Install.
3. Restart Windows again. The drive letter appears.

If a different install folder was chosen, use the same UAS subfolder there. If Setup did not copy the files there, use `USBDRV\uas\98-me` in the extracted download. For Bulk-Only drives, the matching pair is `rdcumsc.inf` and `rdcumsio.inf` in the extracted download's `98-me` folder. Storage attached through Thunderbolt or USB4 that enumerates as USB storage uses the same procedure for its storage protocol. That route was not verified.
