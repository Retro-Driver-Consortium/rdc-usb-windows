# tests/guests/byhand9x

The install and the update by hand on Windows 98 SE and ME: roadmap task 8.2's `98-me\` family folder, which `tests/guests/byhand/README.md` leaves out because these systems' hardware wizard is graphics. Here the wizard is driven by keys from the host. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). A run is built, not read, until a record in `docs/testing/` says what it showed.

The rig is the matrix rig's (`tests/guests/matrix`, imported, not edited) on `tests/guests/run_e0.py`'s machine for the system: the set-up start that puts the poller on the disk, the boots, the poller, the host's answers to the dialogs and the record. The medium's `PKG` folder is the family folder whole (`98-me\` of `tests/guests/installer/make_pkg.py`'s package); `PKG2` is a copy with `rdcuxhci.inf`'s `DriverVer` raised in version and by one day in date (these systems rank drivers by date first).

## The phases

1. **The install by hand.** The set-up start escapes the controller's Add New Hardware wizard, as E0 does. At the first start after it, the wizard is on the screen again and the poller does not run under it: `HandWatch.escape98` walks it by keys instead of escaping it, the keys of the first reading of these systems (`tests/guests/rdcu-9x/README.md`, "A reading", step 1; `STEPS`): 98 SE Enter, Enter, Alt+L, Tab, `D:\PKG`, Enter, Alt+T, Enter, Enter; ME Alt+S, Enter, Alt+M, Alt+L, Tab, `D:\PKG`, Enter, Enter, Enter. A screen is kept after each key, then the wizard's remaining pages and boxes are answered by the watcher (Enter; a copy prompt gets the folders it is offered in turn; a restart question gets No) until no dialog has been in front for six looks. The poller then starts: `guest/BLEG9.BAT` phase 1 reads the driver file and the USB class keys. Switched off.
2. **Read, then the update by hand.** Cold start: the same read, a keyboard through which the host types a token, a stick written and compared. Then `E0 WANT update`: the host opens Device Manager (`control sysdm.cpl,,1`), goes to the controller's Properties (`DEVMGR`, Alt+R), and opens Update Driver (`OPEN_UPDATE`): Alt+U on the General page, where ME's sheet has the button, then Ctrl+PgDn and Alt+U on each later page in turn (ME's pages are General, Advanced, Driver and Resources). After each try the host looks for the wizard (`screens.dialog98` reads `wizard`); no key of the wizard's is sent before it is in front. If it does not open, the sheet and Device Manager are closed with Escape and the row `update-wizard-opened` fails. Once it is open the host walks it by its own keys (`UPDATE_STEPS`), not the install's: ME Alt+S (specify the location), Enter, Alt+D (Display a list), Enter, Alt+H (Have Disk), Home, Shift+End, `D:\PKG2`, Enter (OK), Enter (Next); 98 SE Enter, then the same from Alt+D (98 SE's update pages have not been read). The install's keys are not used because the location page keeps the install's ticks, so its Alt+L unticks the folder instead of ticking it. During the walk `D:\PKG2` is the next folder the watcher offers a copy prompt (`offer_next`); when the sheet or Device Manager is in front again the wizard has gone, and no further key is sent (`dialog98` takes the sheet and Device Manager for a copy prompt, and a folder typed into them reaches their buttons, Device Manager's R&emove among them); the watcher, too, answers no screen whose front window is the sheet or Device Manager (`HandWatch.look9x`), and a step whose screen cannot be read is not sent. The sheet and Device Manager are then closed with Escape. The guest waits ten minutes meanwhile, lists the INF folder and sends the DriverVer lines of its INFs (`guest/BDVER.BAT`) before and after, and reads again. Switched off.
3. **After the update.** Cold start: the same read, a keyboard and a stick again; `E0 END`.

The pages are not read between keys: the wizard's own text is not tested for, so a page that differs from the first reading's makes the install fail and the screens kept (`screens/hand-*.png`) show where. The guest's checks decide.

## The check

`evaluate` reads the guest's `E0 CHECK name PASS|FAIL` lines: the driver file (`SYSTEM32\DRIVERS\RDCUXHCI.SYS`) and the driver named in the USB class's keys (`HKLM\System\CurrentControlSet\Services\Class\USB`, exported by name to a file the guest searches) after the install, after the cold start, after the update and after its restart; the keyboard and stick at each cold start. Two rows are the host's own: `update-wizard-opened` (the update's wizard was read in front), and `update-inf-changed`, from the DriverVer lines the guest sends: `PASS` when the update folder's date and version are in the INF folder after the update and were not before (`inf_changed`). The listing's free space and the INF's file date are not compared. The verdict is `PASS` when every row passed, `FAIL` when any failed, else `INCOMPLETE`; it goes into `result.json` and `summary.txt`. Whether the update installed the updated driver rather than the existing one is read only from the INF folder's copy of the INF; the driver key's own date is not read.

## Running it

```
python tests\guests\byhand9x\selftest.py
python tests\guests\byhand9x\run_byhand9x.py --guest me --base <image> --family <package>\98-me --e0cm <E0CM.EXE> --work <work folder> --port N
python tests\guests\byhand9x\run_byhand9x.py --guest 98se --base <image> --cdrom <98 SE CD> --family <package>\98-me --e0cm <E0CM.EXE> --work <work folder> --port N
```

## Files

| File | What it is |
|---|---|
| `run_byhand9x.py` | The reading: the medium, the wizard walks, the check |
| `selftest.py` | Host self-test: the date change, the rows against the guest's lines, the keys, the guest files |
| `guest/BLEG9.BAT` | The three phases (put on the medium as `E0LEG.BAT`) |
| `guest/BREAD.BAT` | The driver file and the USB class keys read (COMMAND.COM has no call to a label) |
| `guest/BDVER.BAT` | The DriverVer lines of the INFs in `INF\OTHER`, into a file |

## Manual rollback

`--rollback` starts on the clean base and makes the first working binding
the rollback target. It stages two disposable INF variants of the same
driver image with distinct class-key markers. After the update cold start
and I/O checks, it opens Update Driver again and selects the first folder
through Have Disk. After a fourth cold start it reads the keyboard and
stick again. The verdict follows the PCI controller's active Driver value
to its USB class key and requires an INF path, the RDC driver and the
baseline, update and baseline markers across the three read boots.
The family's supplied INF and driver image are read-only inputs.
