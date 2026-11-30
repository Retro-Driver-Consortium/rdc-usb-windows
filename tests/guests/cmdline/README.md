# tests/guests/cmdline

The command-line leg: the USB Tree's device list and eject on its command line (`RDCUTR32 /devices`, `RDCUTR32 /eject "id=<instance id>"`, design record 0036) and the script installer's settings (`RDCUSCR.EXE /set Name=Value`, `/set /show`, `/list /set`, and its refusal of `/devices` and `/eject`; design record 0002, section 9.3), read in a QEMU guest against a running `rdcuxhci.sys` (`docs/roadmap.md`, tasks 11.14 and 12.7). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"); what was read with it goes into `docs/testing/`.

The rig is the USB Tree's (`tests/guests/tree/README.md`), which is the exit matrix's (`tests/guests/matrix/README.md`, over reading E0's, `tests/guests/README.md`): `run_cmdline.py` takes `run_tree.py`'s run, imported, not copied, with its out disk (FAT16, to which the guest copies the files it wrote) and its answers to the Tree's boxes, and puts this folder's `guest\CLEG.CMD` on the medium as `E0LEG.CMD` in place of the Tree's legs. The devices: a keyboard on root port 1 and the Bulk-Only stick on root port 3 of `qemu-xhci`.

The leg is written for Windows 2000 to 7. On Vista and 7 the script installer's manifest asks for an administrator; the poller that runs the leg is already elevated there, so no consent prompt stands before a run (`tests/guests/README.md`, "Vista and 7"). 98 SE and ME are not served.

## The phases

1. `RDCUINST.EXE /yes /notray` from the medium's package, as the Tree's.
2. The keyboard and the stick plugged for the first time, so that Windows installs each one's driver; the stick written and read.
3. After a cold start the keyboard and the stick plugged again, the stick written and read, and its instance id read with `E0CM find` (`STK0.TXT`). Then, each run's output redirected to a file and its exit code sent on COM1 as `E0 EXIT <step> <code>`:
   - the script installer, the package's `tools\rdcuinst\RDCUSCR.EXE`: `/set /show` (every setting, `SHOW1.TXT`), `/set /show DebugView` (a search, `SHOW2.TXT`), `/set /show zzqxnomatch` (no match, `SHOW3.TXT`); `/list /set RdcUsbLogDebugView=1` (what an install would do, `LIST1.TXT`); `/set RdcUsbLogDebugView=5` and `/set RdcUsbNoSuchValue=1`, which it refuses (`BAD.TXT`, `UNK.TXT`); `/notray /set RdcUsbLogDebugView=1` (`SET1.TXT`), `/set /show RdcUsbLogDebugView` after it (`SHOW4.TXT`) and `/notray /set RdcUsbLogDebugView=0`, which puts it back (`SET0.TXT`); `/devices` and `/eject "id=..."`, which it refuses (`SDEV.TXT`, `SEJ.TXT`). Before and after `/list` and after each `/set` the machine-wide value `RdcUsbLogDebugView` (`HKLM\System\CurrentControlSet\Services\RdcUsb`, the key `/set` writes) is read by name with `guest\CVAL.VBS` and sent as `E0 VALUE <point> <name> <value>`.
   - the installed USB Tree, `C:\RDCUSB\RDCUTR32.EXE`: `/devices` (`DEV1.TXT`); `/devices /report <file>`, which it refuses (`DEVX.TXT`); `/eject "id=..."` with an id no device has (`EJX.TXT`); `/devices` with no redirected output, so in a box (step `t-devbox`); then `guest\CID.VBS` takes the stick's id from `DEV1.TXT`'s `id=` line (`DID.TXT`) and the Tree is run with `/eject "id=<that id>"` (step `t-eject`), its confirmation and its answer each in a box; the stick's drive must then be gone within 60 s (`E0 CHECK eject-gone`); `/devices` again (`DEV2.TXT`).
   - the stick unplugged and plugged again by the host, and written and read (`E0 CHECK stick-back-write`, `-read`); the files copied to the out disk; `END`.

Each file is also sent on COM1 between `E0 LOG-BEGIN <name>` and `E0 LOG-END <name>`, the name the file's own in lower case.

The value set is `RdcUsbLogDebugView` (0 or 1, "also send the driver's log to a debugger or DebugView", `src/installer/rdcu_inst_core.c`, `instValues`), chosen because by that meaning its effect is on the driver's log alone, which no step of this leg reads; the leg puts it back to 0 itself.

## The boxes

As the Tree's: the guest says `E0 WANT tree <step> box` before a run of the Tree in its boxes and `E0 EXIT <step> <code>` after it. Between the two the host keeps a screen dump of each box (`screens/tree-<step>-<n>.png`) and answers each with Enter: the list's box has OK alone (`say`, `MB_OK`), and the eject's confirmation is OK and Cancel with OK the default (`usb_confirm`, `MB_OKCANCEL`).

## The check

`run_cmdline.py check` reads the out disk back into `files\` (a file the out disk lacks is taken from its COM1 block, and the check says which, their line ends not read) and holds each file and exit code against what the Tree's and the installer's source say they print (`cl_check.py`):

| Item | PASS when |
|---|---|
| `t-dev1` | exit 0; the first heading `USB devices`; an entry whose `id=` line names `VID_46F4&PID_0001`, with `can be stopped now`, its id equal to `E0CM find`'s (NOT READ when that id is missing or empty); the end `To stop one: RDCUTR32 /eject "id=<instance id>", with the id as listed.`; no line wider than 79 columns but an `id=` line; every line, the last included, ending in CR LF; no line that is not of the list, nor any after its end; each status line exactly the Tree's; every entry with its id and its `can be stopped now` or a `not now:` reason |
| `t-devbox` | exit 0 (the box is in the screen dumps) |
| `t-devx` | exit 1 and "/devices, /eject, /restart, /setlevel, /set, /report, /acpi and /selftest are each used alone." |
| `t-ejx` | exit 1 and "No USB device, and no device behind a Thunderbolt port, has the instance ID" |
| `t-eject` | exit 0 with the list's id, and the stick's drive gone after it |
| `t-dev2` | exit 0; a whole list as for `t-dev1` (its end `No device to stop.` when it lists nothing, else how to stop one); the stick gone from it or listed with a `not now:` reason; NOT READ when the stick is not in it and the list says it may be incomplete |
| `stick-back` | the stick written and read after it was plugged again |
| `s-show` | exit 0; `RdcUsbLogDebugView` listed with its meaning and `Allowed: 0 no; 1 yes`; every entry read whole (meaning, allowed values, machine-wide value) |
| `s-find` | exit 0; `RdcUsbLogDebugView` listed, and every entry listed names `DebugView` in its name, meaning or allowed values |
| `s-none` | exit 0, no entry, and `No setting matches "zzqxnomatch".` |
| `s-list` | exit 0; "RdcUsbLogDebugView: set to 1 by /set" and "/list: nothing was changed."; the machine-wide value read before and after (NOT READ when either is missing) and the same |
| `s-bad`, `s-unk` | exit 1 and "/set: not an allowed value: RdcUsbLogDebugView=5", "/set: not a value this tool sets: RdcUsbNoSuchValue=1" |
| `s-set` | exit 3; "RdcUsbLogDebugView set to 1 for all controllers." (or "changed from 0 to 1"); the machine-wide value 1 after it |
| `s-show1` | exit 0 and `Machine-wide: 1.` for `RdcUsbLogDebugView` |
| `s-back` | exit 3; "RdcUsbLogDebugView changed from 1 to 0 for all controllers."; the machine-wide value 0 after it |
| `s-dev`, `s-ej` | exit 1 and design record 0036's refusal, naming the USB Tree; the text before that record is a FAIL that says so |

An item whose file or exit code is missing is NOT READ, never PASS. `check.txt` and `check.json` hold the items. A package built before design record 0036's change has no `/devices` in its Tree and the earlier refusal in its script installer: the Tree's items and `s-dev`, `s-ej` then fail with what was printed.

What the leg does not read: the Thunderbolt and USB4 group of the list (no such device in QEMU: usb4-emu), the 64-bit Tree and script installer (`RDCUTR64.EXE`, `RDCUSC64.EXE`), the list longer than the Tree's 16 KB box, and an `id=` line longer than 79 columns (the host self-test reads that form; QEMU's ids are shorter).

## Running it

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\cmdline\run_cmdline.py one --guest <2000|xp|vista|7> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder> --port <N> [--qemu <exe>]
python tests\guests\cmdline\run_cmdline.py check --dir <work folder>\<profile> [--qemu <exe>]
python tests\guests\cmdline\selftest.py
```

`one` ends with `check`, and exits 0 only when the guest reached `END` and every item is PASS; `check` can be run again on the folder. `<work>/<profile>` must not exist. Nothing of a run is tracked.

`selftest.py` runs on the host alone: `cl_check.py`'s readers fed the list, the settings listing and the other texts in the forms the source prints them (a reason wrapped at 79 columns, an `id=` line kept whole, an empty list, a line ending in LF alone), its verdicts on a whole made-up run, on one with the earlier refusal and on runs with a file, an exit code or a check missing or wrong; `check` on a made-up work folder; and `CLEG.CMD`'s labels, the files it writes and sends, the exit codes the check reads, and the medium files it names. It prints each check and exits 1 when one fails.

## Files

| File | What it does |
|---|---|
| `run_cmdline.py` | The run (`one`) and the check (`check`) |
| `cl_check.py` | The readers of the Tree's list and the settings listing, and the items |
| `selftest.py` | The host self-test |
| `guest\CLEG.CMD` | The phases, on the medium as `E0LEG.CMD` |
| `guest\CID.VBS` | The stick's id from the Tree's list, for `/eject` |
| `guest\CVAL.VBS` | One named value of the machine-wide key |
