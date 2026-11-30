# The mark service arrives: the arrival check, the build, `-selftest` and the checks

Step 8 of design record 0017, section 12 (roadmap task 9.7), on branch `wt/pfw9`: xHCI98's safe-removal mark service arrived in `src/wdm/mark` from xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, its `xhcimark` folder, with its Stor98 fallback removed (section 3.9), and built. A build record, read on the build host: neither image was registered or run as a service on any machine, guest or emulator; `-selftest` and the two refused switches touch no device, service or registry.

## The reference

xHCI98's `xhcimark.c` at that commit, built with MSVC 6.0 and its `build.cmd`'s options in a copy of that commit's files: `-selftest` **239 checks, 0 failures**. The same file with the Stor98 block cut out, built the same way, the trial of section 3.9: 239 checks, 0 failures. Its `check-imports.ps1` was not run; its rule is the import lists' (below).

## The arrival check

After the merges of the development branch at `c3eaae0` and `4c9e008`:

| Check | Result |
|---|---|
| `scripts/arrival-installer/arrival.py check` | 111 files in 6 folders, 887,003 code tokens, 1,122 permitted regions, 3 line rules, 0 differences; the guard table 0 differences |
| `scripts/check-arrival-sha.ps1` | 281 rows of 12 manifests, each SHA-256 its file's |

`rdcumark.c` differs from `xhcimark.c` by rows of the maps and 23 regions, each with its reason (`src/wdm/mark/ARRIVAL.tsv`): the Stor98 fallback and its callers' calls (question 703), the two values' names (question 705), the service's display name and its program's name in the texts it prints. Its comments, which the check does not compare, name this project's files, values and mutexes and carry no date; so does the manifest's, which the resource compiler embeds in both images.

## The build

`scripts/build-mark.ps1`, against rdc-usb-core at the commit `src/wdm/core.commit` names, from `obj\pins`: `6e13f166bf98` before the merge of `4c9e008`, `6e960adf2fb5` after it, with the same results:

| Image | Bytes | `-selftest` | Imports |
|---|---|---|---|
| `out\wdm\mark\x86\RDCUMARK.EXE` | 184,320 | 239 checks, 0 failures | 108, `KERNEL32` and `ADVAPI32` |
| `out\wdm\mark\amd64\RDCUMK64.EXE` | 211,968 | 239 checks, 0 failures | 120, `KERNEL32` and `ADVAPI32` |

Each also refused an unknown switch and `-selftest` with another switch with exit 1, as the script requires. The count is the reference's and the trial's.

## The import lists

`scripts/imports/rdcumark.exe-x86.allow` and `rdcumk64.exe-amd64.allow`, drafted with `check-imports.ps1 -Report` from these images: each image imports exactly its list's rows, every one of `KERNEL32` or `ADVAPI32`, as xHCI98's `check-imports.ps1` requires of the modules. They are not held to the systems' export tables (no such table for 2000 to 10 is in this repository).

## The names check (B2)

The first reading of the two images found the manifest's comment (two strings in each, naming `xhcimark`), renamed in the comment, and strings of the files the service links. After the merge of the development branch, which names the USB Tree RDC USB Tree in the installer's sentences, 29 of those remain, none of them the service's own: 12 of the installer's `rdcu_inst_core.c` in each image, and of the pure half `rdcu_mark_core.c` 3 in `RDCUMARK.EXE` and 2 in `RDCUMK64.EXE`. Each is a row of `scripts/names/kept.allow` (question 730). Then: 2 images, 29 kept strings, no other name.

## A check is shown to stop (B4)

Each change in a copy of the lists, the check run on the two images:

| Change | Result |
|---|---|
| `kernel32.dll!DeviceIoControl` made a comment in the x86 list | stopped: the import "which rdcumark.exe-x86.allow does not allow" |
| the kept row of `Remove xHCI98 USB 3 drivers` in `RDCUMARK.EXE` taken out | stopped: the string "names xHCI98" |
| a kept row for a string `RDCUMK64.EXE` does not hold added | stopped: "the row is stale" |
| a row `advapi32.dll!RegFlushKey`, which the image does not import, added to the amd64 list | not stopped: with `-Path`, the import check does not refuse a row its image does not import |

## The settings check

The service hands one value name the check cannot read to its own record reader, `mk_rec_get`, in `mk_inventory`: a device instance id, the name of a mark's record under `Services\rdcumark\Marks`. It is a row of `scripts/settings/data-names.allow`, of the kind `device id`. `scripts/check-settings.ps1`, with the core at `6e960adf2fb5`: 211 settings, 2 names of parts not arrived, 21 data-name sites; it passes. A value of question 706 counts as read only where it reaches a registry read: two programs that each write it and neither reads it fail, a case of `tests/test-checks.ps1`, whose 264 cases pass.

## The host suites

`tests/run-host-tests.ps1`, with the core at `6e960adf2fb5`, after the merge of `4c9e008`: 48 suites, 0 failures; `test_mark` 240 checks, 0 failures, the pure half's count before this step (Q11).

## The functions compared

Section 3.9's comparison, by a one-off script on the build host: each top-level function of `xhcimark.c` (git blob `b10ad0f3ef909c8d0457b76d385a2d0d14ce4583`) and of `rdcumark.c`, its comments removed, compared as C tokens, the strings and names of `xhcimark.c` first given the map's names (`ARRIVAL.tsv`'s renames). `xhcimark.c` has 148 functions, `rdcumark.c` 109:

| Result | Functions |
|---|---|
| Only in `xhcimark.c` | 40: the 39 of the Stor98 block and `mk_s98_spend` |
| Only in `rdcumark.c` | `mk_within`, the tokens of `mk_s98_within` but its name |
| In both and different | `mk_restart`, `mk_br_restart`, `mk_unit_spend`, `mk_unit_spent`, `mk_br_gate` and `mk_poll_run`, each at the places of section 3.9's table alone (the `mk_mark_rerun` calls and the handle `sm`, the `mk_s98_spend` calls, the read of the fallback's table, `mk_within` for `mk_s98_within`, `mk_s98_prune` and `mk_s98_poll`); `mk_params`, at the two values' names (question 705); `main` and `mk_usage`, at the program's name and display text in the strings they print (change 1) |
| The same | the other 99 |

Section 3.9's list of changed functions did not name `mk_params`, `main` and `mk_usage`; their differences are the regions of question 705 and of change 1, which the arrival check holds.

## Not done here

- The whole build (`scripts/build.ps1`) on this tree as it stands: a run at `786eda5`, before the data-name row, passed the checks' self-tests and stopped at the settings check's data-name site above, fixed since; the whole build is left to the next run of it.
- E5 of section 11.3, the service registered, started and stopped on 2000 to 10: needs a guest, and no package carries the service yet (step 10).
