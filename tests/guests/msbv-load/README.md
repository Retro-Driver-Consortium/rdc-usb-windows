# tests/guests/msbv-load

The load reading of the Own boot VxD, `RDCUMSBV.VXD` (design record 0223), on Windows 98 SE and ME in QEMU. Each reading is an emulator reading of one image on one base. Python 3, standard library only; the image, the base and QEMU are passed as arguments.

| File | What it does |
|---|---|
| `run_msbv.py` | One reading: an overlay of the base, a medium holding the VxD and the guest files, start `a` (the desktop waited for, `INSTM.BAT` run, the guest restarted), start `b` (the cold boot, the VxD's lines on port 0E9h and SYSTEM.INI on COM1 read), the verdict in `result.json`. Exit 0 PASS, 2 FAIL, 3 the rig failed. `--other-e9` names another image's E9 log whose Init-time lines must match word for word |
| `msbv_eval.py` | The judge, pure: the stages `sys-critical-init`, `device-init`, `scan-begin` and `hooked` present, the `device=` line in SYSTEM.INI, no hook failure |
| `test_msbv_eval.py` | The host self-test of the judge (`python -B test_msbv_eval.py`) |
| `guest/MSBV.INF` | Adds `device=C:\WINDOWS\SYSTEM\RDCUMSBV.VXD` to SYSTEM.INI's `[386Enh]` (`UpdateInis`) |
| `guest/INSTM.BAT`, `guest/CHKM.BAT` | Copy the VxD and apply the INF; dump SYSTEM.INI and the file's listing to COM1 |

The machine is `rdcu-9x`'s (`vm9x.py`) with no USB controller. A VxD that does not load leaves no line on port 0E9h and fails the stage rows.
