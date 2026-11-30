# tests/guests/tray

The USB Tree's notification-area icon (`RDCUTR32.EXE /tray`) read in QEMU guests against a running `rdcuxhci.sys` (`docs/roadmap.md`, task 12.6): its start at login under the Run value `RDC USB Tree`, the removal of the value an earlier build wrote under xHCI98's name `xHCI98 USB Tree` (design record 0002, section 6.2), the icon's green and red, the balloon of the "can run faster" notice (on 98 SE and ME the pop-up in its place), and the Run value after `/notray`, a run without it and `/uninstall`. Every run is an emulator reading.

The rig is the USB Tree's (`tests/guests/tree/README.md`, over the exit matrix's and reading E0's): `run_tray.py` takes `run_tree.py`'s run, with its out disk and its topology (a keyboard on root port 1, QEMU's full-speed hub on port 2 with a mouse on its port 1, a Bulk-Only stick on port 3), and puts this folder's legs on the medium in place of the Tree's. It adds one place for the stick: port 3 of the hub (`hstick`, `2.3`). QEMU's `usb-hub` is a full-speed hub, so the stick, a High Speed device, runs there at Full Speed: the Tree's condition "a High Speed device behind a Full Speed hub" (`src/tree/rdcu_tr_red.h`, `TR_RED_SLOW2`; `rdcu_tr_core.h`, `TR_FW_HUBFS`). The mouse is plugged behind the hub in phase 2 only: QEMU's `usb-mouse` can also run at High Speed, and behind the hub it alone turns the icon red and opens the notice ("QEMU USB Mouse runs at Full Speed (12 Mbit/s) behind a Full Speed hub; it can run at High Speed (480 Mbit/s).", read on XP), so phase 3 leaves it out.

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\tray\run_tray.py one --guest <98se|me|2000|xp> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder> --port <N> [--cdrom <iso>]
python tests\guests\tray\run_tray.py check --dir <work folder>\<profile>
python tests\guests\tray\selftest.py
```

## The phases

`guest\YLEG.CMD` (2000 and XP) and `guest\YLEG.BAT` (98 SE and ME), one phase a start:

1. `YOLD.VBS` sets `xHCI98 USB Tree` under `HKLM\Software\Microsoft\Windows\CurrentVersion\Run` to `"C:\RDCUSB\RDCUTR32.EXE" /tray`, this install's own Tree in the form the installer writes (`inst_tray_run_data`); the screen saver turned off from the next logon (`YSAVER.VBS`: XP's hid the taskbar ten minutes into the logon); the two values read (`y0`); `RDCUINST.EXE /yes` without `/notray`; the two values read again (`y1`).
2. The keyboard, the hub, the mouse and the stick plugged for the first time, so that Windows installs each one's driver; the stick then moved behind the hub and written and read there.
3. At logon the Tree as its Run value started it: its processes (`YPS.VBS`, WMI; asked on 98 SE and ME too, where it reads `unknown` without WMI, and no process item is judged there) (`ps1`). The keyboard, the hub and the stick plugged, the stick on the root port, then the host's readings of the screen (below): `start`, 40 s; the stick moved behind the hub, `hub`, 120 s from the plug; the stick written and read there; `hubafter`, 20 s; the stick back on the root port and written and read; `back`, 60 s. Then `RDCUINST.EXE /yes /notray` (`y2`, and on 2000 and XP the processes again, `ps2`), `RDCUINST.EXE /yes` (`y3`) and `RDCUINST.EXE /uninstall /yes` (`y4`, and on 2000 and XP `ps4`); the files copied to the out disk.

## The readings of the screen

At `E0 WANT tray <name> <seconds>` the host keeps a screen every 5 s for that long (`screens\tray-<name>-<n>.png`) and counts three colours in two parts of it (`tray_check.py`, `counts`): in the right end of the taskbar (its last 240 columns, bottom 36 rows) the red of the red icon's mark and the green of the usual icon's (the generated icons use 255,0,0 and 0,255,0; earlier placeholder readings include 0,130,0 on 2000); above it (the last 560 columns of the 300 rows above the taskbar) the ground of a balloon, the shell's tooltip colour 255,255,225. The counts are in `tray.json`, with the columns of each colour in the taskbar. Other icons have greens too (the Safely Remove Hardware icon, beside the Tree's while the stick is plugged, on XP and 2000), so the green items count only the columns where the red mark was read (`mark_box`): the Tree's icon is in the same place in the red and the green readings, and its mark the same shape. `check` counts the kept screens again (`recount`), so a run is judged by `tray_check.py` as it stands. They tell the icon's colour and that a balloon is up, not what it says: its words and the tooltip's are the host suites' (`test_tr`, `test_trred`, `docs/testing/tree-answer-suites.md`); the kept screens show them. On 98 SE and ME the pop-up in the balloon's place is a window of its own, read from the kept screens (`SEE SCREENS`).

## The check

`check` reads the out disk back into `files\` and holds the run's COM1 lines and `tray.json` against what the installer's source writes (`tray_check.py`, `verdicts`), writing `check.txt` and `check.json`. Each item is `PASS`, `FAIL`, `NOT READ` where its input is missing, or `SEE SCREENS`.

`selftest.py` checks `tray_check.py` on made-up screens and runs, the guest scripts against what the host reads from them (ASCII and CRLF, the points read, the readings asked for and waited out), and the installer's source for the Run value's name, key and data.
