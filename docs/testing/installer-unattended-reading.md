# The installer's unattended mode, the script installer and the run's guard (change set 19): Windows XP SP3 and 98 SE

Readings of design record 0002's change set 19 (section 9.3; roadmap tasks 11.10, 11.12, 11.13 and 11.20): the script installer's `/list`, the window's unattended install with the script installer started while it ran, after a cold start the script installer on the same version and with `/force`, and the uninstall by the installed script installer. Windows XP SP3 only. Emulator readings, in QEMU under TCG: the first reading once (single), and a second of the same steps made after a fault of the guest's batch file was set right (below), so the steps the two share were read twice. Then, after a review's fixes, one reading on Windows 98 SE with no Windows CD attached (single): the unattended run's check of Windows' own files before any change; and after an independent review's fixes, two on 98 SE of the helper's marker (each single).

## Answer

1. **The window's unattended mode installs with no page and reports by its log and exit code.** `RDCUWIZ.EXE /unattended /notray /log C:\RDCU\RUNW.LOG`, started by `start /wait` from a batch file, showed no page; its log began `==== rdcuwiz /unattended 0.1.0.0 ...` and holds what the console's `/yes` run prints: the package check, the plan, the controller and the root hub installed ("USB 3 Controller (RDC) (Red Hat QEMU xHCI): rdcuxhci 0.1.0.0, started"), the Tree, the window, the console and the script installer copied to `C:\RDCUSB`, the Add/Remove Programs entry, "Done. Please restart Windows now.", "Exit code 3." and the log's last line `exit 3`. In the first reading the batch file lost the exit code `start /wait` gave it (it wrote `echo %ERRORLEVEL%>file`, and `cmd` took the `3>` for a handle); the second reading, with the redirection written first, read 3, the run's own.
2. **A second run started during the first stopped before any change.** 20 s into the window's run, the script installer's own install (`RDCUSCR.EXE /notray`) printed "Cannot continue: another Setup run is in progress: nothing is changed. Run Setup again when it has finished." and ended with exit code 1; its log has `run guard: 1 (got 0, owner 2, error 183)` (busy: the event already there, owned by the Administrators). The window had taken the guard at 00:48:40 (`run guard: 0 (got 1, ...)`) and gave it back at its end (`run guard: given back`).
3. **The script installer's `/list` changes nothing.** `RDCUSCR.EXE /list` printed the plan and "/list: nothing was changed." and ended with exit code 0, before anything was installed.
4. **The same version is kept, and replaced on request.** After a cold start, `RDCUSCR.EXE /notray` read each device as "Keep (same version)", printed "No changes were made." and ended with exit code 0; `RDCUSCR.EXE /force /notray` read each as "Reinstall (/force)", updated the controller and the root hub, both started on `rdcuxhci 0.1.0.0` after it, and ended with exit code 3.
5. **The installed script installer uninstalls and passes its copy's exit code on.** `C:\RDCUSB\RDCUSCR.EXE /uninstall` handed the uninstall to a copy of itself in `C:\DOCUME~1\test\LOCALS~1\Temp\RDCUD412.A47` (a new folder of its own, change set 17), waited for it, and ended with the copy's exit code 3. The copy took the run's guard after the starter gave it back, removed the devices, the INF, the services, the helper's device entry, renamed `C:\RDCUSB\RDCUSCR.EXE`, in use, to `RDCUSCR.DEL` for deletion at the restart, and had `C:\RDCUSB` removed at the restart. After the restart: no `C:\RDCUSB`, no `rdcu*` driver file, no `rdcuxhci` service, the controller with no driver (problem 28 in the first reading, problem 1 in the second).

## What was read

| | |
|---|---|
| Source | `wt/inst5` at `2624f40`, built in its own worktree with `scripts/build.ps1` (BUILD PASSED; rdc-usb-core at `7442a89` for `src/wdm` and the installer's settings check, at `b3b7c8e` for `src/nt` and `src/vxd`, the commits their `core.commit` files name) |
| Package | `tests/guests/installer/make_pkg.py` from that build, release flavour, no `nt-x64`. By SHA-256: `RDCUWIZ.EXE` `28a96272939093ebaa8b3addd916e2d21c5444d8254ff3168c1839c8b23eeefe`, `RDCUSCR.EXE` `8f879e5563e2c7a1ba00ae1257b58c18415b558d16eceab9b6de6cf46d5286f8`, `RDCUINST.EXE` `271d4e56605518336e0cbac6fb60e39b7363afe6325ff54c9249d9a63b2b9272`, `nt-x86/rdcuxhci.sys` `f3a742ddc6f99c1c6d49a9dd817d56f0801a2d1609aaeaf8377a96692c8e4753`, `nt-x86/rdcuxhci.inf` `d3be5463c21afa1420e91eab8a6aa43af0624a0c09874ee984ffb90e97cb38d1` |
| Scripts | `tests/guests/installer/inst_run.py --unattended` with `guest/NLEG.CMD` and `guest/NWAIT.CMD`; the device tool `RDCUDEV.EXE` of `tests/guests/rdcu-nt` |
| Emulator | QEMU 11.1.0 ("QEMU emulator version 11.1.0 (v11.1.0-12130-ge470268ff4)"), TCG |
| Machine | The `xp` profile of `tests/guests/rdcu-nt/run_rdcu.py`, one `qemu-xhci` at 00:0a.0 (`p2=4,p3=2`), nothing plugged |
| Guest | XP SP3 (5.1.2600): `t28pre/winxp-base.qcow2`, only read; a new qcow2 overlay per reading |

## The steps

| Step | Program and switches (each with `/log`) | Exit code | What it printed, as read |
|---|---|---|---|
| Phase 1 | `RDCUSCR.EXE /list` | 0 | The plan; "/list: nothing was changed." |
| | `RDCUWIZ.EXE /unattended /notray` (by `start /wait`) | 3 in its log in both readings; 3 read by the batch file in the second | No page; the install; "Done. Please restart Windows now." |
| | `RDCUSCR.EXE /notray`, 20 s after the window started | 1 | "Cannot continue: another Setup run is in progress" |
| | Install folder after it | | `RDCUINST.EXE`, `RDCUSCR.EXE`, `RDCUTREE.EXE`, `RDCUWIZ.EXE`; drivers `rdcuhlpr.sys`, `rdcuxhci.sys` |
| Phase 2, after a cold start | `RDCUSCR.EXE /notray` | 0 | "Keep (same version)" for both devices; "No changes were made." |
| | `RDCUSCR.EXE /force /notray` | 3 | "Reinstall (/force)"; both updated and started |
| | `C:\RDCUSB\RDCUSCR.EXE /uninstall` | 3 | "The uninstall continues in a copy of this program in ...", "The uninstall ran in the window that opened; its exit code is this one's." |
| Phase 3, after the restart | | | `C:\RDCUSB` gone; no `rdcu*` driver file; service `rdcuxhci` not there (error 1060); the controller with no driver, problem 28 (first reading) or 1 (second) |

## Windows 98 SE with no Windows CD (the review's fixes)

One reading (single) of `wt/inst5` at `ae89a05`, built the same way (BUILD PASSED), packaged by `make_pkg.py`, on xHCI98's `t26/win98-clean.qcow2` (98 SE 4.10.2222 A with NUSB 3.3; only read, a new overlay) in `tests/guests/rdcu-9x/vm9x.py`'s machine (`qemu-xhci` with `p2=4,p3=0`) with no CD image attached. The Add New Hardware wizard for "PCI Universal Serial Bus" was cancelled (Escape), then `D:\NRUN9.BAT D` (`tests/guests/installer/guest/NRUN9.BAT`) was typed into Start, Run. QEMU 11.1.0, TCG.

| | |
|---|---|
| Windows' own files | `usbd.sys` not in `SYSTEM32\DRIVERS`, `usbui.dll` not in `SYSTEM` (the batch file's test and the log's `unattended: usbd.sys 0, usbui.dll 0`) |
| Windows' SourcePath | `D:\WIN98\`, no CAB file there (`CAB files 0`; `D:` was the medium, with no `WIN98` folder). The batch file's export of the setup key came back empty; the value is the log's |
| `RDCUSCR.EXE /notray` | Exit code 1, after the questions and before any change: "Cannot continue unattended: Windows' own usbd.sys and usbui.dll are not installed, and Windows' setup files were not found at D:\WIN98\, so Windows would ask for the Windows CD, which no one can answer here. Nothing has been changed. ..." then "No changes were made." No dialog opened |
| `RDCUWIZ.EXE /unattended /notray` (by `start /w`) | Exit code 1, read by the batch file; its log headed `rdcuwiz /unattended` and the same refusal, no page, no dialog |
| The run's guard on 98 SE | Taken by each run (`run guard: 0 (98 SE and ME, error 0)`) and given back at its end; a second run started during the first was not read on 98 SE |

The controller was not listed by either run: the wizard had been cancelled at this start, so Windows listed no USB 3 controller ("Supported devices: none found"); the check is made for a run that installs the USB drivers whether or not a controller is listed. Not read: the bounded wait for the helper (15 minutes), which needs a dialog the check lets through; a run on 98 SE or ME where the two files are in place or the setup files are at the source path; ME.

## Windows 98 SE: the helper's marker (the helper marker's fixes)

Two readings (each single) on xHCI98's `t26/win98-clean.qcow2` (98 SE with NUSB 3.3; only read, a new overlay each), `vm9x.py`'s machine, no CD image, built from `wt/inst5` (BUILD PASSED) and packaged by `make_pkg.py`. The Add New Hardware wizard for "PCI Universal Serial Bus" was walked to "Windows has not installed a driver for this device" (Next, Next, Next, Next, Finish, nothing ticked), so the controller stayed listed (problem 28). Then `D:\NHOLD9.BAT D 1` (`tests/guests/installer/guest/NHOLD9.BAT`): a test machine's set-up, Windows' `SourcePath` pointed at `C:\FAKECAB\` holding an empty `EMPTY.CAB`, so that the unattended run's check of Windows' files lets the run through and Windows then asks for its CD while the helper installs the controller; the test knob `RDCUTESTCAP=60`; the script installer, and at once a second run.

**The first reading: HKEY_DYN_DATA.** With the marker's boot nonce in `HKEY_DYN_DATA`, as the review named it, both runs logged `helper marker: no boot nonce in HKEY_DYN_DATA`: a key of this project's could not be made there on 98 SE. As the rule requires, no helper was started ("The helper's marker could not be written in the Windows folder, so the helper is not started."), the steps were said, exit code 4 for both, nothing of the controller changed. A test of the same key by `regedit` in that guest was not completed (its output never reached COM1). The atoms took the nonce's place (design record 0002, section 9.3, item 5).

**The second reading: global atoms.**

| Step | Exit code | What was read |
|---|---|---|
| Run 1, `RDCUSCR.EXE /notray` | 2 | The check: `usbd.sys 0, usbui.dll 0, SourcePath C:\FAKECAB\, CAB files 1`. The helper's probe: its marker written with process id 0, again with its id, the helper ended, the marker deleted. The controller's job: the marker written twice (nonce 368372171, then process 4294892629), and the "File Copying Problem" and then "Insert Disk" ("Windows 98 Second Edition CD-ROM") dialogs held the helper; after 60 s (the knob) "the wait ended with 258", the device failed, its state not known, the run ended with exit code 2, the marker left: `nonce 368372171`, `pid 4294892629`, the device, `job C:\RDCUSB\DIJOB.TXT`, `result C:\RDCUSB\RDCUDI.RES`, `sum B1B98DE8` |
| Run 2, at once | 1 | "Cannot continue: Windows' device installer that an earlier Setup run left for PCI\VEN_1B36&DEV_000D&... is still running (process 4294892629). Nothing has been changed. ...", the process read as running |
| The dialog cancelled, Windows restarted (`SHExitWindowsEx`), started again | | The marker still there, unchanged |
| Run 3, `NHOLD9.BAT D 2` | 0 | The log: `read 1, paths 1, same start 0 (nonce 368372171), process 4294892629 alive -1`: the marker's atom gone with the restart, so the marker and its two files were deleted and the run said "... has ended (Windows has restarted since); this run reads every device again." It then found the controller on another driver record, not working (Code 28, what the cancelled install left), and left it as the rule for such a controller does: no change, exit 0 |

**A third reading (the marker-read fixes), single.** The same machine and steps, with `NHOLD9.BAT` renaming the marker left by run 1 to `RDCUDI.PN$` (as a crash between the deletion of `RDCUDI.PND` and the rename leaves it) and running once more. Run 1: exit 2, the marker left (nonce 1651651115, process 4294885693). Run 2 against `RDCUDI.PND`: exit 1, refused. Run 2b against `RDCUDI.PN$` alone: exit 1, refused ("... is still running (process 4294885693) ..."; the log `RDCUDI.PN$: read 1, paths 1, same start 1, ... alive 1`). After the dialog was cancelled and Windows restarted, run 3: `process 4294885693 not opened (error 87)`, `same start 0`, `alive 0`: `RDCUDI.PN$` and its files deleted, "(Windows has restarted since)", exit 0. So on 98 SE an id of an earlier start is answered with error 87, which is read as no such process. Not read: an atom deleted by another program while the helper runs (held by `tests/host/test_una.c` alone), a damaged `RDCUDI.PN$`.

The process ids are 98 SE's (large, as its ids are). Not read: a marker cut short or damaged, a marker naming other files, the same-start clearing by a process that has ended, ME.

## Notes

1. The window's unattended run took 1 min 27 s from its first log line to its last, and the script installer's refusal came 20 s into it, so the guard was read while the window held it, not by a race won the other way.
2. The script installer's first lines name it (`rdcuscr 0.1.0.0 - install, update or uninstall the xhci98 package`): the program name of the log's head is set by `inst_eng_tag`; the rest of the sentence is the wording used in that build.
3. The second reading repeated every step with the same exit codes (0, 1, 0, 3, 3) and the same results; its window ran from 01:04:55 to 01:06:25, took the guard at 01:04:55 and gave it back at 01:06:25, and the script installer was refused at 01:05:15 (`run guard: 1 (got 0, owner 2, error 183)`).
4. The problem code of the controller after the uninstall's restart differed between the two readings (28, then 1); both mean no driver is installed, and neither is this change set's.
