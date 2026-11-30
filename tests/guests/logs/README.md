# tests/guests/logs

The driver's log read in QEMU guests (`docs/roadmap.md`, task 2.7: "The driver's log, its levels, and the copy sent to DebugView when set"): this project's package installed by its own installer, then one start of Windows at each setting of `RdcUsbLogVerbosity` and `RdcUsbLogDebugView` (`docs/using/settings.md`, "The driver's log"), each read two ways: the USB Tree's report (`RDCUTR32 /report`, its "RDC USB driver log" section), and DebugView's own log file of the same start. Every run is an emulator reading. What was read with it is in [`docs/testing/driver-log-levels-debugview.md`](../../../docs/testing/driver-log-levels-debugview.md).

The rig is the USB Tree's (`tests/guests/tree/README.md`, over the exit matrix's and reading E0's): `run_logs.py` takes `run_tree.py`'s run, its out disk and its answers to the Tree's boxes, and puts this folder's legs and DebugView on the medium.

## The phases

One phase a start, by marker files in `C:\E0`; each ends by switching the machine off, so that the driver reads the settings again at the next start.

1. `RDCUINST.EXE /yes`, as the matrix's.
2. The install's own values (`RdcUsbLogVerbosity` 2, `RdcUsbLogDebugView` 0), read as below; then `RDCUTR32 /set RdcUsbLogDebugView=1` and `RDCUTR32 /setlevel rdcuxhci=0`.
3. to 7. Levels 0, 1, 2, 3 and 4 with `RdcUsbLogDebugView` 1, each read as below, the next level set with `/setlevel` at its end; at the end of phase 7, `RDCUTR32 /set RdcUsbLogDebugView=0`.
8. Level 4 with `RdcUsbLogDebugView` 0, read as below. `E0 END`.

Each start is read the same way: DebugView started from the guest's disk with a log file of its own (`DBGVIEW.EXE /l C:\E0\DV<start>.LOG`; on Vista and 7 `DBGV6.EXE /accepteula /k /v /l ...`); about 30 s later a screen dump (`screens/dv-<start>.png`, DebugView in the taskbar); then the Bulk-Only stick plugged and a 1 MiB file written to it and compared (an enumeration and a transfer, for the driver to note); the Tree's report written to the out disk (`REP<start>.TXT`); DebugView closed by its window's Alt+F4 (`guest/LDVQ.VBS`; on Vista and 7 by `taskkill /im DBGV6.EXE` without `/f`, which asks the window to close, `LDVQ.VBS` having found no window there) and its log copied to the out disk (`DV<start>.LOG`). Where the guest finds no out disk (on 7 it had no drive letter), the report is written to `C:\E0`, and the report, DebugView's log and the last device tree are sent on COM1 instead (`logs/rep-<start>.txt`, `logs/dv-<start>.txt`), which `check` reads in their place. `<start>` is the level and the DebugView setting: `2D0`, `0D1`, `1D1`, `2D1`, `3D1`, `4D1`, `4D0`.

## DebugView

DebugView is Sysinternals' program; it is not tracked, put on any medium kept, or named by a path here: the run takes it with `--dbgview`, and with `--dbgview6` the later one the leg runs on Vista and 7. The readings used version 4.63 on 98 SE, ME, 2000 and XP (its own VxD on the first two, its own driver on the others) and version 4.81 on Vista and 7, started there with `/accepteula /k /v` (its licence taken, kernel capture on, and what it calls its verbose kernel output on; a reading without `/v` was not made); each one's SHA-256 is in the test record. `guest/LDV.REG` sets the `EulaAccepted` value 4.63 reads (under `HKEY_CURRENT_USER\Software\Sysinternals\DebugView`, the key the program names) for the user the poller runs as, so that it starts without its licence dialog.

## Files

| File | What it does |
|---|---|
| `run_logs.py` | `one`: one reading (the arguments of `run_tree.py one`, and `--dbgview`); `check`: the out disk read back into `files/` and `check.txt` written: for each start, the lines of the report's "RDC USB driver log" section that say the level, the build, the recording and the log's size, the number of log lines shown, whether the file holds the `PORTSC` table, how many log lines are address records, the number of lines DebugView logged, how many are shaped as the driver's records (label=value), and DebugView's first lines; a report with no log section is printed as NOT READ |
| `guest/LLEG.CMD` | The phases on 2000 to 7, put on the medium as `E0LEG.CMD` |
| `guest/LLEG.BAT`, `guest/LR9.BAT` | The phases on 98 SE and ME, put on the medium as `E0LEG.BAT`; `LR9.BAT` reads one start |
| `guest/LDVQ.VBS` | DebugView closed by its window, so that its log is written to its end (the screen dump is the host's) |
| `guest/LDV.REG` | DebugView's `EulaAccepted` value |

## Running it

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\logs\run_logs.py one --guest <profile> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --dbgview <Dbgview.exe> [--dbgview6 <Dbgview.exe>, required on Vista and 7] --work <work folder> --port <N> [--cdrom <iso>]
python tests\guests\logs\run_logs.py check --dir <work folder>\<profile>
```

The profiles and images are the matrix's (`tests/guests/matrix/README.md`). A reading writes `<work>/<profile>/` as the tree rig's does; the base images are only read, and each reading runs on a new qcow2 overlay. Nothing of it is tracked.
