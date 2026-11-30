# The NT 3.1 to 4.0 driver: the shutdown's flush bounded, and the requests of a held worker

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after design record 0006, section 11.3, "The flush bounded, and the requests of a held worker" (adopted for the work, open to the maintainers; under roadmap question 102's decision): the flush in a thread of its own, every wait of the stop bounded by the worker's 60 s from its last return and 120 s from the notice, and admitted SCSI requests handed to the storage core one a pass, so that a shutdown that gives up answers the requests the worker has never seen. The shutdown reading of `docs/testing/rdcu-nt-shut-readings.md` with its `cache` variant (a 4 MB copy to the stick as the last command before the shutdown) on NT 4.0 SP1 and NT 3.1 with UHCI and a stick, the stick's volume then checked on the host. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **The release image's shutdown is as before** on NT 4.0 SP1: at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", "26 contiguous blocks given back, 0 still held" and "controllers stopped"; the restart in 10 s; the 4 MB copy made just before the shutdown complete on the host and the volume clean.
- **A worker held during the flush, before it is handed the flush's first request** (test build A), on NT 4.0 SP1 and NT 3.1, at the restart and at the shutdown: the flush thread waited on, the driver giving up when the worker had not come back for 60 s ("shutdown: the flush did not end: the worker thread has not come back for 60 s: the controllers are left running and their memory kept"), the requests on the port's list answered ("1 request(s)", or 2, "the worker thread had not been handed answered as at the gate"), and the system's own shutdown going on: the restart in 65 s (NT 4.0) and 70 s (NT 3.1), the shutdown reaching "It is now safe to turn off your computer" on both. Before this change that flush would have waited for ever.
- **A worker held right after it has been handed the flush's first request** (test build B), on NT 4.0 SP1 and NT 3.1, at the restart: the driver gives up after 60 s as above and returns, nothing on the list; **the system's restart then did not come in 1,200 s on either**, the screen at "Shutdown in Progress", "Please wait while the system writes unsaved data to the disk". This is the case the design leaves pending and says is not covered: the request handed over stays pending, since the controller may still reach its pages, and the file system that waits on it holds the system's shutdown after the driver has returned (record 0006, section 11.3, "Still not covered"; section 10, question 13).

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-flush`; the images built from the files of `src/nt` as committed in `e8da586`; the guest scripts of `tests/guests/nt/class` as committed there |
| rdc-usb-core | `89881157a776eccbed19fb650da6a9d0164028a3`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 4.0 SP1), each read through a fresh qcow2 overlay; the installed disks were not written |
| The stick | the 64 MB FAT16 image of `docs/testing/rdcu-nt-class-cores.md` (label `RDCUCLS`, `KNOWN.BIN`), a fresh copy for each reading; `WRITE.BIN` 204,923 random bytes; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `e8da586`, `scripts/build.ps1` | 222,548, `927d541f7ec4c26f49ba878883888519e4360f61c0f9d273fa8d2d92b56d6d2e` |
| test build A | `e8da586` with a patch, not committed: once the flush begins (it logs "shutdown: flush begins (test build A)"), the worker, at its next pass and before it hands a request over, logs "worker: held during the flush, before a request is handed over (test build)" and waits for ever on an event nothing sets | 223,204, `54767ee5756219412df2d1baf7befcb329ab0afcead47f4c165fb5516edcc303` |
| test build B | `e8da586` with a patch, not committed: once the flush begins, the worker, in the pass in which it has handed the storage core its first request, logs "worker: held during the flush, a request handed to the storage core (test build)" and waits for ever as above; the request stays in the core's queue, never served | 223,204, `b22dfe589b8d5029dbdf5ef9ed6f3c14a51f43a0b416b848cc216f9ca73a49ca` |

Each built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning. `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `docs/testing/rdcu-nt-shut-readings.md` describes it (three boots a reading, one processor, the driver polling, no hot stick), with `--shell explorer` on NT 4.0 SP1, and `--time-scale 4` for the test builds, so that the script's "screen settled" (then 80 s of a still screen) does not end a shutdown that the driver holds up to 61 s. Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. Up to three QEMU processes ran at once.

## The readings

| Reading | System | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown: the driver's log after the notice | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|
| r-nt40 | NT 4.0 SP1 | release | flushed (0), the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart; nothing after the gate | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| a-nt40 | NT 4.0 SP1 | A | flush begins, worker held, "the flush did not end: ... not come back for 60 s", 1 request answered; at the gate TEST UNIT READY (00h) x3 with success and READ (28h, 4,096 bytes) x2 with no device, the one from the list among them | 65 s | flush begins, worker held, the volume's flush ended (0), the disk's cache not flushed (`c00000c0`), the gave-up line, 2 requests answered; at the gate 00h x3 and 1Eh x1 with success, READ x19 and WRITE (2Ah, 512 bytes) x1 with no device, the two from the list among them | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 01, FFFF; one problem: the volume not marked clean |
| a-nt31 | NT 3.1 | A | flush begins, worker held, the volume's flush ended (0), the disk's cache not flushed (`c00000c0`), the gave-up line, 1 request answered; at the gate 00h x1 and 1Eh x3 with success, READ x2 with no device | 70 s | as at the restart, 2 requests answered; at the gate 00h x1 and 1Eh x4 with success, READ x2 and WRITE x2 (4,096 bytes) with no device | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| b-nt40 | NT 4.0 SP1 | B | flush begins, worker held with a request handed over, "the flush did not end: ... not come back for 60 s"; nothing answered | not in 1,200 s: "Shutdown in Progress" | not read | not read | not read |
| b-nt31 | NT 3.1 | B | as b-nt40 | not in 1,200 s | not read | not read | not read |

"eq" for the stick at every `cl chk` of r-nt40, a-nt40 and a-nt31 (`fc /b`, no differences), the keyboard typed, the indicators 00 02 00. The answers after the gave-up line come from the flush thread, which goes on once its request is answered, and from the system's own shutdown, each answered at the gate (roadmap question 97's rule). `c00000c0` is `STATUS_DEVICE_DOES_NOT_EXIST`: the eject's request was on the list and answered with no device. In a-nt40's boot 3 the copy had reached the stick before the notice, but FAT's clean mark, which it writes during the flush, did not: the volume is left marked as not shut down cleanly, which is what a flush that does not happen leaves. The b readings ended when the script gave up on the restart; QEMU was quit, and boot 3 was not run.

## The whole build

`scripts/build.ps1 -CoreDir` with rdc-usb-core's candidate files at `8988115` and rdc-usb-class-drivers at `11a47ca`, on the tree of `e8da586`: the checks' self-tests, the text check (552 files), the settings check (126 settings), every folder's build (`rdcuusb.sys` 222,548 bytes, no compiler or linker warning; `RDCUHCD.VXD` built against `8988115`) and the import check (16 binaries within their lists; `rdcuusb.sys` 69 imports, none added) ended BUILD PASSED. `tests/run-host-tests.ps1`: 23 suites, 0 failures. `scripts/arrival-nt/arrival.py check`: 317 permitted regions, 0 differences.

## Not read

- NT 3.51 and NT 3.5; EHCI, OHCI and xHCI with this change; two processors.
- The budget of 120 s from the notice: no reading had a worker that kept coming back while the stop went on longer.
- A program's pass-through or eject answered from the list, and a worker held outside the storage core.
- Test build B's boot 3, and a shutdown in which the request handed over is not a file system's.
- A worker held by a real EHCI controller that does not answer its doorbell (QEMU answers it).
