# The install and the update by hand from Device Manager

Roadmap task 8.2. Not read yet in a guest: this record holds the rig, its host self-test and what each reading is to show; the readings come later and are added here when made. Nothing in it is ticked.

## What is to be read

`rdcuxhci.sys` put on QEMU's `qemu-xhci` from the package's `nt-x86\` family folder, as a user points Device Manager at that folder, read after a cold start, then updated by hand from a copy of that folder whose `rdcuxhci.inf` has a higher `DriverVer`, and read again after a restart. The rig, its phases and its check rows are in `tests/guests/byhand/README.md`; it reuses `tests/guests/rdcu-nt`'s `run_rdcu.py` by import, and its device tool `RDCUDEV.EXE` makes the install by the setup calls Device Manager makes (Have Disk's way on 2000 and XP; the update from a folder on Vista and later, Have Disk's way after it when refused). That these are Device Manager's own calls is inferred from the setup API's documentation, not read.

## Host self-test

`python tests\guests\byhand\selftest.py`: 63 checks, 0 failed (Windows python, build host). It checks `byhand.py`'s update folder and its refusals, the check rows and the verdict on made-up COM1 lines (an exit of 3, installed with a restart needed, passing from either way), `guest\BLEG.CMD`'s labels against the names the check reads, the `rdcu-nt` guest files the rig relies on, and the profiles served. No QEMU and no guest.

## The readings still to make

Each on an emulator, QEMU `qemu-system-x86_64` with `qemu-xhci`, from the package of a whole build at `dev` `964be266`'s tree (`rdcuxhci.sys` SHA-256 `71a91f50ee685ff316a10dd9e0a6472ef0c83638411936912ebab6ab71d809c2`, `rdcuxhci.inf` `72c0088fc09f8043862f4f742f77e48ca77126946bcf2ba1b4c414f360da5a11`), the update folder at `DriverVer` version `0.1.0.1`:

| System | Way | Status |
|---|---|---|
| Windows 2000 | Have Disk's way | not read yet in a guest |
| Windows XP | Have Disk's way | not read yet in a guest |
| Windows Vista (32-bit) | update from a folder, then Have Disk's way if refused | not read yet in a guest |
| Windows 7 (32-bit) | the same | not read yet in a guest |
| Windows 8.1 (32-bit) | the same | not read yet in a guest |
| Windows 10 (32-bit) | the same | not read yet in a guest |

Each is to show, by `result.json`'s rows: the install's exit code; the controller's service `rdcuxhci`, started with problem 0, its `DriverVersion` the family folder's, the root hub started, after a cold start; a USB keyboard's token and a SuperSpeed stick's copy compared byte for byte; the update's exit code and its `DriverVersion` read back before and after the restart; the keyboard and a High Speed stick after it; `END`.

## Not served

The `nt-x64\` folder (its INF names a catalog the package holds only once signed, task 8.6) and the `98-me\` folder (the hardware wizard of Windows 98 SE and ME is driven by keys, which this rig does not do), as the rig's `README.md` says. The update the rig makes is of the INF's version over the same image; a second build of a different source is not read.
