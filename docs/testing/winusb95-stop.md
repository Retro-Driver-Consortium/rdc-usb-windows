# The Windows 95 WINUSB stop

Design record 0061, section 13 (roadmap tasks 19.2 and 25.7; question 1434): the Windows 95 install stops before any change where WINUSB is installed, naming WINUSB and `UNINUSB`. Host readings only; nothing here was read on a Windows 95 system. The stop, its host cases and the fixtures it ran on were removed (question 2160; maintainers: "Drop the detection"); this record is history.

## What was run

`tests/host/test_w95.c` on `src/installer/rdcu_inst_w95.c` with `rdcu_inst_stk.c` and `rdcu_inst_core.c`, from the fixtures of `tests/host/fixtures/winusb95/` (the program's first argument names another folder; its default is `fixtures/winusb95` of the suite's own folder, where `tests/run-host-tests.ps1` runs it):

- built with WSL's gcc (`-m32 -std=c89 -pedantic -Wall -Wextra`, with the warnings of `rdcu_inst_core.c` that this suite never raised before left as warnings): `test_w95: 287 checks, 0 failures`;
- built with MSVC 6.0 (`cl /nologo /W3 /WX /Za`): `test_w95: 287 checks, 0 failures`; the two runs above are the branch's, before seven cases were added in the batch (a line longer than 511 characters read as not read where no mark is in the part read); with those, built with WSL's gcc (`-m32 -Wall`) in the batch: `test_w95: 294 checks, 0 failures`, MSVC 6.0 left to the batch's host suites;
- `rdcu_inst_w95w.c`, the file that reads the system and makes the stop, compiled alone with MSVC 6.0 (`cl /nologo /W3 /WX /c`) with no warning. The whole installer build and the `.ps1` checks were not run in this branch: the batch's build runs them.

What the new cases hold: each of the fourteen fixtures gives the answer its README expects (present for the two `SYSTEM.INI`, two `CONFIG.SYS` and two registry samples that name WINUSB, not present for the others); shapes the fixtures do not hold (blanks round the equals sign, the section's case, a drive in the path, a longer name and a name that only ends alike, another key, a section that ended, a bare CR, `DEVICEHIGH` with `/L:` and `SIZE=` tokens before and after the equals sign, an option with no space before it, `INSTALL=`, a second word); a controller's mark (no `Driver` value an absence, the named key not there a failed read, the loader, no `DevLoader`); the verdict (each mark alone, none, each read failed alone, SYSTEM.INI's failing while another mark is found, all three failed); a folder and a file that is not there as failed reads, and a failed read giving the verdict that stops the run; the texts (present, unread, none, cut short).

## Altered copies

Nineteen copies of `rdcu_inst_w95.c`, each with one change, each built with the suite and run; each fails the suite:

| Change | Read |
|---|---|
| any section counted for `SYSTEM.INI` | 2 failures |
| the value compared whole, not by base name | 2 failures |
| `win4g.vxd` looked for | 8 failures |
| the name matched by its start | 3 failures |
| the key compared with case | 1 failure |
| `DEVICEHIGH` not taken | 3 failures |
| `CONFIG.SYS` value compared whole | 5 failures |
| `CONFIG.SYS` name matched by its start | 4 failures |
| options taken into the name | 1 failure |
| options after the equals sign not skipped | 1 failure |
| options before the equals sign not skipped | 1 failure |
| a driver key that is not there taken as absent | 1 failure |
| no `Driver` value taken as a failed read | 3 failures |
| `DevLoader` compared with case | 2 failures |
| `DevLoader` taken where it starts with `*` | 2 failures |
| a failed read taken as absent | 5 failures |
| a failed read overriding a mark found | 1 failure |
| only `SYSTEM.INI` counted | 3 failures |
| `UNINUSB` left out of the text | 1 failure |

A further change, taking a `;` line out of the `SYSTEM.INI` reader, left the suite passing: a `;` line is neither a section nor a `key=value` pair for the reader, so the test was redundant; it was removed and a comment says why.

## Not read

- The glue in `rdcu_inst_w95w.c` (which files are read, `CONFIG.SYS` on the Windows drive and on `C:`, the stop's place before the helper starts, the exit code) has no host suite: it needs the registry and the helper. Its rules are the pure readers' above; the glue is read by the build and by a guest.
- A Windows 95 with WINUSB installed: no system was read; the fixtures are cut from WINUSB 1.4-pre's documents and source (`gap-analysis/winusb-95-install.md`), not exports. The guest leg is for the final round.
- The `.ps1` checks, the whole installer build and Open Watcom were not run in this branch.
