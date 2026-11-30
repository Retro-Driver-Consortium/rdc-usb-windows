# The NT 3.1 to 4.0 driver at rdc-usb-core 18a3075 and rdc-usb-class-drivers 2e9fe9e

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/core.commit` moved to rdc-usb-core `18a307584e86feb108110165d55b63cde943c61d` (contract 0.3: its records 0018 sections 7 and 8, 0021, 0022, 0023 and 0025) and `src/nt/class.commit` to rdc-usb-class-drivers `2e9fe9e9e467d26e0479902a6f7d4734255b6e27` (the rdcu prefix on that repository's own files), in `1a9ceda` (design record 0006, section 2, "The pins since"). The release image's stick copy and shutdown on NT 4.0 SP1 and NT 3.51 with UHCI and EHCI and on NT 3.1 with UHCI, and test build B's shutdown on NT 4.0 SP1 with UHCI. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **The release image** on NT 4.0 SP1 and NT 3.51 with UHCI and EHCI, and on NT 3.1 with UHCI, is as at the pins before (`docs/testing/rdcu-nt-halt-readings.md`): the stick's files compared with no differences at each check, the line typed on the USB keyboard in `KBD.TXT`, the indicators 00 02 00, the pointer moved by the USB mouse (and the Start menu opened on NT 4.0 SP1); at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back with none held, "controllers stopped"; the 4 MB copy made just before the shutdown complete on the host, the volume clean, the shutdown at "It is now safe to turn off your computer". With EHCI the stop gives back 12 contiguous blocks where it gave back 10 at the pins before; none is held.
- **Test build B** (the worker held right after it is handed the flush's first request) on NT 4.0 SP1 with UHCI, as at the pins before: the driver gave up after 60 s (61 s at the shutdown), halted the UHCI the request was on and ended it with no device; the restart came in 65 s, as before; the shutdown reached its last screen. With the core's halt now taking its lock once, the halt was seen in both stops read. The volume left not marked clean is the flush not done, as before.
- **No line of the core's periodic budget** ("no periodic bandwidth") in any driver log read: the keyboard's, the mouse's and the hub's interrupt pipes were each admitted.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-pin3`; the release image built from the files of `src/nt` as committed in `1a9ceda`; the guest scripts of `tests/guests/nt/class` as committed there |
| rdc-usb-core | `18a307584e86feb108110165d55b63cde943c61d`, the commit `src/nt/core.commit` names, a plain clone checked out at it |
| rdc-usb-class-drivers | `2e9fe9e9e467d26e0479902a6f7d4734255b6e27`, the commit `src/nt/class.commit` names, a plain clone checked out at it |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The stick | a 64 MB FAT16 image made by `tests/guests/nt/usbnt-baseline/stick.py` (label `RDCUCLS`, `KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `1a9ceda`, `scripts/build-nt.ps1` | 245,748, `58f009bfb59e6c0ced0988e6435cca2a064ffce93d82546c62368bf1ba2c830f` |
| test build B | the same files with the patch of `docs/testing/rdcu-nt-flush-readings.md`'s test build B, not committed, as `docs/testing/rdcu-nt-halt-readings.md` used it | 246,360, `cad001d158b710191407017cb3d6cd3e4977cf51238804ff328cf9910abc6b79` |

Each built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK): 22 units (21 C files, `usbsched.c` among them, and the resource), no compiler or linker warning. `rdculog.exe` 3,584 bytes, SHA-256 `26095349fe7726497e79d67760c136f30d013df2dc5d0ba93834a2915f53a37f`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `docs/testing/rdcu-nt-halt-readings.md` describes it, with `--shell explorer` on NT 4.0 SP1, `--time-scale 3` on NT 3.51 and `--time-scale 4` for test build B. Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. Six QEMU processes of this work ran at once.

## The readings

| Reading | System | Controller | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| rel-nt40-uhci | NT 4.0 SP1 | UHCI | release | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI | release | flushed (0), ready for removal, the disks flushed, 12 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-uhci | NT 3.51 | UHCI | release | as rel-nt40-uhci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-ehci | NT 3.51 | EHCI | release | as rel-nt40-ehci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt31-uhci | NT 3.1 | UHCI | release | as rel-nt40-uhci; then PREVENT ALLOW MEDIUM REMOVAL (1Eh) x2 at the gate with success | 10 s | as at the restart, 1Eh x3 at the gate with success | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| b-nt40-uhci | NT 4.0 SP1 | UHCI | B | flush begins, worker held with a request handed over, "the flush did not end: ... not come back for 60 s", nothing on the list, "UHCI halted; the request ... (slot 0, command 00) ended with no device"; at the gate 00h x1 with success, READ (28h, 4,096 bytes) x2 with no device | 65 s | the gave-up line (61 s), 1 request on the list answered (WRITE, 2Ah, 512 bytes, with no device; 1Eh with success at the gate), then the halt seen and the request ended; the volume could not be opened (`c000000e`), the disk's cache not flushed (`c00000c0`) | the last screen | `WRITE.BIN` the file written, `BIG.BIN` the file copied; 01, FFFF; one problem: the volume not marked clean |

At every `cl chk` of every reading the stick's files compared with no differences (`fc /b`), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; on NT 4.0 SP1 the USB mouse moved the pointer and opened the Start menu. The EHCI of these readings was found running by the driver ("running as found ..., halted"), the case in which rdc-usb-core's start now turns bus mastering off before its reset and on after it (its record 0018, section 8); it started and served every device. Why the EHCI's stop gives back two more contiguous blocks than at the pins before was not looked into here; the count is of the blocks the core allocated through the host, and none was held after the stop.

## The build and the checks

At `1a9ceda`, with rdc-usb-core at `18a3075` and rdc-usb-class-drivers at `2e9fe9e`:

- `scripts/build-nt.ps1`: `rdcuusb.sys` 245,748 bytes, 22 units, no compiler or linker warning; `rdculog.exe`, `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built.
- `scripts/check-imports.ps1` on the four binaries: each within its list, `rdcuusb.sys` 69 imports, none added.
- `scripts/arrival-nt/arrival.py check`: 16 files, 326 permitted regions, 15 line rules, 0 differences.
- `tests/run-host-tests.ps1` (with rdc-usb-core's `candidate/xhci98` at `18a3075`, the same files as at `src/wdm`'s pin `7442a89`): 24 suites, 0 failures.
- `scripts/check-text.ps1`: 584 files, ASCII with CRLF endings.

## Not read

- NT 3.5; NT 3.1 with EHCI; OHCI and the interim xHCI; two processors.
- Test build B on NT 3.1 and NT 3.51, and with EHCI.
- A refused periodic open (`USB_ERR_NOBW`): no reading came near the budget.
- The whole build of `scripts/build.ps1`: `src/vxd` and `src/wdm` are moved by other work at their own pins.
