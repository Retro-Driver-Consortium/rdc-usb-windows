# The streams extension on rdcuxhci.sys (design record 0011, section 9, items 1, 2 and 6)

`IOCTL_RDCU_STREAMS_EXT` (QUERY, DECLARE, READ) served at dispatch under the controller lock (`hcdStreamsExtIoctl`, `src/wdm/rdcu_hcd_urb.c`), its pure half `src/wdm/rdcu_sext.c`, the endpoints' declared flags kept on the PDO and passed by `hcdCfgStaticStreams` to the open in place of 0 (`HcdStreamsDeclTake`), dropped after a select that closes their pipe and at the PDO's removal (`HcdStreamsDeclDrop`, `hcdPdoNotesReset`), the `usbdx.ext` note and the `streams.ext.*` counters; roadmap task 5.1. Read on the build host alone; not read in a guest.

The core read: rdc-usb-core at `4fc6603c7d50fcde0921a8ac7bb1efeae37e69b4` (`src/wdm/core.commit`).

## The host suite

`tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0, `/W3 /WX /Za`; WDK 7.1 for the amd64 legs): 105 suite runs, each an `OK:` line of the run's log with 0 failures, among them `test_sext` on x86 and on amd64, 184 checks each. `test_sext.c` holds the unit's sizes against the structure of each target (0x24 and 0x28 bytes; `Status` ending at 0x1C and 0x20), the header's checks, the version rule, each operation's answer for 19 rows of what the driver half can see (section 5.2's table: a gone device, an endpoint or not, streams open or not, acknowledged or not, a flagged controller or not), the two halves of `Flags`, what a DECLARE keeps, the IRP status of every answer, the note's packing, and which declarations a select drops (a served `SELECT_CONFIGURATION` every one, a served `SELECT_INTERFACE` its interface's, a refused select only those whose pipe is no longer open, never one of another device record).

## Altered copies

Twenty-six altered copies of `src/wdm/rdcu_sext.c`, each built with `tests/host/test_sext.c` by GCC (`-m32 -std=c89 -fsanitize=address`) and run; the unaltered copy passed (184 checks, 0 failures) and every altered copy failed:

| Altered | Failures |
|---|---|
| a `Size` short of version 1 taken | 2 |
| the signature not checked | 2 |
| version 0 taken | 1 |
| READ refused as an operation | 2 |
| the higher version answered | 3 |
| a gone device answered | 9 |
| QUERY answering no count | 3 |
| DECLARE with streams open recorded | 4 |
| DECLARE on a handle that is no endpoint recorded | 2 |
| DECLARE answering no controller flag | 3 |
| READ answering the controller flag for the acknowledgment | 3 |
| READ with none open served | 1 |
| the client's half of `Flags` dropped | 3 |
| a bus bit the client set kept | 1 |
| a bus bit kept by DECLARE | 1 |
| `ALREADY_OPEN` mirrored as `STATUS_INVALID_PARAMETER` | 1 |
| a gone device not winning over a refusal | 2 |
| the note's fields wrapped, not saturated | 1 |
| the note's fields swapped | 3 |
| the amd64 width answered with x86's size | 1 |
| a refused select dropping every entry | 2 |
| a served `SELECT_INTERFACE` dropping every entry | 1 |
| a served `SELECT_INTERFACE` keeping its own interface's | 1 |
| an entry of another device record kept | 2 |
| an entry whose pipe closed kept | 2 |
| a refused select keeping nothing | 2 |

The driver half (the dispatch, the controller lock, the PDO's entries, the select's call of the drop, the open's flags) has no host suite; it is read by section 10's test client, which is not written yet.

## The build and the checks

- `scripts/build-wdm.ps1 -Arch x86`: `rdcuxhci.sys` x86 release 554,317 bytes (270 compiler or linker warning lines) and qemu 651,613 bytes (272), with the helper, the connection manager, USB4 networking, `RDCUPFW.SYS` and `RDCUMARK.EXE`, each OK. No warning line names `rdcu_sext.c`, and none of `rdcu_hcd_urb.c`'s falls in the lines this branch adds (the warnings are the `volatile` qualifier ones, C4090 and C4024, that the files carried before). amd64 not built here.
- `scripts/arrival-wdm/arrival.py check`: 160 files, 581,535 code tokens compared, 1341 permitted regions in 71 files, 138 line rules, 0 differences. This branch's regions of `rdcu_hcd_urb.c`, `rdcu_hcd_cfg.c`, `rdcu_hcd_pdo.c`, `rdcu_hcd_log.c` and `rdcu_hcd.h`, and the line rule of `src/wdm/sources`, are in its fragment; two regions of `rdcu_hcd_urb.c` are changed in the shared list, the same lines with this branch's text added. The manifest rows were refreshed by `scripts/refresh-arrival-sha.ps1`.
- `scripts/check-irql.py`: 32 files, 1164 functions, 0 gaps.

## Not read

- In a guest: the extension through a client (record 0011, section 10's test client in `tests/guests`, not written), the acknowledgment of a declaring client on a flagged controller (fault 33 of the test build in QEMU), and a declaration dropped, or kept, by a select. These readings are owed in release 1 under [roadmap task 5.1-R](../roadmap.md) (question 2025).
