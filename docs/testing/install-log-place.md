# The install log's place: Windows 98 SE, ME, 2000 and XP

Roadmap task 11.10, "The install log, and where it is written" (design record 0002, section 9.3, item 3; question 164). Emulator readings in QEMU, each single (one run per system). The leg is `tests/guests/instlog` (its `README.md` says what each step does and what each item holds).

## What was read

Every earlier reading of the installer gave `/log` (`installer-unattended-reading.md`, the installer and Tree rigs), so where the log goes without it had not been read in a guest. This leg gives `/log` only in the two runs that read it.

On each system, from a fresh overlay of the base image, with no `C:\RDCUINST.LOG` and no temp folder's `RDCUINST.LOG` before the first run: the leg deletes any it finds first. It says so on COM1 for the root's file on every system and for the temp folder's on 98 SE and ME, and no such note came in these runs; on 2000 and XP the temp folder's file would have been deleted without a note (the note was added to `LLEG.CMD` after these runs), so whether one was there is not read:

1. the console's install, `RDCUINST.EXE /yes /nopause /notray`, no `/log`;
2. after a cold start, the script installer's update, `RDCUSCR.EXE /notray`; the window's unattended update, `RDCUWIZ.EXE /unattended /notray`; `RDCUSCR.EXE /notray /log C:\E0\W\GIVEN.LOG`; the root's `C:\RDCUINST.LOG` made read-only (`attrib +r`) for one `RDCUSCR.EXE /notray`, then writable again for one more; and `RDCUSCR.EXE /notray /log C:\E0NODIR\X.LOG`, a folder that is not there.

After each run the guest copied the root's file and the temp folder's to the out disk; the check (`run_instlog.py check`, `il_check.py`) holds them and what each run printed against the source.

## The build

This repository at `2fafaff2` (branch `wt/next7`; `src/installer`, `src/tree` and `src/wdm` as at `dev` `19f90f99`, the branch adding only this leg and documents), `src/wdm/core.commit` rdc-usb-core `6e960adf`, `src/wdm/class.commit` rdc-usb-class-drivers `334f1052`; `scripts/build-wdm.ps1 -Arch x86 -Flavour release`, `build-installer.ps1`, `build-tree.ps1 -Arch x86` and `build-class.ps1`, each exit 0, and the package made by `tests/guests/installer/make_pkg.py` (release flavour). From its `PACKAGE.TXT`:

| File | SHA-256 |
|---|---|
| `tools/rdcuinst/RDCUINST.EXE` | `2b547d330029e7232f5ecf2961988472e13cae0e410c0bb05165e731d12e4bf5` |
| `tools/rdcuinst/RDCUSCR.EXE` | `674c20aa5ad3bf00a4df58b865a73963bfc8d72d9caa7df9d56fe8f587c2ef84` |
| `tools/rdcuinst/RDCUWIZ.EXE` | `62502816ed92cf281a7090574bf166d2b474542fb853e421fd2a43cbfeadb8fc` |
| `98-me/rdcuxhci.sys`, `nt-x86/rdcuxhci.sys` | `969f078459e4f5f56f72050cbd2688ac3df2f9623c797319d9175b649678c11d` |

The guests ran under TCG with QEMU 11.1.0 on the second build machine, on the base images `win98-clean.qcow2` (98 SE with NUSB 3.3, with the 98 SE CD), `winme-stock-base.qcow2`, `win2k-clean.qcow2` and `winxp-base.qcow2`, each only read.

## What was observed

Every item of the check PASS on each of the four systems, 7 of 7 (table below). On 98 SE, ME and XP the leg ran at `2fafaff2`, whose check, run at the end of each guest run, failed the items that read heads (1, 1 and 2 of 7 PASS), since it did not yet take off the time `log_put` writes before every line (`[hh:mm:ss.mmm] `); the same files, read again by the check at `c973f6d0`, gave 7 of 7. On 2000 the leg ran at `c973f6d0` (its guest files the same as at `2fafaff2`), and the check at the end of the run gave 7 of 7. The table is the check as it stands on this branch, which also holds the temp folder's file unchanged across the `/log` run, read again over all four systems' files: 7 of 7 on each. The package was the same for all four.

| Item | 98 SE | ME | 2000 | XP |
|---|---|---|---|---|
| `install`: the console's install, no `/log`: the root's file | PASS | PASS | PASS | PASS |
| `s-upd`: the script installer, no `/log`: appended to the root's file | PASS | PASS | PASS | PASS |
| `w-una`: the window's unattended mode, no `/log`: appended to the root's file | PASS | PASS | PASS | PASS |
| `s-given`: `/log` path: the log there, the root's file untouched | PASS | PASS | PASS | PASS |
| `s-ro`: the root's file read-only | PASS (the temp folder's file) | PASS (the temp folder's file) | PASS (no log) | PASS (no log) |
| `s-back`: writable again: appended to the root's file | PASS (naming the temp folder's) | PASS (naming the temp folder's) | PASS | PASS |
| `s-bad`: `/log` path that cannot be written: no log, nothing else tried | PASS | PASS | PASS | PASS |

As read, on every system:

- **The root's file.** The install printed `Log: C:\RDCUINST.LOG` and ended `Exit code 3. The log is C:\RDCUINST.LOG.`; `C:\RDCUINST.LOG` held one run headed `==== rdcuinst 0.1.0.0, <date> <time> ====` ending `exit 3`. Each later run with no `/log` left the file beginning with what it held before and added one run: headed `rdcuscr`, then `rdcuwiz /unattended`, each ending `exit 0`, the exit code the guest read.
- **`/log` path.** `Log: C:\E0\W\GIVEN.LOG`; that file held the one run, headed `rdcuscr`, ending `exit 0`; the root's file was the same, byte for byte, before and after.
- **The root's file read-only, 98 SE and ME.** The run printed `Cannot write the log to C:\RDCUINST.LOG. Using C:\WINDOWS\TEMP\RDCUINST.LOG.` and `Log: C:\WINDOWS\TEMP\RDCUINST.LOG` (`TEMP` and `TMP` were `C:\WINDOWS\TEMP` on both); that file, new, held the run, with `Cannot write the log to C:\RDCUINST.LOG (open: errno 13, error 5). Another log may be there.`; the root's file was unchanged. The next run, the root's file writable again, appended there and said `Another log may be at C:\WINDOWS\TEMP\RDCUINST.LOG.`, and the temp folder's file stayed as it was.
- **The root's file read-only, 2000 and XP.** The run printed `Cannot write the log to C:\RDCUINST.LOG. Continuing without a log.`, `Log: none` and `Exit code 0. The log is (none).`, and went on to its end; no temp folder's `RDCUINST.LOG` was there after it, and the root's file was unchanged. The next run appended to the root's file and named no other log.
- **A `/log` path that cannot be written.** `Cannot write the log to C:\E0NODIR\X.LOG. Continuing without a log.` and `Log: none`; the root's file (and on 98 SE and ME the temp folder's) unchanged, and no `C:\E0NODIR\X.LOG`.

The exit codes the guest read: the install 3 (a restart needed), every later run 0.

## What was not read

- Vista and later: the leg is not offered there. The installer's programs ask for an administrator (`rdcuinst.manifest`, `rdcuwiz.manifest`); the poller on Vista and 7 runs from an elevated logon task, and a program it starts asks for no consent (`tests/guests/README.md`, "Vista and 7"), so no prompt would stand before the leg's runs, but the leg was not run there. Their place is the same code path as 2000 and XP's (`log_open` tries no temp folder where the platform is NT), inferred from the source, not read.
- A Windows on a drive other than `C:`, a full drive, the 64-bit programs, the graphical installer's pages (its `Log file:` line), the console's interactive run, and the uninstall's copy of itself.
- Each system once: single readings.

## Logs

Not tracked: each run's `host.log`, `result.json`, `check.txt` and the out disk's files, kept by the maintainers' scratch for this task.
