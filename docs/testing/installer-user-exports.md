# The installer's x86 programs held to the user-mode exports of NT 3.1 to 4.0 and Windows 95

Step 1 of design record 0057 (its section 8; roadmap task 11.15, question 1191): the table of the systems' user-mode exports, `docs/gap-analysis/user-exports.csv`, made by `scripts/gap/userexports.py`, and the lists `scripts/imports/systems-user.list` names, held to it by `scripts/check-imports.ps1`. Build-host readings of files only, no guest and no image run: the generator reads the maintainers' media, the check reads the lists and the table, not the binaries. Host-only; not visible in a guest.

## The table, made

`python -I scripts/gap/userexports.py --media <media> --work <empty folder> --out <folder>`, from this branch, with the media of `scripts/gap/media.py`. Its output:

```
nt31: read from winnt31-wks-3.10.511.1.iso
nt35: read from winnt35-wks-3.50.807.iso
nt351: read from winnt351-wks-3.51.1057.1-en.iso
nt40: read from winnt40-wks-4.00.1381-sp1-en.iso
w95rtm: read from win95-rtm-oem.iso
w95: read from win95-osr2-4.00.1111.iso
5390 rows, 42 files
```

The tracked `user-exports.csv` is that run's file, byte for byte (SHA-256 `9c8828f85994feb99c7ed9f4fc2e0949209d6d177918a11ecb3cf7f2258468ca`); `user-exports-files.csv` (`0b7f60ae7ee3e63eefafba856af744daa5d54f628a744eac2daab0f04a237e2a`) lists the 42 files read, seven per system, with version, size, SHA-256 and where each came from. On both Windows 95 images every module came from `WIN95\WIN95_02.CAB`, and no second, different copy of one was found in the other cabinets. The versions are those of the record's table of versions, and the SHA-256 values those of the reading made for the record before the script existed (outside the repository, with the same `pe.py`).

## What the table shows for the four programs

Each row of each list looked for in the table, a single reading (a script outside the repository reading the tracked list files and the tracked table); the names not exported:

| List (rows) | NT 3.1 | NT 3.5 | NT 3.51, NT 4.0 SP1, 95 RTM, 95 OSR2 |
|---|---|---|---|
| `setup.exe-x86.allow` (50) | 7: `kernel32.dll` `FreeEnvironmentStringsA`, `FreeEnvironmentStringsW`, `GetEnvironmentStringsW`, `GetStringTypeA`, `GetVersionExA`, `LCMapStringA`; `shell32.dll` `ShellExecuteExA` | 1: `ShellExecuteExA` | 0 |
| `rdcuwiz.exe-x86.allow` (183) | 16: `comctl32.dll` `CreatePropertySheetPageA`, `DestroyPropertySheetPage`, `PropertySheetA`; `kernel32.dll` the six of `SETUP.EXE`, `GetShortPathNameA`, `GetSystemTimeAsFileTime`; `shell32.dll` `SHBrowseForFolderA`, `SHGetMalloc`, `SHGetPathFromIDListA`; `user32.dll` `GetSysColorBrush`, `SetScrollInfo` | 7: the three of `comctl32.dll`, `GetSystemTimeAsFileTime`, the three of `shell32.dll` | 0 |
| `rdcuinst.exe-x86.allow` (112), `rdcuscr.exe-x86.allow` (111) | 9: `kernel32.dll` the six of `SETUP.EXE`, `CompareStringA`, `GetShortPathNameA`, `GetSystemTimeAsFileTime` | 1: `GetSystemTimeAsFileTime` | 0 |

`comctl32.dll!#17` (`InitCommonControls`) is exported, by that ordinal, on all six. So `systems-user.list` names the four lists for `NT 3.51, NT 4.0 SP1, 95 RTM, 95 OSR2`, as the record's section 8 has it; NT 3.5 and NT 3.1 are the record's step 2.

## The generator, altered

Copies of `scripts/gap` under a scratch folder, one change each, run as above; each must stop with no table written:

| Change | Read |
|---|---|
| `NOSUCH.DLL` added to `MODULES`, NT 3.1 alone | exit 1, `not read: NOSUCH.DLL not found on winnt31-wks-3.10.511.1.iso; no table written`, nothing in the output folder |
| NT 3.1's SHA-256 in `media.py` changed in its last digit | exit 1, `not read: winnt31-wks-3.10.511.1.iso has SHA-256 ee2a2715...223c0b, expected ee2a2715...223c0c; no table written`, nothing written |
| a file left in `--work` | exit 1, `--work ... is not empty`, nothing written |
| the USB supplement (`w95supp`, a kind it does not read) added to `SYSTEMS` | exit 1, `not read: w95supp is of kind supp, not read here; no table written`, nothing written |

Three of the copies, run once unchanged (an earlier attempt whose change was not applied), each wrote both tables, 5390 rows and 42 files.

## Not run

- `scripts/check-imports.ps1`, which runs the self-test of the third map (an ordinal row held as a name is, a name missing on one system, a name a case apart, an ordinal missing, a system with no column) and holds the four lists to the table: its run was refused on the build host and is left to the batch build, which runs the check over every flavour. So the check's new code has not run anywhere yet.
- `scripts/check-text.ps1`, likewise refused, and left to the batch build.
- The whole build: left to the batch build of the repository.
- Any guest: the readings of the record's step 6 are in the branch's guest job list, not read yet in a guest.
