# The NT 3.1 to 4.0 driver with rdc-usb-class-drivers a5592e7: a USB CD

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/class.commit` moved to rdc-usb-class-drivers `a5592e746c0df2c2f4a9fc32241936e695b29d18` (its merge of the maintainers' answer to rdc-usb-dos question 179, "report refusals"; that repository's record 0004, section 10): on a CD slot (type 5) alone, START STOP UNIT and PREVENT ALLOW MEDIUM REMOVAL that the device refuses with ILLEGAL REQUEST are returned by the storage core as the failure, with the sense data, instead of as success. `src/nt/ntscsi.c` passes Windows' own SCSI requests to that core without looking at them, so the CD class driver (`cdrom.sys`) now sees such a refusal as an error, as from a real SCSI drive. `src/nt/core.commit` is unchanged (rdc-usb-core `1fbca9085b74d03bff78d8cff3590734262b19fe`). Every reading here is an emulator reading, in QEMU, and a single one; nothing was read on a real machine or with a real USB CD drive.

## Answer

- **The build and the checks hold at the new pin.** `rdcuusb.sys` 262,428 bytes (the size at the pin before, `docs/testing/rdcu-nt-pin6-readings.md`), no compiler or linker warning, 69 imports, each in its list; the arrival check 0 differences; the host suites 26, 0 failures.
- **A USB CD works through the driver on NT 4.0 SP1 and NT 3.51.** With QEMU's usb-storage on an ISO as the one USB storage device, the driver bound it as a type 5 slot ("msc 3 lun 0: slot 0, type 5, 'QEMU     QEMU CD-ROM'"), the CD had a drive letter with its volume label (Explorer on NT 4.0 SP1 showed "Rdcucd (H:)"), its root was listed and a 204,923-byte file copied off it compared equal (`fc /b`: "no differences encountered"), on UHCI on both systems and on EHCI on NT 4.0 SP1.
- **The refusal path was reached, and Windows sees it as an error.** QEMU's CD refuses an eject while its medium is locked (sense 5/53/02, ILLEGAL REQUEST, "removal prevented"), so this emulated drive does refuse. The CD class driver's own requests, one after the other on the CD's letter: lock the medium (ok), eject while locked: **failed, error 1 (`ERROR_INVALID_FUNCTION`)**, unlock (ok), eject (ok, QEMU's tray open). The driver's log, on every reading with the new pin, holds five lines "disk 0: command 1b lba 0 count 0 (0 bytes) failed: srb 84 scsi 02 sense 5/53/02, 0 bytes done" for that one eject (command 1B is START STOP UNIT; SRB status 84 is an error with autosense valid; five identical failures, taken to be the CD class driver's retries). With the pin before, the same sequence on the same guests: eject while locked **ok, error 0**, no failed line in the log; the refusal was reported as success.
- **QEMU's CD accepted PREVENT ALLOW MEDIUM REMOVAL every time.** No reading reached a refused PREVENT ALLOW MEDIUM REMOVAL: QEMU's scsi-cd accepts every lock request (it keeps a lock flag), so that half of the change was not read, here or with the pin before.
- **A CD unplugged and plugged in again** worked on UHCI on both systems, as before. On EHCI on NT 4.0 SP1 it did not: the driver logged "msc 2 lun 0: no free disk slot (RdcUsbStorageMaxDisks=4)" and the CD got no slot. The pin before did the same on the same reading, so it is not from this change (see "Found beside the answer"; issue 0015).
- **Windows 2000 SP4 was not read:** this image is the driver for NT 3.1 to 4.0 (`src/nt/README.md`); Windows 2000 and XP use the WDM driver of `src/wdm`, whose class cores are not those of this folder, and `src/wdm` was not rebuilt here.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/ntcd`; the image built from the files of `src/nt` as they stand on that branch (no file of `src/nt` changed but `class.commit`); the guest scripts of `tests/guests/nt/helper` as that branch has them (`cdread.py`, `mkiso.py`, `hl.cmd` with `cdrd`, `cdmedia` and `cdej`, and `hltest.c` with `cdmedia`) |
| rdc-usb-core | `1fbca9085b74d03bff78d8cff3590734262b19fe`, the commit `src/nt/core.commit` names, a detached worktree, removed after |
| rdc-usb-class-drivers | `a5592e746c0df2c2f4a9fc32241936e695b29d18`, the commit `src/nt/class.commit` names, a detached worktree, removed after. Its change from `93e44c90825a5c5178a8f6baf53317a7811ce614` in the folders this image builds: `src/storage/rdcumsco.c`, 6 lines added, 1 changed; `src/hid` unchanged |
| The images read | new: `rdcuusb.sys` 262,428 bytes, SHA-256 `31b96642c2dcff10fb8d68068a2e2fa16b7031a7b7855833ebda3789bfa9ce61`. Before: `rdcuusb.sys` 262,940 bytes, SHA-256 `e697b03c6eb49ce6670fe18d6ef64d6629b4feea2ef5a48a02642b3dce6e6dc6`, built by `scripts/build-nt.ps1` from `dev` at `6594cdd` with rdc-usb-core as above and rdc-usb-class-drivers at `93e44c9` (a detached worktree, removed after); that tree differs from the new one in the text of copyright notices (`version.rc` and four files) and in `class.commit`; the 512 bytes between the two sizes were not examined |
| `rdcumon.exe`, `rdcuejct.exe`, `rdculog.exe` | 11,776 bytes, SHA-256 `639a0281f2af992a13e63bafa97e2234ded22c584d6c18998198f67ff2bce2dd`; 6,656 bytes, SHA-256 `b5181600f73b9c42a99b8056efcf8df678290a8b893062155bc67b608d498b00`; 3,584 bytes; both readings used the same three |
| `hltest.exe` | 7,168 bytes, SHA-256 `4bfb0813160b88bc59572ee98e6d900a5ef4ce075abc63515cbb6436315a3c8c`, built by `tests/guests/nt/helper/build.cmd`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it |
| The CD | `tests/guests/nt/helper/mkiso.py`: a 249,856-byte ISO 9660 image, label `RDCUCD`, one file `WRITE.BIN` (204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`), SHA-256 `41b9b3381adae235dfd5da84dbefbe798c2b94d838577b6d00fa2992c183aae4` |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written. Logged on as Administrator |

## How it was read

`tests/guests/nt/helper/cdread.py read`, two boots, one processor, the driver polling, with the letter helper started at logon as in `docs/testing/rdcu-nt-letter-helper.md`; NT 4.0 SP1 with `--shell explorer`, NT 3.51 with `--time-scale 3` and `--probe last`. The one USB storage device is QEMU's usb-storage on the ISO (`media=cdrom`), behind the hub on UHCI (hub port 2) and on root port 3 on EHCI at boot, and plugged in again, a new device on the same image, on UHCI at hub port 2 and on EHCI at root port 4 (the script's own choice for the reconnect, not the port it had); no stick and no other CD.

1. **Boot 1.** `lc inst boot` and `hl inst`: the driver installed as a boot-start service from `rdcuusb.reg`'s values, the two helper programs copied in; restart.
2. **Boot 2.** `hl let`: every drive letter and what it points at; the CD's is the one that points at a `\Device\CdRom`. `hl cdrd`: the root listed, `WRITE.BIN` copied to C: and compared with the floppy's. The drives shown by Explorer (NT 4.0). QEMU's `info block` (the tray and its lock). `hl cdmedia` (`hltest cdmedia`): on the CD's letter, `IOCTL_CDROM_MEDIA_REMOVAL` to lock, `IOCTL_CDROM_EJECT_MEDIA` while locked, `IOCTL_CDROM_MEDIA_REMOVAL` to unlock and `IOCTL_CDROM_EJECT_MEDIA`, each result printed. `info block` again; the driver's log (`cl log`). The CD pulled (`device_del`) and a new device plugged in on the same image (`drive_add`, `device_add`, its tray closed); `hl let`, `hl cdrd` once more; `hl cdej` (`rdcuejct` on the CD's letter); `info block`; shutdown. The driver's log is read from COM1.

The same reading was made with the image before, on the same guests, as the control.

## The readings

| Reading | System | Controller | Image | CD letter, file read | Lock; eject while locked; unlock; eject | Log lines "failed ... sense 5/53/02" | Tray after the four | Plugged in again | `rdcuejct` on the CD's letter |
|---|---|---|---|---|---|---|---|---|---|
| cd-nt40-uhci | NT 4.0 SP1 | UHCI | new | H:; root listed, file equal | ok; **failed, error 1**; ok; ok | 5 | open | H:, file equal | "Cannot open drive H: (error 5)", exit 1 |
| cd-nt40-ehci | NT 4.0 SP1 | EHCI | new | H:; as above | ok; **failed, error 1**; ok; ok | 5 | open | no slot ("no free disk slot"), no H: | not read (no CD letter) |
| cd-nt351-uhci | NT 3.51 | UHCI | new | H:; as above | ok; **failed, error 1**; ok; ok | 5 | open | H:, file equal | as above |
| ctl-nt40-uhci | NT 4.0 SP1 | UHCI | before | H:; as above | ok; **ok**; ok; ok | 0 | open | H:, file equal | as above |
| ctl-nt40-ehci | NT 4.0 SP1 | EHCI | before | H:; as above | ok; **ok**; ok; ok | 0 | open | no slot, no H: | not read (no CD letter) |
| ctl-nt351-uhci | NT 3.51 | UHCI | before | H:; as above | ok; **ok**; ok; ok | 0 | open | H:, file equal | as above |

What these say beside the table:

- **The ejected medium is gone once the eject is allowed,** with either image: QEMU's tray was open after the fourth request on every reading. What the new image changes is the second request's answer, not the end state. The tray was read after all four requests, not between the second and the third, so whether the tray stayed closed after the refused eject was not read directly; the refused command's failed lines in the driver's log and the error returned to the program are what show it.
- **Eject through Explorer was not read:** no Eject command for a drive was looked for in NT 4.0's Explorer or NT 3.51's File Manager, and none was seen on the screens kept; the CD class driver's own eject request, which is what a Windows 2000 or later shell sends, is what `hltest cdmedia` sends.
- **A second CD drive letter, left unexplained.** On NT 4.0 SP1, with the helper running, there were two CD drive letters after logon in every recorded reading with either image: G: (`\Device\CdRom0`) and H: (`\Device\CdRom1`). The CD's volume (label `RDCUCD`) is H:. G: answered "The device is not ready." to a directory listing at every NT 4.0 reading, and stayed after the CD was pulled, when H: was gone. On NT 3.51 the letter listing also showed G: and H: in the recorded readings, but G: was not opened there (see the next item), so nothing was read of it. The letters are the same with the image before, so this is not from this change. Nothing here shows that both CD objects belong to the USB slot: G: may be a CD device of the guest of its own, or a second class object for the slot; neither was checked, because the SCSI addresses of the two CD objects were not captured. Issue 0013.
- **A preliminary NT 3.51 attempt, not recorded as a reading.** The first NT 3.51 run listed G:'s root with `dir`; the guest held at a prompt for more than ten minutes and the run was ended by hand. Its artifacts were not kept. The NT 3.51 readings in the table were made after that, with `--probe last`, which reads the last CD letter (H:) alone.

## Found beside the answer

- **`rdcuejct` cannot eject a CD drive.** On the CD's letter, with the CD loaded and no lock held, it printed "Cannot open drive H: (error 5)" and exited 1, on NT 4.0 SP1 and NT 3.51, with the image before and with the new one. Error 5 is access denied: the program opens the drive for writing, which a CD drive refuses. It is not from this change; the slot was not ejected through it. Issue 0014 has the diagnosis from the code; the CD class driver's eject request worked.
- **On EHCI a CD pulled and plugged in again got no slot** ("msc 2 lun 0: no free disk slot (RdcUsbStorageMaxDisks=4)"), with the new image and with the image before; on UHCI the same step gave the CD its slot again. The same step with a stick on EHCI is not part of the earlier records' readings; it was not looked into.

## The build and the checks

At the commit of this record, with rdc-usb-core at `1fbca90` and rdc-usb-class-drivers at `a5592e7`:

- `scripts/build.ps1 -CoreDir <the core's worktree>\candidate\xhci98`: `src/vxd` and `src/nt` built, then the build stopped at `src/wdm`: "rdc-usb-core is at 1fbca90, whose files under candidate\xhci98 differ from those of 95b07ee, the commit src\wdm\core.commit expects". That is `src/wdm`'s own pin, not this branch's; the core at `95b07ee` was not checked out here, so `src/wdm` was not built. `src/nt`: `rdcuusb.sys` 262,428 bytes, `0 compiler or linker warning line(s)`; `rdculog.exe` (3,584 bytes), `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built.
- `scripts/check-imports.ps1 -Path out/nt/x86/rdcuusb.sys`: 69 imports, each in its list, none added.
- `scripts/arrival-nt/arrival.py check`: 16 files, 326 permitted regions, 15 line rules, 0 differences.
- `tests/run-host-tests.ps1` (rdc-usb-core's `candidate/xhci98` at `1fbca90`, MSVC 6.0 and WDK 7.1's amd64 compiler for `test_streams_map`): 26 suites, 0 failures, and `test_streams_map`'s amd64 leg 221 checks, 0 failures.
- `scripts/check-text.ps1`: these files and this record, ASCII with CRLF endings.

## Not read

- A refused PREVENT ALLOW MEDIUM REMOVAL: QEMU's CD accepts every lock. Any other refusal of either command, from a device that answers a lock with ILLEGAL REQUEST, and what the CD class driver does with it beyond the eject read here.
- A real USB CD drive; a USB CD with the disc changed or a disc with several tracks; audio CDs; a CD read through `\\.\` ioctls other than the two sent.
- Windows 2000 SP4 and XP (the WDM driver).
- NT 3.1 (its guest has no CD drive) and NT 3.5; OHCI and xHCI; two processors; a CD and a stick together.
- What G: is and why it appears (issue 0013); why `rdcuejct` is refused on a CD (issue 0014); why the EHCI CD got no slot when plugged in again (issue 0015).
