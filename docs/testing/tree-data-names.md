# The USB Tree's data names and its settings key

A reading, made on the build hosts, of the change in design record 0002, section 2 that gives the 32-bit Tree's own data its new name `RDCUTR32` (questions 1146 to 1148): the report and snapshot files, the default snapshot base, `RDCUTR32-SET`, `RDCUTR32 ANSWER`, the settings key `HKCU\Software\RDC\RDCUTR32`, the move of an earlier build's key `HKCU\Software\RDC\RDCUTREE` into it at the Tree's start, and the uninstall's removal of both keys and of a copy left under `RDCUTREE.EXE`. Host-only so far. Not read yet in a guest (section "Not read").

## What was read

| | |
|---|---|
| This repository | branch `wt/trname2` (from `wt/trname-w` `9e5dd5e3`, `dev` `d3b417e3` merged in) |
| rdc-usb-core | `16f81a9`, the dev checkout, for the arrival check and the builds |
| The suite | `tests/host/test_trkey.c`, linked with `src/installer/rdcu_inst_trkey.c`, run by `tests/run-host-tests.ps1`; the sources it reads are staged by the runner (`tree`, `installer`) |
| Compilers | gcc under WSL, for iteration and the altered copies; MSVC 6.0, the runner's own leg, on the second build host with `-Rebuild` |

## What the suite holds

| Part | Checks |
|---|---|
| The move (`inst_trkey_move`, over an in-memory model of the two keys) | no old key: nothing; an old key and no new one: every value copied, the old key deleted; both keys: a value the new key holds kept (question 1147), the rest copied; an empty old key: deleted; an old key that does not open: `INST_TRKEY_UNREAD`, nothing written; a value not read: the enumeration stopped and the old key kept; a value not written: the old key kept, and at the next start moved without writing a value twice; the old key not deleted: kept, deleted at the next start; the old key gone by the deletion (another copy of the Tree moved it): moved; more values than the bound: kept; the bound's own count: moved; a value of the largest size and the unnamed value: copied whole; a value past the buffer, and a size answered past the buffer: nothing written, the old key kept |
| The removal (`inst_trkey_remove`) | both keys deleted, one, none; a deletion refused: said, the other key still deleted; `/list`: each key looked for, nothing deleted; a key not read, and a deletion refused, given in the state returned (the suite does not read the uninstall's console lines) |
| The sources as staged | the stems the same width; `INST_TREE_KEY`, `INST_TREE_KEY_OLD`, `INST_TREE_EXE_OLD`; no `RDCUTREE` in `rdcutree.c`, `rdcu_tr_core.c`, `rdcu_tr_set.c`, `rdcu_tr_snap.c`, `rdcu_tr_cms.c`, `rdcu_tr_cmsw.c`, `rdcu_tr_core.h`, `rdcu_tr_log.h`; the Tree's key taken from the installer's name; the snapshot's files, base and help under `RDCUTR32`; `RDCUTR32 ANSWER` and `RDCUTR32-SET`; the move in `WinMain` before the tray's and the window's first read of the settings; the uninstall removing the keys after the Tree's copies are closed and under the lock, and only when every copy answered closed (`tray_remove_in` and `tray_old_exe_remove` each answer it, `tray_remove_in` on NT for a copy renamed `.DEL` too), else keeping the keys and setting the flag that keeps Setup and its records; a copy of `RDCUTREE.EXE` neither deleted nor deleted at the restart setting that flag too; `/list` saying which keys would go, the earlier file name removed in the run and in `/list` |

## Result

- gcc under WSL: `test_trkey: 117 checks, 0 failures` (exit 0).
- MSVC 6.0 on the second build host, at `2c9efa30`: `OK: test_trkey: test_trkey: 117 checks, 0 failures`, among 61 suites of `tests/run-host-tests.ps1 -Rebuild`, each `OK` (`test_tr` 2,063 checks and `test_trrst` 297, both 0 failures; the runner's exit 0, 36 s).

## The suite against faults

Twelve altered copies of `src/installer/rdcu_inst_trkey.c`, each built and run once (gcc under WSL), each failing the suite (exit 1; the failures counted in brackets): a value the new key holds overwritten (5); `HaveNew` answering "not known" taken as absent (2); the old key deleted after a value failed (7); no read past the bound (1); the enumeration going on past a value it could not read (2); the old key absent at the deletion counted as kept (1); an old key that does not open taken as no key (1); a copied value not counted (9); the removal deleting the new key twice and not the old (5); `/list` deleting (2); a refused deletion counted as done (2); a size past the buffer accepted (3). The last was not caught at first: the model never answered a size past its buffer, so the case "a size answered past the buffer" was added to the suite, after which it failed as required. Six altered copies of the staged `src/installer/rdcu_inst_eng.c`, each failing the suite (1 failure each): the keys removed whatever the copies answered; a copy of `RDCUTREE.EXE` not deleted without the flag that keeps Setup's records; the earlier file name's answer not gathered; the tool's own close not taken; a running `.DEL` not asked to close; an absent tool answering closed whatever its `.DEL`. These hold the source's order and words, not its behaviour on a machine. The copies were not tracked; in the last run of all eighteen the suite gave 117 checks unaltered.

## Builds and checks

On the second build host, from the branch's own clone at `2c9efa30` with rdc-usb-core `16f81a9`, each step run once: `scripts/build-installer.ps1` exit 0 (every program: x86, amd64 and win16); `scripts/build-tree.ps1` exit 0 (`RDCUTR32.EXE` 712,704 bytes, `RDCUTR64.EXE` 973,312 bytes); `scripts/check-imports.ps1` exit 0, the 10 binaries built within their lists, `RegDeleteKeyA` the one new row of `rdcutr32.exe-x86.allow` (220 rows) and `rdcutr64.exe-amd64.allow` (243); `scripts/check-text.ps1`, `check-lists.ps1`, `check-paths.ps1` exit 0; `scripts/check-settings.ps1` exit 0, with one new row of `scripts/settings/data-names.allow` for the value reader of `rdcu_inst_trkeyw.c` (`w_io` hands `w_have_new` to the move, which the check cannot follow; the names it reads are the Tree's own values, enumerated). `scripts/check-names.ps1` exit 1, on outputs of a whole build this run did not make (`rdcucm.sys`, `rdcupfw.sys`, `RDCUPFW.VXD`, `RDCUNVSD.VXD`, `RDCUMARK.EXE`, `RDCUMK64.EXE`) and the kept rows that name them; none is a file of this change, and the whole build is left to the batch.

The installer's and the Tree's arrival check (`scripts/arrival-installer/arrival.py check`): 0 differences (115 files, 1,329 permitted regions; the guard table 0 differences), with the code this change adds to `rdcu_inst_eng.c` and `rdcutree.c` recorded as regions of `permitted-differences.json` (set `0002`) and the arrival manifests' rows refreshed by `scripts/refresh-arrival-sha.ps1`.

## Not read

- No guest. The move of an earlier build's key on Windows 98 SE (one key every user shares) and on NT, the uninstall's removal of both keys and of `RDCUTREE.EXE`, and `/list`'s lines are not read yet in a guest. The reading is listed for the guest rounds: on 98 SE, the old key present with the Tree's values before the Tree's first start, the new key holding them and the old key gone after it, both gone after the uninstall; the same on XP SP3 for one user's key.
- `rdcu_inst_trkeyw.c`, the half on `HKEY_CURRENT_USER`, is built and its imports checked, but not run: the suite runs the pure half over a model.
