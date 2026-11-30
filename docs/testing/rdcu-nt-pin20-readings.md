# The NT 3.1 to 4.0 driver at rdc-usb-core c14f4fa

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/core.commit` moved from rdc-usb-core `48c434c` to `c14f4faaf78e38863a3d98da35ef04cd7e84c828`, whose folders this host builds are those of `b999a7976dba73186e8437badb025b649081372e` (that repository's record 0042, suspend and resume with the devices kept, its task 3.29, and record 0045's statements, its task 3.33), with `src/nt/class.commit` unchanged, on branch `wt/pin20` (design record 0006, section 2, "The pin after those"; roadmap question 425). No code of the host changed; `NtScsiEndHeld`'s comment did. A smoke reading: the release image's stick copy, keyboard, mouse, unplug, restart and shutdown on NT 4.0 SP1 and NT 3.51 with UHCI and with EHCI, compared with `rdcu-nt-pin19-readings.md`. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 18.1 is not ticked by it.

## Answer

- **The release image** on NT 4.0 SP1 and NT 3.51 with UHCI and with EHCI is as at the pin before (`rdcu-nt-pin19-readings.md`): the stick's files compared with no differences at each check, the line typed on the USB keyboard in `KBD.TXT`, the indicators 00 02 00, the pointer moved by the USB mouse (on NT 4.0 the Start menu opened); with `--hot` on NT 4.0, the second stick's files compared, the stick pulled ("device 4: removed" behind the UHCI's hub, "device 3: removed" on the EHCI, then "slot 1: device removed"), plugged in again and compared again, and the keyboard pulled ("device 0: removed"), another plugged in and a second line typed on it (`KBD2.TXT`); at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back with none held (26 with UHCI, 12 with EHCI, 34 and 17 with the second stick, as before), "controllers stopped"; the 4 MB copy made just before the shutdown complete on the host, the volume clean.
- **Record 0040, section 2, as at the pin before**: on QEMU's `usb-ehci` the driver's log has "ehci: halted with no companion controller; CONFIGFLAG kept at 1" at each restart and shutdown.
- **Record 0042 not reached**: this host calls neither `UsbSuspendController` nor `UsbResumeController` (question 425) and marks no controller sleeping; no line of a suspend, a resume, a register user or the hand-off in any log. QEMU's EHCI carries no legacy support capability, so the hand-off's new failure at a read of all ones is not reached.
- **The two data commands answered "no device" after the stop**, which the UHCI reading at `20c39e0` logged once at its shutdown and the readings at `48c434c` did not, were logged once again, at boot 3's shutdown of rel-nt40-uhci (commands 25h and 28h, after "controllers stopped"); the volume was clean and the copy complete. They come and go with timing between readings; on that path this pin adds only tests of sleep marks that read 0, and the core's UHCI code did not change.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin20`; the release image built from the files of `src/nt` as committed there; the guest scripts of `tests/guests/nt/class` |
| rdc-usb-core | `b999a7976dba73186e8437badb025b649081372e`, a detached worktree, for the image read; the image built again at `c14f4faaf78e38863a3d98da35ef04cd7e84c828`, the commit `src/nt/core.commit` names, and after `dev` was merged with `class.commit` at `427c03e`, each differing from the image read only in the link's time stamp and the checksum, and, for a build made on a later day, in the build date the driver logs at its start; for the comparison, the branch's base built against `48c434c357cb2637e116fb0787f859b837ecbf47`; each a detached worktree, removed after |
| rdc-usb-class-drivers | `a81deed301d6c9a8bbe2c5933a7192e38db5a9b6` for the image read, and `427c03e71f57afc5d51a094e2e22e9dd9fffec97` after the merge, the same files under their new paths; detached worktrees, removed after |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed NT 4.0 SP1 and NT 3.51 disks of the earlier records, each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The stick | the 64 MB FAT16 image of `rdcu-nt-pin6-readings.md` (label `RDCUCLS`, `KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `src/nt` on `wt/pin20`, `scripts/build-nt.ps1` | 276,952, `50d25b61b76a93459058cef5291e8160c23abb017d2b8c485292988e40e653b1` |
| release at `48c434c` | the branch's base, the same script | 271,344, `69a0a5c0559934b426938a2c0bced95a23a4fa2a08d259613b324473265c151c` |

Built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning. The image is 5,608 bytes longer than at `48c434c`: `.text` 4,450 bytes longer (4,608 in the file, with the section's alignment), `.reloc` 60 bytes longer within its page, and the debug data after the sections 1,000 bytes longer; `.data`, `INIT` and `.rsrc` the same size. Most of the code is `hcehci.c`'s suspend and resume and `usbdisc.c`'s two entries, linked and not called. Its import table is that of the image at `48c434c`, the same 69 names. `rdculog.exe` 3,584 bytes; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `rdcu-nt-pin5-readings.md` describes it, with `--shell explorer` on NT 4.0 SP1 and `--time-scale 3` on NT 3.51, and on NT 4.0 once more with `--hot` and a second stick (label `RDCUHOT`, the same `KNOWN.BIN`, a fresh copy). Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. Up to three readings ran at once, beside other guests, each started only with the host's processors below about 80% busy.

## The readings

| Reading | System | Controller | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|
| rel-nt40-uhci | NT 4.0 SP1 | UHCI (PIIX3), the keyboard on port 1, a hub on port 2 with the mouse and the stick | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart, then two data commands answered no device after the stop | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI (`usb-ehci`, no companions), the keyboard, mouse and stick on ports 1 to 3, high speed | flushed (0), ready for removal, the disks flushed, `CONFIGFLAG` kept at 1, 12 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| hot-nt40-uhci | NT 4.0 SP1 | UHCI as above, `--hot`: the second stick plugged in behind the hub (port 2.3), pulled and plugged in again; the keyboard pulled and another plugged in | two volumes flushed (0), both ready for removal, the disks flushed, 34 blocks given back, 0 held, stopped | 10 s | one volume; 26 blocks given back, 0 held, stopped | the last screen | `WRITE.BIN` (both sticks), `BIG.BIN` the files written; 00, FFFF; clean |
| hot-nt40-ehci | NT 4.0 SP1 | EHCI as above, `--hot`: the second stick on port 4, pulled and plugged in again; the keyboard pulled and another plugged in | two volumes flushed (0), both ready for removal, the disks flushed, `CONFIGFLAG` kept at 1, 17 blocks given back, 0 held, stopped | 10 s | one volume; `CONFIGFLAG` kept at 1, 12 blocks given back, 0 held, stopped | the last screen | `WRITE.BIN` (both sticks), `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-uhci | NT 3.51 | UHCI, as rel-nt40-uhci | as rel-nt40-uhci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-ehci | NT 3.51 | EHCI, as rel-nt40-ehci | as rel-nt40-ehci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

rel-nt351-ehci is the second reading of that row. In the first, the same in every other line, the line typed on the USB keyboard did not reach `KBD.TXT`: the screen shows the first key of it (`e`) taken into the `cls` the script types on the PS/2 keyboard just before (`cels`), and the rest of the line, every key in order, run as a command of its own (`cho USBkbd_typed>a:\kbd.txt`, not recognized). The script does not wait for the guest to take the PS/2 keys before it types on the USB keyboard, and NT 3.51 was slowed by `--time-scale 3` and a busy host; the USB keyboard lost no key and the indicators read 00 02 00 in that reading too. The reading was made again, on a fresh overlay and stick copy, and is the row above.

At every `cl chk` of each reading the stick's files compared with no differences (`fc /b`, 6 comparisons on each reading, 10 with `--hot`), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; the USB mouse moved the pointer, and on NT 4.0 opened the Start menu.

## The build and the checks

On `wt/pin20`, with rdc-usb-core at `c14f4fa` (and `b999a79` for the image read) and rdc-usb-class-drivers at `427c03e` (and `a81deed`):

- `scripts/build-nt.ps1 -CoreDir <the core's worktree>`: `rdcuusb.sys` 276,952 bytes, no compiler or linker warning; `rdculog.exe`, `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built. 23 files compiled (22 C units and `usbnt.rc`), as at `48c434c`; `rdcukept.c` staged and not compiled.
- `scripts/check-imports.ps1`: `rdcuusb.sys` 69 imports, each in its list, none added.
- `scripts/arrival-nt/arrival.py check --core <the worktree>`: 16 files, 326 permitted regions in 12 files, 15 line rules, 27 rename rows, 0 differences; `ARRIVAL.tsv`'s row for `ntscsi.c` made again for its comment (`arrival.py manifest`), the other rows unchanged.
- `tests/run-host-tests.ps1`, `tests/test-checks.ps1`, `scripts/check-settings.ps1` and `scripts/check-text.ps1`: in `rdcuhcd-core-c14f4fa.md`, run once for the branch.

`scripts/build.ps1` as a whole was not run: `src/wdm` pins another commit of the core.

## Not read

- NT 3.1 and NT 3.5 at this pin; OHCI and the interim xHCI on any NT; two processors; test build B; interrupts.
- An EHCI whose hand-off reads all ones (record 0042, section 5.2), and a controller that reads all ones at a poll or a stop (record 0044), which no harness configuration reaches; the SMBus answer of record 0040, section 3 (no 1002:4396 in any emulator); a transfer a core retains (record 0036).
