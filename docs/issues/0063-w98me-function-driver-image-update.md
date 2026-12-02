# 0063 - Windows 98 SE and ME, Setup exits with code 2 when a function-driver row is selected

**State:** Fixed in 0.1.2.0. Seen in emulation on 0.1.1.0 in a Windows 98 SE serial-driver upgrade test and its retry (two runs).

## Seen

In the Windows 98 SE serial upgrade test and its retry, Setup reported "installed image update failed" and exited with code 2.

In 0.1.1.0, selecting an affected row on Windows 98 SE or ME can produce the same error on a fresh install or an upgrade. The message starts with "`<file>.sys`:" or with "rdcupad:" for gamepad. The rows are offered unticked on a fresh install and cover serial, MIDI, gamepad, audio, webcam, experimental UAC1 when offered, and printer on Windows 98 SE only. Setup still copies the files, adds their folder to `DevicePath` when it fits (issue 0062), and continues with the Bulk-Only storage and UAS rows. On upgrade, the error skips the installed image update, a regression of [issue 0060](0060-upgrade-keeps-old-drivers-bound.md) for the affected rows.

## Cause

Setup writes the staged package's local media folder into field 4 of the copied INF's `[SourceDisksNames]` rows (design record 0002, section 9.9). In `src/installer/rdcu_inst_eng.c`, `copy_one` calls `flat_inf_copy`, which calls `flat_inf_bytes`, to write the changed 9x INF. Later `cls_install` calls `fn_apply_image_9x` through `fn_apply_image`. In 0.1.1.0, its `fn_apply_flat_file` check compares the staged INF with the original package bytes from `pkg_src` and rejects Setup's own valid INF before checking the SYS file or looking for an existing binding. On Windows 2000 and later, `fn_apply_image` uses the NT path, so this error does not affect those systems.

In 0.1.2.0, Setup verifies the staged INF byte for byte against the expected local media projection. It also verifies that the INF and SYS are in the copy journal and that the staged SYS matches the package.

## Workaround for 0.1.1.0

Ignore this exit code when Setup reports the installed image update error. After an upgrade, use Device Manager > Update Driver and point it at `C:\RDCUSB\USBDRV\<kind>\98-me` (use `C:\RDCUSB\USBDRV\test\uac1\98-me` for experimental UAC1). For a device with no driver, plug it in and point the hardware wizard at the same folder when prompted. Then restart Windows. Use the same subfolder under the install folder chosen in Setup if it differs. You can also leave the affected rows unticked. Uninstalling 0.1.0.0 first does not avoid the error.
