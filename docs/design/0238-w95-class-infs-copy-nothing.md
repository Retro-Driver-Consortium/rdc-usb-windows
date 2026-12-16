# 0238 - Windows 95: the class INFs copy nothing

Status: proposed; coded and read in guests by the lane that wrote it (single emulator readings, [w95-osr2-restart-prompts.md](../testing/w95-osr2-restart-prompts.md)); to be read by one independent review before merge.
Scope: Windows 95 OSR2 and the first release, the class INFs of the `winwdm` package; issue [0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md).
Extends records 0071 and 0232; they stay as written.

## 1. What this record is

After the installer's restart, OSR2 asked for the driver disk for the stick and the keyboard (an Insert Disk box and a Copying Files box for `rdcumsc.sys`), though the installer had already placed every image. This record makes the class INFs' Windows 95 sections copy nothing, and says what the readings showed about the prompts that remain.

## 2. What the readings found

1. The Windows 95 (undecorated) install sections of `rdcuhdu.inf`, `rdcumscw.inf`, `rdcumsio.inf`, `rdcuserw.inf`, `rdcunetw.inf`, `rdcuprnw.inf`, `rdcuau95.inf` and `rdcumd95.inf` carried `CopyFiles`. The installer puts the INFs in `INF\OTHER`, so SETUPX took Windows' SourcePath as the source and asked for the disk. Control (unchanged package): two Insert Disk and two Copying Files boxes. Package with `CopyFiles` removed from those sections: none, the stick bound to `rdcumsc.sys` and the keyboard to `rdcuhdu.sys`.
2. The Update Device Driver Wizard itself remained for the compatible-id matches (`USB\Class_08`, `USB\Class_03`) with the INFs in `INF\OTHER`; moving the INFs to `WINDOWS\INF`, or deleting the driver index after the install, left it open. Adding a hardware-id line for the emulator's own stick and keyboard removed it (the exit-0 leg). So the wizard follows the kind of match, and a product INF cannot carry the hardware id of every user's device.
3. On the first release the root hub, matched by its hardware id, never gets a driver after the restart and the four-choice New Hardware Found box is shown, in every variant read (see the test record).

## 3. What changes

1. The Windows 95 install sections of the class INFs and `rdcunetw.inf` have no `CopyFiles`; the NT sections keep theirs. Each says the installer already placed the image.
2. The Windows 95 storage-unit INF is the Windows-owned `rdcumsiw.inf` (`src/wdm/class`), the shipped `rdcumsio.inf`'s Windows 95 form without the copy, in the `winwdm` package. The function drivers' `rdcumsio.inf` stays in the 98-me package unchanged. The installer's file table, `mscInfName`, `make-packages.ps1`, `build-class.ps1` and `check-wwinf.ps1` use the new name; `check-wwinf.ps1` now requires the Windows 95 form not to copy and the NT form to copy. An install that recorded `rdcumsio.inf` in INF\OTHER retires it after the replacement is installed.
3. The rig's prompt-is-FAIL mode lists the OSR2 wizard and does not fail on it; Insert Disk and Copying Files boxes fail, and the stick and keyboard must be bound to this package's drivers.

## 4. What stays

- The wizard on OSR2 for devices matched by compatible id (Next, Finish); the installer's documented limits for the first release's root hub.
- Windows 98 SE and ME and NT: no INF or installer behaviour changes there.

## 5. xHCI98

xHCI98 has no Windows 95 support. On 98 SE and ME it removed the wizard's Insert Disk by placing the images in `SYSTEM32\DRIVERS` before the wizard; the wizard stays unless the opt-in SilentInstall capability is used. rdc-winwdm does not map SilentInstall to CONFIGMG on Windows 95, so the wizard cannot be silenced the same way here.

## 6. Tests

Host: `test_w95`, `test_parts`, the other installer suites, `check-wwinf.ps1` and `tests/test-checks.ps1` (altered copies for the new rule). Guest: see the test record.

## Amendment for rdc-winwdm 1.4

The maintainers dropped the Windows 95 and Windows NT 3.1 to 4.0 USB4
networking route before release. rdc-winwdm 1.4 has no NDIS host. The
hosted miniport INF and package parts described here are retired.
USB4 networking requires Windows 98 SE or later. The connection manager
still serves Windows 95 and Windows NT 3.1 to 4.0.

Setup removes the old miniport files on upgrade using the installed
file records and the existing ownership checks. The hosted connection
manager settings that enabled the miniport are retired. Verify that
the older Setup routes no longer offer networking, that an upgrade
removes the recorded files, and that the native routes still carry
and offer the miniport.
