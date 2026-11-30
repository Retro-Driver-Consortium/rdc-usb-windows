# The NT 3.1 to 4.0 driver at rdc-usb-core 4b55059 and rdc-usb-class-drivers 93e44c9

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/core.commit` moved to rdc-usb-core `4b55059551d39151de40154bb4e3de8d003df8b3` (contract 0.3 with its records 0026, `rdcutypes.h`, 0027, `rdcustream.h`, and 0028, RDCUQUAL) and `src/nt/class.commit` to rdc-usb-class-drivers `93e44c90825a5c5178a8f6baf53317a7811ce614` (the HID core at WINUSB's parity, that repository's record 0005, section 10: `rdcuhdtp.c`, the pen's eraser, the parsers' refusals), in `648325b` (design record 0006, section 2, "The pins after that"). The release image's stick copy, keyboard, mouse and shutdown on NT 4.0 SP1 with UHCI and EHCI and on NT 3.51 with UHCI. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **The release image** on NT 4.0 SP1 with UHCI and EHCI and on NT 3.51 with UHCI is as at the pins before (`docs/testing/rdcu-nt-pin3-readings.md`): the stick's files compared with no differences at each check, the line typed on the USB keyboard in `KBD.TXT`, the indicators 00 02 00, the pointer moved by the USB mouse (and the Start menu opened on NT 4.0 SP1); at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back with none held (26 with UHCI, 12 with EHCI, as before), "controllers stopped"; the 4 MB copy made just before the shutdown complete on the host, the volume clean, the shutdown at "It is now safe to turn off your computer".
- **No line of the core's periodic budget** ("no periodic bandwidth") in any driver log read, and no HID device refused: the keyboard and the mouse, QEMU's, are bound as before. No touchpad was read: QEMU has no precision touchpad.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin5`; the release image built from the files of `src/nt` as committed in `648325b`; the guest scripts of `tests/guests/nt/class` as committed there |
| rdc-usb-core | `4b55059551d39151de40154bb4e3de8d003df8b3`, the commit `src/nt/core.commit` names, a detached worktree, removed after |
| rdc-usb-class-drivers | `93e44c90825a5c5178a8f6baf53317a7811ce614`, the commit `src/nt/class.commit` names, a detached worktree, removed after |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The stick | a 64 MB FAT16 image made by `tests/guests/nt/usbnt-baseline/stick.py` (label `RDCUCLS`, `KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `648325b`, `scripts/build-nt.ps1` | 262,332, `8e0fff4cfe9e9f52bcff559b3516f9a53abf64bd8be0f9b01648d11188d0ce27` |

Built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK) within `scripts/build.ps1`: 23 units (22 C files, `rdcuhdtp.c` among them, and the resource), no compiler or linker warning. The image is 16,584 bytes longer than at the pins before (245,748), the touchpad unit and the HID core's additions. `rdculog.exe` 3,584 bytes, SHA-256 `d847a824f3b5fe913df4c5efb3e742b543922a008f11d82d55fc2381c255ecd6`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `docs/testing/rdcu-nt-pin3-readings.md` describes it, with `--shell explorer` on NT 4.0 SP1 and `--time-scale 3` on NT 3.51. Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. Three QEMU processes of this work ran at once.

## The readings

| Reading | System | Controller | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| rel-nt40-uhci | NT 4.0 SP1 | UHCI | release | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI | release | flushed (0), ready for removal, the disks flushed, 12 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-uhci | NT 3.51 | UHCI | release | as rel-nt40-uhci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` of every reading the stick's files compared with no differences (`fc /b`), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; on NT 4.0 SP1 the USB mouse moved the pointer and opened the Start menu, on NT 3.51 it moved the pointer. The EHCI was found running by the driver ("running as found (status 0000c00c), halted"), as at the pins before; it started and served every device.

## The build and the checks

At `648325b`, with rdc-usb-core at `4b55059` and rdc-usb-class-drivers at `93e44c9`:

- `scripts/build.ps1 -CoreDir <the core's worktree>\candidate\xhci98`: BUILD PASSED, every folder (`src/wdm` at its own pin `7442a89`, whose `candidate/xhci98` is the same at `4b55059`: `git diff --stat 7442a89 4b55059 -- candidate/xhci98` is empty). `rdcuusb.sys` 262,332 bytes, 23 units, no compiler or linker warning; `rdculog.exe`, `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built.
- `scripts/check-imports.ps1` within it: `rdcuusb.sys` 69 imports, each in its list, none added.
- `scripts/arrival-nt/arrival.py check`: 16 files, 326 permitted regions, 15 line rules, 0 differences.
- `tests/run-host-tests.ps1` (with rdc-usb-core's `candidate/xhci98` at `4b55059`): 26 suites, 0 failures; `test_streams_map`, x86 and amd64, which needs `src/include/rdcustream.h` and failed at the core's pin before for want of it, 221 checks each.
- `scripts/check-text.ps1`: 611 files, ASCII with CRLF endings.

## Not read

- NT 3.1; NT 3.5; NT 3.51 with EHCI; OHCI and the interim xHCI; two processors; test build B.
- A precision touchpad, a pen with an eraser, a HID descriptor the parsers now refuse: QEMU offers none of them.
- A refused periodic open (`USB_ERR_NOBW`): no reading came near the budget.
