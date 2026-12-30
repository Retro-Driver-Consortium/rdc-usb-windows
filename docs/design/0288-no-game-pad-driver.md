# 0288. Setup carries no game pad driver

Status: Proposed.

The maintainers: the game pad drivers are removed, as rdc-winhid now carries them; dropping the hand-installed Xbox One and Series driver for Windows 8 to 11 is accepted. rdc-usb-function-drivers records its side as its record 0115. This ships only after the rdc-winhid release that carries the pads is published.

The function drivers' 0.2.3.0 must have their commit `794c9f3d` merged in before this repository pins it.

## What changes

- The package carries no `USBDRV\gamepad` file: the pinned release's `gamepad/` files are declared omissions of the download inventory, and its rows are out of `scripts/class-release-files.sha256`. Setup offers the game pad row on no system and shows no line for it.
- The x64 game pad catalog's digest stays in the installer as a fixed value, for the removal.

## What stays

A pad that an earlier release set up is not touched by the new version.

- A run of Setup, an update included, neither installs nor withdraws the game pad row, whatever its tick or the Windows version: the row is for removal only. Before this record a run withdrew the row where it was unticked or where it did not serve the system (Windows 7 and later after an upgrade of Windows).
- The uninstall takes the row back as before: Setup's own package goes where no device uses it, and stays, with what it needs, where one does. `rdcupad.sys` is not deleted.
- Interrupted runs of an earlier release are recovered as before.
- Setup offers, copies and applies no game pad file that the folder it runs from may still hold.
- An older command line that names `rdcupad` (`/drv:`, `/nodrv:`) is still taken; the choice does nothing.
- Not changed: an update replaces Setup's own copies of the package, the install folder's on Windows 98 SE and Me and the Have Disk copy on Windows 2000 and later, so its copies of the pad files there go with it; the driver Windows installed for the pad stays. The uninstall removes Setup's copies and checks devices and the shared certificate as before.
- The USB Tree keeps the pad's settings.

The install code of the row stays in the installer and no package reaches it.

## Testing

Host: `test_ext_eng`: an unticked row and a Windows the row does not serve keep the earlier package, and a package without the driver shows no line; each fails on the earlier installer. `test-class-release-infs.ps1`, `test-cut-run.py` and the inventory group of `test-checks.ps1`. The upgrade gate's judge expects a pad the candidate no longer carries to keep the earlier release's driver and to start (`test_upgrade.py`). Guest: Windows 98 SE, 2000 and XP with rdc-usb-windows 0.2.2.0 and a working pad, updated and then uninstalled; owed.
