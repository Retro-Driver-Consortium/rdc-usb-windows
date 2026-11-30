# The NT 3.1 to 4.0 driver after the fixes of design record 0006, section 11

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` after the changes of design record 0006, section 11 (the ten defects found by reading the code): the class reading and the shutdown reading of `docs/testing/rdcu-nt-class-shutdown.md` again on NT 4.0 SP1 and NT 3.1 with UHCI and EHCI; the system address of an MDL at a page offset (section 11.1) on NT 3.1, NT 3.51 and NT 4.0 SP1; what the system sends to the port after the shutdown notice (section 11.3) with a diagnostic image on the same three; and a 4 MB file copied to the stick just before the shutdown, or with its copy started just before it, the stick's volume then checked on the host. Every reading here is an emulator reading, in QEMU, and each row is one reading (single). Nothing here was read on a real machine. Roadmap task 15.5 is not ticked by it.

## Answer

- **The class cores and the shutdown read as before the changes** on NT 4.0 SP1 and NT 3.1 with UHCI and EHCI: the stick at boot as D:, `KNOWN.BIN` copied and compared, `WRITE.BIN` written and compared, again after a restart; a stick plugged in while Windows runs as E:, read, written, pulled and plugged again; a line typed on the USB keyboard, and on a second one plugged in its place; the indicator reports 00 02 00; on NT 4.0 the Start menu opened by a click of the USB mouse and the loader's countdown stopped by the USB keyboard after the reset. At each restart and shutdown the driver's log has "shutdown: stopping", each mounted volume "flushed (0)", "the disks flushed", "N contiguous blocks given back, 0 still held" and "controllers stopped"; no line of a volume or disk not flushed, of input records lost or of a rundown not proven. On the host after the shutdown: `WRITE.BIN` of both sticks and `LAST.BIN`, written as the last command before the shutdown, the file written; the volume clean (boot sector byte 37 = 00, FAT entry 1 = FFFF) and `fatcheck.py` clean.
- **Finding 1 does not hold on NT 3.1, NT 3.51 and NT 4.0 SP1** (section 11.1): every read of the stick's first sector into a user buffer at page offset 102h, F02h or 0 held the boot sector, the reads were equal and no guard byte changed, at every `cl chk` (five in a class reading, three in a harsh one).
- **After the shutdown notice no file system writes to the stick** on NT 3.1, 3.51 and 4.0 SP1 (section 11.3); NT 3.1's disk driver alone sends its own shutdown commands after the gate has closed.
- **A 4 MB file copied to the stick just before the shutdown is complete on the host**, on NT 3.1 and NT 4.0 SP1, and the volume checks clean; so does the same copy started in a window of its own just before the shutdown, but there the copy had ended before the notice came.
- **NT 3.1 stopped with the first build of finding 6** (a kernel mutex): STOP 0000000D, MUTEX_LEVEL_NUMBER_VIOLATION, in `DriverEntry`'s boot wait, `rdcuusb.sys` on the stack. The image read in the table below uses a synchronization event instead (record 0006, section 11.6).

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-fix`; the image built from the files of `src/nt` as committed in `295bfd8`; the guest scripts of `tests/guests/nt/class` as committed with this record |
| rdc-usb-core | `fdc97bdcba3fe4500d354361dd5d56aad4db9045`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names |
| The image read | `RDCUUSB.SYS`, 212,972 bytes, SHA-256 `8dbbaaabf1f6d359217a2b1275bc0a738a196f83dd4b661e87c66fb7d298d700`, built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning; 67 imports, within `scripts/imports/rdcuusb.sys-x86.allow` |
| The diagnostic image | the same files with a patch that logs every SRB reaching the port after the shutdown notice (its function, CDB operation, LBA and count for READ and WRITE, whether the gate was closed, the device above the port) and the notice itself; 213,584 bytes, SHA-256 `849fc0c48e0155262f39aab2a7d34b4e0257a79d2825fd56f3e58e9430a39fb7`. Not committed: the patch is test instrumentation. The NT 3.51 reading used the same patch on the files of commit `37cb085` (with the kernel mutex of finding 6's first build); that file was not kept |
| `offread.exe` | built by `tests/guests/nt/class/build.cmd`, 3,072 bytes, SHA-256 `990b57c7c76417330d64a7874362f04dd267b2fe458e979b36778737ee40b5af`; its nine imports exported by NT 3.1's and 4.0's `KERNEL32.DLL` (`checkexports.py`) |
| `rdculog.exe`, `ntsvc.exe` | 3,584 bytes, SHA-256 `9056b10c0163ccc9e72fdb29509e0136de4107f38b350697b1de0b33ab564310`; `ntsvc.exe` as `docs/testing/rdcu-nt-lifecycle.md` lists it, SHA-256 `ae4b1f3c358f57070eac40c68c5c791bf287ec5ad204e0e68d983d740880e9e7` |
| The whole build | `scripts/build.ps1` on the tree of the commit that adds this record, with rdc-usb-core at `fdc97bd` and rdc-usb-class-drivers at `11a47ca`: the checks' self-tests, the text check, the settings check (113 settings), every folder's build and the import check (14 binaries within their lists) passed, ending BUILD PASSED. Its VxD stage takes rdc-usb-core from the folder beside the tree, so the build was run with this worktree and the core's beside each other through two directory junctions |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay, deleted after the reading; the installed disks were not written |
| The sticks | the 64 MB FAT16 image of `docs/testing/rdcu-nt-class-cores.md` (label `RDCUCLS`, `KNOWN.BIN`) and the 32 MB hot plug image, fresh copies for each reading; `WRITE.BIN` 204,923 random bytes; `BIG.BIN` is `WRITE.BIN` twenty times over, 4,098,460 bytes, made in the guest |

## How it was read

`tests/guests/nt/class/ntclass.py read`, as `docs/testing/rdcu-nt-class-shutdown.md` describes it (three boots a reading, one processor, the driver polling), with `--hot` on the class readings and `--bios` on NT 4.0's, and with the floppy holding `offread.exe`, which `cl chk` runs before `rdculog`. `--harsh cache`: boot 3 makes `C:\BIG.BIN` and copies it to the stick (`cl big`) as the last command before the shutdown. `--harsh during`: the copy is started in a window of its own (`cl bigbg`) and the shutdown begun two seconds later. Every reading ends with `fatcheck.py`'s check of the stick's image on the host. The driver's log is read from COM1, which the driver writes to the end of the shutdown. At most three QEMU processes of this work ran at once.

## The readings

| Reading | System | Controller | Image | Stick, after restart | Hot stick | Keyboard; second | LEDs | Click; loader key | Shutdown log | Host: files; volume; `fatcheck` | `offread` |
|---|---|---|---|---|---|---|---|---|---|---|---|
| x-nt40-uhci | NT 4.0 SP1 | UHCI | fixed | eq, eq, eq | eq, eq; eq | typed; typed | 00 02 00 | Start menu; yes | 2 volumes, then 1, flushed (0); stopped | all the file written; 00, FFFF; clean | 15 OK |
| x-nt40-ehci | NT 4.0 SP1 | EHCI | fixed | eq, eq, eq | eq, eq; eq | typed; typed | 00 02 00 | Start menu; yes | as above | as above | 15 OK |
| x-nt31-uhci | NT 3.1 | UHCI | fixed | eq, eq, eq | eq, eq; eq | typed; typed | 00 02 00 | not read; not run | as above | as above | 15 OK |
| x-nt31-ehci | NT 3.1 | EHCI | fixed | eq, eq, eq | eq, eq; eq | typed; typed | 00 02 00 | not read; not run | as above | as above | 15 OK |
| d-nt351-uhci | NT 3.51 | UHCI | diagnostic (first) | eq, eq, eq | eq, eq; eq | typed; typed | 00 02 00 | not read; not run | as above | as above | 15 OK |
| d-nt40-cache | NT 4.0 SP1 | UHCI | diagnostic | eq, eq | not run | typed | 00 02 00 | Start menu; not run | 1 volume flushed (0); stopped | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean | 9 OK |
| d-nt31-cache | NT 3.1 | UHCI | diagnostic | eq, eq | not run | typed | 00 02 00 | not read; not run | as above | as above | 9 OK |
| d-nt40-during | NT 4.0 SP1 | UHCI | diagnostic | eq, eq | not run | typed | 00 02 00 | Start menu; not run | as above | `WRITE.BIN`, `BIG.BIN` the files written; 00, FFFF; clean | 9 OK |
| d-nt31-during | NT 3.1 | UHCI | diagnostic | eq, eq | not run | typed | 00 02 00 | not read; not run | as above | as above | 9 OK |

"eq": `fc /b` in the guest found no differences. "N OK": `offread.exe`'s reads, each at offset 102h, F02h and 0 at every `cl chk`, all OK. "Shutdown log": the driver's lines at the restart and at the shutdown.

## What the port sees after the notice (the diagnostic readings)

The driver's log, boot 3, from the notice to the end of the shutdown; "gate closed" marks what came after `ScsiDown` was set.

- **NT 3.51, UHCI** (`LAST.BIN`, 200 KB): the notice; TEST UNIT READY twice and SRB_FUNCTION_FLUSH, during the driver's own flush; nothing after the gate closed. Boot 2's restart, with the hot stick: the same for each of the two volumes.
- **NT 4.0 SP1, UHCI, `cache`**: TEST UNIT READY; WRITE at LBA 320 (the root directory), 64 and 192 (the two FAT copies); TEST UNIT READY; PREVENT ALLOW MEDIUM REMOVAL; WRITE at LBA 63 (the boot sector: FAT's clean mark); SRB_FUNCTION_FLUSH; nothing after the gate closed.
- **NT 4.0 SP1, UHCI, `during`**: TEST UNIT READY twice, PREVENT ALLOW MEDIUM REMOVAL, WRITE at LBA 63, SRB_FUNCTION_FLUSH; nothing after the gate closed.
- **NT 3.1, UHCI, `cache`**: TEST UNIT READY; READ and WRITE at LBA 320; PREVENT ALLOW MEDIUM REMOVAL; SRB_FUNCTION_FLUSH; after the gate closed: PREVENT ALLOW MEDIUM REMOVAL from the partition device and from no device above the port, answered with no device, and SRB_FUNCTION_SHUTDOWN, answered with success.
- **NT 3.1, UHCI, `during`**: TEST UNIT READY; WRITE at LBA 64, 192, 71, 199 (the FAT copies), 320 twice and a READ at 320; PREVENT ALLOW MEDIUM REMOVAL; SRB_FUNCTION_FLUSH; after the gate closed, as in `cache`, PREVENT ALLOW MEDIUM REMOVAL four times in all and SRB_FUNCTION_SHUTDOWN.

On every system the notice came once, in one thread. No WRITE reached the port after the gate closed. FAT's clean mark (boot sector byte 37) was 00 on the host after every reading.

## Readings that read nothing

- **d-nt40-uhci, first try**: the logon keys were sent before Windows NT 4.0 showed its logon dialog (the host was building the whole tree and running ten QEMU processes); the driver was never installed and the rest of the reading typed into the logon screen. Not counted; NT 4.0's diagnostic readings are the two above.
- **d-nt31-uhci, first try**, with the first build of finding 6: STOP 0000000D, MUTEX_LEVEL_NUMBER_VIOLATION, during `DriverEntry`'s boot wait, `rdcuusb.sys` on the stack; the reading stopped at `cl chk 1`. This is the reading that changed the tree lock to a synchronization event.

## Not read

- The two-processor NT 4.0 guest: 20 stop and start cycles and a shutdown under load were not read; findings 5 and 8 are races on two processors, so their fixes are read here on one processor only.
- A copy cut by the stop: in the `during` readings the 4 MB copy ended before the notice.
- OHCI and xHCI with these changes; NT 3.5; NT 3.51 with the fixed image (its reading is of the first diagnostic image).
- An input queue that fills (finding 10): no reading drove the class driver's queue full; the host test reads it.
- A kernel between NT 4.0 SP1 and SP4 for finding 1.
