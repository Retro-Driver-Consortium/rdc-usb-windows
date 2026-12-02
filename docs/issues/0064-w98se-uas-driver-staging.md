# 0064 - Windows 98 SE, a late UAS disk has no drive letter

**State:** Open (fix awaiting guest reading). Reported on Windows 98 SE hardware with 0.1.1.0. The unbound late-arrival case was reproduced in a single Windows 98 SE emulator reading.

## Seen

On Windows 98 SE, a late UAS disk has no drive letter. The drive was absent during Setup in the reported case. The 0.1.1.0 Setup log shows the UAS step completed, with the RDCUAS.SYS replacement queued, rdcuasio.pdr copied to SYSTEM\IOSUBSYS and rdcuasio.inf copied to INF. The earlier xHCI98 run detected an xhciuas device and xhciuas.inf (RDCUINST.LOG lines 48 and 63). By the 0.1.1.0 run the staged INF reported at line 2085 was RDC's own rdcuxhci.inf. Line 2353 was the plan. Lines 2481-2482 and 3533-3535 record the queued image and file placement. RDCUINST.LST lines 11-14 list the UAS parent and IOS child files.

In 0.1.1.0, when Setup's helper fails to install a UAS disk, its manual instructions point the hardware wizard at the install root. In 0.1.2.0, the Specify a location, Have Disk and Copy files from prompts point at USBDRV\98-ME under the chosen install folder, where rdcuas.inf belongs. If the local INF is missing, the prompts also name USBDRV\UAS\98-ME in the extracted download.

## Cause

With xHCI98 removed by its own uninstall, RDC Setup 0.1.1.0 with
the drives disconnected returned restart required. After restart and
connection, the UAS parent had no driver binding, USB Tree reported
problem 1, and the New Hardware wizard waited. There was no drive
letter. The installer had supplied a DevicePath source and placed the
driver images. It had left the UAS parent INF outside the Windows INF
search used for the automatic install.

On Windows 98 SE and ME, 0.1.2.0 prepares the UAS parent and IOS child
INFs in Windows INF search with their driver files already placed or
queued for restart. It also retains the shared DevicePath source.
Setup offers to clear verified stale driver bindings of disconnected
USB devices, including during an upgrade from xHCI98. That upgrade's
journal handles the xhciuas bindings when replacing xHCI98 UAS. After
a separate xHCI98 uninstall, Setup offers to clear a verified disconnected
xhciuas Driver value once the replacement is ready and committed.
Setup keeps the Enum key, working vendor bindings, and the Windows
drive, and records the old binding before clearing it.
Setup withdraws the logon disk check left by earlier 0.1.2.0 candidates.
The check is deferred under [design record 0126](../design/0126-windows-9x-storage-bindings.md)
because it wedged Windows 98 SE at first logon. For a missing letter,
follow the steps below.

To undo a binding clear before reconnecting the drive, open Regedit and
find the instance ID under HKLM\Software\RdcUsb\StaleUsbBindings. Copy
that string's data to the Driver string value under HKLM\Enum\<instance ID>
if Windows has not already assigned a driver. Keep the registry backup
until the drive works. If Setup cannot trace the Windows drive, it
leaves the stale bindings alone. Use the Device Manager steps below.
Uninstall keeps an undo entry while its Enum key exists with no Driver
value. It prunes completed or obsolete entries and removes the journal
key when empty. The RdcUsb install key is removed when empty.

## Workaround

On Windows 98 SE and ME, connect your USB drives and docks before running Setup so Setup can bind them. Keep the dock and drive connected during recovery. If a drive was used with xHCI98 before, Windows may keep its old driver entry. In Device Manager, remove that drive or use Update Driver with the folder below, then restart. Do not remove the device that holds the Windows drive.

Before updating the parent, check CompatibleIDs under HKLM\Enum\USB.
Prot_62 identifies UAS. For Prot_50, use the Bulk-Only driver instead.
Back up the registry with scanreg /backup before editing it.

1. In Device Manager, use Update Driver for the UAS device and browse for `rdcuas.inf` in `C:\RDCUSB\USBDRV\98-ME` in 0.1.2.0 or `C:\RDCUSB\USBDRV\uas\98-me` in 0.1.1.0. Restart Windows.
2. When Windows finds the disk child device (`RDCUUAS\IosDisk`, named "USB Attached SCSI disk (RDC)" in `rdcuasio.inf`), point the hardware wizard or Update Driver at the same folder. The child may appear under Other devices with a yellow mark. This installs `RDCUASIO.PDR` into `C:\WINDOWS\SYSTEM\IOSUBSYS`. Use the wizard or Update Driver because `rdcuasio.inf` has no `DefaultInstall` section for right-click Install.
3. Restart Windows again. If there is a disk entry but still no drive letter, check that the disk has an MBR and a FAT16 or FAT32 partition.

If a different install folder was chosen, use the corresponding subfolder there. If Setup did not copy the files there, use `USBDRV\uas\98-me` in the extracted download. For Bulk-Only drives, the matching pair is `rdcumsc.inf` and `rdcumsio.inf` in the extracted download's `98-me` folder. Storage attached through Thunderbolt or USB4 that enumerates as USB storage uses the same procedure for its storage protocol. That route was not verified.
