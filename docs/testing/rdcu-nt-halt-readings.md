# The NT 3.1 to 4.0 driver: the request a held worker was handed, ended after its controller's halt

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after design record 0006, section 11.3, "The request a held worker was handed" (roadmap question 113, the maintainers' decision: "Halt that controller, then end it (Recommended)"), with `src/nt/core.commit` moved to rdc-usb-core `b3b7c8e` (contract 0.2: `UsbHaltController`, `OsPciBusMasterOff`, `Hc->Failed`; its records 0016 section 9, 0017, 0018, 0019 and 0020). Test build B of `docs/testing/rdcu-nt-flush-readings.md` (the worker held right after it is handed the flush's first request) on NT 4.0 SP1 and NT 3.1 with UHCI, and the release image's stick copy and shutdown on NT 4.0 SP1 and NT 3.51 with UHCI and EHCI. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **After the two corrections of record 0006, section 11.3** (the storage core given a driver-owned shadow buffer in place of the caller's, and the request served at once after its hand-over), read again: test build B on NT 4.0 SP1 and NT 3.1 as below, the halt seen and the request ended, the restart in 70 s on both, the shutdown at its last screen; the release image on NT 4.0 SP1 with EHCI as before, the 4 MB copy, through the 128 KB shadow, complete on the host and the volume clean. The section "After the two corrections" at the end gives them. The rest of this record is of the image before the corrections.
- **After the two further corrections** (the shadow zeroed for data in before the hand-over; the shadow freed when the port is not made), read again: test build B on NT 4.0 SP1, the halt seen, the request ended, the restart in 65 s and the shutdown at its last screen; the release image on NT 4.0 SP1 with UHCI as before. The section "After the further corrections" gives them.
- **A worker held right after it has been handed the flush's first request** (test build B), on NT 4.0 SP1 and NT 3.1: the driver gave up when the worker had not come back for 60 s, as before, then halted the UHCI the request was on and ended the request ("shutdown: UHCI halted; the request the worker thread was handed (slot 0, command 00) ended with no device"), and **the system's restart came in 65 s (NT 4.0) and 70 s (NT 3.1)**, where before this change it did not come in 1,200 s on either. The shutdown that followed reached "It is now safe to turn off your computer" on both. The halt was seen in each of the four stops read.
- **What the flush not done leaves**, as with test build A of the earlier record: on NT 4.0 the volume left marked as not shut down cleanly; on NT 3.1 the 4 MB copy made just before the shutdown, which the file system wrote lazily after the gate had closed, answered with no device and not on the stick (`BIG.BIN` on the host differs from the file copied). Neither is a change of this record: with the worker held, the flush does not happen.
- **The release image** on NT 4.0 SP1 and NT 3.51 with UHCI and EHCI is as before: at the restart and at the shutdown "a mounted volume flushed (0)", "the disks flushed", every contiguous block given back ("26 ... 0 still held" with UHCI, "10 ... 0 still held" with EHCI) and "controllers stopped"; the files compared with no differences at each check; the 4 MB copy made just before the shutdown complete on the host and the volume clean.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-pin2`; the release image built from the files of `src/nt` as committed in `d89c705`; the guest scripts of `tests/guests/nt/class` as committed there |
| rdc-usb-core | `b3b7c8e5742ee5630655426eaa2346b0a50911c8`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The stick | a 64 MB FAT16 image made by `tests/guests/nt/usbnt-baseline/stick.py` as `docs/testing/rdcu-nt-class-cores.md` has it (label `RDCUCLS`, `KNOWN.BIN` 102,400 random bytes, SHA-256 `3a88367d90968f543d8f675f3f46b4563ac22331ef35eed0200af8e4e73c141b`), a fresh copy for each reading; `WRITE.BIN` 204,923 random bytes, SHA-256 `215832f8d4e7b60a00bb78ea81155e0cd7b02e40810b54e08dd597bb483486c9`; `BIG.BIN` is `WRITE.BIN` twenty times over, made in the guest |

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `d89c705`, `scripts/build-nt.ps1` | 232,336, `98baf5d3de2926c436a19bb2534d693e0e15035f7defa22eb38b46664d029fcc` |
| test build B | the files of `d89c705` (but for one comment of `ntos.c`, naming the interim xHCI core as a caller of `OsPciBusMasterOff`, written after this image was built), with the patch of `docs/testing/rdcu-nt-flush-readings.md`'s test build B, not committed: once the flush begins (it logs "shutdown: flush begins (test build B)"), the worker, in the pass in which it has handed the storage core its first request, logs "worker: held during the flush, a request handed to the storage core (test build)" and waits for ever on an event nothing sets; the request stays in the core's queue, never served | 232,948, `2c24e3b313d56ff3e4a551508a25dce1b4088bb9467b610f323e149402ca95c0` |

Each built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning. `rdculog.exe` 3,584 bytes, SHA-256 `45e5c402caa3adfdec73095c088b709725a6a25e47fbc17f354bedcb47bb3e92`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it, SHA-256 `ae4b1f3c358f57070eac40c68c5c791bf287ec5ad204e0e68d983d740880e9e7`.

## How it was read

`tests/guests/nt/class/ntclass.py read --harsh cache --boot-wait 120`, as `docs/testing/rdcu-nt-shut-readings.md` describes it (three boots a reading, one processor, the driver polling, no hot stick), with `--shell explorer` on NT 4.0 SP1, `--time-scale 3` on NT 3.51, and `--time-scale 4` for test build B, so that the script's "screen settled" does not end a shutdown that the driver holds up to 61 s. Boot 2 ends with a restart and boot 3 with a shutdown, each bringing the notice; boot 3 copies `C:\BIG.BIN` to the stick as the last command before the shutdown. The driver's log is read from COM1. Up to six QEMU processes of this work ran at once.

## The readings

| Reading | System | Controller | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown: the driver's log after the notice | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| b-nt40 | NT 4.0 SP1 | UHCI | B | flush begins, worker held with a request handed over, "the flush did not end: ... not come back for 60 s", nothing on the list, "UHCI halted; the request ... (slot 0, command 00) ended with no device"; at the gate TEST UNIT READY (00h) x1 with success and READ (28h, 4,096 bytes) x2 with no device | 65 s | as at the restart, and 1 request on the list answered (WRITE, 2Ah, 512 bytes, with no device; 1Eh with success at the gate) before the halt; then the halt seen and the request ended as at the restart; the volume could not be opened (`c000000e`), the disk's cache not flushed (`c00000c0`) | the last screen | `WRITE.BIN` the file written, `BIG.BIN` the file copied; 01, FFFF; one problem: the volume not marked clean |
| b-nt31 | NT 3.1 | UHCI | B | flush begins, worker held with a request handed over, the gave-up line, nothing on the list, "UHCI halted; ... (slot 0, command 00) ended with no device"; the volume could not be opened (`c000000e`), the disk's cache not flushed (`c00000c0`); at the gate WRITE (4,096 bytes) x1 with no device, PREVENT ALLOW MEDIUM REMOVAL (1Eh) x2 with success | 70 s | as at the restart, 1 request on the list answered; WRITE x119 at the gate with no device, 61 of them before the halt's line and 58 after, the file system's lazy writes of the copy; 1Eh x3 with success | the last screen | `WRITE.BIN` the file written; 00, FFFF; one problem: `BIG.BIN` differs from the file copied |
| rel-nt40-uhci | NT 4.0 SP1 | UHCI | release | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt40-ehci | NT 4.0 SP1 | EHCI | release | flushed (0), ready for removal, the disks flushed, 10 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-uhci | NT 3.51 | UHCI | release | as rel-nt40-uhci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |
| rel-nt351-ehci | NT 3.51 | EHCI | release | as rel-nt40-ehci | 20 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` of every reading the stick's files compared with no differences (`fc /b`), the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; on NT 4.0 SP1 the USB mouse moved the pointer and opened the Start menu. "Command 00" in the halt's line is TEST UNIT READY, in every stop read the first request the flush brought to the port; once it ended with no device, the volume's open answered `c000000e` (`STATUS_NO_SUCH_DEVICE`) on NT 3.1 and on NT 4.0's shutdown, and the flush thread went on to the eject's request, answered from the gate with no device (`c00000c0`, `STATUS_DEVICE_DOES_NOT_EXIST`). The halt is logged by the driver only; rdc-usb-core logs a halt it does not see.

## The whole build

At `d89c705`, with rdc-usb-core at `b3b7c8e` for `src/nt` and at `8988115` for `src/vxd` and `src/wdm` (the commits their `core.commit` files name), and rdc-usb-class-drivers at `11a47ca`:

- `scripts/build.ps1 -CoreDir` with `b3b7c8e`'s candidate files: the checks' self-tests (170 cases, each as expected), the text check (572 files) and the settings check (128 settings) passed; the build then stopped at `src/vxd`, whose `core.commit` names `8988115`, as it must when one core checkout serves every folder and the pins differ.
- The steps after it, each folder at its own pin: `src/vxd` (`RDCUHCD.VXD` 72,349 bytes, against `8988115`), `src/nt` (`rdcuusb.sys` 232,336 bytes, no compiler or linker warning), `src/wdm`, `src/installer` and `src/tree` built; the import check, both flavours: 16 binaries within their lists, `rdcuusb.sys` 69 imports, none added.
- `src/vxd` against `b3b7c8e`, in a scratch copy with its pin moved there for the purpose and not committed: the link fails, `OsPciBusMasterOff` an undefined reference from `hcehci.obj` and `hcxhci.obj`. The VxD host must define it before its pin moves (rdc-usb-core's record 0018, section 6).
- `tests/run-host-tests.ps1`: 24 suites, 0 failures.
- `scripts/arrival-nt/arrival.py check`: 16 files, 322 permitted regions, 0 differences; `scripts/arrival-wdm/arrival.py check`: 0 differences; `scripts/arrival-installer/arrival.py check`: 0 differences; `scripts/arrival-vxd/vxdranges.py check`: 0 failures.

## After the two corrections

Read after design record 0006, section 11.3, "Two corrections", built in `c1f3682`, with the same rdc-usb-core, rdc-usb-class-drivers, emulator, guests, stick and method as above.

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `c1f3682` but for one comment of `ntscsi.c` (in `NtScsiFeed`, naming the end of a request on no controller), written after this image was built | 234,020, `6582c14fa6d07e2ea04a9227872a0cb87b2442a1906c8f377310c387d5a87b17` |
| test build B | the same files with the same patch as test build B above, the worker held between the hand-over and the storage service that now follows it | 234,120, `2a86a87bcbaf085d40c2eb2b159b2954d992b0f5ce7ad2b9fc64c8726aaa6756` |

`rdculog.exe` 3,584 bytes, SHA-256 `4fae9b278f092d3a65a56f2fc22814e7b2a31a9a9d3d7ee7118cc8dccf43765c`. The driver's log at the start: the SCSI port made as before (its largest transfer is not logged).

| Reading | System | Controller | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown: the driver's log after the notice | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| b2-nt40 | NT 4.0 SP1 | UHCI | B | flush begins, worker held with a request handed over, "the flush did not end: ... not come back for 61 s", nothing on the list, "UHCI halted; the request ... (slot 0, command 00) ended with no device"; at the gate 00h x1 with success, READ x2 with no device | 70 s | the gave-up line, 1 request on the list answered (WRITE, 512 bytes, with no device; 1Eh with success at the gate), then the halt seen and the request ended; the volume could not be opened (`c000000e`), the disk's cache not flushed (`c00000c0`); at the gate 00h with success, READ x2 with no device | the last screen | `WRITE.BIN` the file written, `BIG.BIN` the file copied; 01, FFFF; one problem: the volume not marked clean |
| b2-nt31 | NT 3.1 | UHCI | B | the gave-up line, nothing on the list, the halt seen and the request ended; 1Eh x2 with success at the gate; the volume could not be opened (`c000000e`), the disk's cache not flushed (`c00000c0`) | 70 s | the gave-up line, 3 requests on the list answered, the halt seen and the request ended, the volume not opened, the cache not flushed; WRITE x14 at the gate with no device, the file system's lazy writes of the copy, 1Eh x3 with success | the last screen | `WRITE.BIN` the file written; 00, FFFF; one problem: `BIG.BIN` not in the image |
| rel2-nt40-ehci | NT 4.0 SP1 | EHCI | release | flushed (0), ready for removal, the disks flushed, 10 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` the stick's files compared with no differences, the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; on NT 4.0 SP1 the USB mouse moved the pointer and opened the Start menu. As before the corrections, the flush not done is what leaves NT 4.0's volume not marked clean and NT 3.1's last copy off the stick (here its directory entry too). The shadow buffer is the driver's own and is not among the contiguous blocks the stop counts.

**The whole build** at `c1f3682` (the comment above included), each folder at its own core pin as before: the checks' self-tests (170 cases, each as expected), the text check (573 files), the settings check (128 settings); `src/vxd` (`RDCUHCD.VXD` 72,349 bytes, against `8988115`), `src/nt` (`rdcuusb.sys` 234,020 bytes, no compiler or linker warning), `src/wdm`, `src/installer` and `src/tree` built; the import check, both flavours: 16 binaries within their lists, `rdcuusb.sys` 69 imports, none added. `tests/run-host-tests.ps1`: 24 suites, 0 failures, `test_ntrules` 51 checks. `scripts/arrival-nt/arrival.py check`: 16 files, 325 permitted regions, 0 differences; the wdm and installer arrival checks 0 differences; `vxdranges.py check` 0 failures.

**Not read after the corrections:** a worker that comes back to its request after the end (the test build holds it for ever, so what it would write into the shadow is not seen); a pass-through longer than the shadow; the 64 KB shadow; UHCI's and OHCI's stick copy with the release image; NT 3.51.

## After the further corrections

Read after design record 0006, section 11.3, "Two further corrections", built in `c83ad56`, with the same rdc-usb-core, rdc-usb-class-drivers, emulator, guests, stick and method as above.

| Image | Built from | Bytes, SHA-256 |
|---|---|---|
| release | the files of `c83ad56` | 234,068, `523d9e6c8a8f1e0ef878b795fe21cf22d1a8bca32978272d22515c2de22d4d3a` |
| test build B | the same files with the same patch as test build B above | 234,168, `945467c6f0220b93f3acc91def1c5ff0b57f1d2b5752d8c17cedb98a58bc3b52` |

`rdculog.exe` 3,584 bytes, SHA-256 `d53f1fb9ea2b566455c989762f02b3c653aca2430e714bc42d52ee8fabd4281b`.

| Reading | System | Controller | Image | Boot 2, the restart: the driver's log after the notice | The restart | Boot 3, the shutdown: the driver's log after the notice | The end | Host: files; volume; `fatcheck` |
|---|---|---|---|---|---|---|---|---|
| b3-nt40 | NT 4.0 SP1 | UHCI | B | flush begins, worker held with a request handed over, the gave-up line ("not come back for 60 s"), nothing on the list, "UHCI halted; the request ... (slot 0, command 00) ended with no device"; the volume could not be opened (`c000000e`); at the gate 00h x1 with success, READ x2 with no device | 65 s | the gave-up line (61 s), 1 request on the list answered (WRITE, 512 bytes, with no device; 1Eh with success at the gate), the halt seen and the request ended; the volume not opened, the disk's cache not flushed (`c00000c0`); at the gate 00h with success, READ x2 with no device | the last screen | `WRITE.BIN` the file written, `BIG.BIN` the file copied; 01, FFFF; one problem: the volume not marked clean |
| rel3-nt40-uhci | NT 4.0 SP1 | UHCI | release | flushed (0), ready for removal, the disks flushed, 26 blocks given back, 0 held, stopped | 10 s | as at the restart | the last screen | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean |

At every `cl chk` the stick's files compared with no differences, the line typed on the USB keyboard was in `KBD.TXT` and the indicators read 00 02 00; the USB mouse moved the pointer and opened the Start menu. As before, the flush not done is what leaves the volume not marked clean in b3-nt40.

**The whole build** at `c83ad56`, each folder at its own core pin as before: the checks' self-tests (170 cases, each as expected), the text check (573 files), the settings check (128 settings); `src/vxd` (`RDCUHCD.VXD` 72,349 bytes, against `8988115`), `src/nt` (`rdcuusb.sys` 234,068 bytes, no compiler or linker warning), `src/wdm`, `src/installer` and `src/tree` built; the import check, both flavours: 16 binaries within their lists, `rdcuusb.sys` 69 imports, none added. `tests/run-host-tests.ps1`: 24 suites, 0 failures, `test_ntrules` 51 checks. `scripts/arrival-nt/arrival.py check`: 16 files, 326 permitted regions, 0 differences; the wdm and installer arrival checks 0 differences; `vxdranges.py check` 0 failures.

**Not read after the further corrections:** a pass-through of MODE SELECT(6) marked data in (the case the zeroing is for), a start in which the port is not made, NT 3.1 with test build B, EHCI.

## Not read

- A halt not seen (`USB_ERR_DMAKEPT`): QEMU's controllers always halt.
- EHCI, OHCI and the interim xHCI with test build B; NT 3.5 and NT 3.51 with it; two processors.
- A program's pass-through or eject as the request the worker was handed; a worker held inside a transfer, as a real EHCI that does not answer its doorbell would hold it (the test build holds it before the storage core serves the request).
- The budget of 120 s as the reason for giving up.
- `OsPciBusMasterOff`: QEMU reports no removal of a controller, so the core never called it in these readings; `USBNT_STATE_FAILED`: QEMU raises no fatal controller error, and no program reads the flag yet.
