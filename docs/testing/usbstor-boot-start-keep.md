# usbstor kept a boot driver: the code's first checks

The code of design record 0058 (roadmap task 8.3, questions 1197, 1198 and 1256): the pure half `src/wdm/rdcu_ustor.c`, its suite `tests/host/test_ustor.c`, the driver part `src/wdm/rdcu_hcd_ustor.c` with its hooks in `rdcu_hcd_pdo.c`, `rdcu_hcd_entry.c`, `rdcu_hcd_pnp.c`, `rdcu_hcd_ctl.c` and `rdcu_hcd.h`, and the helper's line of the 32-bit F6 floppy (`src/wdm/txtsetup.oem`). Build-host checks only. Not built whole yet (the whole build is made once for the batch), and not read yet in a guest: the readings of the record's section 8 are queued.

## The host suite

`tests/host/test_ustor.c` against `src/wdm/rdcu_ustor.c`, built with gcc `-m32 -std=c89 -pedantic -Wall -Wextra -DXHCI_HOST_TEST` against rdc-usb-core's `src/xhci` and `src/include`, as the host suites' stage lays them out: `test_ustor: 125 checks, 0 failures`, exit 0, no warning. It holds:

- the keeping of a relations list: kept for a success with a list of 1 to 16 objects; not for 0, 17, a null list or a failed request;
- whether a device PDO counts: by the object's identity alone (another stick's unit, an IDE disk's PDO, a filter's object, a null target or owner do not count), and only when live (each of not listed, not started, removed, surprise-removed, stopping, deleted, dormant and a ghost takes it out), with a list kept and read only to its count;
- the match: two and three controllers, a stick with two logical units, a USB system disk behind another controller driver, the same unit in two live lists (two, no write), a stopped stick, a PDO with no list; no fact is a serial number, so sticks with the same serial number or none are not told apart by one;
- the admission: unchanged (admitted); a new generation, a removal, a surprise removal, a dropped list, a second holder, another PDO alone, no first match (each refused);
- the value: 1, 3 and 4 written; 0, unread, `REG_SZ`, binary, two and eight bytes not;
- the verdict: every fact holding (the write), each step failing alone (not NT; a routine not found; majors 3, 4 and 6; the link; the device number failing, short or not a disk; the descriptor failing or short of `BusType`'s end, and exactly at it; ATA and SCSI buses; the target relation failing, null, with a count of 0 or 2, a null object; no match, two; another driver's unit; the value missing, of another type or size, already 0; not admitted), and the order of the steps in six pairs;
- whole looks over a table: the system disk as a stick's second unit (the write), an IDE system disk, a USB disk on another controller, no list seen, a removal during the look (none writes);
- the state of section 4: a controller counted once across a stop and start, a removal lowering once, a removal before any successful start lowering nothing, a count that never goes below 0; a start with no thread, with one running, with the device made and the look done, back from zero; the last removal deleting the device (and nothing to delete), the thread's controller removed with others left (a new thread) and with all done, another controller's removal while the thread runs; the thread's end: a start counted while it was ending makes it go on when the device is not made or the look not done (the last removal having deleted the device, or the look never made for want of a controller), and not with no start since, with none counted, at the unload or on another major.

The suite is listed in `tests/run-host-tests.ps1` and its two files in the host suites' stage (`scripts/build-programs.psm1`); its MSVC 6.0 run is the batch's.

## Altered copies

Each a copy of `rdcu_ustor.c` with one change, built and run as above with the suite; each must fail:

| Copy | Change | Read |
|---|---|---|
| a1 | the identity comparison removed (any kept object counts) | exit 19; 19 failures of 125 |
| a2 | the generation check removed from the admission | exit 1 |
| a3 | the lifecycle checks removed | exit 12 |
| a4 | the count of matches made "at least one" | exit 1 |
| a5 | the driver-name check removed | exit 2 |
| a6 | the admission removed | exit 2 |
| a7 | the order changed: the bus checked after the match | exit 4 |
| a8 | the write made unconditional | exit 37 |
| a9 | a value already 0 written again | exit 1 |
| a10 | a list longer than the most kept | exit 1 |
| a11 | the system: any major of 5 or more | exit 1 |
| a12 | the admission: the noted PDO not compared | exit 1 |
| a13 | a start ignores a thread already running | exit 2 |
| a14 | the last controller leaves the device in place | exit 2 |
| a15 | no new thread after a removal, none running and the work not done | exit 2 |
| a16 | every start counted, the flag ignored | exit 6 |
| a17 | a removal lowers whatever the flag | exit 1 |
| a18 | the thread ends whatever start came while it was ending | exit 3 |
| a19 | the thread goes on with no start since | exit 1 |

All nineteen failed.

## The driver's files

- **Compiled for syntax** (MSVC 6.0 `cl /Zs /W3 /Gz` with the Windows 2000 DDK's headers and rdc-usb-core at the commit `src/wdm/core.commit` names, both flavours' defines): `rdcu_hcd_ustor.c`, `rdcu_hcd_pdo.c`, `rdcu_hcd_entry.c`, `rdcu_hcd_pnp.c`, `rdcu_hcd_ctl.c`, `rdcu_ustor.c`: no error, and no warning but the `InterlockedIncrement`, `InterlockedDecrement` and `InterlockedExchange` qualifier warnings `rdcu_hcd_pdo.c` already had on lines this change does not touch. Not linked: the import check of the image is the batch's.
- **Imports**: every routine `rdcu_hcd_ustor.c` calls by name is on the x86 image's allow list (`RtlInitUnicodeString`, `ZwClose`, `ZwSetValueKey`, `IoGetDeviceObjectPointer`, `IoCreateDevice`, `IoDeleteDevice`, `IofCallDriver`, `IofCompleteRequest`, `KeInitializeEvent`, `KeSetEvent`, `KeWaitForSingleObject`, `KeDelayExecutionThread`, `PsCreateSystemThread`, `PsTerminateSystemThread`, `ObReferenceObjectByHandle`, `ObfReferenceObject`, `ObfDereferenceObject`, `ExFreePool`, `InterlockedExchange`, `InterlockedIncrement`), read against `scripts/imports/rdcuxhci.sys-x86.allow`; the thirteen of section 6 are found by name; no `RtlZeroMemory` (the kit spells it as `memset`). Read, not built.
- **The arrival check** (`scripts/arrival-wdm/arrival.py check`, with rdc-usb-core at that commit): "162 files, 584566 code tokens compared, 516 permitted regions in 58 files, 132 line rules; 0 differences" once the rows were refreshed, with twelve new regions and two widened ones in `rdcu_hcd_pdo.c`, `rdcu_hcd.h`, `rdcu_hcd_entry.c`, `rdcu_hcd_pnp.c` and `rdcu_hcd_ctl.c`, the `sources` rule of `rdcu_m4gate.c` widened to the two new files, and three line rules of `txtsetup.oem`: the helper's driver line (question 1256) and, for question 1196, the `usbstor` line and the disk d2's description, taken word for word from the batch's fix `a581b988`. `scripts/refresh-arrival-sha.ps1`: 7 rows refreshed, then 3 and 2 again as the thread's removal, unload and end paths changed.
- **Not tested on the host**: the kernel side's interleavings (a removal while the thread finds routines through that controller, a thread ending while another controller starts, the unload waiting for a look, the shutdown's look behind the thread's). The pure state the suite holds is the decisions they take; the interleavings themselves are for the readings.
- **The checks**: `check-platform` ("314 C files, 90 use(s) of IoIsWdmVersionAvailable, each listed": the version below Vista is asked of `PsGetVersion`, not of the WDM level), `check-paths`, `check-arrival-sha`, `check-settings`, `check-text` and `check-lists`, each exit 0; `tests/test-checks.ps1` ("All 327 cases passed") with five new facts on the tree's own `txtsetup.oem` (the helper on a driver line of `RDCUXW2K` with its service name, after `rdcuxhci.sys`'s, no `dll` line for it there, no `[Config.rdcuhlpr]`, `RDCUXHCI` keeping its `dll` line).

## Not read yet

The readings of design record 0058, section 8, all release-blocking for task 8.3, are in the guest queue's job list of this work; none has been run.
