# USB Tree diagnostics file and start-failure record: readings

Roadmap task 12.11-R, design records 0261 and 0262: a controller whose start fails, read on Windows XP and Windows 98 SE in QEMU. Emulator readings, each single. The readings of the login file are historical. The automatic run was removed before 0.1.8.0 (design record 0262, section 8).

## What was run

- **Tree:** `RDCUTR32.EXE` built from this change (`scripts/build-tree.ps1`), SHA-256 `2e9fd538909e2a51d6dbc7780faf89bd9de02050caa993bf721dc5dd9cfb62f1`, put on the guest as the Tree and, for the start at login, copied to `C:\RDCU\RDCUTR32.EXE` on XP and `C:\RDC\RDCUTR32.EXE` on 98 SE.
- **Driver:** the qemu flavour of `rdcuxhci.sys` (`scripts/make-package.ps1`), SHA-256 `6e9ea423f5765f2bab78dd5e1a5afd1bfcd71da3296a3a5edd3feee93f9e4f9e`, with its INF; the test build's `RdcUsbQemuStartFailLate` value makes the start fail after the device node starts. On XP the package was installed unsigned (`--unsigned-package`).
- **Rigs:** `tests/guests/rdcu-nt/run_rdcu.py --fail-start` with `RLEG.CMD` (Windows XP, the Red Hat QEMU xHCI) and `tests/guests/rig98/run_rig98.py one --fail-start` with `RDFAIL.BAT` (Windows 98 SE, the same controller), through the shared guest queue; the host takes each check from the serial console.
- **Machines:** QEMU on the first machine, one copy-on-write overlay per reading.

## What was read

Windows XP (28 guest checks and the host's replacement check, none failing) and Windows 98 SE (the 14 rows below), the readings that ended with the Tree of the sums above:

- the controller at Code 10 with its status read and not started;
- `RdcUsbStartFailure` in the controller's own driver key, read whole: the test build's fault (step 14), the status, the code 3 and the package's version;
- the Tree's report listing the controller as `not started (Code 10)` with the record and the fault's detail, and a Driver log item; on 98 SE the log read through the door the driver keeps after the failed start;
- the start at login written as Setup writes it: `RDCUDIAG.TXT` at the root of the Windows drive at the failed start, with no key sent before it was read, holding its head, the controller's Code 10, resources, record and log, the Setup-log part, the report with its log pointer and the end line;
- a `C:\RDCUDIAG.TXT` already present, a one-line stub the rig writes before the failed start: the start at login replaced it, so the file read holds the end line and not the stub (XP check `failstart-diag-replaced`, 98 SE row `diag-replaced`);
- `RDCUTR32 /collect <file>` writing the same whole file, its end line last;
- the fault set to 0 and a start that succeeds: the record cleared, the controller listed running, the report without the not-started line, and `/collect /auto` saying "Nothing to collect" with no file written (on XP the exit code and the text; on 98 SE no file after the host's 75-second wait).

Rows on 98 SE: `install`, `armed`, `disarmed`, `fail-code`, `fail-record`, `fail-tree`, `fail-door-log`, `started`, `clear-record`, `clear-tree`, `diag-auto`, `diag-replaced`, `diag-collect`, `diag-none`.

## Not read

Windows Me, 2000, Server 2003, Windows 95 and NT 4.0 under rdc-winwdm, XP x64 and `RDCUTR64.EXE`, Vista and later with the documents-folder place, the wait for a controller still starting, File > Save Report from the window, a machine with no input device, and a real machine. See `untested-release-1.md`.

The readings above were made before Collect Diagnostics was merged into Save Report (design record 0262, section 7): their `/collect <file>` is now `/report <file>`, and the files they read ended "End of the diagnostics." where the report ends "End of the report.". The rigs now read the one report. The failed start was read again through it (task 12.11-R) on the 0.1.8.0 cut (`e0c358d49`) with the qemu flavour of rdcuxhci.sys, SHA-256 `fd485fc20861e747de4786cf090d0f5a6b498ece2b013f3ab0a3f622cabcccc8`, and RDCUTR32.EXE `1e57f6e8045c3fa08e46dd007d5a5956ba299bd2c777e95842ab19bc176fd05c`. On Windows XP (22 guest checks and the host's record check, none failing) and Windows 98 SE (13 rows: `install`, `armed`, `disarmed`, `fail-code`, `fail-record`, `fail-tree`, `fail-door-log`, `started`, `clear-record`, `clear-tree`, `login-nofile`, `diag-collect`, `clear-login-nofile`), the controller sat at Code 10 with its `RdcUsbStartFailure` record (step 14, status 0xC0000001, code 3). The report, made by `/report`, listed it as `not started (Code 10)` with the record and the fault's detail, and a Driver log item: on XP the text saying Windows removes the driver from a controller whose start failed, on 98 SE the log read through the door. The report and the `/report` file ended "End of the report.". No RDCUDIAG.TXT was written at the failed start or after the start that succeeded, and `/collect /auto` was refused as an unknown switch. With the fault at 0, the record was cleared, the controller was listed running and the report had no not-started line. rdcuehci's own failed start is read below.

## rdcuehci's own failed start

Roadmap task 12.11-E. The qemu flavour of `rdcuehci.sys` reads `RdcUsbQemuStartFailLate` from the machine-wide key and, for any value but 0, fails the controller's start after the stack below has started and the register window is picked (step 14, detail 3, status 0xC0000001; the release flavour has no such read: its image holds no such name). Emulator readings, each single, on QEMU's ICH9 EHCI set (`ich9-usb-ehci1` and its three companions), through the shared guest queue, with the unified `/report <file>`:

- **Driver and Tree:** the qemu flavour of `rdcuehci.sys`, built from the source of this change (the branch head that records it), SHA-256 `8fcf434bf6a0b0f468fa192740e5e5d0a90f4e276ecea12522d9263713136be3`, with its INF, and `RDCUTR32.EXE` `1e57f6e8045c3fa08e46dd007d5a5956ba299bd2c777e95842ab19bc176fd05c`.
- **Windows XP** (`tests/guests/ehci/run_ehci.py one --fail-start --tree`, `EHLEG.CMD`): the 10 checks passed. The fault was read back as 1; the controller `PCI\VEN_8086&DEV_293A` was at Code 10; `RdcUsbStartFailure` read whole was step 14, code 3; the Tree's report was complete; the fault was read back as 0 and the controller restarted at Code 0; the record was cleared and the second report was complete.
- **Windows 98 SE** (`tests/guests/rig98/run_rig98.py one --controller ich9 --flavour qemu --fail-start --tree`): the 13 rows passed: `install`, `armed`, `disarmed`, `fail-code`, `fail-record`, `fail-tree`, `fail-door-log`, `started`, `clear-record`, `clear-tree`, `login-nofile`, `diag-collect`, `clear-login-nofile`. The controller was at Code 10 with the record (step 14, code 3), listed `not started` with the record and its log read through the door, then running with the record cleared after the fault was set to 0.

Not read: Windows Me, 2000, Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, and a real machine.

## Later xHCI start-failure records

The MSVC 6.0 test_trlgx fixture ran 861 checks against the Tree
parser from b4b5877f8 with five failures. Four were version 3
display checks for identity, handoff, elapsed wait and port-map
evidence. The fifth was a No Op record with reserved word 1
marked valid. The updated parser passed all 861 checks. It
shows version 2's blocks in the version 3 fixture at the same
offsets and omits the reserved word.

The test_tr suite passed 2638 checks. The guest parser suites
test_sfr.py, test_rdcu_failstart.py, test_rig98_failstart.py,
test_rigparsers.py and test_ehci_eval.py passed 9, 8, 12, 10 and
114 checks, respectively.
The source checks and wording register self-test passed.
