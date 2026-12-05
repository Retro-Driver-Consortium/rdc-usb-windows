# tests/guests/w98fe

The readings of design record 0226 on Windows 98 first edition (4.10.1998): the installer and the drivers of the 98 SE and ME family on the first edition, in QEMU. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). A run is built, not read, until a record in `docs/testing/` says what it showed.

The first edition cannot be driven like the 98 SE guests of `tests/guests/rig98` or `tests/guests/matrix`: its Run box takes seconds to open under `-icount shift=1` (the setting its NDIS needs, `docs/testing/ntwdm-win98-reference.md`), and its Welcome window takes the focus. So nothing is typed. The prepared image carries one file, `RDGO.BAT`, in its Startup folder; at each logon it says `RD BOOT` on COM1, waits (`RDSLEEP.EXE`, the seconds the host gave) while the host answers the hardware wizards with `tests/guests/rdcu-nt/screens.py`'s watcher, and runs the start's job, `JOB.BAT` on the medium (D:).

## Files

| File | What it does |
|---|---|
| `fe9x.py` | `prep` (the raw copy of the base with `RDGO.BAT`), `new` (the overlay, the medium and the sticks), `boot` (one start with the controllers and devices the reading names; devices a job asks for with `RD WANT plug NAME` and `RD WANT unplug NAME` lines), `logs` (the `RD LOG-BEGIN` blocks written out by name) |
| `guest/rdsleep.c`, `build-rdsleep.cmd` | `RDSLEEP.EXE seconds`, built with Visual C++ 6.0; the first edition's MS-DOS box cannot time `CHOICE` out |
| `guest/rde9.asm`, `build-rde9.cmd` | `RDE9.COM TEXT` and `RDE9.COM -f FILE`, built with NASM: the lines a job sends, to QEMU's debug console (port 0E9h), since the first edition's COM1 reports a write fault from its second start (`e9ify` in `fe9x.py` rewrites every `>COM1` of the guest scripts) |
| `leg.py` | one leg of the readings for a guest queue wrapper: `install`, then on that installed disk `use` (a key sent to the USB keyboard's device id alone; `boot --no-ps2`, machine option `i8042=off`, was tried and the first edition guest then stops at its splash screen), `usehs`, `tree` (`RDCUTR32 /devices`, then `/eject` with the id read) and `uninstall`; a start that does not finish its job is repeated on the same disk |
| `fehand.py`, `fewatch.py` | one key, screen or watcher step by hand on a start left running with `--nowatch` |
| `jobs/*.BAT` | the jobs of each reading (below) |

The guest scripts of `tests/guests/detect`, `rdcu-9x` and `installer` (`RDSNAP.BAT`, `RDSEND.BAT`, `RDSTICK.BAT`, `RDKBD.BAT`, `IRUN9.BAT`) go onto the medium as they are.

## A reading

```
python fe9x.py prep --base BASE.img --out PREP.img
python fe9x.py new  --base PREP.img --pkg PKG --work WORK --name NAME --extra TOOLS
python fe9x.py boot --dir WORK\NAME --tag b1 --port N --cd win98fe-retail.iso --copy-dir E:\WIN98 --dev ... --job jobs\list.BAT --wait 300
```

`PKG` is a package folder as `tests/guests/installer/make_pkg.py` lays it out; `TOOLS` holds `RDSLEEP.EXE` and `RDE9.COM` (both are needed: the jobs call both) (`build-rdsleep.cmd`, `build-rde9.cmd`). The base is only read: every start is on one qcow2 overlay of `PREP.img`, and each start's serial log, screens and `host.log` are kept in the run folder.

The watcher (`tests/guests/rdcu-nt/screens.py`) is tuned on 98 SE screens. On the first edition it can take the minimized `RDSLEEP.EXE` console of a start's wait for a file copy dialog (a `copy-files` line in `host.log`, text typed into that console); the console takes the text and nothing else happens, but `leg.py`'s install leg fails on any `copy-files` line, so read such a line's screenshot before believing it.
