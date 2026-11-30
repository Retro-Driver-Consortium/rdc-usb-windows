# tests/guests/startprog

A rig that starts named programs in a Windows NT 3.1 to 4.0 or Windows 95 guest and keeps what each said: the loader's message when the system refuses the program, or the program's own message. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). Design record 0057, section 3 (the subsystem version the installer's images declare; roadmap question 1190: what NT 3.1 and 3.5 say) and roadmap tasks 11.15 and 19.2 (the installer's programs load on NT 3.51, NT 4.0 and Windows 95 and reach design record 0054's message) are what the readings are for. Before this rig no rig of the repository started a program on these systems and kept a message: `tests/guests/nt` loads drivers only.

## Files

| File | What it does |
|---|---|
| `rdcumsg.c` | The guest's helper. `rdcumsg REPORT SECONDS[:HOLD] PROGRAM [ARGUMENTS]` starts the program as a child sharing its console (so what the program prints goes where the helper's output was sent), and while it runs writes to `REPORT` every window that was not on the screen before and is a dialog box or has a title, with its static texts and buttons, then answers it with its default button after `HOLD` seconds (never past `SECONDS`), so that the program goes on to its end. After the program's exit it goes on watching, within `SECONDS`, until 10 seconds pass with nothing new and no window it reported is left, because a program `SETUP.EXE` starts speaks after `SETUP.EXE` has ended; a window of such a program still up at `SECONDS` is written as `TIMEOUT` and its program ended, and more windows than it keeps (1024) end the run as `TOO MANY WINDOWS`, which is no reading. It writes the exit status, or the error `CreateProcess` gave, or `TIMEOUT` where the program is still running after `SECONDS` (it is then ended). Test code, not a program of this project. `run_prog.py` refuses a helper that imports a call not in its list `HELPER_IMPORTS`, calls Windows NT 3.1 and Windows 95 both export. Linked as a console program of version 3.10 with no C run time, so every system here loads it (the recipe of `tests/guests/nt/loadtest/build.cmd`'s `LDTESTU.EXE`) |
| `build-rdcumsg.cmd` | Builds it with Visual C++ 6.0 and the NT 4.0 DDK's `KERNEL32.LIB` and `USER32.LIB`: `build-rdcumsg.cmd <MSVC 6.0 folder> <NT 4.0 DDK ddk folder> <output folder>` |
| `run_prog.py` | One reading on one guest (below); `check` evaluates a run folder again; `selftest` runs the host test |
| `test_prog.py` | The host test: the report's parser, the checks over made-up reports, each altered copy to fail them, and the media. `python test_prog.py`, no guest |

`run_prog.py` takes `tests/guests/nt/ntvm.py`, `floppy.py` and `tests/guests/winwdm-usbd/run_wwusbd.py` (its guest, its NT harness steps, its Windows 95 start) from the folders beside it.

## A reading

```
python run_prog.py nt  --system nt31|nt35|nt351|nt40 --progs SETUP.EXE,tools\rdcuinst\RDCUINST.EXE --progdir <folder> --helper rdcumsg.exe --base <disk> --run <folder> [--expect none|winwdm]
python run_prog.py w95 --system osr2|rtm ... --boot <MS-DOS boot floppy>
```

The package is copied from `--progdir` into a folder of the run, its layout kept, which the guest sees as its second disk (QEMU's `vvfat`, read only, as `D:`); the helper and a batch file are on the floppy (`A:`), where the reports and the programs' output come back (`A:\Rn.TXT`, `A:\On.TXT`, for the n-th program). On NT the rig logs on as Administrator, opens a command prompt as `run_wwusbd.py` does and types `A:\RUN`; on Windows 95 a set-up start (an MS-DOS 7 boot floppy, as `run_wwusbd.py w95`) writes a Run value for `A:\RUN.BAT` with the real-mode `REGEDIT`, and the second start runs it at the first logon. The host takes a screen every few seconds and keeps those that differ from the one before; `--hold` seconds (4) keeps each dialog up so that one is taken of it. `result.json` has each program's report and output verbatim, the SHA-256 of the helper and of each program, and each check's verdict.

`--expect none` (question 1190): each program's outcome is kept, and a message is found: a dialog, what the program printed, an exit status, `CreateProcess`'s error, or its still running. It says whether the program loaded, as a reading; no outcome fails it. `--expect winwdm` (task 11.15): each program loaded (no loader message in a dialog, no exit status of 0xC0000000 or above) and a dialog or its output says "This Windows needs rdc-winwdm" (design record 0054, section 5). The exit code: 0 no check failed, 1 a check failed, 2 the run did not finish, 3 the guest stopped.

What a reading cannot show: a loader message the system prints to no window, or raises on a desktop the helper cannot list (a service desktop, or a window of another session), is not in the report; the screens are kept for that case, and a program that shows nothing and exits is "exit status N" alone.
