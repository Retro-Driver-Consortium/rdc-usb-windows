# 0014 - rdcuejct cannot eject a CD (error 5)

**State:** closed: fixed by `55b3b41`, `6bda647`, `76953e1` and `36cdb88` on branch `wt/cdeject`. Fixed as the maintainers decided below; read on NT 4.0 SP1 and NT 3.51 in an emulator, single readings (`docs/testing/rdcu-nt-cd-eject.md`).

## What was observed

`docs/testing/rdcu-nt-cd-refusals.md`: `rdcuejct H:` on the USB CD's letter, the CD loaded and nothing locked, printed "Cannot open drive H: (error 5)" and exited 1, on NT 4.0 SP1 and NT 3.51, with the image before and the one after rdc-usb-class-drivers `a5592e7`. Error 5 is `ERROR_ACCESS_DENIED`. The CD class driver's own eject request, sent by `hltest cdmedia`, worked.

## What the code does

- `src/nt/rdcumon/usbeject.c`, line 170, opens the drive's `\\.\X:` handle with `GENERIC_READ | GENERIC_WRITE`; a CD drive refuses write access.
- The volume lock in `src/nt/rdcumon/devmap.c` (`LockPath`, line 238) asks for `GENERIC_READ | GENERIC_WRITE` and falls back to read-only only when the open fails with `ERROR_WRITE_PROTECT`. A CD answers access denied instead, so the fallback is not taken.

Design record 0007, section 3 (line 45 of `docs/design/0007-nt-letter-helper-and-eject.md`), says a CD-ROM slot's volumes are found through its `\Device\CdRomN` and that a write-protected partition is opened for reading; the record describes the CD case and the write-protected case, but the opens above do not meet it for a CD.

## Direction

Whether `rdcuejct` should eject a CD slot at all is for the maintainers. If it should: open the handle for reading first (or retry for reading on `ERROR_ACCESS_DENIED` as well as `ERROR_WRITE_PROTECT`), skip the write-only steps for a CD, and read the result with a CD loaded and with the medium locked, now that the storage core reports a refused START STOP UNIT. No change is made here.

## Decided

Asked whether `rdcuejct` should eject a USB CD slot (maintainers: "Yes, fix it (Recommended)"): open the CD read-only, also retry read-only on access denied, skip the write-only steps for a CD, and read it with a disc loaded and with the medium locked; record 0007 already describes the CD case.

**Since question 493** (the NT 3.1 to 4.0 host retired, kept in the tree with no new work): the fix is kept as a fix to the retained legacy NT host (`src/nt`, kept in the tree with no new work since question 493). The fix was authorized before that question (maintainers: "Yes, fix it (Recommended)") and built then. Keeping it was put to the maintainers after the retirement (maintainers: "Keep the fix (Recommended)"). It does not touch the Phase 25 path through rdc-winwdm.

## What changed

- `src/nt/rdcumon/ejopen.h`, written new, holds the rules; `tests/host/test_ejopen.c` tests them (55 checks, 0 failures; built with `EJOPEN_BEFORE`, the rules before the change, 8 fail).
- `usbeject.c`: a drive letter that points at a `\Device\CdRomN` is opened for reading alone; it is used for the SCSI address only. `devmap.c`, `LockPath`: a CD slot's `\Device\CdRomN` is opened for reading alone and is not flushed (`FlushFileBuffers` needs write access, and a CD has nothing to write). A disk's volume is opened as before, for reading and writing, and for reading alone after `ERROR_WRITE_PROTECT` only.
- The retry on access denied: with the CD opened for reading from the start there is nothing to retry for it, and a disk refused for access is still refused, as before (roadmap question 471).
- NT 3.51's CD file system, on a handle open for reading, answers the volume lock with `ERROR_ACCESS_DENIED` and has no dismount (`ERROR_INVALID_FUNCTION`). So a plain `rdcuejct` there says the drive is in use. With `/f`, and only with `/f`, which goes on to the dismount after a refused lock, a CD's dismount that its file system does not have counts as done and the slot is released (`6bda647`; since corrected, the exception holds with `/f` alone, `76953e1`, and `rdcuejct` makes its second, forced call after a CD's failure as after busy, `36cdb88`; roadmap question 472). A refused lock is not taken as "no lock": NT 4.0's CD file system answers a volume in use with the same error.
- A locked medium: `rdcuejct` sends no START STOP UNIT. The driver's eject request is the storage core's SYNCHRONIZE CACHE and the slot made ready for removal (record 0007, section 3), so the refusal the storage core now reports is not reached by `rdcuejct`. With the medium locked by the CD class driver, `rdcuejct` released the slot and exited 0, the medium still locked in the device. This was kept as record 0007 has it (roadmap question 470). The maintainers answered that question (maintainers: "Release anyway (Recommended)"), the option put to them as: "As built and as record 0007 says: rdcuejct unplugs the drive safely; ejecting the disc is the drive's own button."

## Read

`docs/testing/rdcu-nt-cd-eject.md`, with UHCI:

- On NT 4.0 SP1, `rdcuejct` on the CD's letter said "The disk in slot 0 can now be removed safely." and exited 0, with a disc loaded and with the medium locked. The letter was then gone.
- On NT 3.51, the plain form said the drive was in use, and `/f` released the slot and exited 0, in both cases.
- The lock stayed in the device, and the tray stayed closed.
- A stick on another port was released as before.

