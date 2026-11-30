# tests/guests/instlog

The install log's leg: where each front end of the installer writes its log when no `/log` is given, that each run is appended to it, a `/log` path, and what happens when the root's file cannot be written (`docs/roadmap.md`, task 11.10; design record 0002, section 9.3, item 3; question 164). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"); what was read with it goes into `docs/testing/`.

The place, as the source has it (`src/installer/rdcu_inst_eng.c`, `log_open`, `log_try`; `src/installer/rdcu_inst_core.c`, `inst_log_pick`, `inst_log_fail_text`, `inst_log_temp_path`): a path `/log` names, and nothing else when that cannot be written; otherwise `RDCUINST.LOG` at the root of the drive Windows is on, opened for appending, each run starting with a head line `==== <program> <version>, <date and time> ====`; on 98 SE and ME, when the root's file cannot be written, `RDCUINST.LOG` in the temp folder, each of the two naming the other; on 2000 to 10 no other place, the run saying "Continuing without a log." and going on. Every line of the file starts with the time, `[hh:mm:ss.mmm] ` (`log_put`), which the check takes off before it reads a line. The log's last line is `exit <code>` (`inst_eng_end`).

Every earlier reading of the installer gave `/log`, so the place without it had not been read in a guest.

The rig is the USB Tree's (`tests/guests/tree/README.md`), which is the exit matrix's (`tests/guests/matrix/README.md`): `run_instlog.py` takes `run_tree.py`'s run, imported, not copied, with its out disk (FAT16, to which the guest copies the files it kept), and puts this folder's `guest\LLEG.CMD` and `guest\LLEG.BAT` on the medium as `E0LEG.CMD` and `E0LEG.BAT` in place of the Tree's legs. No device is plugged.

The leg is written for Windows 98 SE and ME (`LLEG.BAT`, with `LKEEP.BAT`) and 2000 and XP (`LLEG.CMD`). Vista and later are not offered. The installer's programs ask for an administrator (`src/installer/rdcuinst.manifest`, which the console and the script installer carry, and `rdcuwiz.manifest`), but no consent prompt stands before them there: the poller on Vista and 7 runs from an elevated logon task, and what it starts runs elevated with no prompt (`tests/guests/README.md`, "Vista and 7"). For readings, see `docs/testing/install-log-place.md`.

## The phases

1. Any `C:\RDCUINST.LOG` and temp folder's `RDCUINST.LOG` the image held deleted (said on COM1), then the console's install, `RDCUINST.EXE /yes /nopause /notray` from the medium's package, with no `/log` (`I1.TXT`, step `install`).
2. After a cold start, each run's output redirected to a file and its exit code sent on COM1 as `E0 EXIT <step> <code>`; after each run the root's `RDCUINST.LOG` is copied as `L<n>.LOG` and the temp folder's as `T<n>.LOG`, each where it is there:
   - the script installer's update, `RDCUSCR.EXE /notray` (`S2.TXT`, `s-upd`, `L2`);
   - the window's unattended update, `RDCUWIZ.EXE /unattended /notray` started and waited for (`w-una`, `L3`);
   - `RDCUSCR.EXE /notray /log C:\E0\W\GIVEN.LOG` (`S4.TXT`, `GIVEN.LOG`, `s-given`, `L4`);
   - the root's file made read-only, `RDCUSCR.EXE /notray`, the file made writable again (`S5.TXT`, `s-ro`, `L5`, `T5`);
   - `RDCUSCR.EXE /notray` once more (`S6.TXT`, `s-back`, `L6`, `T6`);
   - `RDCUSCR.EXE /notray /log C:\E0NODIR\X.LOG`, a folder that is not there (`S7.TXT`, `s-bad`, `L7`, `T7`);
   - the files copied to the out disk; `END`.

The environment's `TEMP` (and on 98 SE and ME `TMP`) is kept in `TEMP.TXT`.

## The check

`run_instlog.py check` reads the out disk back into `files\` and holds each file and exit code against the source (`il_check.py`). Text a program printed is compared with its white space made single spaces, since the console wraps at 79 columns.

| Item | PASS when |
|---|---|
| `install` | `I1.TXT` says `Log: C:\RDCUINST.LOG` and ends `The log is C:\RDCUINST.LOG.`; `L1` holds one run, headed `rdcuinst`, its last line `exit <the step's code>` |
| `s-upd` | `L2` begins with `L1`, and what it adds is one run headed `rdcuscr` ending `exit <code>`; `S2.TXT` says `Log: C:\RDCUINST.LOG` |
| `w-una` | `L3` begins with `L2`, and adds one run headed `rdcuwiz /unattended` ending `exit <code>` |
| `s-given` | `S4.TXT` says `Log: C:\E0\W\GIVEN.LOG`; `GIVEN.LOG` holds one run headed `rdcuscr` ending `exit <code>`; `L4` is `L3`; `T4` is `T3` (both absent, or the same) |
| `s-ro`, 2000 and XP | `S5.TXT` says `Cannot write the log to C:\RDCUINST.LOG. Continuing without a log.`, `Log: none` and `The log is (none).`, and names no other place; `L5` is `L4`; no temp folder's file |
| `s-ro`, 98 SE and ME | `S5.TXT` says `Cannot write the log to C:\RDCUINST.LOG. Using <temp>\RDCUINST.LOG.`, `Log: <that file>` and `The log is <that file>.`; `T5` holds one run headed `rdcuscr` ending `exit <code>`, with `Cannot write the log to C:\RDCUINST.LOG (open: ...` and `Another log may be there.`; `L5` is `L4` |
| `s-back` | `L6` begins with `L5` and adds one run headed `rdcuscr` ending `exit <code>`; `S6.TXT` says `Log: C:\RDCUINST.LOG`; on 2000 and XP that run names no other log; on 98 SE and ME it says `Another log may be at <the temp folder's file>.` and `T6` is `T5` |
| `s-bad` | `S7.TXT` says `Cannot write the log to C:\E0NODIR\X.LOG. Continuing without a log.` and `Log: none`; `L7` is `L6`; `T7` is `T6`; `C:\E0NODIR\X.LOG` was not made |

An item whose file or exit code is missing is NOT READ, never PASS. `check.txt` and `check.json` hold the items. What the exit codes are is not held, only that each log's last line gives the code the program ended with.

What the leg does not read: a Windows on a drive other than `C:` (the root is that of the drive `GetWindowsDirectoryA` names), a full drive (a file that opens and takes nothing, `log_try`), the 64-bit programs, Vista and later, and the uninstall's copy of itself.

## Running it

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\instlog\run_instlog.py one --guest <98se|me|2000|xp> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder> --port <N> [--cdrom <iso>] [--qemu <exe>]
python tests\guests\instlog\run_instlog.py check --dir <work folder>\<profile> [--qemu <exe>]
python tests\guests\instlog\selftest.py
```

`one` ends with `check`, and exits 0 only when the guest reached `END` and every item is PASS; `check` can be run again on the folder. `<work>/<profile>` must not exist. Nothing of a run is tracked.

`selftest.py` runs on the host alone: `il_check.py`'s readers fed logs and printed texts in the forms the source writes them (a head with a space in the program's name, a line wrapped at a space, CR LF), its verdicts on a whole made-up run of each family and on runs with a file, an exit code, an append or a place wrong; `check` on a made-up work folder; and the two legs' labels, the files they write, the exit codes the check reads, that no run of theirs names `/log` but the two that read it, and the medium files they name. It prints each check and exits 1 when one fails.

## Files

| File | What it does |
|---|---|
| `run_instlog.py` | The run (`one`) and the check (`check`) |
| `il_check.py` | The readers of the logs and the printed texts, and the items |
| `selftest.py` | The host self-test |
| `guest\LLEG.CMD` | The phases on 2000 and XP, on the medium as `E0LEG.CMD` |
| `guest\LLEG.BAT` | The phases on 98 SE and ME, on the medium as `E0LEG.BAT` |
| `guest\LKEEP.BAT` | After a run on 98 SE and ME: the root's and the temp folder's file kept |
