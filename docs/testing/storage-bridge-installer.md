# The installer's storage bridges on Windows 98 and ME

The 98/ME storage bridge (design record 0063; class design record 0034, section 2.12; roadmap questions 1473 to 1475): the pure rule `inst_pdr_way` and the line `inst_pdr_line` in `src/installer/rdcu_inst_cls.c`, held by `tests/host/test_cls.c`; and the pair's copies as one transaction, their order, their marker and their rollback, `inst_pdr_stage` in `src/installer/rdcu_inst_pdr.c`, held by `tests/host/test_pdr.c` over a file set of its own. These suites run on the host only. See [Guest readings](#guest-readings) for the installer readings. The standalone compiler checks below covered the engine's calls into the module, its marker operation and its `pdr_remove`. The batch's whole build compiles and links them.

## What was run

- `tests/host/test_pdr.c` with `rdcu_inst_pdr.c`, from the runner's stage (the test folder with `installer` beside it): `test_pdr: 22989 checks, 0 failures` under gcc 32-bit and 64-bit (WSL, `-std=c89 -pedantic -Wall -Wextra -Werror -Wno-unused-parameter`), under MSVC 6.0 (`/W3 /WX`) and under Open Watcom 2 (`wcl386 -wx -we -bt=nt`).
- The file set: each file a name and its bytes; `Flush` writes a file and its name through, `Seal` writes the marker's byte through; a run can be made to fail at any operation that changes or writes through a file, or stopped there as by a power loss (a copy then torn), and with `LoseDrops` the stop also undoes, latest first, every deletion, rename and copy that no `Flush` of the name it touched wrote through since, as changes still in the cache would be lost; a `Seal` can be made to report a failure after its byte was written, that byte then not written through until a `Flush` of the marker; what is not written through stays so from one run to the next until a stop. Its watch counts every state, after each change and after each stop, in which the INF at its place is a package's beside a port driver that is not that package's, or none.
- The checks: a first install (both files put, nothing left beside them); an upgrade (both replaced, the previous copies gone once both are in); the port driver's copy failing on a first install (no INF published, nothing kept) and on an upgrade (both previous files back, nothing left); the INF's copy failing on an upgrade (both previous files back) and on a first install (no half pair left); a copy of other bytes for the port driver and for the INF; the port driver already the package's with the INF failing (the port driver left as it was); both already the package's (no file changed); a file in use (a step, the previous pair stays); a comparison that cannot be read (the file replaced, the copy not kept, the previous pair back); a marker that cannot be read and two markers (the run stops, no file changed); a marker that cannot be made (the files renamed aside go back); an upgrade from a first package to a second stopped with the second's port driver put and both previous files aside under the marker, then a run of a third package whose INF fails (the first package's pair back, whole); the copies a completed transaction left (dropped, the pair kept); a file renamed aside before the marker, then the run stopped (put back first).
- And, from each of the nine states the two places can be in (absent, another package's file, this package's file, for each), with the stop's lost deletions and without: a run stopped at each of its operations; then a run of the same package and one of another package whose INF fails (the pair the stopped run found, whole, with nothing beside it, or the stopped run's own pair where it stopped after its seal), one whose comparison cannot be read (the same), one that completes (its pair and nothing else), and a second stopped run at each of its operations followed by a run that fails at its INF (the pair found, whole); each operation failing alone, then the next runs (the pair the failed run ended with, then the next package's pair and nothing else); and the INF's copy failing with each operation of the putting back failing too, or the run stopped at it with its deletions kept or lost (what was not put back finished by the next run); any operation failing and then any later operation of the same run, then a run whose INF fails stopped at each of its operations with what was not written through lost, then a run whose INF fails (a whole pair); a seal that reports a failure, with its byte written and without (nothing put back, the marker kept, the next run ending with a whole pair, the one the seal decided or, where its byte was lost before the next run wrote it through, the previous one); the INF already the package's while the port driver is replaced, with the port driver's copy failing (both previous files back); `inst_pdr_recover` alone, as the engine runs it before the package's files, after a run stopped at each operation (the pair found, or the stopped run's own after its seal, and nothing else); and `inst_pdr_remove`, the uninstall, from each whole state, from a run stopped at each of its operations with its changes kept and lost, and from a run whose seal failed with its byte written and without: alone (nothing left), failing at each of its own operations (it says so) and then run again (nothing left), and stopped at each of its operations with what it had not written through lost and then run again (nothing left), the watch counting no state with an INF beside a port driver it did not come with, or none. From each state that is a whole pair or a port driver alone, the watch counted no state with the INF beside another package's port driver. Read from `rdcu_inst_eng.c` as it stands: `pdr_install` stages through the module, copies nothing itself, keeps the previous files beside their places, makes the marker beside the port driver, gives the writes through, the seal and the names on the way out, and finishes a stopped run before it looks at the package's files; `pdr_remove` takes the pair away through `inst_pdr_remove`, deletes none of it itself, and removes nothing after a pair the module could not take away.
- `tests/host/test_cls.c` with `rdcu_inst_cls.c`, `rdcu_inst_stk.c` and `rdcu_inst_core.c`, in the runner's stage under gcc 32-bit: `test_cls: 165 checks, 0 failures`. The compiler's `-Wno-missing-field-initializers`, `-Wno-overlength-strings` and `-Wno-unused-function` are for `rdcu_inst_core.c`'s baseline warnings, untouched here; no other flags were added.
- The installer's arrival check (`scripts/arrival-installer/arrival.py check`): the engine's lines for the bridge recorded as permitted regions of change set 0063 (the include, the declarations and the plan's call folded into the regions already at those places; the install's call, the uninstall's two calls and the functions as regions of their own), the manifest's row of `rdcu_inst_eng.c` brought up to date by `scripts/refresh-arrival-sha.ps1`, into this branch's fragment: 115 files, 1458 permitted regions, 0 differences; the guard table 0 differences.
- `rdcu_inst_eng.c` compiled with `rdcu_inst_pdr.c`, not linked or run: MSVC 6.0 `/W3 /WX /c`, and WDK 7.1's amd64 compiler `/W3 /WX /O2 /MT /c`; no warning.

## The altered copies

Twenty-seven altered copies of `rdcu_inst_pdr.c`, each compiled with the suite under gcc 32-bit and each failing it:

| Copy | Change | Failures |
|---|---|---|
| no marker recovery | a marker a stopped run left not acted on | 9260 |
| seal ignored | a sealed marker taken as unsealed | 4381 |
| new file kept | a port driver that had no previous copy not taken away when the pair is put back | 1864 |
| marker always TX0 | the marker's name not saying which files had no previous copy | 1996 |
| copies dropped before the seal | the `.OLD` copies deleted before the marker is sealed | 9710 |
| old copy always dropped | with no marker, a `.OLD` dropped even when its file is absent | 1803 |
| unreadable comparison same | a comparison that cannot be read taken as the same | 248 |
| copy not compared | a copy taken as installed without being written through and compared | 2476 |
| INF first | the INF put before the port driver | 10523 |
| no unmove | the files renamed aside not put back when the marker cannot be made | 7 |
| no marker | no marker made | 4077 |
| two markers guessed | two markers taken as one | 2 |
| stuck marker dropped | the marker taken away though the port driver could not be put back | 422 |
| unmove INF first | the files renamed aside put back the INF first | 156 |
| INF withdrawn by deletion | the INF taken away by a deletion alone, not by a rename written through | 197 |
| marker disposed by deletion | the marker taken away by a deletion alone | 449 |
| INF restored before the port driver | the INF's previous copy published before the port driver is back | 6574 |
| seal failure rolls back | a seal reporting a failure followed by a putting back | 24 |
| same INF left | the INF already the package's left out when the port driver takes part | 27 |
| `.NEW` dropped unflushed | a `.NEW` found by the recovery deleted without being written through first | 14 |
| in place not written through | a file found in its place with no marker not written through again | 3 |
| uninstall without recovery | the uninstall not finishing what a stopped run left first | 1806 |
| uninstall port driver first | the uninstall taking the port driver away before the INF | 4154 |
| uninstall INF by deletion | the uninstall taking the INF away by a deletion alone | 107 |
| uninstall goes on | the uninstall taking the port driver away though the INF would not go | 642 |
| recovered seal not written through | a marker read as sealed acted on before it is written through | 98 |
| old copies by deletion | a completed transaction's `.OLD` copies taken away by a deletion alone | 45 |

Five altered copies of `rdcu_inst_cls.c`, rebuilt against `test_cls` in the stage at `fedfc06b`, each failing it: 98 not staged, 2 failures; ME not staged, 1; 95 staged, 1; NT staged, 2; the wrong line, 1. `rdcu_inst_cls.c` and `test_cls.c` changed since in the record's number and then in the line's text and two width checks (below); these five were not run again.

## The plan's line and the console's width

The console's self-test (`RDCUINST.EXE /selftest`), run in emulators on XP and on 98 SE (single readings), failed its ordinary pass: "2 lines needed the console's wrap". The two were this bridge's plan line on the 98 SE screens, `inst_pdr_line`'s text printed under "Storage bridge:" after two spaces, 99 columns, which the console wrapped. The line now reads "rdcumsio.pdr copied to SYSTEM\IOSUBSYS, rdcumsio.inf to the INF folder" (72 columns with its indent), and `tests/host/test_cls.c` holds both of `inst_pdr_line`'s texts within the console's width with that indent (`test_cls: 187 checks, 0 failures` under gcc and MSVC 6.0); an altered copy that makes the line a word too wide fails that check alone. The self-test was not run again on the corrected images.

## Guest readings

In the single `98se-uas-r4` QEMU emulator reading, the package carried both IOS bridge pairs. The installer planned both bridges, and after restart the Bulk-Only and UAS fixtures each bound with its own INF and PDR and an IOS disk child at problem 0. The separate `98se-uninstall-r6` emulator reading observed uninstall removing both bridges from a working installation. See the [installer function-driver emulator readings](installer-function-drivers-emulator.md).

Not read: the bridge install and uninstall on ME, the UAS drive letter, the console self-test on the corrected images, or recovery of the bridge file transaction after a power loss on FAT, including removal of files left by a stopped run.

## The UAS bridge (design record 0063, section 7)

The second row of the table of bridges, `rdcuasio.inf` and `rdcuasio.pdr` (questions 1631 to 1634), with the engine's plan, install and uninstall over every row. The host readings for the second row follow. The Windows 98 SE readings above cover its installation and removal.

- `tests/host/test_cls.c`: `test_cls: 202 checks, 0 failures` (185 before the row) under gcc 32-bit with the flags above, and under MSVC 6.0 by `tests/run-host-tests.ps1 -Rebuild`.
- `tests/host/test_pdr.c`: `test_pdr: 23008 checks, 0 failures` (22989 before), with `two_bridges` (the two transactions over one file set) and the engine's reading of `pdr_install`, `pdr_install_row`, `pdr_remove` and `pdr_remove_row`, under gcc 32-bit and 64-bit (`-std=c89 -pedantic -Wall -Wextra -Werror -Wno-unused-parameter`) and under MSVC 6.0 by the runner.
- `tests/run-host-tests.ps1`: 101 suites, each `0 failures` (93 rebuilt with `-Rebuild`; the 8 amd64 suites in a second run once WDK 7.1 was found under `tools\`).
- `scripts/build-installer.ps1`: exit 0, its 10 programs built (x86, amd64 and win16), every unit compiling; `scripts/check-imports.ps1`: the 10 binaries within their lists.
- The installer's arrival check: the engine's changed lines joined into the permitted region of change set 0063 by `arrival.py regions --merge`, the manifest row of `rdcu_inst_eng.c` refreshed into this branch's fragment: 126 files, 1641 permitted regions, 0 differences; the guard table 0 differences.

Eleven altered copies, each built with its suite under gcc and each failing it: of `rdcu_inst_cls.c` against `test_cls`, the UAS bridge said as not served on 95 (3 failures), its port driver named as the storage bridge's (4), the 95 rule ignoring the row (2), the line of every row the first row's (1), the UAS bridge not staged on ME (1); of `rdcu_inst_eng.c` against `test_pdr`, the install stopping after the first row (1), the install over one row (1), the row's port driver path the first row's (1), the row's way the first row's (1), the uninstall of the first row alone (1), the uninstall's INF path the first row's (1).
