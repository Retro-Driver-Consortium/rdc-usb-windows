# 0295 - Windows 98 SE and ME: the silent install turned on at a first install, and USB disks at the uninstall

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Section 2's rule is decided by the maintainers ("only new installs"). The texts are approved by the maintainers. Related: [issue 0127](../issues/0127-w98me-uninstall-leaves-usb-disk-without-driver.md), [issue 0128](../issues/0128-w98me-silent-install-not-turned-on-by-setup.md), [notes on SilentClasses](notes-silentclasses.md).

## 1. Why

Windows 9x QuickInstall, and the USB storage drivers it brings, put an entry for USB disks in `SilentClasses`: a new flash drive installs without the wizard. Behind `rdcuxhci.sys` the wizard came for each, since `RdcUsbSilentInstall` is 0 by default.

## 2. The silent install

Setup writes `RdcUsbSilentInstall` = 1 under `HKLM\System\CurrentControlSet\Services\RdcUsb` when all of these hold (`inst_silent_propose`):

- Windows 98, 98 SE or ME.
- `SilentClasses` has an entry that a SCSI, Bulk-Only disk matches, among the first 32 the driver keeps.
- The package has no Add/Remove Programs entry: the run is not an update.
- The value is absent under `Services\RdcUsb`.
- No controller with an entry in `Enum\PCI`, plugged in or not, has the value in its driver key. The INF writes a 0 there, and the USB Tree may too: the two cannot be told apart, so it is kept.
- The user did not set the value in this run.

`SilentClasses` is only read. The Settings page shows the proposed 1 as chosen: left so, or picked again after a 0, it stays Setup's own 1. A 1 the user gives with `/set`, or sets where Setup proposes none, is the user's: Setup then also merges its own list. The whole rule is asked again after the user's confirmation, before the first change. The list's entry and the machine-wide value are asked once more just before the write. The registry has no test-and-set, so a choice the USB Tree saves in the instant between the two is lost. The Summary page and the log say it in one line. The uninstall deletes the value with the other machine-wide ones.

| Case | Result |
|---|---|
| Update from an earlier version | Never turned on; the USB Tree sets it |
| Earlier version uninstalled, then a new install | A first install: turned on |
| The same, with a controller's old driver key (and its 0) left behind and no `Enum\PCI` entry naming it | Turned on. No driver reads that key. It is not changed |
| An `Enum\PCI` entry still naming a driver key with a 0, as after an install by hand | Not turned on |
| A first install that stopped after its controller had its driver | Not turned on: the key has the INF's 0 |

## 3. USB disks at the uninstall

The uninstall removes every device entry on `rdcumsc.sys` with its disk or CD entries, plugged in or not, before the driver's files go. Entries on other storage drivers stay. Windows looks for another driver only for a device that has no entry.

Where the helper cannot run, the devices are removed by hand in Device Manager, which shows only what is plugged in. A USB disk that is not plugged in then does not stop the uninstall. Its entry stays, and Setup says what to do if it has no driver later.

## 4. Limits, known and kept

- A value the user sets at a controller in the middle of the install run, after the confirmation, is not told apart from the INF's own 0: the machine-wide 1 is then in force.
- On the Settings page a value picked away from what is in force and back again is no choice, as for every other setting.
- With no USB 3 controller in the computer yet, the value is written for one to come. The Settings page has no row for it then; the Summary names it, and `/set RdcUsbSilentInstall=0` or the USB Tree turns it off.
- Another build of `rdcumsc.sys` put in by hand is not the package's file: the uninstall stops at it and keeps it with its INF, after the entries on it were removed. Windows finds those devices again with it when they are plugged in, or at the next start.
- A USB disk plugged in between the uninstall's last look at the devices and the removal of the driver's files can bind to the driver once more. That holds for every driver of the package. Removing the device in Device Manager and plugging it in again puts it right.

## 5. Tests

Host suites `test_trset` (the rule), `test_x98_inst` (the uninstall's order) and `test_silreg` (the list in the programs). In guests with Windows 9x QuickInstall: a first install, two new flash drives, a CD drive and a mouse with no wizard, the uninstall, and the flash drives back on Windows' other storage driver.
