# tests/guests/f6install

Windows 2000 and XP installed onto a disk behind the USB controller: roadmap task 8.3's "install onto a USB disk" (design record 0012, section 8), which `tests/guests/f6/README.md`'s `--mode setup` stops short of (it ends at the list of partitions). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). A run is built, not read, until a record in `docs/testing/` says what it showed.

`run_f6install.py` imports `tests/guests/f6/run_f6.py`, which is not edited: its machines, screen readers, keys to the USB keyboard alone and answers to the F6 screens.

## What a run does

On the default USB route, the machine is the F6 rig's with one change: its only disk is a blank one on the `qemu-xhci` (root port 4, `--usb-mb`, default 4096), with no IDE disk and no stick; the CD (`--cd`, only read), the F6 floppy (`--floppy`) and a `usb-kbd` on root port 1 are as there.

1. **Text-mode Setup.** F6, S, the floppy, the option, "Setup will load support" as in the F6 rig; then Enter at the welcome screen, F8 at the licence, Esc at an offer to repair, and at the list of partitions a check that a disk not on `atapi` is listed and Enter on the highlighted unpartitioned space; the format question, Enter (its first choice); then Setup's formatting, list of files and file copy are waited out (a screen is kept at each change) until Setup says it will restart. Stage 1 passes when the file copy was seen and Setup then restarted (QEMU ended within 120 s of Enter at the restart screen). A STOP screen, no disk behind `rdcuxhci`, or an unanswered screen for `--stale` seconds fails it.
2. **The start from the disk.** QEMU is started again with the same disk, no CD and no floppy, the disk first in the boot order. For `--boot-minutes` (default 8) a STOP screen is looked for and a screen dump is taken every 30 s as a PPM and kept as `stage2-NNN.png` written from the same pixels that are judged (where the PNG cannot be written, a copy of the PPM, `stage2-NNN.ppm`; where that cannot be made either, the dump is named by the PPM itself, `stage2.ppm`, which the next dump writes over: `keep_dump`). A STOP screen is found by its words in text mode, and in a graphics mode, where 2000 and XP draw it, by its colour in each dump: at least 80 percent of the pixels sampled every fourth pixel along each axis dark blue (red and green at most 0x20, blue at least 0x60), as XP's (0, 0, 128) (`stop_blue`); Windows OCR attempts to read the code and the STOP entry names the dump. A dump that could not be taken or read makes the stage `NOT READ`, never `PASS`, since a STOP screen could have been missed in it. Stage 2 passes when there was no STOP, every dump was read, at least two of the dumps differ, and the port 0xE9 trace (the qemu flavour's, `e9-stage2.log`) holds a line naming `rdcuxhci`: the driver started from the disk as the boot driver. With changing screens and no such line the stage is `NOT READ` and says so.

Without `--stage3`, graphical-mode Setup is not driven, and a run ends where the first start from the disk has shown the system loading. What stage 2 shows is then that the disk starts and the driver runs from it; it does not show a finished installation.

## Release-flavour readings

Use the complete reading with --stage3 --judge offline --leg none and the
explicit F6 option from the kit's txtsetup.oem. For the release-flavour
x86 run, pass `--choice RDCUXW2K`. The rig reads the choices from the
floppy. If you pass `--oem-from <family folder>`, its TXTSETUP.OEM must
match the floppy byte for byte. Offline runs
require 7-Zip on PATH or in its default installation folder.
Before boot, the default
--judge auto selects offline evidence with --stage3 for the IDE route
or a floppy driver without the qemu flavour marker. The two-stage run
requires the USB route and a qemu-flavour floppy for trace judging. The
persist and replug legs require the trace judge, --target usb and a
qemu-flavour floppy.
A missing or empty required trace gives NOT READ for that evidence.

--target usb is the default. --target ide adds a blank IDE disk
(--ide-mb, default 8192) and uses the F6 rig's token stick on USB root
port 4 in every stage. It selects the IDE disk's unpartitioned space by
checking the highlight and its disk heading.

The USB keyboard is attached on root port 1 in every stage. Both routes
use the same CD, floppy and keyboard rules below. Each keeps its target
disk attached throughout: the USB disk on root port 4 or the IDE disk on
the IDE controller.

| Stage | CD and floppy | Boot device | Keyboard input |
|---|---|---|---|
| 1, text-mode Setup | Read-only CD and the run's copy of the F6 floppy | CD | PS/2 for the CD boot prompt, then USB for Setup |
| 2, without --stage3 | Both removed | Target disk | No keys sent |
| 2, with --stage3 | CD attached for Setup files, floppy removed | Target disk | Windows 2000 uses USB with offline judging or PS/2 with trace judging. XP SP3 starts with USB and can fall back to PS/2. XP x64 uses PS/2. |
| 3, first desktop | CD attached, floppy removed | Target disk | Logon and Windows 2000 shutdown keys use USB with offline judging or PS/2 with trace judging. XP x64 logon uses PS/2. |
| 4, persist or replug | CD attached, floppy removed | Target disk | PS/2 if logon needs a key |

The offline reading requires the requested choice on the F6 load-support
screen, Setup advancing with USB keyboard input after the CD prompt, a
clean graphical Setup restart, the desktop's COM1 version line, and an
orderly shutdown. The final COM1 read can confirm logon after shutdown.
The receipt records screen coverage for graphical Setup and the desktop.
A session with no screen samples is NOT READ for that stage. A graphical
Setup restart with a blocking prompt on the last screen is also NOT READ.
On non-ACPI
Windows 2000, the screen saying it is safe to turn the computer off also
records completed shutdown. A STOP fails the reading. Its code is read
from text mode or via host Windows OCR in graphics mode when readable.
The graphical Setup frames after key input are processed only in memory.

After QEMU exits, the rig converts only its own installed-system disk to
raw with qemu-img and uses 7-Zip to read setupapi.log and the four relevant
driver files from the volume. The receipt includes SetupAPI lines when
the controller's latest successful install binds RDC xHCI. When the
transaction names a service, it must be rdcuxhci. The receipt also
records whether the floppy and installed rdcuxhci.sys hashes match,
whether hidclass.sys, hidparse.sys and usbd.sys are present, and the
boot, shutdown and STOP evidence. It keeps both hashes, offline-setupapi.log,
the screens and the run logs, and removes the raw and qcow2 images.

### Windows XP Professional x64 SP2

Use `--guest xp64 --target ide --stage3 --leg none` with the x64 release
floppy as made, with its `RDCUXHCI` entry and no CD files added. The key
file's default image column for this route is
`winxp/winxp-pro-sp2-vl-x64.iso`. XP x64 uses the same `WINNT.SIF` as
32-bit XP. The XP x64 USB-disk route refuses `--stage3` because the
64-bit `txtsetup.oem` has no `usbstor` line (record 0058, question 1253).

Text-mode Setup uses USB input. During graphical Setup the rig identifies
the unsigned-driver and product-key prompts from in-memory screen OCR.
QEMU's PS/2 `send-key` selects Continue Anyway at the driver prompts,
where the USB keyboard is unavailable (issue 0038), and enters the
product key when Setup asks for it. `result.json` records the PS/2
method and count of unsigned-driver answers under `xp64_ps2`, along with
the product-key and optional logon keypress counts. These inputs are
allowed by the offline judge. It reads `WINDOWS\setupapi.log` and requires
the installed `WINDOWS\system32\drivers\rdcuxhci.sys` to match the x64
driver on the floppy. It records the presence of `usbd.sys`, `hidclass.sys`
and `hidparse.sys` as observations.

## Stage 3: graphical Setup to the desktop (`--stage3`)

For trace-backed USB runs, design record 0058, section 10, step 3: the readings of its section 8 that need a system installed onto the USB disk. Each is built, not read, until a record in `docs/testing/` says what it showed.

- **The answer file.** The run's copy of the floppy gets `WINNT.SIF` in its root, added in place (`add_root_file`: a free directory entry, free clusters, both FATs); every packaged file is read back afterwards and must be byte for byte what it was (`floppy_files_unchanged` in `result.json`), so the floppy is otherwise the one packaged. The file (`answer_file`) is `tests/guests/bases/baseimg.py`'s for Windows 2000 with these differences: `AutoPartition` 0, so text mode still shows the list of partitions and the format question, which stage 1 answers as above; unsigned drivers installed without a question (`DriverSigningPolicy`, `NonDriverSigningPolicy`); XP's first-start screens skipped (`UnattendSwitch`); and the first logon's `GuiRunOnce` commands. Text mode is expected to skip the welcome screen and the licence and to restart by itself at its end: QEMU ending after the file copy is taken as that restart. The file holds no product key.
- **The product key.** The rig reads the matching `--key-image` row from the user's `--keys` file and passes the key directly to keyboard input. The receipt records the attempt, keyboard and character count. Graphical Setup frames are read over VNC into memory. Saving frames ends before the first key attempt.
- **XP graphical prompts.** In-memory OCR identifies the product-key page, product-key messages and unsigned-driver dialogs. XP SP3 starts with USB for all three. It types the key followed by Enter on the key page, clearing the fields first on retries, sends Enter to product-key messages, and sends Alt+C to unsigned-driver dialogs. If each of two USB key attempts leaves the same page with empty fields, it uses PS/2 for the final try. If a product-key message stays open after two USB Enter answers, it sends Enter over PS/2. The receipt records `product_key_keyboard`, `usb_key_failed` and the fallback reason. An unsigned-driver dialog that stays unchanged after the USB answer can also be answered by PS/2. The receipt's `steps` give the keyboard used for each answer and `xp_ps2` counts PS/2 input by purpose. The offline verdict accepts that recorded PS/2 input. XP x64 uses its PS/2 path described above.
- **Windows 2000 product-key timing.** A screen unchanged for `--key-static` seconds (default 120), apart from a blinking caret, triggers a key attempt. The three attempts are Enter then the key then Enter, clear the fields then the key then Enter, and Enter followed by the clear-and-type sequence.
- **Stage 2** is graphical Setup's session (the CD attached for its files) up to its own restart, for `--setup-minutes` (default 150). A screen every 10 s; a STOP screen fails it (`stop_blue`; that it also takes a STOP screen drawn in text mode, by its blue background, is inferred, not read); until the key is first typed one screen in three is kept as `stage2-NNN.png`. It passes when the guest restarted by itself (the `SHUTDOWN` event's reason `guest-reset`, read with QEMU held at the guest's end by `-no-shutdown`), at least one screen was sampled, every sample was read and, with trace judging, the trace names `rdcuxhci` (`setup_verdict`).
- **Stage 3** is the second start from the disk, for `--desktop-minutes` (default 30): the desktop is reached when the logon's `GuiRunOnce` writes the system's version line (`ver`) to COM1 (`serial-stage3.log`). A logon box still standing 8 minutes after the start gets Enter (no password), at most three times. XP then writes `reg query`'s answer for `usbstor`'s `Start` to COM1 and shuts itself down (`shutdown -s`); if it has not 5 minutes after the logon, the rig presses the ACPI power button once and says so. Windows 2000 has no `reg.exe` or `shutdown.exe`: the rig shuts it down from the desktop with Alt+F4 and Enter on the PS/2 keyboard. It passes when the desktop was reached and the session ended by the guest's own shutdown or restart (`desktop_verdict`), an end in which Windows sends its drivers the shutdown request.
- **Legs** (`--leg`). `f6`: the stages above. `persist` (XP): the first logon also sets `usbstor`'s `Start` to 3 with `reg add`, writes it to COM1, leaves `C:\rdcu4.cmd` for the next logon's `RunOnce` (the version line and `Start` to COM1, then a shutdown) and restarts (`shutdown -r`); stage 4 is the third start, read as stage 3. `replug` (XP): `persist`, with a second stick on root port 3 plugged, unplugged and plugged again from QMP once the desktop is reached, the restart's delay long enough for it. `none`: the stages alone, with no ustor judges.
- **The trace judges** (`ustor_check.py`, `leg_judges`). Each session's port 0xE9 trace (`e9-stageN.log`) is judged by the strings of the driver's own trace calls (`src/wdm/rdcu_hcd_ustor.c`, `src/wdm/rdcu_hcd_pdo.c`), each a line `rdcuxhci: ustor: <string>=<eight hex digits>` (rdc-usb-core's `XhciDbgValue`). `setup` (stage 2): the routines found, the shutdown notification registered, and the look at shutdown matching one PDO, the disk's PDO `usbstor`'s, `Start` 3 (set back by Installing Devices), admitted, the verdict 0, `Start` set to 0 and the key flushed, both with status 0; `Start` already 0 there is `NOT READ` (the write not exercised). `next` (stages 3 and 4): the first look at start that reads the value (a try before it that ended at a step the thread tries again is passed over) reads `Start` 0 and ends with verdict 13 (already 0): the value the shutdown wrote is the one the driver reads at the next start. `persist` (stage 3): the look at shutdown reads the 3 set by hand and writes and flushes 0. `replug`: `persist`, and a list dropped (the stick's unplug) and a list kept after it (its plug again), both before the look at shutdown. `rel` (the rdcu-nt rig's traces, a system on an IDE disk): a list kept at a device PDO, a look ending at the bus with a bus other than USB (verdict 7), no write. `python ustor_check.py <judge> <trace>...` runs one alone.

A run's `verdict` under `--stage3` is `PASS` when every stage and every judge of its leg passed, `FAIL` when one failed, else `NOT READ`; `result.json` holds each judge's verdict and reasons under `ustor`, and each later start's COM1 lines (`stage3_serial`, `stage4_serial`).

## The result

`result.json` holds each step (`host.log` has them with the screens' words), the stages' verdicts (`stage1`, `stage2`) and, where one failed, why; `verdict` is `PASS` when both passed, `FAIL` when either failed, else `NOT READ`. The exit code is 0 only for `PASS`. A run writes `<work>/<guest>-install/`: `host.log`, `txt-NNN.txt` and `.png` for every new screen, `stage2-NNN.png`, the trace files, `usbdisk.qcow2` (large: retained after the run, to be deleted by whoever ran it) and `result.json`.

## Running it

```
python tests\guests\f6install\selftest.py
python tests\guests\f6install\run_f6install.py --guest 2000|xp|xp64 --cd <CD.iso> --floppy <f6.img> [--oem-from <the package folder>] [--choice RDCUXHCI] [--usb-mb 4096] --work <work folder> [--port N] [--qemu <exe>]
python tests\guests\f6install\run_f6install.py --guest 2000|xp ... --stage3 --keys <the key file> --key-image <its image column> [--leg f6|persist|replug|none]
python tests\guests\f6install\ustor_check.py rel|setup|next|persist|replug <trace>...
```

The floppy is `scripts/make-f6-floppy.ps1`'s, as for the F6 rig. The readings of design record 0058 need the qemu flavour's package of a build that carries its code (`rdcuxhci.sys` with the `ustor:` trace lines, `txtsetup.oem` with the helper on a `driver` line).

## Files

| File | What it is |
|---|---|
| `run_f6install.py` | The run: the disk, the stages, the screens and their answers, the answer file and the key, the record |
| `offline.py` | SetupAPI, installed-driver and STOP evidence for offline runs |
| `ustor_check.py` | The trace judges of design record 0058's readings |
| `rfb.py` | The screen read over VNC into memory |
| `selftest.py` | Host self-test of the install screens' reader, the stages' QEMU arguments, the answer file and its addition to the floppy, the verdicts, the trace judges (each string checked against the driver's source) and the screen reader, with altered copies of `ustor_check.py` and `run_f6install.py` that each must fail a case |
