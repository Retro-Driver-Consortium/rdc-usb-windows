# The NT 3.1 to 4.0 driver: rdcuejct on a USB CD (issue 0014)

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuejct.exe` after the fix of issue 0014, as the maintainers decided it (maintainers: "Yes, fix it (Recommended)"): a CD slot's volume opened for reading, nothing that needs write access asked of it, and, with `/f`, a CD's dismount that its file system does not have counted as done (roadmap questions 470 to 472). The CD is read with a disc loaded and with its medium locked, and a USB stick is released beside it as before. The driver image is not changed by the fix; `src/nt/ntscsi.c` and `src/nt/core.commit` are as `dev` has them. Every reading here is an emulator reading, in QEMU, and a single one; nothing was read on a real machine or with a real USB CD drive.

**Scope.** This record covers the retained legacy NT host, `rdcuusb.sys` in `src/nt` with its programs, which roadmap question 493 retires and keeps in the tree with no new work until task 25.9. It does not cover the Phase 25 path, on which this project's WDM drivers serve NT 3.1 to 4.0 through rdc-winwdm. The fix is kept as a fix to the retained legacy NT host (`src/nt`, kept in the tree with no new work since question 493). The fix was authorized before that question (maintainers: "Yes, fix it (Recommended)") and built then. Keeping it was put to the maintainers after the retirement (maintainers: "Keep the fix (Recommended)").

## Answer

- **NT 4.0 SP1: `rdcuejct` on the CD's letter releases the slot.** With the disc loaded and the medium not locked, it said "The disk in slot 0 can now be removed safely." and exited 0. Before the fix it said "Cannot open drive H: (error 5)" and exited 1 (`docs/testing/rdcu-nt-cd-refusals.md`). The CD's letter H: was gone at once, and the driver's log says "slot 0: ready for removal".
- **NT 3.51: the CD is opened now, but its file system cannot lock it for a reader.** The open for reading succeeded. `rdcuejct H:` then said "Drive H: is in use; close all files and windows on it and try again, or use rdcuejct H: /f to dismount it anyway." and exited 1. It said the same a minute later, with nothing open on the CD. `hltest cdvol` showed why. On a handle open for reading, NT 3.51's CD file system answered `FSCTL_LOCK_VOLUME` with error 5 (`ERROR_ACCESS_DENIED`) and `FSCTL_DISMOUNT_VOLUME` with error 1 (`ERROR_INVALID_FUNCTION`). `rdcuejct H: /f` said "Drive H: is in use, dismounting anyway." and "The disk in slot 0 can now be removed safely.", and exited 0. That is question 472's answer: a CD's dismount that its file system does not have counts as done. With the image before that answer, `/f` said "Drive H: could not be dismounted (error 1); the disk in slot 0 was not released." and exited 1. NT 4.0 SP1's CD file system locked and dismounted the same CD without `/f`.
- **With the medium locked, the slot is released and the lock stays.** The CD class driver's own lock (`hltest cdlock`: `IOCTL_CDROM_MEDIA_REMOVAL`, prevent) answered ok and was left in place. Then `rdcuejct` on the letter said the slot can be removed safely and exited 0, on NT 4.0 SP1 at once and on NT 3.51 with `/f`. QEMU's `info block` showed the drive "locked, tray closed" afterwards. `rdcuejct` sends no START STOP UNIT: the driver's eject request is the storage core's SYNCHRONIZE CACHE, and then the slot is made ready for removal (record 0007, section 3). So the refusal the storage core now reports for a CD (`docs/testing/rdcu-nt-cd-refusals.md`) is not reached. The driver's log holds no failed command at either eject. Kept so under question 470, which the maintainers answered (maintainers: "Release anyway (Recommended)").
- **A USB stick is released as before.** A stick plugged in on another port, with the CD left in its slot, took slot 1 with a letter. `rdcuejct` on that letter said "The disk in slot 1 can now be removed safely." and exited 0, and the letter was gone at once, on both systems.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/cdeject` from `dev` at `1fe6fbf`: the programs built from `src/nt` at `6bda647` (the final readings) and at `55b3b41` (the earlier readings below); the guest scripts of `tests/guests/nt/helper` as that branch has them (`cdread.py eject`, `hl.cmd` with `cdlock` and `cdvol`, `hltest.c` with `cdlock`, `cdunlock` and `cdvol`) |
| rdc-usb-core | `48c434c357cb2637e116fb0787f859b837ecbf47`, the commit `src/nt/core.commit` names, a detached worktree, removed after |
| rdc-usb-class-drivers | `427c03e71f57afc5d51a094e2e22e9dd9fffec97`, the commit `src/nt/class.commit` names, a detached worktree, removed after |
| The programs of the final readings | `rdcuusb.sys` 271,344 bytes, SHA-256 `fde78fb1ea5434c431cac83822f50b4548d344e1e600dbce3741ab0278dd93d4`; `rdcuejct.exe` 7,168 bytes, SHA-256 `619b448e6f29f904c1ff9b2e05a7859147ff42637d0e646c7a35801b532994f7`; `rdcumon.exe` 11,776 bytes, SHA-256 `cfca0722252797b573e65e6b542b668b940dc9cf2fe05d520ac02343404b3866`; `rdculog.exe` 3,584 bytes. The driver's source is `dev`'s; its SHA-256 differs from one build to the next of the same tree, and its size does not |
| `hltest.exe` | 7,680 bytes, SHA-256 `2508aa810dfda4f70145eb915e36bf3a6041b4fc2fae5c7fddeb1723ae1030af`, built by `tests/guests/nt/helper/build.cmd`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it |
| The CD | `tests/guests/nt/helper/mkiso.py`, the ISO of `docs/testing/rdcu-nt-cd-refusals.md`: 249,856 bytes, label `RDCUCD`, one file `WRITE.BIN` (204,923 bytes), SHA-256 `41b9b3381adae235dfd5da84dbefbe798c2b94d838577b6d00fa2992c183aae4` |
| The stick | the 32 MiB FAT image of the earlier records' second stick, SHA-256 `3a0a0618a4ce09b0dc9d1a46ab0a41d169363979ae26bc9a20461942ad36b233`, a copy for each reading |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written. Logged on as Administrator |

## How it was read

`tests/guests/nt/helper/cdread.py eject`, two boots, one processor, UHCI, the driver polling, the letter helper started at logon. NT 4.0 SP1 was read with `--shell explorer`. NT 3.51 was read with `--time-scale 3` and `--probe last`. The CD is QEMU's usb-storage on the ISO (`media=cdrom`), behind the hub at port 2.2. EHCI was not read: a CD plugged in again there gets no slot (issue 0015).

1. **Boot 1.** `lc inst boot` and `hl inst`; restart.
2. **Boot 2.** `hl let 1` and `hl cdrd 2` on the last CD letter (its root listed, `WRITE.BIN` copied and compared). Then `info block`, and `hl cdej 3`: `rdcuejct` on the CD's letter, its output and exit code, the letters and the slots. Then `info block` and the driver's log. Where `rdcuejct` was refused, after a minute: `hl cdvol 30` (the volume's lock once, its result), `hl cdej 31`, `hl cdvol 32` with the dismount, and `hl ej 33` with `/f`.
3. The CD pulled (`device_del`), and a new device plugged in on the same image and port. Then `hl let 4`, `hl cdrd 5`, `info block`, and `hl cdlock 6`: `hltest cdlock` locks the medium and leaves it locked, then `rdcuejct` on the letter. Where that was refused, `hl ej 61` with `/f`. Then `info block` and the driver's log.
4. The stick plugged in at hub port 2.3, the CD left in its slot. Then `hl let 7`, `hl ej 8` on its letter, `hl let 9`, the driver's log; both pulled; shut down.

## The readings

| Reading | System | Programs | Disc loaded: `rdcuejct L:` | Then | Medium locked: `rdcuejct L:` | Then | Tray after | Stick: `rdcuejct` |
|---|---|---|---|---|---|---|---|---|
| f-nt40-uhci | NT 4.0 SP1 | `6bda647` | safe to remove, exit 0; H: gone | (none needed) | lock ok; safe to remove, exit 0; H: gone | (none needed) | locked, tray closed | slot 1, safe to remove, exit 0 |
| f-nt351-uhci | NT 3.51 | `6bda647` | "Drive H: is in use", exit 1; again a minute later, the same | lock error 5, dismount error 1; `/f`: safe to remove, exit 0; H: gone | lock ok; "in use", exit 1 | `/f`: safe to remove, exit 0; H: gone | locked, tray closed | slot 1, safe to remove, exit 0 |

Earlier readings, with the programs built at `55b3b41` (the read-only open without question 472's change), each single:

- **NT 4.0 SP1**, the same steps: as f-nt40-uhci for the CD, with the disc loaded and with the medium locked. The stick was plugged in on the CD's port after the CD was pulled; it took slot 0 and got no letter, so `rdcuejct` was not run on it. Slot 0 was the CD's at boot, so the disk class driver made no disk device for it. The steps were changed to plug the stick in on another port. A second NT 4.0 SP1 reading with the changed steps and the same programs read as f-nt40-uhci in every column. The first reading's files were not kept, only its log lines.
- **NT 3.51**, twice: `rdcuejct` on the CD was "in use", exit 1, with the disc loaded and with the medium locked. In the second reading, `hltest cdvol` gave lock error 5 a minute after the file was read, and lock error 5 with dismount error 1. `rdcuejct H: /f` said "Drive H: could not be dismounted (error 1); the disk in slot 0 was not released." and exited 1. The stick was released as in the table. This is what question 472 answers.

What these say beside the tables:

- **The second CD letter G:** (`\Device\CdRom0`, "The device is not ready.") was there on both systems, as in the earlier records, and stayed after the CD's slot was released. Issue 0013; nothing new was read of it.
- **QEMU's tray stayed closed** after every `rdcuejct`: releasing a slot sends the device no eject, so the disc stays in the drive until the drive is unplugged.
- **A plain `rdcuejct` on NT 3.51 cannot tell a CD in use from one that is not,** since its CD file system refuses the lock either way. `/f` releases it whatever is open on it. On a read-only medium nothing written is lost; a program with a file open on the CD sees the medium gone, as after the drive's own eject button.

## The build and the checks

At `6bda647`, with rdc-usb-core at `48c434c` and rdc-usb-class-drivers at `427c03e`, the programs of the final readings:

- `scripts/build-nt.ps1`: `rdcuusb.sys` 271,344 bytes, `0 compiler or linker warning line(s)`; `rdculog.exe` 3,584 bytes, `rdcumon.exe` 11,776 bytes, `rdcuejct.exe` 7,168 bytes.
- `scripts/check-imports.ps1`: `rdcuejct.exe` 17 imports and `rdcuusb.sys` 69, each in its list, none added.
- `scripts/arrival-nt/arrival.py check`: 16 files, 330 permitted regions in 12 files, 15 line rules, 0 differences.
- `tests/run-host-tests.ps1 -Rebuild` (rdc-usb-core at `c14f4fa`): 34 suites and `test_streams_map`'s amd64 leg, 0 failures; `test_ejopen` 27 checks, 0 failures.

**Two corrections, with `dev` merged** (`src/nt/core.commit` at rdc-usb-core `c14f4fa`, `src/wdm/core.commit` at `416d577`):

- Question 472's exception was not limited to `/f`. `EjNoDismount` now takes `/f` as well, and `LockPath` passes it, so without `/f` a CD's missing dismount stops the eject (`76953e1`).
- A gap in the caller. `rdcuejct`'s first `DevMapLockSlot` is made without `/f`, and it was called again with `/f` only after busy. So a CD whose lock succeeds but whose file system has no dismount stopped even with `/f`. Now `EjLockAgain` decides the second call: after busy, and on a CD slot after a failure, when `/f` was given. A disk's failure is final, as before (`36cdb88`).

At `36cdb88`:

- `scripts/build-nt.ps1`: `rdcuusb.sys` 276,952 bytes (`dev`'s driver), SHA-256 `0f3844397cfde6623da53b9c28e48592b2d4cd2e1cecbcb3307363ca6da7c16f`, `0 compiler or linker warning line(s)`. `rdculog.exe` 3,584 bytes. `rdcumon.exe` 11,776 bytes, SHA-256 `8bb05d3e0378829c2b87193d97ca7ce3347868b82c794f31e1fd5ebae6ea5d1f`. `rdcuejct.exe` 7,168 bytes, SHA-256 `ca555ec3132f34e6c9a831b42948b1dbf73b48b044377a6bd2aa315eed0d22c5`.
- `scripts/check-imports.ps1`: `rdcuejct.exe` 17 imports, `rdcumon.exe` 49, `rdcuusb.sys` 69, each in its list.
- `scripts/arrival-nt/arrival.py check`: 16 files, 331 permitted regions in 12 files, 15 line rules, 0 differences.
- `tests/run-host-tests.ps1 -Rebuild` (rdc-usb-core at `416d577` for the suites that take the core's files): 34 suites and `test_streams_map`'s amd64 leg, 0 failures.
- `test_ejopen`: 55 checks, 0 failures.
  - `LockPath`'s lock and dismount are played against NT 3.51's and NT 4.0 SP1's CD file systems as read.
  - `rdcuejct`'s own flow is played on top: a CD that locks and has no dismount, without `/f` (not released) and with `/f` (released, at the second call); NT 3.51's CD, plain (stops) and busy then `/f` (released); NT 4.0 SP1's CD (released at the first call); and disks, whose results and calls are as before.
  - Built with `EJOPEN_BEFORE` (the rules before the fix): 8 failures.
  - Built with copies of `ejopen.h` that keep each of the two defects corrected above, compiled with gcc: 2 failures each. The exception ignoring `/f` fails the missing dismount without `/f`. The second call made after busy alone fails the CD that locks with no dismount under `/f`.
- `scripts/check-text.ps1`: ASCII with CRLF endings.

**Read again with the programs of `36cdb88`** (the image and `rdcuejct.exe` above, `hltest.exe` as in the table of parts), the same steps, single readings:

| Reading | System | Disc loaded: `rdcuejct L:` | Then | Medium locked: `rdcuejct L:` | Then | Tray after | Stick: `rdcuejct` |
|---|---|---|---|---|---|---|---|
| g-nt351-uhci | NT 3.51 | "Drive H: is in use", exit 1; the same a minute later | lock error 5, dismount error 1; `/f`: "in use, dismounting anyway", safe to remove, exit 0 | lock ok; "in use", exit 1 | `/f`: safe to remove, exit 0 | locked, tray closed | slot 1, safe to remove, exit 0 |
| g-nt40-uhci | NT 4.0 SP1 | safe to remove, exit 0 | (none needed) | lock ok; safe to remove, exit 0 | (none needed) | locked, tray closed | slot 1, safe to remove, exit 0 |

Each answered as the reading of the same system with the programs of `6bda647` did. The driver's log said "ready for removal" three times in each reading: the CD twice and the stick once.

## Not read

- A real USB CD drive; NT 3.1 and 3.5 (the NT 3.1 guest has no CD drive); OHCI, EHCI and xHCI; two processors.
- A CD with a file open on it while `rdcuejct` runs, on either system.
- `rdcuejct` on a write-protected stick, whose open and retry are as before the fix.
- The `/slot N` and `/list` forms, unchanged by the fix.
