# The NT 3.1 to 4.0 driver at rdc-usb-class-drivers a81deed

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after `src/nt/class.commit` moved from rdc-usb-class-drivers `a5592e7` to `a81deed301d6c9a8bbe2c5933a7192e38db5a9b6` (that repository's records 0009, changes S1 to S6 and section 4.2, 0010, changes A2 to A10 and section 3.1, and 0004, section 11, the slots' snapshot), with `src/nt/core.commit` still at rdc-usb-core `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e`, on branch `wt/clspin` (design record 0006, section 2, the last "The pin after those"). A smoke reading: the letter helper's reading of `docs/testing/rdcu-nt-letter-helper.md` (a stick copied to and from, ejected, unplugged, plugged in again, pulled without eject, the shutdown) on NT 4.0 SP6a with UHCI and with EHCI, and on NT 3.51 with UHCI. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **Copy, eject and unplug are as at the pins before**, on each reading: the known file copied off each stick and the file written to it compared with no differences in the guest (`fc /b`, at `cl chk` 1, 5 and 7); `rdcuejct` on the second stick, run at once after the write, said safe to remove with exit code 0, and its letter was gone (on NT 3.51 at the reading 30 seconds later, as before); the stick pulled after it held, on the host, the file written, byte for byte; plugged in again, it had the letter it had and the file compared equal; pulled without eject, its letter was gone at the next reading.
- **The stick present at start, written, ejected and the system shut down**: `LAST.BIN`, copied to it as the last thing and followed at once by `rdcuejct`, was on the host the file written, and `WRITE.BIN` too; the volume's flags were clean (boot sector byte 37 = 00, FAT entry 1 = FFFF).
- **The shutdowns** logged "a mounted volume flushed (0)" where a volume was mounted, "the disks flushed", every contiguous block given back with none held, "controllers stopped"; on the EHCI with no companions `CONFIGFLAG` kept at 1, as at `20c39e0` (`rdcu-nt-pin18-readings.md`).
- **The control device's requests with bad buffers** (`hl ctl 8`) refused as `rdcu-nt-letter-helper.md` lists, on each reading.
- **NT 4.0 SP6a** is read here for the first time with this driver; the earlier records read NT 4.0 SP1. Nothing in its readings differed from those on SP1 but the one gap below.
- **One gap, on NT 4.0 SP6a with UHCI, in the harness**: in boot 3, after `hl mon 12` (the helper started by hand), the outputs `HL12.TXT` and `HL13.TXT` read from the floppy held the bytes of an earlier file and no end line, so the reading after the helper's start (`hl let 13`) has no letters. The helper's window, kept on the screen in the same step, shows it running: the boot letters D: to G: of the USB slots taken back, the CD drive moved back to D:, E: given to slot 0. The same steps on the EHCI reading wrote both files and read E: for the stick. The floppy is not a USB device; a guest's write of the floppy not yet reaching its image when the harness read it is the likely reading, not established. Single; not followed further.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/clspin`; the release image built from the files of `src/nt` as committed there (no file of `src/nt` changed but `class.commit`); the guest scripts of `tests/guests/nt/helper` and `tests/guests/nt/class` |
| rdc-usb-core | `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e`, the commit `src/nt/core.commit` names, a detached worktree, removed after |
| rdc-usb-class-drivers | `a81deed301d6c9a8bbe2c5933a7192e38db5a9b6`, the commit `src/nt/class.commit` names, a detached worktree, removed after |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| NT 4.0 SP6a guest | an installed NT 4.0 Workstation disk from the SP1 medium of the earlier records with Service Pack 6a applied (`winver`: Build 1381, Service Pack 6a), installed with the multiprocessor HAL and kernel and run here on one processor; raw image SHA-256 `5eb8f4c375c6761768b60817e9e37a37d22b04c48753a7d6ad0981913a3e75ac`, read through a fresh qcow2 overlay for each reading, deleted after; the installed disk was not written |
| NT 3.51 guest | the installed NT 3.51 disk of the earlier records, SHA-256 `ece7cfbda07969ab9fedfd5c00811a7350cd85123aba67aef100b7fae38414be`, through a fresh qcow2 overlay, deleted after |
| The sticks | the 64 MB and 32 MB FAT16 images of `rdcu-nt-letter-helper.md` (`KNOWN.BIN` 102,400 bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`; `WRITE.BIN` 204,923 bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`), a fresh copy of each for each reading |
| `src/nt/rdcuusb.reg` | SHA-256 `0579fbc26751ee3808cb8ad0c8a73f00e549f01a2e7d5c9b828669174b2389e1` |

| Binary | Built by | Bytes, SHA-256 |
|---|---|---|
| `rdcuusb.sys`, release | `scripts/build-nt.ps1` | 270,360, `e56ed079b81c1abcab86b05c51284e1a8ef8bc17bfcc89ba2a4e71e7edfbe19b` |
| `rdcumon.exe` | the same | 11,776, `ed37407f605f9ec23af3455f3f102ac47740902b8436671e881b30c1e7a71d84` |
| `rdcuejct.exe` | the same | 6,656, `1a348a25e5f0ea826e13e78101d2c5b85b67c43d07cb50135420f8d00cc200e4` |
| `rdculog.exe` | the same | 3,584, `eff16c4976cb88c81282546e87a34440765838a07208d8b9579b2164f2e53ac4` |
| `hltest.exe` | `tests/guests/nt/helper/build.cmd` | 7,168, `414a4d81e3898b980c077ee62b4f73b61982e1088b14a0df7e86b98e47426385` |
| `ntsvc.exe` | `tests/guests/nt/firstimage/build.cmd` | `4bd4f3d212d87d7c4ba63ae647e0109e53ece30bbaed6ce0129ccbd2fad62355` |

The image is 6,732 bytes longer than at `a5592e7` (263,628): the storage core's changes S1 to S6 and the HID core's absolute pointers. The build is not byte for byte repeatable (the linker's time stamps), so a program's hash may differ from an earlier record's for the same source.

## How it was read

`tests/guests/nt/helper/nthelper.py read --hc uhci` or `--hc ehci`, NT 4.0 with `--shell explorer --boot-wait 120`, NT 3.51 with `--time-scale 3`, as `rdcu-nt-letter-helper.md` describes the three boots: boot 1 installs the driver as a boot-start service and the helper into `Userinit`; boot 2 reads the letters, copies to and from the first stick, plugs in the second, copies to and from it, ejects it with `rdcuejct` at once after the write, pulls it, plugs it in again, pulls it without eject, runs the control device's bad-buffer requests, writes `LAST.BIN` to the first stick, ejects it and shuts down; boot 3, without the helper at logon, starts it by hand, ends it, plugs in the second stick and shuts down. The driver's log is read from COM1. The readings ran beside other guests of other work, one or two of this branch at once, with the host's load read before each start.

## The readings

| Reading | System | Controller | `cl chk` 1, 5, 7 | Eject of the second stick, then pulled | Plugged in again; pulled without eject | `LAST.BIN`, `WRITE.BIN` on the host; volume | Shutdowns: blocks given back, held | Boot 3 |
|---|---|---|---|---|---|---|---|---|
| sp6a-uhci | NT 4.0 SP6a | UHCI (PIIX3), the keyboard on port 1, a hub on port 2 with the mouse, the first stick and the second | no differences | safe to remove, exit 0, letter gone; `WRITE.BIN` the file written | F: again, compared; letter gone | the files written; 00, FFFF | 33, 0; 34, 0 | four slot letters D: to G: without the helper; `hl let 13` not read (the gap above); after the helper ended, the second stick got no letter |
| sp6a-ehci | NT 4.0 SP6a | EHCI (`usb-ehci`, no companions), the keyboard, mouse and first stick on ports 1 to 3, the second on port 4 | no differences | safe to remove, exit 0, letter gone; `WRITE.BIN` the file written | F: again, compared; letter gone | the files written; 00, FFFF | 16, 0; 17, 0; `CONFIGFLAG` kept at 1 at each | D: to G: without the helper; E: once started by hand; after it ended, no letter for the second stick |
| nt351-uhci | NT 3.51 | UHCI, as on NT 4.0 | no differences | safe to remove, exit 0; the letter still listed in the same step and gone 30 s later, as in `rdcu-nt-letter-helper.md`; `WRITE.BIN` the file written | F: again, compared; letter gone | the files written; 00, FFFF | 33, 0; 34, 0 | D: to G: without the helper; E: once started by hand; after it ended, no letter for the second stick |

## The build and the checks

On `wt/clspin`, with rdc-usb-core at `20c39e0` and rdc-usb-class-drivers at `a81deed`:

- `scripts/build-nt.ps1 -CoreDir <the core's worktree> -ClassDir <the class worktree>`: `rdcuusb.sys` 270,360 bytes, no compiler or linker warning; 23 files compiled; `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe` built.
- `scripts/check-imports.ps1`: `rdcuusb.sys` 69 imports, `rdcumon.exe` 49, `rdcuejct.exe` 17, `rdculog.exe` 8, each in its list, none added.
- `scripts/arrival-nt/arrival.py check --core <the core's worktree>`: 16 files, 34,595 code tokens compared, 326 permitted regions in 12 files, 15 line rules, 27 rename rows, 0 differences; `ARRIVAL.tsv` unchanged (the arrival check reads no file of rdc-usb-class-drivers).
- `tests/run-host-tests.ps1`: every suite 0 failures, the amd64 leg of `test_streams_map` among them (none of them builds the class cores).
- `scripts/check-settings.ps1`: 130 settings, passed. `scripts/check-text.ps1`: passed.
- `tests/test-checks.ps1`: 179 of 181 cases passed. The two that failed are packaging cases (a clean fixture with the six class INFs; a section header with a comment ending a section): `scripts/make-packages.ps1` now asks for `out\ehci\x86\release\rdcuehci.sys` and `rdcuehci.inf` (task 24.8's packaging part), which the cases' fixture at this branch's base does not stage. Neither case reads `src/nt` or its pin. `dev` has since made the fixture stage them (`9add89d`), and `tests/test-checks.ps1` on `dev` with that commit passed all 181 cases.

## Not read

- NT 3.1 and NT 3.5 at this pin; OHCI and the interim xHCI on any NT; two processors; test build B; interrupts; NT 4.0 SP1.
- The keyboard and mouse beyond their presence on the bus; an absolute pointer, a touch screen, a pen or the PenPartner (record 0010's changes; QEMU's `usb-tablet` was not attached).
- The storage core's changes S1 to S6 one by one: no medium past 2 TB, no unit attention or refusal of MODE SENSE(10) made on purpose, `UsbScsiPollMs` not set by this host.
