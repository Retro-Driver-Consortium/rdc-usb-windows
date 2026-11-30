# Design record 0025, section 9.2: `rdcuxhci.sys`'s `DriverEntry` with no registry path

What was run for design record 0025, section 9.2 (task 2.12; questions 1304 to 1306), on branch `wt/hcdplat`: the build host only, no guest, no machine, no emulator. Every run once. Host-only, not visible in a guest: no system the image was read on gives it no registry path (the record's section 9.2, its table), and with a path the call passes the same text and length as before.

| Check | Result |
|---|---|
| `tests/host/test_platp.c` with `src/wdm/rdcuplat.c`, gcc under WSL, `-std=c89 -Wall -Wextra -pedantic` | x86 leg (no `_WIN64`): 13 checks, 0 failures; 64-bit leg (`_WIN64` defined): 7 checks, 0 failures; no warning |
| `tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0; WDK 7.1 for the amd64 legs) | exit 0; 66 suites, each 0 failures; `test_platp` 13 checks and `test_platp-amd64` 7, `test_plat` 37 and `test_plat-amd64` 32 among them |
| `scripts/arrival-wdm/arrival.py check` | 162 files, 512 permitted regions in 58 files (511 at the base, `afddda9`), 129 line rules; `src/wdm/rdcu_hcd_entry.c` no difference. 2 differences, both in `src/wdm/txtsetup.oem` (the line naming `USBSTOR.SY_` and the line `driver = d2, usbstor.sys, usbstor`), the same 2 at the base: not of this change |
| `scripts/refresh-arrival-sha.ps1` | 1 row refreshed, `src/wdm/rdcu_hcd_entry.c` in `src/wdm/ARRIVAL.tsv`; 16 manifests, 315 rows read |
| `scripts/check-platform.ps1` | 321 C files, 90 uses of `IoIsWdmVersionAvailable`, each listed: no use added or removed |
| `scripts/check-imports.ps1` | the three system lists pass; no binary built, nothing checked. The change calls only `RdcuPlatInit`, which is in the image (`rdcuplat.c`): no import is added |
| `scripts/check-text.ps1`, `scripts/check-lists.ps1` | passed: 1266 files, ASCII with CRLF endings; 33 ticked tasks, every summary sentence agrees |

**The suite.** `test_platp` calls `RDCU_PLAT_INIT_PATH` as `DriverEntry` does, with a structure of a `UNICODE_STRING`'s members and no system header. x86 leg: no path, under NT's selector and under VMM's 0x0028, is neither kernel, the facts `00080003` and `00280003`; NTKERN's path is the VMM, NT's is NT, with their facts; no path after a path reads the facts again; a path of length 0, and one with a length and no text, are no form; a length shorter than the text is the length read, not the text. 64-bit leg: no path is NT, the facts `00000002`; NT's path is NT, `00000202`; a length with no text is NT with no form.

**Altered copies.** Nine copies of `src/wdm/rdcuplatp.h`, each built with the suite on both legs (gcc under WSL) and run; not tracked. Eight fail the x86 leg: the call made only with a path, stage 1's form (3 failures; 3 on the 64-bit leg); the text never passed (5; 1); the length never passed (5; 1); `MaximumLength` passed for `Length` (2; 0); the length in characters (1; 0); the test of the pointer turned about (the leg stops with a fault, exit 139, on both); no call at all (10; 6); the length 2 bytes longer (1; 0). One passes both legs: a length other than 0 passed with no path, which `RdcuPlatPathForm` reads as no path whatever the length, so no caller can see it.

**WINUSB 1.4-pre.** Not looked at: `src/wdm/rdcu_hcd_entry.c` arrived from xHCI98 (`src/hcd_entry.c`; `src/wdm/ARRIVAL.tsv`), and `rdcuplat.*` and `rdcuplatp.h` are this project's own, so no file changed here came from WINUSB.

**Not run:** any build of `rdcuxhci.sys` (the batch's whole build takes this branch), so no object comparison and no import check of the image; any guest.
