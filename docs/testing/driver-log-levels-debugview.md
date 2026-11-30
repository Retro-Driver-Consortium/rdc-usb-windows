# The driver's log, its levels and its copy to DebugView: read in QEMU

Roadmap task 2.7, "The driver's log, its levels, and the copy sent to DebugView when set": `rdcuxhci.sys` (release) installed by this project's installer, then one start of Windows at each setting of `RdcUsbLogVerbosity` (0 to 4) and `RdcUsbLogDebugView` (0 and 1) (`using/settings.md`, "The driver's log"), each read two ways: the USB Tree's report (`RDCUTREE /report`, its "RDC USB driver log" section), and DebugView's own log file of the same start. The rig is `tests/guests/logs/` (its README says how a start is read). Every reading here is an emulator reading, in QEMU under TCG; the results below are single readings, with no claim of repeatability (where a system has more than one run, the text says which; XP's results are those of its completed eight-phase run).

## Answer

1. **The levels, as the report shows them** (98 SE, 2000 and XP; ME, Vista and 7 below). At level 0 the section said "Recording:  off (RdcUsbLogVerbosity 0)" with no counters and no log, and the report's dump said "the driver refused the read, status 6: the log channel is off". At level 1, "Recording:  off (RdcUsbLogVerbosity 1: counters only)" and the nonzero counters (64 to 66 of 366), no log. At level 2, "Recording:  on (RdcUsbLogVerbosity 2)", the counters and the log (144 records since the start on 98 SE, 155 on 2000 and XP, with `RdcUsbLogDebugView` 0). At level 3, the same and the port status table in the report file (its heading `port  PORTSC    PP CCS PED  PR PLS spd | CSC PEC WRC OCC PRC PLC CEC`, a row for each of the four ports), where at levels 1 and 2 the file says "PORTSC table: on screen only - it goes into this file at verbosity 3 and above." At level 4, the same, and with `RdcUsbLogDebugView` 0 the log held the records whose value is an address: `start.bar`, `start.common.pa`, `start.ok` (98 SE, 2000 and XP) and `noroute.rcba` (2000 and XP); the level-2 start's log held none of them. The Tree's own line for the level ("Logging level: 0 - off", "1 - counters only", "2 - the log (default)", "3 - adds port status", "4 - adds memory addresses (for developers)") followed each setting.
2. **The copy to DebugView** (the same three systems). With `RdcUsbLogDebugView` 0 (level 2, and level 4) DebugView logged nothing on 2000 and XP (logs of 0 lines); on 98 SE no DebugView log reached the out disk at the starts 2D0, 0D1, 1D1 and 4D0 (`check.txt`: "no log on the out disk"), so what DebugView showed at those four starts was not read there. With it 1, at levels 2, 3 and 4 DebugView logged the ten records of the stick's plug, in order, one a line (`enum.port.look=030080B9`, `enum.port.reset=03800E03`, `enum.port.speed=03030302`, `enum.port.rate=030012C0`, `enum.port.slot=03010001`, `id.form=00030201`, `enum.port.end=030A0000`, `flush.reason=00000002`, `flush.dropped=00000000`, `flush.truncated=00000000`), and the report's log was "(empty)" under the note "(RdcUsbLogDebugView is on: lines already handed to the debugger are not here.)", its count of records since the start (150 to 165) still counting them. At levels 0 and 1 with it 1, DebugView logged nothing on 2000 and XP (logs of 0 lines): nothing is recorded there to send; not read on 98 SE (no log kept).
3. **What DebugView did not see.** DebugView was started from the poller after logon, so of the 150 to 165 records each start counted, it logged only the ten made after it started; the earlier ones had been handed to the debugger with none listening and are in neither the report nor DebugView's log. This is the setting as `using/settings.md` describes it ("The log sent to DebugView as well"), read here, not a defect found; a start captured from boot was not read.
4. **The settings changed by the Tree.** On each of the three, `RDCUTREE /set RdcUsbLogDebugView=1` and `=0` ended with exit code 3 (done, Windows to restart) and each `/setlevel rdcuxhci=<n>` with exit code 0, and each took effect at the next start, as the report's level shows. Their boxes, kept on 2000 (`screens/tree-set-dv0-1.png`, `tree-level-0-1.png`): "RdcUsbLogDebugView set to 0 - no. Restart Windows for this to take effect: RdcUsbLogDebugView." and "rdcuxhci: RdcUsbLogVerbosity set to 0 - off, for 1 controller."

## Per system

**Windows 98 SE, 2000 and XP**: one installation start followed by seven measurement starts each, the report of each measurement start read; DebugView's log read at all seven measurement starts on 2000 and XP, and on 98 SE at the three starts with the copy on (2D1, 3D1, 4D1) only (items 1 to 4 above). On 98 SE one start (boot b4) hung at boot, before the guest's first marker, the guest's clock stopped and the CPU at ring-0 VMM addresses; QEMU was ended and the start run again as an extra start, which is the one read. An earlier try on 98 SE, not kept, showed E0POLL "illegal operation" at the first start after the install; it was not reproduced.

**Windows ME** (two runs, each single). In both, the shutdown after phase 2 stopped at a black text screen and QEMU was ended after 420 s, so the values phase 2 set (`RdcUsbLogDebugView` 1, level 0) never took effect: the start named 0D1 read level 2, not 0. Run 1 (local) also lost phase 6's level 4. Run 2 (second machine) read: level 2 (144 records), level 1 ("Recording: off (RdcUsbLogVerbosity 1: counters only)", no log), level 2 again (144), level 3 (144 records, the PORTSC table in the file), level 4 (147 records, with `start.bar=FEBF0000`, `start.common.pa=0FEC0000` and `start.ok=D2F5B000` in the log; the starts named 4D1 and 4D0 both reported `RdcUsbLogDebugView` 0 and both showed those address records), as 98 SE, 2000 and XP did. On ME no DebugView log reached the out disk at any start, and the level 0 start and the copy to DebugView were not read. Which of ME's own steps hangs at the shutdown was not found. Recorded as issue 0031 (`../issues/0031-me-shut-down-stops-at-black-text-screen.md`), with the code's answer that the level change does not reach the driver before its controller's next start.

**Windows Vista and 7** (single, second machine, DebugView 4.81). Only the first two starts of Vista and the first of 7 were read; both runs were stopped by me when their Tree boxes stopped answering.
- Vista, start 2D0: the install ended with exit code 3; the report said "Recording:  on (RdcUsbLogVerbosity 2)" and "Log (146 records since the start)", the PORTSC table "on screen only", and DebugView's log held 43 nonblank lines: one capture header and 42 lines of the kernel's own transaction manager ("KTM: ..."), none of them driver records (0 lines of the form label=value). This agrees with `RdcUsbLogDebugView` 0.
- Vista, start 0D1: `RDCUTREE /set RdcUsbLogDebugView=1` and `/setlevel rdcuxhci=0` had each been sent to the guest's Tree (`set-dv1` ended with exit code 3 after 626 s, the level 0 box after 614 s with one box seen; the screens `tree-set-dv1-1.png` and `tree-level-0-1.png` show the desktop and a black screen, not the Tree's boxes), and the start's report file (`REP0D1.TXT`) is 22,815 bytes of NUL, not a report; its DebugView log was 0 bytes. Whether the two settings were written was not read, so this start shows neither level 0 nor the copy to DebugView on Vista.
- Vista, level 1 box: the Tree's box was waited for 1500 s and one box was seen (`host.log`); the run was then stopped.
- 7, start 2D0: the report came over COM1 (the out disk has no drive letter there): "Recording:  on (RdcUsbLogVerbosity 2)", "Log (146 records since the start)"; DebugView closed by `taskkill` and its log empty. Then the `/set` box: its screen `tree-set-dv1-2.png` shows a "Windows is not genuine" notice over the Tree's box; the box took 1010 s, and the level 0 box did not appear in 1500 s; the run was stopped.
- Not read on Vista and 7: any start with a level other than 2, any start with `RdcUsbLogDebugView` 1, and so the copy to DebugView on those systems.

## What was read

This repository at `dev` `45291e9` with the rig of this record's branch beside it (the readings were made on that build; `dev` has moved since), built with `scripts\build-wdm.ps1 -Arch x86 -Flavour release`, `scripts\build-installer.ps1` and `scripts\build-tree.ps1` against rdc-usb-core `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, the commit `src/wdm/core.commit` names; `scripts\check-imports.ps1 -Flavour release` passed; packed with `tests\guests\installer\make_pkg.py` with rdc-usb-class-drivers at `427c03e71f57afc5d51a094e2e22e9dd9fffec97`, the commit `src/wdm/class.commit` named at `45291e9`. The whole build (`scripts\build.ps1`) was not run.

| File | SHA-256 |
|---|---|
| `rdcuxhci.sys` (x86, release) | `1a865fb68394197a4d5961ab3e05cb246ca088c3aace4b036cd435482cbc0afe` |
| `rdcuxhci.inf` | `6b5d0d76b46de04915ce75650a5daa95f47040c722ac83c613ef23ddd8a63734` |
| `RDCUINST.EXE` | `3eaf2af7b9cf9016ce398923defe32d05d9c65c1c6655c78fa5a46dd51a16bf0` |
| `RDCUTREE.EXE` | `8ba7c11f48aca1ae5a24050c988cd9c3d710a57c9746ae7898439657e51e2ff1` |

DebugView, Sysinternals' program, not tracked (`tests/guests/logs/README.md`, "DebugView"):

| Version | Where it ran | `Dbgview.exe` SHA-256 | From |
|---|---|---|---|
| 4.63 | 98 SE, ME, 2000, XP | `707c4e4ab8bc9a961e8a6222af8c6fd04754c6c13d6d568aab0d4a1091dfa60b` | `DebugView.zip` (`730ab89b811bac0f71b177a3fad542a8566bcec083f5b8e3b9c03722ede3c698`), an earlier copy of https://download.sysinternals.com/files/DebugView.zip kept by the Internet Archive (https://web.archive.org/) |
| 4.81 | Vista, 7 | `1244bd02a203bec1b1e0ab85ed8ed83501ec4d17e613f1934951abeb7956abb0` | `DebugView.zip` (`98edbe8d5e10d8c81f91c1d79668df8dd3924abd6bb64e3450613c43bf0c60f6`), a later copy of the same URL kept there |

The version Sysinternals serves at that URL now was tried once on 7 and did not start there (Windows reported a missing `api-ms-win-core-libraryloader-l1-2-0.dll`; that run was given up and its screen not kept, so this is single and from the agent's reading of the screen alone); its image header asks for Windows 6.0 or later. It was not used.

QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each guest the machine of `tests/guests/run_e0.py` for its system, `-device qemu-xhci,p2=4,p3=0`, the disk a new qcow2 overlay of an image of xHCI98's working tree, only read; the out disk and the stick (QEMU's `usb-storage`, plugged on root port 3 at each start) as `tests/guests/logs/README.md` says.

| System as read in the guest | Image | SHA-256 |
|---|---|---|
| Windows 98 4.10.2222 A, with NUSB 3.3 | `vm/t26/win98-clean.qcow2` | `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee` |
| Windows ME 4.90.3000 | `vm/t37me/winme-stock-base.qcow2` | `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` |
| Windows 2000 Professional 5.0.2195, Service Pack 4 | `vm/t26/win2k-clean.qcow2` | `6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df` |
| Windows XP Professional 5.1.2600, Service Pack 3 | `vm/t28pre/winxp-base.qcow2` | `533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d` |
| Windows Vista | `vm/t28pre/vista-base.qcow2` | `d541695b620f89b5d50c1ad928e468ba3adcb61c06a80d7daaea08ad4ad154e1` |
| Windows 7 | `vm/t28pre/win7-base.qcow2` | `19411f5c7c81ca22d0e1308c6f3529024ee6c04f9622a7c8d2bc11d84e894436` |

The SHA-256 values of the first four images are those `tree-guest-readings.md` records for the same files; the last two were taken for this record.

## Not covered

- The copy to DebugView on ME, Vista and 7, and level 0 on ME, Vista and 7 (see "Per system"). Read on 98 SE, 2000 and XP only.
- A start captured by DebugView from boot (item 3); DebugView here starts after logon.
- The hung ME shutdown after phase 2 (two runs) and the one 98 SE start that hung at boot were not investigated.
- The test-flavour build.
- Roadmap task 2.7 is therefore read on three systems of six; the line there says so.
- Every reading is a single emulator reading; nothing here was read on hardware.
