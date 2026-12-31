# 0126 - Windows 98 SE with Microsoft's later USB files: the storage driver is not updated, or left out

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Changed in Setup. Read in guests; not yet confirmed on the reporter's PC.

## What was reported

A Windows 98 SE made with Windows 9x QuickInstall, updated from 0.2.2.0 to 0.2.3.0. The controllers work. The USB DVD drive has no drive letter, and Windows asks about each new flash drive. In the USB Tree report the drive's `RDCUMS\GENCDROM` entry has `InfSection` `NoDriver` and 0.2.2.0's date: the storage driver's files are 0.2.2.0's.

Setup 0.2.3.0 logged "unknown or inconsistent" and, with the storage box ticked, "rdcumsc: copied only: service could not be read".

## Cause

Four findings, in the order Setup meets them:

1. `NTMAP.SYS`, `USBD.SYS`, `USBHUB.SYS`, `UHCD.SYS` and `OPENHCI.SYS` were Microsoft's later versions (4.10.2223 to 4.10.2228). The classifier knows 98 SE's first ones and NUSB's, took these for a mixed NUSB, and Setup then left USB storage alone. On a first install the storage driver was left out for the same reason, and a flash drive had no driver.
2. The drives had been given `rdcumsc.sys` in the hardware wizard, from a folder. Windows keeps that INF as `INF\OTHER\Retro Driver Consortiumrdcumsc.inf` and records it by its short name (`RETROD~4.INF`). Setup compared the name with `rdcumsc.inf` and took the driver for another maker's.
3. `rdcumsc.sys` in `SYSTEM32\DRIVERS` was then one that no selection of an earlier Setup run names, and Setup does not replace such a file. Found in a guest, once 1 and 2 were changed.
4. The older INFs in `INF\OTHER` would have stayed. The older `rdcumsio.inf` gives a CD or DVD drive no driver.

"Confirm this list to be offered the RDC storage driver" in the note had nothing behind it.

## What was done

- A present file that 98 itself has, in bytes of no NUSB version, is no sign of a storage installation (`updated`, `src/installer/rdcu_inst_nusb.c`). A storage file, a USB 2.0 file, one of NUSB's versions, a file that cannot be read, or a drive on another driver still is.
- A drive and its unit are this project's when the text of the INF their driver key names says so, as was done for UAS.
- Setup replaces an `rdcumsc.sys` that no run recorded when this project's INF, no newer than the package's, is in `INF\OTHER` and every device on the driver is bound through one of this project's INFs.
- After that it writes the package's INFs over older ones in `INF\OTHER`, in place, so that the short names stay. Backups go once Windows' driver index is rebuilt; a run that ended before that is undone by the next one. The uninstall, and a run that withdraws the driver, remove these INFs.
- The texts for an unknown storage installation say that the RDC driver is not installed, and promise no confirmation. A run that updates the driver says so.

A DVD drive that had no driver needs nothing more: 0.2.3.0 and later give its unit a new instance id, and Windows installs it from the new INF when it next sees the drive (function drivers, design record 0034, section 2.17).

Windows 98 first edition has the same classifier and is changed with it. Windows ME uses its own storage driver, and Windows 95's Setup does not classify storage and always puts its INFs in `INF\OTHER` itself: neither has this fault.

Host suites: `test_nusb`, `test_ext_eng`, `test_infours`.

## Read in guests

Windows 98 SE in QEMU with Microsoft's five later USB files, on an xHCI controller, a flash drive and a DVD drive on USB:

- 0.2.2.0, then 0.2.3.0: the fault as reported. The storage box was ticked, the log said "copied only", and 0.2.2.0's files stayed.
- From that state, Setup with the change, the DVD drive not connected: `rdcumsc.sys` and both INFs in `INF\OTHER` were the package's. After the restart the DVD drive had its letter with no window to answer, and the flash drive kept working.
- 0.2.2.0 straight to Setup with the change, the DVD drive connected: the same.
- A first install on a system made by QuickInstall without its driver library: the storage driver was installed, and the flash drive and the DVD drive had letters.
- A system with NUSB 3.3: the storage box is unticked and the installation is left alone.

NUSB 3.6 and Windows 98 first edition were read in the host suites only.

## With 0.2.3.0 as released

Running Setup again does not help. In Device Manager, update the driver of "USB mass storage (bulk-only) (RDC)" and then of "USB CD or DVD drive (RDC)" with Have Disk and the download's `98-me` folder, and restart. If Windows asks for the disk "Retro Driver Consortium drivers", give the same folder again.

## Limits

- A storage INF that someone renamed before installing it is not refreshed.
- On ports of an EHCI controller each new flash drive opens the hardware wizard (Next until Finish); `RdcUsbSilentInstall` is for USB 3 controllers.
