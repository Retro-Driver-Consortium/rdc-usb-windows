# tests/guests/byhand

The reading of roadmap task 8.2, the install and the update by hand from Device Manager: `rdcuxhci.sys` put on QEMU's `qemu-xhci` (`PCI\VEN_1B36&DEV_000D`) from a family folder of the package `scripts/make-packages.ps1` makes, as a user points Device Manager at that folder, read after a cold start, then updated by hand from a second folder with a higher `DriverVer`, and read again after a restart. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done").

The rig is `tests/guests/rdcu-nt`'s (its `README.md`): `run_byhand.py` subclasses `run_rdcu.py`'s `Reading`, imported, not copied, for the machine of each profile, the set-up start, the boots, the poller, the host's answers to the dialogs, the devices and the record. Only three things differ: the medium's `PKG` folder is the family folder whole (not `make-package.ps1`'s folder of three files), a second folder `PKG2` is added, and this folder's `guest\BLEG.CMD` goes on the medium as `RLEG.CMD`, so that `rdcu-nt`'s poller runs it in place of that rig's phases.

The profiles are the 32-bit ones of `run_rdcu.py` (`2000`, `xp`, `vista`, `7`, `81`, `10`), with the family folder `nt-x86\`. The 64-bit folder `nt-x64\` is not served: it names `rdcuxhci.cat`, which the package holds only once `scripts/sign-test.ps1` has signed it (task 8.6), and a changed INF would need the catalog made and signed again. Windows 98 SE and ME (`98-me\`) are not served: their hardware wizard is graphics, driven by keys (`tests/guests/rdcu-9x/README.md`), and this rig drives none.

## What "by hand" means here

Device Manager's own windows are not driven. The install is made by the calls those windows make, through `tests/guests/rdcu-nt`'s device tool `RDCUDEV.EXE` (`guest\rdcudev.c`), as `docs/testing/rdcuxhci-first-reading-nt-family.md` made it:

- on 2000 and XP, Have Disk's way (`RDCUDEV havedisk`): the INF's driver list built for the device, its best match selected with `DIF_SELECTBESTCOMPATDRV`, and installed with `DIF_INSTALLDEVICE`;
- on Vista and later, the update of the device's driver from a folder (`RDCUDEV update`, `UpdateDriverForPlugAndPlayDevices` with `INSTALLFLAG_FORCE`), then Have Disk's way when that is refused.

That these are the calls Device Manager makes is inferred from the setup API's documentation, not read in a guest. The INF given is the folder's `rdcuxhci.inf`; Have Disk in Device Manager is shown a folder and lists every INF there that matches the device, which only `rdcuxhci.inf` does among the folder's INFs for this controller (inferred from their model sections, not read in a guest).

## The update folder

`byhand.py`'s `make_update` copies the family folder whole and changes one line, `rdcuxhci.inf`'s `DriverVer`, to the version `--version` gives (default `0.1.0.1`), every other byte of every file kept. So the update the reading makes is of the INF's version over the same image; a second build of a different source is not read. It refuses a folder with no `rdcuxhci.inf`, an INF with no or more than one `DriverVer` line, and a version not above the folder's.

## The phases

1. **The install by hand.** The system's report, the controller before, the `PKG` folder's listing and the system's state (`RDCUDEV snap`); a pause in which the host closes 2000's and XP's Found New Hardware wizard; the install from `PKG\rdcuxhci.inf` (above), its exit code (`R EXIT install-<way> <code>`), the part of `setupapi.log` or `setupapi.dev.log` it wrote; the controller, root hub, service and file. Switched off.
2. **Read, then the update by hand.** After a cold start: the controller, root hub (`USB\RDCUXHCI_ROOT_HUB`), service and file; a `usb-kbd`, through which the host types a token into Start, Run; a `usb-storage` stick at SuperSpeed, a 1 MiB file copied to it and compared byte for byte, its own file compared with the medium's copy. Then the update from `PKG2\rdcuxhci.inf` the same way (`R EXIT update-<way> <code>`), its part of the setup log, the state again, the OEM INFs and the system's state. A restart.
3. **After the update's restart.** The host starts this boot with no USB 3 ports (`qemu-xhci,p3=0`, as `run_rdcu.py` does after its phase 2), so the stick comes up at High Speed: the state, the keyboard's token and the stick's copy again, the device tree; the stick's volume flushed and 20 s let pass (`docs/testing/w2k-highspeed-stick-directory-loss.md`). `END`, switched off.

## The check

`byhand.py`'s `evaluate` reads the COM1 lines and the logs `run_rdcu.py` cuts from them:

| Row | PASS when |
|---|---|
| `install-by-hand` | the install's last exit line is `0`, or `3` (installed, restart needed), from either way |
| `state-after-install-cold-start` | the controller's service is `rdcuxhci`, it is started with problem 0, its driver key's `DriverVersion` is the family folder's, and the root hub is started with problem 0 |
| `kbd-first`, `stick-ss-write`, `stick-ss-read` | the guest's `R CHECK` line says `PASS` |
| `update-by-hand` | as `install-by-hand`, for the update |
| `state-after-update` | as the install's state, with the update folder's `DriverVersion`, read before the restart |
| `state-after-update-restart` | the same, after the restart |
| `kbd-updated`, `stick-hs-write`, `stick-hs-read` | the guest's `R CHECK` line says `PASS` |
| `end` | `R END` was seen |

A row with nothing to read is `NOT READ`. The verdict is `PASS` when every row passed, `FAIL` when any failed, else `INCOMPLETE`; it, the rows, the family folder and the update folder's versions and SHA-256 go into `result.json` beside `run_rdcu.py`'s record. `run_byhand.py` exits 0 only when the guest reached `END` and the verdict is `PASS`.

## Files

| File | What it does |
|---|---|
| `run_byhand.py` | One reading on one guest (above) |
| `byhand.py` | The update folder and the check; standard library only |
| `selftest.py` | Host self-test of `byhand.py`, of `BLEG.CMD`'s labels against the names the check reads, and of the `rdcu-nt` guest files the rig relies on; no QEMU, no guest |
| `guest\BLEG.CMD` | The phases (above); its parts `:state`, `:kbd`, `:stick`, `:snap` and `:send` are `tests/guests/rdcu-nt/guest/RLEG.CMD`'s |

## Running it

```
python tests\guests\byhand\selftest.py
tests\guests\rdcu-nt\build-rdcudev.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <tool folder>
python tests\guests\byhand\run_byhand.py --guest <profile> --base <image> --family <build>\out\pkg\release\nt-x86 --tool <tool folder> --work <work folder>
```

Everything takes its paths as arguments: the guest images, the build, the kits and the work folder are the user's own and are never named here. The base image is only read; the guest runs on a qcow2 overlay in `<work>\<name>`. Put the work folder outside any synchronised folder.
