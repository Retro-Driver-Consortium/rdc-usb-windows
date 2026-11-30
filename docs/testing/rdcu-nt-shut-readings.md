# The NT 3.1 to 4.0 driver: data-less commands answered after the shutdown's gate

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after the maintainers' decision on design record 0006, section 10, question 11 (roadmap question 97: the shutdown's order kept, and after the gate closes a SCSI command that moves no data answered with success): the shutdown reading of `docs/testing/rdcu-nt-fix-readings.md` with its `cache` variant (a 4 MB file copied to the stick as the last command before the shutdown) on NT 3.1 and NT 4.0 SP1 with UHCI and a stick, the stick's volume then checked on the host. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **On NT 3.1 the disk driver's own commands after the gate closes are answered with success.** The driver's log, at the restart and at the shutdown, after "shutdown: controllers stopped": "shutdown: slot 0: command 1e after the stop, no data: success", twice at the restart and three times at the shutdown (1Eh is PREVENT ALLOW MEDIUM REMOVAL). The earlier diagnostic image saw the same commands answered with no device. SRB_FUNCTION_SHUTDOWN is answered with success as before, by a path this change does not touch, and is not logged.
- **On NT 4.0 SP1 nothing reaches the port after the gate closes**, as in the earlier readings: no line after "controllers stopped".
- **No error is logged** by the driver at either shutdown on either system (no line of a volume or disk not flushed, of a command answered with no device, or of memory still held), and every shutdown has "a mounted volume flushed (0)", "the disks flushed", "26 contiguous blocks given back, 0 still held" and "controllers stopped". The disk driver's own view of the answer was not read: it reports nothing the reading can see.
- **The 4 MB copy made just before the shutdown is complete on the host** on both systems: `BIG.BIN` is the reference, 4,098,460 bytes, `WRITE.BIN` the file written, the volume clean (boot sector byte 37 = 00, FAT entry 1 = FFFF) and `fatcheck.py` clean.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-shut`; the image built from the files of `src/nt` as committed in `2054cc3`; the guest scripts of `tests/guests/nt/class` as committed there |
| rdc-usb-core | `fdc97bdcba3fe4500d354361dd5d56aad4db9045`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names |
| The image read | `RDCUUSB.SYS`, 213,572 bytes, SHA-256 `960dea13c174a56c41ab0be1dfe76d40d37af497690f97e8423a05c712580981`, built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning |
| `rdculog.exe`, `ntsvc.exe` | 3,584 bytes, SHA-256 `7d5fa6a03231b1adb952583a3687610609559de8e4bb5b4b3762f06c633f8288`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it, SHA-256 `ae4b1f3c358f57070eac40c68c5c791bf287ec5ad204e0e68d983d740880e9e7` |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The stick | the 64 MB FAT16 image of `docs/testing/rdcu-nt-class-cores.md` (label `RDCUCLS`, `KNOWN.BIN`), a fresh copy for each reading; `WRITE.BIN` 204,923 random bytes; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `docs/testing/rdcu-nt-fix-readings.md` describes it (three boots a reading, one processor, the driver polling, no hot stick), with `--shell explorer` on NT 4.0 SP1. Boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1, which the driver writes to the end of the shutdown; the late commands are read from the image's own log lines (`GateClosed`), with no diagnostic patch. Two QEMU processes ran at once.

## The readings

| Reading | System | Controller | Stick, after restart | Keyboard | LEDs | After the gate: restart; shutdown | Shutdown log | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| s-nt31-uhci-cache | NT 3.1 | UHCI | eq, eq | typed | 00 02 00 | 1Eh success x2; 1Eh success x3 | 1 volume flushed (0); 26 blocks given back, 0 held; stopped | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| s-nt40-uhci-cache | NT 4.0 SP1 | UHCI | eq, eq | typed | 00 02 00 | nothing; nothing | as above | as above |

"eq": `fc /b` in the guest found no differences. "After the gate": the driver's lines after "controllers stopped", at boot 2's restart and boot 3's shutdown.

## The whole build

`scripts/build.ps1` on the tree of `fefa7ac`, with rdc-usb-core at `fdc97bd` and rdc-usb-class-drivers at `11a47ca`: the checks' self-tests, the text check (523 files), the settings check (113 settings), every folder's build and the import check (14 binaries within their lists) passed, ending BUILD PASSED; `rdcuusb.sys` 213,572 bytes, no compiler or linker warning (its SHA-256 differs from the image read, built from the same files at another path). `tests/run-host-tests.ps1`: 22 suites, 0 failures. `scripts/arrival-nt/arrival.py check`: 194 permitted regions, 0 differences. The build's VxD stage takes rdc-usb-core from the folder beside the tree (`..\rdc-usb-core`) whatever `-CoreDir` says, so it was run from a folder holding a junction to this worktree and one to a checkout of the core at `fdc97bd`, both removed afterwards.

## Not read

- NT 3.51 and NT 3.5; EHCI, OHCI and xHCI with this change (the gate is the same for every controller); two processors.
- What NT 3.1's disk driver does with an error, against what it does with success: neither leaves anything the reading can see.

## After the merge of dev, and the bounded wait for the worker (roadmap question 102)

What was read on branch `wt/nt-shut` after `dev` was merged into it (the letter helper and eject program, the text-setup keyboard and the core pin at `8988115`) and after the shutdown's wait for the worker thread was bounded at 60 s (record 0006, section 11.3, "The shutdown's wait for the worker"). Emulator readings, single, as above (`ntclass.py read --harsh cache --boot-wait 120`, UHCI, QEMU 11.1.0), rdc-usb-core at `8988115` and rdc-usb-class-drivers at `11a47ca`.

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `2034620` | 220,536, `ac41ffddd2a7739d11d44384ca4e52f8f0fefaa6ffff8cc3a062e8c4b08e9a29` |
| test build 1, the worker hung at its end | `2034620` with a patch, not committed: the worker, told to end, logs "worker: hung (test build)" and waits for ever on an event nothing sets | 221,628, `c42d156471920abd9c5a660bd964a2394ba1d6093123bb81cd8cb4e9277e0ec6` |
| test build 2, the worker hung at the notice | `8644925` with a patch, not committed: the notice makes the worker wait for ever as above, logs "notice held 61 s (test build)" and waits 61 s before the shutdown's stop | 221,728, `39bd879cf700b6331d537e9899669eba859e05f20c583d292a3e57083ac8cb5d` |

| Reading | System | Image | After the notice, the driver's log | The restart | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|
| m-nt31-rel | NT 3.1 | release | as the first readings: flushed (0), 26 blocks given back, 0 held, stopped; 1Eh success x2 at the restart, x3 at the shutdown | 10 s | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| m-nt40-rel | NT 4.0 SP1 | release | flushed (0), 26 blocks given back, 0 held, stopped; nothing after the gate | 10 s | as above |
| m-nt40-hang-end | NT 4.0 SP1 | test build 1 | flushed (0), the disks flushed, "worker: hung", then "the worker thread did not end in 60 s: the controllers are left running and their memory kept"; no stop, no block given back | the shutdown went on: status shutdown after 65 s | as above |
| m-nt31-hang-notice | NT 3.1 | test build 2 | "notice held 61 s", then "the worker thread has not come back for 61 s: the disks are not flushed, the controllers are left running and their memory kept"; then WRITE (2Ah, 4,096 bytes) answered no device and 1Eh twice answered with success | the shutdown went on: status shutdown after 70 s | `WRITE.BIN` the file written; 00, FFFF; `BIG.BIN` not in the image (below) |

"eq" for the stick at every `cl chk` in all four (`fc /b`, no differences), the keyboard typed, the indicators 00 02 00.

- **m-nt31-hang-notice, `BIG.BIN`**: in boot 3 the test build held the notice 61 s and the reading's end ("screen settled", 20 s of a still screen) came during that hold, so QEMU ended before the system's shutdown; the copy had not reached the stick, as nothing was flushed. Not a reading of the bound; the restart of boot 2 is.
- **A first reading of test build 2 on NT 3.1**, on the files of `2034620`, before the gate was closed on this path: the log as above up to "has not come back for 61 s", then the restart did not come in 300 s: the requests the file system sent to the port afterwards were queued for the held worker. This is the reading that closed the gate there (`NtScsiCloseGate`, commit `8644925`).
- Not read: test build 1 on NT 3.1, test build 2 on NT 4.0 SP1; a worker held by a real EHCI controller that does not answer its doorbell (QEMU answers it).

The whole build on `8644925` with rdc-usb-core at `8988115` and rdc-usb-class-drivers at `11a47ca`: `scripts/build.ps1 -CoreDir` (this branch's change: the VxD stage now takes the same core checkout, so no junction was needed) ended BUILD PASSED: the text check (544 files), the settings check (117 settings), every folder's build (`rdcuusb.sys` 221,104 bytes, no warning; `RDCUHCD.VXD` built against `8988115`) and the import check (16 binaries within their lists). `tests/run-host-tests.ps1`: 22 suites, 0 failures. `scripts/arrival-nt/arrival.py check`: 315 permitted regions, 0 differences.
