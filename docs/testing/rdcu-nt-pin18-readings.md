# The NT 3.1 to 4.0 driver at rdc-usb-core 20c39e0

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/core.commit` moved from rdc-usb-core `1fbca90` to `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e` (that repository's records 0036, the retained transfers on the interim seam, 0038, the kept transfers of the contract and `src/common/rdcukept.c`, and 0040, sections 2 and 3, `CONFIGFLAG` kept at 1 at the stop of an EHCI with no companions and the SMBus revision a host may answer), with `src/nt/class.commit` still at rdc-usb-class-drivers `a5592e746c0df2c2f4a9fc32241936e695b29d18`, on branch `wt/pin18` (design record 0006, section 2, "The pin after those"). A smoke reading: the release image's stick copy, keyboard, mouse, restart and shutdown on NT 4.0 SP1 with UHCI and with EHCI. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 18.1 is not ticked by it.

## Answer

- **The release image** on NT 4.0 SP1 with UHCI and with EHCI is as at the pin before (`rdcu-nt-pin6-readings.md`): the stick's files compared with no differences at each check, the line typed on the USB keyboard in `KBD.TXT`, the indicators 00 02 00, the pointer moved by the USB mouse and the Start menu opened; at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back with none held (26 with UHCI, 12 with EHCI, as before), "controllers stopped"; the 4 MB copy made just before the shutdown complete on the host, the volume clean.
- **Record 0040, section 2, reached**: QEMU's `usb-ehci` has no companion controllers ("6 ports, 0 companion controller(s)"), and at the restart and at the shutdown the driver's log has, after the devices removed, "ehci: halted with no companion controller; CONFIGFLAG kept at 1, its ports unserved until the next start", once each. The next boot found the controller running as before ("running as found (status 0000c00c), halted") and served every device.
- **Record 0040, section 3, not reached**: the name is asked only at the start of a 1002:4396; QEMU's EHCI is 8086:24CD. No line of it in any log.
- **Records 0036 and 0038**: nothing of them is called by this host (record 0006, section 2); no line of either in any log.
- **Two data commands answered "no device" after the gate closed** at UHCI's shutdown (boot 3): "shutdown: slot 0: command 25 after the stop, 8 bytes: no device" and "command 28 after the stop, 512 bytes: no device" (READ CAPACITY and READ(10), sent by Windows after the notice; which of its drivers sent them was not read), logged after "the disks flushed" and before the devices removed. That is the answer `ntscsi.c`'s `GateClosed` gives a command that moves data once the shutdown has closed the gate (roadmap question 97); the readings at the earlier pins did not log it, and the volume was clean on the host. Single; not followed further.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin18`; the release image built from the files of `src/nt` as committed there (no file of `src/nt` changed but `core.commit`); the guest scripts of `tests/guests/nt/class` |
| rdc-usb-core | `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e`, the commit `src/nt/core.commit` names, a detached worktree, removed after |
| rdc-usb-class-drivers | `a5592e746c0df2c2f4a9fc32241936e695b29d18`, the commit `src/nt/class.commit` names, a detached worktree, removed after |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guest | the installed NT 4.0 SP1 disk of the earlier records, read through a fresh qcow2 overlay, deleted after the reading; the installed disk was not written |
| The stick | the 64 MB FAT16 image of `rdcu-nt-pin6-readings.md` (label `RDCUCLS`, `KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `src/nt` on `wt/pin18`, `scripts/build-nt.ps1` | 263,628, `b86a1623e1fcac82ec3ed61ad95e3952bd90a7e1096045134473589df423179a` |

Built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning. The image is 1,200 bytes longer than at `1fbca90` (262,428): `UsbXferRetained`, the two cores' `Retained` entries and the EHCI core's additions. `rdculog.exe` 3,584 bytes, SHA-256 `8657ddd26e204cc51d704942e8b2f966e5de714ea4bd11ef64d94a483971d0f3`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120 --shell explorer`, as `rdcu-nt-pin5-readings.md` describes it. Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. The two readings ran at once, beside other guests of other work.

## The readings

| Reading | System | Controller | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|
| rel-nt40-uhci | NT 4.0 SP1 | UHCI (PIIX3), the keyboard on port 1, a hub on port 2 with the mouse and the stick | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart, with the two commands above | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI (`usb-ehci`, no companions), the keyboard, mouse and stick on ports 1 to 3, high speed | flushed (0), ready for removal, the disks flushed, `CONFIGFLAG` kept at 1, 12 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` of both readings the stick's files compared with no differences (`fc /b`, 6 comparisons on each reading), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; the USB mouse moved the pointer and opened the Start menu.

## The build and the checks

On `wt/pin18`, with rdc-usb-core at `20c39e0` and rdc-usb-class-drivers at `a5592e7`:

- `scripts/build-nt.ps1 -CoreDir <the core's worktree>`: `rdcuusb.sys` 263,628 bytes, no compiler or linker warning; `rdculog.exe`, `rdcumon.exe` (11,776 bytes) and `rdcuejct.exe` (6,656 bytes) built. 23 files compiled; `rdcukept.c` staged and not compiled (`SOURCES` does not name it).
- `scripts/check-imports.ps1`: `rdcuusb.sys` 69 imports, each in its list, none added.
- `scripts/arrival-nt/arrival.py check --core <the worktree>`: 16 files, 326 permitted regions in 12 files, 15 line rules, 27 rename rows, 0 differences; `ARRIVAL.tsv` unchanged.
- `tests/run-host-tests.ps1`, `scripts/check-settings.ps1` and `scripts/check-text.ps1`: in `rdcuhcd-core-20c39e0.md`, run once for the branch.

`scripts/build.ps1` as a whole was not run: `src/wdm` pins another commit of the core (`c79c482`), whose `candidate/xhci98` differs from `20c39e0`'s.

## Not read

- NT 3.1, NT 3.5 and NT 3.51 at this pin; OHCI and the interim xHCI on any NT; two processors; test build B; interrupts.
- The SMBus answer of record 0040, section 3 (no 1002:4396 in any emulator), and a transfer a core retains (record 0036; no harness configuration reaches it, its record says).
