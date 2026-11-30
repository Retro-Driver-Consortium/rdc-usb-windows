# Design record 0025, section 9: stage 6, `rdcuhlpr.sys`

What was run for design record 0025, section 9, stage 6 (task 2.12; the helper's two uses and `DriverEntry`), on branch `wt/wplat`: the build host only, no guest, no machine, no emulator. Every run once.

| Check | Result |
|---|---|
| `scripts/check-platform.ps1` | not run (this lane cannot run the PowerShell checks, and the repository has no Python twin); the list `scripts/platform/wdm-version.allow` goes from 34 rows and 54 uses to 32 rows and 52 uses: `rdcu_hlpr_entry.c`'s two rows, one of (1, 0x10) and one of (6, 0), are out, and the file holds no `IoIsWdmVersionAvailable` |
| `scripts/arrival-wdm/arrival.py check`, rdc-usb-core at the pin `687bc2f` | 162 files, 565 permitted regions in 70 files (564 at the base), 133 line rules; 0 differences |
| `scripts/refresh-arrival-sha.ps1` | not run (PowerShell); a Python twin in the lane's scratch recomputed the `sha256_here` column: 15 manifests, 288 rows read; 2 rows refreshed, `src/wdm/hlpr/rdcu_hlpr_entry.c` and `src/wdm/hlpr/sources` |
| `tests/host/test_hlpr.c`, gcc under WSL, `-m32 -std=c89 -pedantic -Wall -Wextra -Werror` | 9 checks, 0 failures |
| `scripts/check-text.ps1`, `scripts/check-lists.ps1`, `scripts/check-imports.ps1`, `scripts/check-arrival-sha.ps1` | not run (PowerShell; no Python twins in this repository) |

**The suite.** `test_hlpr` (new) reads `src/wdm/hlpr/rdcu_hlpr_entry.c` as it stands, comments and blanks taken out, and holds `DriverEntry` to design record 0025, section 9, stage 6: no use of `IoIsWdmVersionAvailable` left; `RDCU_PLAT_INIT_PATH(RegistryPath)` read first, before the flavour marker's strings, and `RegistryPath` not marked unused; the load refused unless the kernel is surely NT (`if (!RdcuPlatIsNt())` returns `STATUS_NOT_SUPPORTED`); and the MSI pair asked of `MmGetSystemRoutineAddress`, once each, with no version test before them.

**Altered copies** (gcc under WSL; each copy built or read with the suite and run; not tracked). Five copies of `rdcu_hlpr_entry.c`, each failing (1 or 2 failures): the kernel gate on the WDM version again; `RDCU_PLAT_INIT_PATH` removed; the MSI pair behind `IoIsWdmVersionAvailable(6, 0)` again; the gate on `RdcuPlatIsVmm`; a new use of (1, 0x10) added. Three copies of `test_hlpr.c` with one expectation each mutated wrong, each compiling and failing: the no-version check expecting one use, the gate's site expecting another status, the pair's count expecting three.

**WINUSB 1.4-pre.** Not looked at: `rdcu_hlpr_entry.c` arrived from xHCI98 and the two lines changed are in regions this project added there (`scripts/arrival-wdm/permitted-differences.json`), not WINUSB's code.

**Not run:** any build of `rdcuhlpr.sys` (the batch's whole build takes this branch), so no object comparison, no import check of the image, and no compile of `rdcu_hlpr_entry.c` beyond what `test_hlpr` reads as text; any guest. The readings the stage's row asks before it is merged are not read yet in a guest: on Windows 2000, XP, 7 and 10 x86, the helper bound with the timer and routine services, and the MSI service on 7 and 10, listed here for the final smoke round.

**The image's imports.** The import check of the built `rdcuhlpr.sys` found `IoIsWdmVersionAvailable` still imported: the image's import table lists it among the names `wdmsec.lib`'s `IoCreateDeviceSecure` object brings (`ZwSetSecurityObject`, `SeCaptureSecurityDescriptor` and the rest), and no source of the helper calls it any more (`test_hlpr` holds that). `scripts/imports/rdcuhlpr.sys-x86.allow` therefore keeps its row, now `optional` and attributed to that library object, as that file does for the library's other names.
