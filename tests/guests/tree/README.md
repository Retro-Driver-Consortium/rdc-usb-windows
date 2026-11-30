# tests/guests/tree

The USB Tree (`RDCUTR32.EXE`) read in QEMU guests against a running `rdcuxhci.sys` (`docs/roadmap.md`, tasks 12.3 and 12.5): the report, the snapshot and its counter names, the probe, the firmware tables, the quick save, the restart of the controller and what the restart refuses. Every run is an emulator reading. What was read with it is in [`docs/testing/tree-guest-readings.md`](../../../docs/testing/tree-guest-readings.md).

The rig is the exit matrix's (`tests/guests/matrix/README.md`, over reading E0's, `tests/guests/README.md`): `run_tree.py` takes `run_matrix.py`'s run and puts this folder's legs on the medium. What it changes: one more IDE disk, the out disk (FAT16), to which the guest copies the files the Tree wrote; the devices, a keyboard on root port 1, QEMU's full-speed hub on port 2 with a mouse on its port 1, and a Bulk-Only stick on port 3; and the Tree's own boxes, which the host answers while the guest waits for the Tree's exit code.

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\tree\run_tree.py one --guest <profile> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder> --port <N> [--cdrom <iso>]
python tests\guests\tree\run_tree.py check --dir <work folder>\<profile> --core <rdc-usb-core>
```

## The phases

1. `RDCUINST.EXE /yes`, as the matrix's.
2. The devices plugged for the first time, so that Windows installs each one's driver.
3. The devices plugged again after a cold start, then, on every system: `/report`, `/snapshot TS1`, `/probe`, the counter names (`/snaptest -selftest-counters`), `/acpi`; `/restart` with an id no device has, with the PCI-to-ISA bridge's id, and cancelled; a restart of the controller confirmed; `/report` and `/snapshot TS2` after it; the window, the controller selected in it and restarted from its Action menu; the quick save by its key (Ctrl+Alt+F11, set in the registry before the window starts).
   - 98 SE and ME also: the restart asked for with the stick plugged in, which the Tree is to refuse; the stick stopped with `/eject` and unplugged before each restart and plugged again after it; `RdcUsbAcpiTables` set to 0, the controller restarted, and `/acpi` asked again; the guest's memory saved by the host, to find each firmware table in it.
   - Vista and 7 also: after `rst-1` and its readings, `rst-lim` asks for the same restart from a limited interactive token and accepts UAC; `rst-lim-no` repeats it and refuses UAC. Both are followed by the keyboard, mouse, tree and stick readings, before the window opens.
   - 2000 and XP also: the restart asked for while a program writes a file on the stick, and the restarts with the stick, the keyboard and the mouse in place.

After each step the devices are read as reading E0 reads them: a token typed with the USB keyboard alone, the mouse's motion on the screen, the configuration manager's tree, a 1 MiB file written to the stick and compared (and read back on the host at the end).

## The boxes

The guest says `E0 WANT tree <step> <mode>` before each run of the Tree and `E0 EXIT <step> <code>` after it. Between the two the host keeps a screen dump of each box (`screens/tree-<step>-<n>.png`) and answers it: Tab and Enter for the first restart box of mode `confirm` on Vista and 7 (the observed focus is on the list), Shift+Tab and Enter on the others (Cancel has focus), Enter for every other. The window restart uses the same keys. The command-line leg inherits this engine but confirms its eject with Enter alone. On 2000 and XP a box found without the focus (no dark blue active title bar) is first given it with Alt+Tab. On Vista and 7 the host cannot tell an active title bar from an inactive one (their basic theme draws both in nearly the same pale blue), so the guest keeps the box in front: `TRUN.VBS` starts a second copy of itself (`/keep`) that brings the window titled `RDC USB Tree` forward every 2 s (WScript.Shell's `AppActivate`) while the Tree runs, and the host sends no Alt+Tab. A box is taken as on the screen when the screen has changed from the desktop's and then stayed the same between two readings; on Vista and 7 the default button of the box in front pulses and the busy pointer turns, so there a screen whose changed points of the host's 4-pixel grid all lie within 120 by 48 pixels counts as the same (the readings it rests on: `docs/testing/cmdline-vista-7.md`). `check` reads the out disk back into `files/`, compares the counter names with the fields of `XHCIHC_COUNTERS` in the core's header, and checks each firmware table's length and checksum and looks for it in the guest's memory.

## The limited restart on Vista and 7

The poller is elevated. `TLEG.CMD` reads `CurrentVersion` as `TRUN.VBS` does and runs the limited steps only for `6.`. `TLIM.VBS` registers `TRLIM` with `schtasks /create /xml`: the current logged-on user's `UserId`, `InteractiveToken` and `LeastPrivilege` in task schema 1.2, then `schtasks /run /tn TRLIM`. This is the XML equivalent of a limited interactive task, without a stored password or a scheduled date. The schema is documented at [Task Scheduler schema](https://learn.microsoft.com/windows/win32/taskschd/task-scheduler-schema). The script gives that user Modify on the rig's `C:\E0` so its medium token can write the results. The task's batch file checks `whoami /groups` for medium integrity (`S-1-16-8192`) before starting the Tree; a different token does no restart and reports `token-not-medium`. Its output is sent as `<step>-token`; task commands and failures as `<step>-task`.

The task runs `RDCUTR32.EXE /restart "id=<controller>"` under `cmd /c`, then writes `%ERRORLEVEL%` on a separate batch line to `C:\E0\LIM.TXT`. The elevated script polls for that file for at most 20 minutes, emits the exit as `E0 EXIT <step> <code>`, and deletes the task; on timeout it first asks to end it. It uses the same foreground keeper as the other Tree runs.

The guest emits `E0 WANT uac <step>` and `E0 WANT tree <step> confirm` before starting the task. The host saves the Tree's own confirmation as `screens/tree-<step>-1.png` and takes its Restart button (a shield on Vista and later, not a separate Yes/No question). It waits 15 seconds, saves `screens/uac-<step>-before.png`, answers the secure desktop with Alt+C on Vista or Alt+Y on 7 for `rst-lim`, or Alt+N on either for `rst-lim-no`, then saves `screens/uac-<step>-after.png` after 15 seconds. The Tree's answer is saved with the other Tree boxes and dismissed with Enter. These waits and keys need a guest reading; screens must show that consent, rather than another window, received them.

From `run_restart` and `rst_elev_run`, a completed restart returns 0 and the elevated child's answer under "Controller restarted"; refusing UAC returns 1 and "Nothing was restarted: administrator rights were not given." (`TR_RST_A14`). `check` fails on Vista and 7 if either exit is missing or differs, or if either step lacks passing keyboard and stick checks or a USB mouse reading with changed screen pixels. The result message and configuration manager tree remain screen and log readings to inspect. The limited task's interactive launch, medium-token check, focus and consent timing, the exact child answer, and devices surviving both runs remain to be settled in guests; host selftests make no guest claim.

Host checks, without a guest:

```
python tests\guests\tree\selftest.py
python tests\guests\cmdline\selftest.py
```

## The controller and the INF

`--controller xhci|ehci|ich9` and `--inf rdcuxhci.inf|rdcuehci.inf` (`../ctlopt.py`, with its host test `../test_ctlopt.py`, `python test_ctlopt.py`) change what the machine offers and what the installer is told, for `one` and `check` alike. `xhci` (the default) is `qemu-xhci` with `rdcuxhci.inf`: nothing changes. `ehci` is QEMU's `usb-ehci` alone (`PCI\VEN_8086&DEV_24CD`), `ich9` the ICH9 set (`ich9-usb-ehci1` at 00:1D.7 with `ich9-usb-uhci1` to `uhci3` as its companions, `PCI\VEN_8086&DEV_293A`); both are named `xh`, so the devices' buses need no change. The INF defaults to the controller's own; the installer is given `/ehci /noxhci` for `rdcuehci.inf` and `/xhci /noehci` for `rdcuxhci.inf` on an EHCI controller (a pairing that does not suit: the reading then expects the driver not to run it). The guest scripts on the medium are rewritten as they are copied: the controller's id, the installer's switches, the driver file looked for. The package needs the EHCI driver: `make_pkg.py --ehci`.

## The modes

`--mode full` (default) is the phases above. `--mode door` stops after the first snapshot. `--mode door` and `--mode trkey` take guests `98se`, `me`, `2000` and `xp`. For the XP first-release Standard PC base, use `--xp-standard-pc` and TCG. For the Windows 2000 SP3 base, use `--w2k-sp3-logon` to answer the logon and retry a boot that restarts there.

For EHCI, the door leg plugs a high-speed stick and saves the configuration manager's tree, the PCI registry export and, on 2000 and XP, the WMI listing. It runs the Tree's report and first snapshot and keeps the outputs and serial exit lines for inspection. `check --mode door` writes `door.txt`. It requires a successful install and the driver-file check, a controller with problem 0, evidence of its RDC binding, and that controller's RDC root hub with the stick beneath it. On 98 SE and ME the RDC controller name supplies the binding evidence if Windows reports no service. On stock 98 SE the stick may report problem 28 if no mass-storage driver binds. The leg reads enumeration and does not require storage I/O, a full-speed hub, or HID. Device Manager pages, user-mode handle opens, USBView and Driver Verifier require separate legs.

## The settings key

`--mode trkey` uses `guest/KLEG.CMD` on 2000 and XP and `guest/KLEG.BAT` on 98 SE and ME. After install it plants `HKCU\Software\RDC\RDCUTREE` with View, Splitter, Window and QuickSaveKey, and copies the package's x86 Tree to the tool directory as `RDCUTREE.EXE`. The rig exports the parent key before and after running the installed Tree with `/report`. It plants the old key again, exports both keys on either side of `/uninstall /list`, then exports again after `/uninstall /yes`. Each stage writes a fresh export to the OUT disk and records its byte count on COM1 after the copy. The host saves these files in `exports/` and requires the matching completion line and both `RigMark` values, in the parent and the `ZZRIG` subkey. The guest also records its interactive user when it plants or exports the keys and when it invokes uninstall.

The trkey run writes `trkey.txt` with its verdict. `check --mode trkey` can repeat the verdict from the saved evidence. It checks command exits, all four migrated values, disappearance of the old key at first start, the exact `/list` entries for both keys and the earlier executable, their preservation during `/list`, and their removal during uninstall. An uninstall exit of 3 makes the guest start again. The check requires the installer to log immediate removal or scheduled deletion of the legacy executable and the new boot to show it absent. The guest emits its fixture marker only after a successful copy. Set `RDCU_TRKEY_FOREIGN=1` for a separate control that expects a foreign helper under that name to survive, with the two keys still removed.

`one --prepare-only` writes the overlay and media files for a host preflight without starting the guest.

| File | What it does |
|---|---|
| `guest/KLEG.CMD`, `guest/KLEG.BAT` | The settings key phases on 2000 and XP, and on 98 SE and ME (put on the medium as `E0LEG.CMD` and `E0LEG.BAT` in this mode) |
| `guest/K9EXP.BAT`, `guest/K9FILES.BAT` | `KLEG.BAT`'s export of a key and its look for the earlier file name |
| `guest/RDCUTREE.REG` | The earlier build's key as it was planted |
