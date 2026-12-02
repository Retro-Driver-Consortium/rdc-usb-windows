# 0060 - Installing over an older release keeps old drivers bound

**State:** Fixed in 0.1.1.0 on Windows 2000 and XP and for Bulk-Only storage and the controller drivers on Windows 98 SE and ME. UAS on Windows 98 SE and ME is not claimed: its upgrade has not been read there ([issue 0064](0064-w98se-uas-driver-staging.md)). Automatic replacement of the affected Windows 98 SE and ME function-driver images regressed in 0.1.1.0 ([issue 0063](0063-w98me-function-driver-image-update.md)). Automatic upgrades on Vista through 10 remain open and are planned for the next release.

## Seen

An upgrade could leave the older MIDI, audio, printer, serial, video, USB Audio 1.0 test or gamepad driver bound. In-use mass storage on Windows 98 SE and Me and INF-only driver entries could also keep the old files or bindings. On Vista through 10, updating the core drivers and UAS required `/restage`.

## Cause

The WININIT, forced update and `/restage` paths inherited from xHCI98 covered its own drivers. The function-driver rows added after the split could install the drivers but did not replace images or refresh INFs for devices that were already bound.

## Fix

The shared image apply (`2e197a93`), driver-store restage (`a811b3d4`) and INF-only refresh (`6030ec69`) changes are in `bdc8bb666353a61e9b1e8f610a6458ba5b129ec5`, integrated as `6f5ee4b88e573add79612851c8158cd53ef5fc54`. Windows 98 SE and Me can queue replacement of in-use mass-storage files for restart. Windows 2000 and XP replace older drivers automatically. On Windows 98 SE and ME, automatic replacement covers Bulk-Only storage and the controller drivers; a 98 SE UAS upgrade has not been read. The media-path rewrite in design record 0002, section 9.9, prevents automatic replacement for the rows in issue 0063.

The emulator upgrade readings at `231e928fb99e06f3117e8efc307a848827dccf3b` passed for serial and mounted Bulk-Only storage on Windows 98 SE (no UAS disk) before the 0.1.1.0 media-path rewrite, and for MIDI, the CDC INF-only refresh, UAS and gamepad on XP. A repeat Setup run on XP kept the updated gamepad driver without reinstalling it. A fresh Windows 7 x64 install verified the function-driver certificate and UAS disk I/O.

On Vista through 10, run `INSTALL.BAT /restage` after installing 0.1.1.0 over 0.1.0.0, or uninstall 0.1.0.0 first. Automatic restaging and applying the release's function-driver entries on these systems are planned for the next release.
