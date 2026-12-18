# tests/guests/f6

The F6 floppy read in QEMU: in text-mode Setup and in the Recovery Console of Windows 2000, XP and XP x64 (`docs/roadmap.md`, task 8.3; design record 0012, sections 4 and 8). Each run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). What was read with it is in [`docs/testing/phase8-f6-recovery-console.md`](../../../docs/testing/phase8-f6-recovery-console.md).

`run_f6.py` starts the guest from the user's own Windows CD, with the floppy `scripts/make-f6-floppy.ps1` makes in drive A:, a `qemu-xhci` (`p2=4,p3=4`) with a `usb-kbd` on root port 1 and a `usb-storage` stick on root port 4, and a disk on IDE: an overlay of an installed system image (`--base`, only read), an empty disk (`--blank MB`), or a FAT16 disk holding no system (`--fat-blank`). It reads the screen from VGA text memory (QMP `pmemsave` of `0xB8000`, as `../nt/ntvm.py` does) and answers each screen:

1. "Press any key to boot from CD", where the disk holds a system: Enter on QEMU's PS/2 keyboard (`send-key`), before Setup has started.
2. "Press F6 if you need to install a third party SCSI or RAID driver": F6, on the USB keyboard (`--f6-key usb`, the default; the BIOS serves it then) or on the PS/2 one (`--f6-key ps2`).
3. "Setup could not determine the type of one or more mass storage devices": S; the floppy: Enter; the list of the floppy's options: with `--choice`, the highlight moved to the option it names and Enter, the run failing when that option's description is not on the list or not highlighted after a few moves (an unknown `--choice` stops the run before QEMU starts); without it, Enter on the option Setup highlights. The descriptions are read from `txtsetup.oem` in the package folder `--oem-from` names, and the highlight bar from the text attributes (a row with ten or more characters in another attribute than the commonest of the screen's characters, the last line of text left out). "Setup will load support for the following mass storage device(s)": Enter, or, with `--choice`, a failed run when another option is named there.
4. `--mode rc`: at the welcome screen R (Windows 2000: then C at its repair options); the installation's number when the Recovery Console asks which one to log onto (with no installation on the disk, XP and XP x64 went straight to their prompt); an empty Administrator password when it asks for one (a refused password ends the run, not read). At its prompt, `MAP`; then, for each drive `MAP` lists that is neither a CD nor a floppy, `TYPE <drive>:\RDCUF6.TXT`, until the stick's token is on the screen; then `EXIT` (the guest restarts and QEMU ends, which ends the run).
5. `--mode setup`: Enter at the welcome screen, F8 at the licence, Esc at an offer to repair, and at the list of partitions it reads the disk lines, presses Down once and checks that the screen text matches except for the key line (the last non-blank row), that there is no STOP screen, and that one partition list entry is selected on each screen with the new selection below the old one. An entry is "Unpartitioned space", a "Partition<n>", or a Windows 2000 FAT partition such as "C:  FAT (QEMU VVFAT)", each with its size. It then stops the guest. The verdict is set only once both are read.

Every key from step 2 on goes to the USB keyboard alone: QMP `input-send-event` to the display device the `usb-kbd` is bound to (its `display` property), which reaches that keyboard and no other (`../README.md`, "How each device is read"). The stick holds one file, `RDCUF6.TXT`, a token made for the run.

A run passes:

- `--mode rc`: when the token is read on the screen after a `TYPE` command: every key of the command came through the USB keyboard, and the file from the USB stick, both behind `rdcuxhci.sys` loaded from the floppy.
- `--mode setup`: when the list of partitions names a disk not on `atapi` and the highlight moved down that list at a key sent through the USB keyboard.

## Running it

Python 3 (standard library only), QEMU's `qemu-system-x86_64` with `qemu-img` beside it:

```
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-f6-floppy.ps1 -Package <nt-x86 folder> -Out <f6.img> -CdI386 <the CD's I386 folder>
python tests\guests\f6\run_f6.py --guest 2000|xp|xp64 --mode rc|setup --cd <CD.iso> --floppy <f6.img> --oem-from <the package folder> [--choice RDCUXW2K|RDCUXHCI] (--base <image> | --blank <MB> | --fat-blank) --work <work folder>
python tests\guests\f6\selftest.py
```

`--guest` gives the machine: `2000` and `xp` as the earlier F6 readings (`docs/testing/phase8-f6-and-test-signing.md`), `xp64` as the XP x64 base of `../installer/inst_run.py`. A run writes `<work>/<guest>-<mode>/`: `host.log` (each step and the keys sent), `txt-NNN.txt` and `.png` for every new screen, `e9.log` (port 0xE9, the qemu flavour's trace), `cmdline-run.txt`, `result.json` (each step, the verdict, the floppy's SHA-256, QEMU's version, the 0xE9 line count and the lines naming an error, failure, refusal, time-out or stall, but twenty exact lines of the driver's counter trace at zero, `rdcuxhci: <label>=00000000`, `E9_ZERO_COUNTERS` in `run_f6.py`). A guest restart ends QEMU (`-no-reboot`). Nothing of it is tracked.

`selftest.py` holds the screen readers and the 0xE9 filter to made-up screens and lines on the host: no guest (66 checks).

## G3 XP x64 Setup readings

Use the XP x64 SP2 CD and the amd64 qemu-flavour F6 floppy. Select
RDCUXHCI, use a blank IDE disk and set --timeout 900 --stale 300.

| Reading | Arguments | Evidence |
|---|---|---|
| X15.1 | --g3 pr --xhci-opts x-pr-hold-ms=70,x-pr-at-handoff=0x08 | USB disk listed, keyboard moves the highlight, port 4 prwait success with a nonzero wait, handoff counted and completed before the next port 4 reset write |
| X15.1 control | --g3 pr-control --xhci-opts x-pr-hold-ms=1500,x-pr-at-handoff=0x08 | Port 4 exhausts its 1 s budget without a reset write or USB disk |
| X15.2 | --g3 bot --stick-dev usb-uas-storejet,drive=stick | USB disk listed with keyboard movement and port 4 forced-BOT selection (transport 1, reason 4, alternate 0) |
| X15.2 control | --g3 uas-control --stick-dev usb-uas | Partition list reached without a USB disk |

The PR pair uses p3=0 so the USB 2 stick on connector 4 is root port 4.
The StoreJet pair has four SuperSpeed ports and its SuperSpeed
connector 4 maps to root port 4. The runner adds a SCSI disk behind
plain usb-uas. The floppy supplies the text Setup registry with no
RdcUsbForceBulkOnly value. The judge reads e9.log and serial.log for
driver evidence. The PR pair also keeps the QEMU port reset trace.
The result includes the final QMP pr-held and pr-handoff counters
when available. The two controls exit 0 with EXPECTED-FAIL when the
partition screen and required control evidence are present. STOP or
failure to reach the partition list fails a control too.

## Files

| File | What it is |
|---|---|
| `run_f6.py` | The run: the disk, the stick, QEMU, the screens and their answers, the record |
| `selftest.py` | Host checks of `run_f6.py`'s readers |
