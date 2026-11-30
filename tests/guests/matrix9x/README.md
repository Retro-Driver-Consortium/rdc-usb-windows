# tests/guests/matrix9x

The legs of the exit matrix on Windows 98 SE and ME: roadmap task 6.1's readings of how the controller's events arrive (`RdcUsbInterruptMode`), which `tests/guests/matrix/README.md` ("The legs") serves on 2000 to 10 only (`MLEG.BAT` has none). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). A run is built, not read, until a record in `docs/testing/` says what it showed.

`run_matrix9x.py` imports `tests/guests/matrix/run_matrix.py`, which is not edited, and changes two things in it: which legs a 98 SE or ME profile is given (`select9`), and the guest's `E0LEG.BAT`, which it builds from matrix's `MLEG.BAT` (`build_leg_bat`) with a fifth phase added. Everything else is matrix's: the machine, the set-up start, phases 1 to 4, the host's answers to the dialogs, the record and the check.

## The legs

| Leg | Values | What is read |
|---|---|---|
| `im0` | `RdcUsbInterruptMode` 0 | The USB keyboard types its token and the stick is written and compared, under the mode; with the qemu flavour the host reads the driver's start record from the start's port 0xE9 trace |
| `im1` | `RdcUsbInterruptMode` 1 | As `im0` |
| `im2` | `RdcUsbInterruptMode` 2 | As `im0` |
| `im2p` | mode 2, `RdcUsbPollIdleMs` 200, `RdcUsbPollActiveMs` 4 | As `im0`, with other polling periods |
| `im4` | `RdcUsbInterruptMode` 4 | As `im0`; these systems run the unsupported test feature as `0` (`docs/using/settings.md`) |

Mode 3 is left out: 98 SE and ME have no message-signalled interrupts, so `3` always fails to start there. The "big" legs (staging, event ring) and the other kinds are not served here.

## How the phase 5 works without a file reader

COMMAND.COM can read no file line by line and has no `defined` test, so the host writes one small batch file a leg on the medium (`E0DATA\L01.BAT` to `L12.BAT`, each setting `XLN`, `XLK` and `XLA`) in place of matrix's `LEGS.TXT`. At the end of phase 4 `guest/LARM.BAT` arms the first leg not done: every value any leg sets is deleted (`LRESET.REG`), that leg's values (`L-<name>.REG`) are set, `C:\E0\LAnn.ON` marks it armed and `E0 LEG <name> armed` goes to COM1. The next start is phase 5: `guest/LFIND2.BAT` finds the armed leg, `C:\E0\LDnn.ON` marks it begun before it runs, the keyboard and the stick are read, `E0 LEG <name> end` is said, and the next leg is armed; with none left `C:\E0\P6.ON` is written and the guest says `E0 END`. The host's lines and the record are matrix's (`E0 LEG <name> armed`, `begin`).

## Running it

```
python tests\guests\matrix9x\selftest.py
python tests\guests\matrix9x\run_matrix9x.py one --guest me --base <image> --package <make_pkg.py's folder> --e0cm <E0CM.EXE> --work <work folder> --port N --legs im0,im1,im2,im2p,im4 [--flavour qemu]
```

`--legs all` is the five legs above. `--legs-only` is refused. `all` and `summary` are matrix's own (`run_matrix.py`; its `all` starts matrix's own `one`, which has no 9x legs). The result is matrix's (`result.json`, `summary` with a line a leg).

## Files

| File | What it is |
|---|---|
| `run_matrix9x.py` | The legs' choice for 98 SE and ME, the guest batch file built from matrix's, the leg files on the medium |
| `selftest.py` | Host self-test: the choice, the built batch file's labels and calls, the helper files |
| `guest/LARM.BAT` | Arms the next leg |
| `guest/LFIND1.BAT`, `guest/LFIND2.BAT` | Find the next leg to arm and the armed leg to run |
