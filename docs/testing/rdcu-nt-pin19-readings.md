# The NT 3.1 to 4.0 driver at rdc-usb-core 48c434c

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/core.commit` moved from rdc-usb-core `20c39e0` to `48c434c357cb2637e116fb0787f859b837ecbf47` (that repository's record 0041, the controller entries on the interim seam with the stop drain of its question 203, and record 0044, removed UHCI and OHCI controllers kept), with `src/nt/class.commit` still at rdc-usb-class-drivers `a5592e746c0df2c2f4a9fc32241936e695b29d18`, on branch `wt/pin19` (design record 0006, section 2, "The pin after those"). A smoke reading: the release image's stick copy, keyboard, mouse, unplug, restart and shutdown on NT 4.0 SP1 and NT 3.51 with UHCI and with EHCI. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 18.1 is not ticked by it.

## Answer

- **The release image** on NT 4.0 SP1 and NT 3.51 with UHCI and with EHCI is as at the pin before (`rdcu-nt-pin18-readings.md`; for NT 3.51, `rdcu-nt-pin6-readings.md`): the stick's files compared with no differences at each check, the line typed on the USB keyboard in `KBD.TXT`, the indicators 00 02 00, the pointer moved by the USB mouse (on NT 4.0 the Start menu opened); with `--hot` on NT 4.0, the second stick's files compared, the stick pulled ("device 4: removed" behind the UHCI's hub, "device 3: removed" on the EHCI, then "slot 1: device removed"), plugged in again and compared again, and the keyboard pulled ("device 0: removed"), another plugged in and a second line typed on it (`KBD2.TXT`); at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back with none held (26 with UHCI, 12 with EHCI, as before), "controllers stopped"; the 4 MB copy made just before the shutdown complete on the host, the volume clean.
- **Record 0040, section 2, as at the pin before**: on QEMU's `usb-ehci` ("0 companion controller(s)") the driver's log has "ehci: halted with no companion controller; CONFIGFLAG kept at 1" at each restart and shutdown.
- **Records 0041 and 0044 not reached**: this host calls none of the controller entries (question 360), and no controller read all ones; no line of either in any log, and no release answered other than `USB_OK`.
- **The two data commands answered "no device" after the gate closed**, which the UHCI reading at `20c39e0` logged once at its shutdown, were not logged in this reading.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin19`; the release image built from the files of `src/nt` as committed there (no file of `src/nt` changed but `core.commit`); the guest scripts of `tests/guests/nt/class` |
| rdc-usb-core | `48c434c357cb2637e116fb0787f859b837ecbf47`, the commit `src/nt/core.commit` names, a detached worktree, removed after; for the comparison, `wt/pin19`'s base built again against a detached worktree at `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e`, which gave 263,628 bytes as `rdcu-nt-pin18-readings.md` lists |
| rdc-usb-class-drivers | `a5592e746c0df2c2f4a9fc32241936e695b29d18`, the commit `src/nt/class.commit` names, a detached worktree, removed after |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed NT 4.0 SP1 and NT 3.51 disks of the earlier records, each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The stick | the 64 MB FAT16 image of `rdcu-nt-pin6-readings.md` (label `RDCUCLS`, `KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `src/nt` on `wt/pin19`, `scripts/build-nt.ps1` | 264,612, `31461728aa2187eb9a6b6a45e2bc5665b1ab4a7b836cc8a0159cda64507af39c` |

Built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning. The image is 984 bytes longer than at `20c39e0` (263,628): the controller entries of `usbdisc.c`, the drain's count in `usbxfer.c` and the UHCI and OHCI cores' additions. Its import table is that of the image at `20c39e0`, the same 69 names. `rdculog.exe` 3,584 bytes, SHA-256 `d066ac2728df5f7de49c30537d052faf416e3bafc07f19d2bc21a1fdd4295889`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `rdcu-nt-pin5-readings.md` describes it, with `--shell explorer` on NT 4.0 SP1 and `--time-scale 3` on NT 3.51, and on NT 4.0 once more with `--hot` and a second stick (label `RDCUHOT`, the same `KNOWN.BIN`, a fresh copy). Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. The NT 4.0 readings ran at once, the NT 3.51 readings one after the other, beside other guests.

## The readings

| Reading | System | Controller | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|
| rel-nt40-uhci | NT 4.0 SP1 | UHCI (PIIX3), the keyboard on port 1, a hub on port 2 with the mouse and the stick | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI (`usb-ehci`, no companions), the keyboard, mouse and stick on ports 1 to 3, high speed | flushed (0), ready for removal, the disks flushed, `CONFIGFLAG` kept at 1, 12 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| hot-nt40-uhci | NT 4.0 SP1 | UHCI as above, `--hot`: the second stick plugged in behind the hub (port 2.3), pulled and plugged in again; the keyboard pulled and another plugged in | two volumes flushed (0), both ready for removal, the disks flushed, 34 blocks given back, 0 held, stopped | 10 s | one volume; 26 blocks given back, 0 held, stopped | the last screen | `WRITE.BIN` (both sticks), `BIG.BIN` the files written; 00, FFFF; clean |
| hot-nt40-ehci | NT 4.0 SP1 | EHCI as above, `--hot`: the second stick on port 4, pulled and plugged in again; the keyboard pulled and another plugged in | two volumes flushed (0), both ready for removal, the disks flushed, `CONFIGFLAG` kept at 1, 17 blocks given back, 0 held, stopped | 10 s | one volume; `CONFIGFLAG` kept at 1, 12 blocks given back, 0 held, stopped | the last screen | `WRITE.BIN` (both sticks), `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-uhci | NT 3.51 | UHCI, as rel-nt40-uhci | as rel-nt40-uhci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-ehci | NT 3.51 | EHCI, as rel-nt40-ehci | as rel-nt40-ehci | 25 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` of each reading the stick's files compared with no differences (`fc /b`, 6 comparisons on each reading, 10 with `--hot`), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; the USB mouse moved the pointer, and on NT 4.0 opened the Start menu.

## The build and the checks

On `wt/pin19`, with rdc-usb-core at `48c434c` and rdc-usb-class-drivers at `a5592e7`:

- `scripts/build-nt.ps1 -CoreDir <the core's worktree>`: `rdcuusb.sys` 264,612 bytes, no compiler or linker warning; `rdculog.exe`, `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built. 23 files compiled; `rdcukept.c` staged and not compiled, as at `20c39e0`.
- `scripts/check-imports.ps1`: `rdcuusb.sys` 69 imports, each in its list, none added.
- `scripts/arrival-nt/arrival.py check --core <the worktree>`: 16 files, 326 permitted regions in 12 files, 15 line rules, 27 rename rows, 0 differences; `ARRIVAL.tsv` unchanged.
- `tests/run-host-tests.ps1`, `tests/test-checks.ps1`, `scripts/check-settings.ps1` and `scripts/check-text.ps1`: in `rdcuhcd-core-48c434c.md`, run once for the branch.

`scripts/build.ps1` as a whole was not run: `src/wdm` pins another commit of the core, whose `candidate/xhci98` differs from `48c434c`'s.

## Not read

- NT 3.1 and NT 3.5 at this pin; OHCI and the interim xHCI on any NT; two processors; test build B; interrupts.
- A controller that reads all ones at a poll or a stop (record 0044), which no harness configuration reaches; the SMBus answer of record 0040, section 3 (no 1002:4396 in any emulator); a transfer a core retains (record 0036).
