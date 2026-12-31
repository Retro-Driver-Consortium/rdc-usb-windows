# 0128 - Windows 98 SE and Me: Setup could not turn the silent install on

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Fixed; Setup also turns it on by itself where Windows is already set up that way.

## What was seen

`RdcUsbSilentInstall` set to 1 in Setup's Settings: "D:\RDC\tools\silent\RDCUSIL.REG cannot be read: silent install is not turned on", and Setup ended with "Not everything is done". No download has that file. The same setting in the USB Tree works, because the Tree carries the list itself.

## What was done

- Setup's programs carry `rdcusil.reg` as a resource, as the USB Tree does. The package check stops when one of them does not (`Test-SilentList`, `scripts/make-packages.ps1`).
- Windows 9x QuickInstall and the USB storage drivers it brings fill `SilentClasses` with an entry for USB disks, so that new ones install without the wizard. Behind `rdcuxhci.sys` the wizard came for each, since the driver's own switch was off. Setup now turns the switch on by itself on 98 and Me when `SilentClasses` has an entry a Bulk-Only SCSI disk matches.

The rule is [design record 0295](../design/0295-silent-install-on-9x-first-install.md).

## Read in guests

Windows 98 SE, 98Lite and ME from QuickInstall 1.1.0 with its driver library, one emulator reading each. A first install turned the setting on, and new flash drives installed with no wizard on the xHCI controller; on 98 SE a CD drive and a mouse too, on ME a CD drive. On 98 SE the uninstall deleted the value. After 0.2.3.0 was installed and uninstalled, a new install turned it on, also with an old driver key left behind that held a 0.

Behind `rdcuehci.sys` the wizard comes for each new device: that driver has no silent install.
