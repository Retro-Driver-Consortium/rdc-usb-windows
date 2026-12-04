# 0075 - Windows 98 SE and ME, a UAS drive can freeze the system under heavy benchmark loads

**State:** Fixed in 0.1.3.0 on Windows 98 SE (maintainers); Windows ME proof still owed. Known issue of 0.1.2.0 with a workaround. Seen on Windows 98 SE with two bridges; Windows ME shares the same storage path and was not read.

## What was seen

A maintainer's real laptop (Intel 400-series mobile xHCI controller, drive on a root port) under Windows 98 SE with the 0.1.2.0 release candidate: the first test of CrystalDiskMark froze the whole system. The drive is a UAS drive on an ASMedia bridge (`174C:5106`). The same drive worked under xHCI98 3.6.0.0 on the same machine. A quick save of the USB Tree taken after the restart showed an idle, healthy UAS drive and no benchmark read in it.

## What the readings show

- The same freeze came with a second drive, an SM2320 bridge (`090C:2320`), whose trace showed the UAS pipes open and no transfer error, so the ASMedia bridge's transfer error and refused recovery seen in some runs are not needed for the freeze.
- Windows XP with the same 0.1.2.0 drivers ran CrystalDiskMark on a UAS SM2320 drive at 350 MB/s and more (maintainers' reading), so the shared controller and stream code is not the cause; the failure is in the parts only Windows 98 SE and ME use.
- A Bulk-Only reading made with `RdcUsbForceBulkOnly` set to `1` first looked clean and then froze; the reading was taken without the restart that makes the setting apply, so it does not count. A SanDisk Bulk-Only stick ran CrystalDiskMark without errors on the same laptop. The frozen drive then ended in Windows' "Disk Write Error" screen when the drive was unplugged, the pending write completing with an error on removal.
- An earlier suspicion of the 9x storage side's reserve, refill, retry and watchdog code (0.1.2.0) is not what the emulator reading showed.

## Cause

Under UAS write load the Windows 98 SE and ME worker thread of the storage unit stops being scheduled, so a request that was queued is never launched. The system then waits on the request until the I/O supervisor times it out and reports "Disk Write Error". The same drives on Windows XP are not affected. This was reproduced in the emulator (QEMU 98 SE with `usb-uas`, small piece sizes) and read in the traces; a lost wakeup in the worker's wait was the first candidate, and the fixes that targeted it (a single event wait, a polling backstop, a raised thread priority) did not cure it, which pointed to the thread not running at all.

Open point: why the I/O supervisor's own timeout did not rescue the real machine. On the real laptop the system stayed frozen until the drive was unplugged. The emulator shows the timeout firing after about 21 s. Not established.

## xHCI98

xHCI98 3.6.0.0 ran the same drive without the freeze. Whether xHCI98 carries a UAS path equivalent to the one suspected here was not read.

## Workaround

Set `RdcUsbForceBulkOnly` to `1` so the drive uses Bulk-Only mode ([Settings](../using/settings.md)); unplug and plug in the drive after the change.

## Fix

Fixed in 0.1.3.0 (rdc-usb-function-drivers' design record 0089, `uas-own-ios-async-data-path`, and its test record `docs/testing/uas-own-ios-async.md`; function-driver commit `2b170169`): on Windows 98 SE and ME the UAS disk's read and write pieces are submitted and completed from the calldown DPC through a non-blocking bridge, so no worker thread sits in the hot path; other commands keep the worker. Windows NT, 2000 and XP are unchanged.

- Real hardware (maintainers, the laptop above, Windows 98 SE, SM2320 `090C:2320`): CrystalDiskMark finished, 3.46 GB moved, no freeze, no errors.
- Emulator: the stalling reproduction, which stalled in 6 of 6 tries before, ran clean in 4 of 5 after, with one transient 30 s pause that is still being explained.
- Not yet read: Windows ME, and the ASMedia `174C:5106` drive with the fix.

The speed of the fixed path is about 80 MB/s, tracked in [0079](0079-w98me-uas-throughput.md).
