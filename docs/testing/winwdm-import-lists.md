# The import lists held to what rdc-winwdm answers

The check of design record 0053, section 5 (roadmap task 25.3, question 1110): `scripts/check-imports.ps1` holds every row of each list `scripts/imports/systems-winwdm.list` names to `docs/gap-analysis/winwdm-names.csv` on the systems named. Build-host readings only, no guest and no image: the check reads the lists and the table, not the binaries. Host-only; not visible in a guest.

## The check over the tracked lists

`scripts/check-imports.ps1 -Path scripts/imports/README.md`, run from the branch's worktree (the path a file that is no image, so that the run does only the list checks and then fails on that file, as the check does on any file it cannot read). Its output:

```
OK: import check: 4 list(s) of systems-9x.list, every row registered on each system named
OK: import check: 4 list(s) of systems-winwdm.list, every row answered on each system named
```

So `rdcuxhci.sys-x86.allow` (77 rows), `rdcuehci.sys-x86.allow` (58), `rdcucm.sys-x86.allow` (68) and `rdcuusbd.sys-x86.allow` (2) are answered on every Windows 95 and NT column named for them, and the self-test of the list reader and of the two export checks passed (it runs first, on every run, and stops the check on a failure). `systems-9x.list`'s check is the one it was, with its wording passed as defaults.

## Altered copies

Each a copy of `scripts/imports` and `docs/gap-analysis/{wdm9x.csv,winwdm-names.csv}` under a scratch root, one change each, the branch's script run with `-Root` at the copy; each must fail:

| Change | Read |
|---|---|
| `ntoskrnl.exe!ExRaiseStatus all` added to `rdcuusbd.sys-x86.allow` | Failed: `is answered neither by rdc-winwdm nor by the system on 95 RTM, 95 OSR2` |
| `ntoskrnl.exe!NoSuchName all` added to the same list | Failed: `is in no row of the table (run scripts\gap\winwdm.py again)` |
| `rdcuwtst.sys-x86.allow 95 RTM` added to `systems-winwdm.list` | Failed: `ntoskrnl.exe!_except_handler3` and `ntoskrnl.exe!ExRaiseStatus`, each `is answered neither by rdc-winwdm nor by the system on 95 RTM` |
| `rdcuwdm.sys-x86.allow needed by` added to `systems-winwdm.list` | Failed: `'needed by' is not a system of the export table` |

## The table, made again

`python -I scripts/gap/winwdm.py` against rdc-winwdm `b265e7a` and rdc-usb-class-drivers `1372957`, into a scratch file: the same counts of missing names per image and system as section 5 of the study names for this project's images (`rdcuxhci.sys`, `rdcuehci.sys`, `rdcucm.sys`, `rdcuusbd.sys`: 0 on every system), and against the tracked table every system column the same; three rows differ in `needed by` alone (`KeInitializeDpc`, `KeInitializeTimer`, `KeSetTimer`, which name `rdcuehci.sys` in the new file). The tracked table is not changed here. The comparison is against the table at `d5e85405`; the merged table includes those three updates from the task 25.1 study update.

## Not run

The whole build, which runs this check for each flavour over the built images: left to the batch build of the repository.
