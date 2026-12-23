# 0082 - Windows 95 OSR2, the restart after the install asks for the driver disk

**State:** Fixed for the Insert Disk and Copying Files boxes by design record [0238](../design/0238-w95-class-infs-copy-nothing.md) on 0.1.3.0 (single emulator readings, [w95-osr2-restart-prompts.md](../testing/w95-osr2-restart-prompts.md)). Open, documented, for the Update Device Driver Wizard itself (OSR2) and for the first release's root hub box (RTM). Emulator readings only.

## What was seen

On Windows 95 OSR2 in QEMU, after the installer's restart the stick on the xHCI controller and its HID keyboard each opened the Update Device Driver Wizard, and the wizard then showed "Insert Disk" and a Copying Files box for `rdcumsc.sys` ("could not be found"). The files were already in `SYSTEM32\DRIVERS`. On Windows 95 first release (RTM) the restart shows the four-choice New Hardware Found box for the root hub, and no driver is bound to it.

## Cause

- The Windows 95 (undecorated) install sections of the class INFs had `CopyFiles`. The installer puts each INF in `INF\OTHER`, so SETUPX takes Windows' own SourcePath (the Windows CD folder) as the source and asks for the disk, though the image is already in place.
- The wizard itself comes from the match: a compatible-id match (`USB\Class_08`, `USB\Class_03`) opens it on OSR2 whether the INF is in `INF\OTHER` or `WINDOWS\INF` and whether or not the driver index is rebuilt; only a hardware-id match avoids it (the readings in the test record). The root hub, matched by its hardware id, gets only the plain New Hardware Found box that closes by itself.

## What changed

The Windows 95 sections of `src/wdm/class/*.inf` and `src/wdm/net/rdcunetw.inf` copy nothing (NT sections keep `CopyFiles`); the storage-unit INF for Windows 95 is the Windows-owned `rdcumsiw.inf`. With it the stick binds to `rdcumsc.sys` and the keyboard to `rdcuhdu.sys` with no Insert Disk and no Copying Files box.

## What stays

The Update Device Driver Wizard stays on OSR2 for devices matched by compatible id: Next and Finish complete it, and it asks nothing about the files. The test rig lists it and does not fail on it. Windows 95 first release still shows its four-choice box for the root hub (see the test record for the readings). It binds the hub, and a serial adapter in the same way, when the driver-from-disk choice is given `C:\WINDOWS\INF\OTHER`; no file is asked for (one emulator run, first release, xHCI, FTDI adapter). [The steps for the user](../using/install-winwdm.md#first-release-the-new-hardware-found-boxes) are in the install guide. Having Setup refresh Windows' driver index was tried and does not help: in both runs the index files' contents were the same after it as before Setup, and the box stayed ([design record 0287](../design/0287-w95-driver-index-refresh.md)). Why the first release finds no driver by itself is not known, and the manual steps are the answer.

## xHCI98

xHCI98 has no Windows 95 support. On Windows 98 SE and ME its answer to the class wizard's Insert Disk was to place the images in `SYSTEM32\DRIVERS` before the wizard runs; the wizard itself stays unless the opt-in SilentInstall capability is used. This record's fix is the same idea: nothing is left for the wizard to copy.

## Workaround

None needed on OSR2 once the fix is in; on the first release, the steps above. Before the fix, point the Insert Disk box at the package's `winwdm` folder.
