# The NT 3.1 to 4.0 driver at rdc-usb-core 1fbca90

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/core.commit` moved to rdc-usb-core `1fbca9085b74d03bff78d8cff3590734262b19fe` (that repository's record 0029, the OHCI cancel keeping a part-done TD's toggle and taking back every TD still on the ED's queue, and its roadmap task 3.4, EHCI `QhAlloc` giving back the qTDs it took when one cannot be allocated), with `src/nt/class.commit` still at rdc-usb-class-drivers `93e44c90825a5c5178a8f6baf53317a7811ce614`, in `8637703` (design record 0006, section 2, "The pin after those"). The release image's stick copy, keyboard, mouse and shutdown on NT 4.0 SP1 with UHCI, OHCI and EHCI and on NT 3.51 with UHCI; on OHCI also a second stick plugged in, pulled and plugged in again and the keyboard pulled and replaced. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **The release image** on NT 4.0 SP1 with UHCI and EHCI and on NT 3.51 with UHCI is as at the pins before (`docs/testing/rdcu-nt-pin5-readings.md`): the stick's files compared with no differences at each check, the line typed on the USB keyboard in `KBD.TXT`, the indicators 00 02 00, the pointer moved by the USB mouse (and the Start menu opened on NT 4.0 SP1); at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back with none held (26 with UHCI, 12 with EHCI, as before), "controllers stopped"; the 4 MB copy made just before the shutdown complete on the host, the volume clean, the shutdown at "It is now safe to turn off your computer".
- **OHCI on NT 4.0 SP1**, where record 0029's change is, with `RdcUsbOhciOutPackets` 32 (QEMU's OHCI, rdc-usb-core record 0009): the same, and with `--hot` the second stick plugged in behind the hub, its files compared with no differences, pulled ("device 4: removed", "slot 1: device removed") and plugged in again and compared again; the USB keyboard pulled, another plugged in and a second line typed on it (`KBD2.TXT`). At the restart two mounted volumes flushed (0), 11 contiguous blocks given back, 0 held; at the shutdown 9, 0 held; controllers stopped; the volume clean on the host and the hot stick's `WRITE.BIN` the file written.
- **No line of the core's periodic budget** and no device refused in any driver log read.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin6`; the release image built from the files of `src/nt` as committed in `8637703`; the guest scripts of `tests/guests/nt/class` as committed there |
| rdc-usb-core | `1fbca9085b74d03bff78d8cff3590734262b19fe`, the commit `src/nt/core.commit` names, a detached worktree, removed after |
| rdc-usb-class-drivers | `93e44c90825a5c5178a8f6baf53317a7811ce614`, the commit `src/nt/class.commit` names, a detached worktree, removed after |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The sticks | a 64 MB FAT16 image made by `tests/guests/nt/usbnt-baseline/stick.py` (label `RDCUCLS`, `KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; for `--hot` a second such image (label `RDCUHOT`, the same `KNOWN.BIN`); `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `8637703`, `scripts/build-nt.ps1` | 262,428, `1a71e1d2c8f2f3241a1f2f583eb806137d595e60039792437f240cf39f218814` |

Built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK) within `scripts/build.ps1`, no compiler or linker warning. The image is 96 bytes longer than at the pins before (262,332), the OHCI core's additions. `rdculog.exe` 3,584 bytes, SHA-256 `4dfe33e8586558597f23a77857d86c6e0ab693d624945f29adff629603df2155`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `docs/testing/rdcu-nt-pin5-readings.md` describes it, with `--shell explorer` on NT 4.0 SP1 and `--time-scale 3` on NT 3.51; on OHCI `--hot` with the second stick, and the floppy made with `--set RdcUsbOhciOutPackets=32`. Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. Four QEMU processes of this work ran at once, beside one Windows 98 SE guest of `docs/testing/rdcuhcd-core-1fbca90.md`.

## The readings

| Reading | System | Controller | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| rel-nt40-uhci | NT 4.0 SP1 | UHCI | release | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI | release | flushed (0), ready for removal, the disks flushed, 12 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ohci | NT 4.0 SP1 | OHCI, `--hot` | release | two volumes flushed (0), both ready for removal, the disks flushed, 11 blocks given back, 0 held, stopped | 10 s | one volume; 9 blocks given back, 0 held, stopped | the last screen | `WRITE.BIN` (both sticks), `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-uhci | NT 3.51 | UHCI | release | as rel-nt40-uhci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` of every reading the stick's files compared with no differences (`fc /b`: 6 comparisons on each reading, 10 on OHCI with the second stick's), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; on NT 4.0 SP1 the USB mouse moved the pointer and opened the Start menu, on NT 3.51 it moved the pointer. The EHCI was found running by the driver, as at the pins before; it started and served every device.

## The build and the checks

At `8637703`, with rdc-usb-core at `1fbca90` and rdc-usb-class-drivers at `93e44c9`:

- `scripts/build.ps1 -CoreDir <the core's worktree>\candidate\xhci98`: BUILD PASSED, every folder (`src/wdm` at its own pin `4d76b86`, whose `candidate/xhci98` is the same at `1fbca90`: `git diff --stat 4d76b86 1fbca90 -- candidate/xhci98` is empty). `rdcuusb.sys` 262,428 bytes, no compiler or linker warning; `rdculog.exe`, `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built.
- `scripts/check-imports.ps1` within it: `rdcuusb.sys` 69 imports, each in its list, none added.
- `scripts/arrival-nt/arrival.py check`: 16 files, 326 permitted regions, 15 line rules, 0 differences; `ARRIVAL.tsv` unchanged.
- `tests/run-host-tests.ps1` (with rdc-usb-core's `candidate/xhci98` at `1fbca90`): 26 suites, 0 failures.
- `scripts/check-text.ps1`: 614 files, these records among them, ASCII with CRLF endings.

## Not read

- A cancel part-way through a TD of several packets on OHCI, the case record 0029 fixes: no reading here was seen to reach it (the driver's log does not say where in a TD a cancel came), and the core's register-model tests are where it is read (rdc-usb-core `docs/testing/register-model-transfers.md`).
- An allocation failing in EHCI `QhAlloc`.
- NT 3.1; NT 3.5; NT 3.51 with OHCI or EHCI; the interim xHCI; two processors; test build B; interrupts.
