# The USB Tree on Windows NT 3.1 to 4.0 and Windows 95: design record 0065

Design record 0065 (roadmap tasks 19.3 and 25.7; questions 1655 to 1662): `RDCUTR32.EXE` on NT 3.5 to 4.0 and Windows 95 under rdc-winwdm, its walk over rdc-winwdm's list of hosted devices, its doors through `WINWDM.386`'s gateway, its removal by rdc-winwdm's request, its icon and window, and the names NT 3.5 and NT 3.1 lack bound at run time. Host-only so far; not read yet in a guest.

## What the systems' files say

Read on the build host from the maintainers' media, nothing run (design record 0065, "What it was written from"):

- No `CFGMGR32.DLL` or `SETUPAPI.DLL` in the `I386` folder of NT 3.1, 3.5 or 3.51, nor in the `WIN95` cabinets of Windows 95's first release or OSR2 (7-Zip's listings).
- NT 4.0 SP1's `CFGMGR32.DLL` (SHA-256 `a992b1c4eb3a8070e862d8a4b438de3207836111273187770f74dcce6c9f46d7`) exports 149 names, `CM_Locate_DevNodeA` and the walk's routines among them, and not `CM_Request_Device_EjectA` or `CM_Query_And_Remove_SubTreeW`; its `SETUPAPI.DLL` (`0fdf29385c0c87a8023d778849fa81078bc93b814a3d3b681f476fccd1c5df3f`) exports `SetupDiGetClassDevsA` and not `SetupDiEnumDeviceInterfaces` (their export tables read with a script).

## The import check

- **Before the change**, by `scripts/imports/rdcutr32.exe-x86.allow`'s 220 rows held to `docs/gap-analysis/user-exports.csv` (a script over the two files): none missing on NT 3.51, NT 4.0 SP1, 95 RTM and 95 OSR2; 6 on NT 3.5; 19 on NT 3.1 (the record's section 2).
- **After it**, `check-imports.ps1 -Report` on the built images: `RDCUTR32.EXE` imports 214 names, `RDCUTR64.EXE` 233. Gone from both: `GetShortPathNameA`, the five `SHELL32` names (`ShellExecuteA` stays, every system exporting it) and `DrawFrameControl`, `DrawIconEx`, `FindWindowExA`, `LoadImageA`, `SetMenuDefaultItem`, `SetWindowRgn`; from `RDCUTR64.EXE` also `GetVersionExA` and `LCMapStringA`. `RDCUTR32.EXE` still imports `GetVersionExA` and `LCMapStringA`, though no call in `src/tree` reaches them now but through the run-time look-up: they are taken to be the static C runtime's (inferred, as record 0057, section 3 found). New: `EnterCriticalSection`, `InitializeCriticalSection` and `LeaveCriticalSection` (the first and last already imported by `RDCUTR64.EXE`), `ShellExecuteA`, `DrawIcon`, `GetClassInfoA`.
- `check-imports.ps1` (no switches) exits 0: "5 list(s) of systems-user.list, every row exported on each system named", the Tree's list now named for NT 3.5, NT 3.51, NT 4.0 SP1, 95 RTM and 95 OSR2; "RDCUTR32.EXE (x86): 214 imports, each in its list"; "RDCUTR64.EXE (amd64): 233 imports, each in its list".

## The host suite

`tests/host/test_trwcm.c` on `src/tree/rdcu_tr_wcm.c`: 138 checks, 0 failures, built with gcc (`-std=c89 -pedantic -Wall -Wextra`, no warning) on the build host. What it holds is the record's section 8 list.

Altered copies of `rdcu_tr_wcm.c`, each one change, each compiled with the suite (gcc) and the suite then run on its own with a 20-second limit, its exit status kept: 31 copies, every one compiled; 29 end with failed checks (exit 1 to 27, the summary line printed), 2 end by a crash (a line deeper than its parent's next read: exit 139, a segmentation fault; an id field's NUL not required: exit 134, an abort); none survives, none timed out. The changes: the hash's basis; its case folding; a `removed` node kept; an odd indent read; a line deeper than its parent's next read; the `&` of the hashed form; a key one character past its bound; a record count one past the answer; a parent loop not cut; a failed node's problem; the removable bit; a new id given a handle when the slots are full; handle 0 taken; `rdcuehci`'s controller not given its compatible id; an empty form matched; a key two nodes have taken as one's; a hashed form over the parent's first form only; a form past the parent's last made; the `class:` value taken one character early; a `caps:` of other than eight digits taken; `G` taken as a hexadecimal digit; Windows 95's capabilities taken without bit 1; their shift one bit off; a removed node's child kept; the instance's end read past its `]`; the instance path's `&`; a cut answer's last line read; a PCI node's key not its instance id; `DN_DRIVER_LOADED` left out of a started node's status; `no-driver` read as `failed`; an id field's NUL not required.

The whole runner, `tests/run-host-tests.ps1` with MSVC 6.0 (`/Za` where the runner asks it): of its 102 suites and legs, 94 pass with 0 failures, `test_trwcm` among them (138 checks); the 8 amd64 legs (`test_plat`, `test_platp`, `test_csvc`, `test_cm_breq`, `test_cm_irq`, `test_streams_map`, `test_usbd`, `test_wsvc`) were not run, the runner finding no WDK 7.1 under the worktree's `tools` folder; none of them builds a file this record changes.

## The build

`scripts/build-tree.ps1` with MSVC 6.0 and WDK 7.1 from the build host's kits: exit 0, `RDCUTR32.EXE` and `RDCUTR64.EXE` built, `rdcu_tr_wcm.c` and `rdcu_tr_wcmw.c` among the units (`/W3 /WX`).

## The arrival check

`scripts/arrival-installer/arrival.py check`: 0 differences once the regions of `rdcutree.c`, `rdcu_tr_snap.c`, `rdcu_tr_cmsw.c`, `rdcu_tr_netw.c` and `rdcu_tr_popw.c` are recorded (this branch's fragment of `permitted-differences.json`, set `0065`; three earlier include regions joined with this record's include lines in the shared file) and the five rows of `src/tree/ARRIVAL.tsv` brought up to date by `refresh-arrival-sha.ps1`.

## NT 3.1: the runtime unit (design record 0057, section 13)

The seven names MSVC 6.0's static C runtime imports and NT 3.1 lacks (`CompareStringA`, `FreeEnvironmentStringsA` and `W`, `GetEnvironmentStringsW`, `GetStringTypeA`, `GetVersionExA`, `LCMapStringA`) are now supplied by the runtime unit, `src/installer/rdcu_rt31.c` and `rdcu_rt31w.c`, through the import names of `tr_rt31.obj`, which the build writes. Host-only; not read in a guest.

- **The build.** `scripts/build-tree.ps1 -Arch x86` with MSVC 6.0, on the build host in one local slot: exit 0, `RDCUTR32.EXE` 733,184 bytes, `rdcu_rt31.c` and `rdcu_rt31w.c` among the units that compile (`/W3 /WX`). `RDCUTR64.EXE` was not built again; nothing of its build changed. `scripts/build-installer.ps1 -Arch x86`: exit 0, `RDCUINST.EXE`, `RDCUSCR.EXE`, `RDCUFIN.EXE`, `RDCUWIZ.EXE` and `SETUP.EXE` built, the unit in each but `RDCUFIN.EXE`.
- **The import check.** `check-imports.ps1` (no switches) over the six x86 images: exit 0, "5 list(s) of systems-user.list, every row exported on each system named", the Tree's list now named for NT 3.1 too. `RDCUTR32.EXE` 207 imports, `RDCUINST.EXE` 107, `RDCUSCR.EXE` 106, `RDCUWIZ.EXE` 178, `SETUP.EXE` 45, `RDCUFIN.EXE` 110, each in its list. The first five equal their lists' rows, the seven names (six for `SETUP.EXE` and the window) gone and `SETUP.EXE`'s `SetLastError` added. The image without the unit (this branch's base, `RDCUTR32.EXE` of design record 0065's build) held to the new list fails on exactly the seven names.
- **What each program still lacks on NT 3.1**, its list's rows held to `docs/gap-analysis/user-exports.csv` (a script over the two files):
  - `RDCUTR32.EXE`: none.
  - `RDCUINST.EXE` and `RDCUSCR.EXE`: `GetShortPathNameA` and `GetSystemTimeAsFileTime`.
  - `SETUP.EXE`: `ShellExecuteExA`.
  - `RDCUWIZ.EXE`: ten, the window's (design record 0057, section 3).
  
  So the Tree now loads by imports on NT 3.1, and the installer's programs do not yet.
- **The image's header.** Subsystem version 4.0, operating-system version 4.0, section and file alignment 4096 (read from `RDCUTR32.EXE`). Whether NT 3.1 starts a 4.0 image is reading 1190-R, owed.
- **The host suite.** `tests/host/test_rt31.c` on `rdcu_rt31.c`: 63 checks, 0 failures, built with gcc (`-std=c89 -pedantic -Wall -Wextra -Werror`). In the whole runner, `tests/run-host-tests.ps1` with MSVC 6.0, it gives the same 63 checks, 0 failures; the runner exits 0, with 105 suites and legs each at 0 failures. Twelve altered copies of `rdcu_rt31.c`, one change each, were compiled with the suite and run: nine end with failed checks. The other three are equivalent to the original:
  - the NT build's 15-bit mask, which the NT branch already ensures (bit 31 clear);
  - less-or-equal where the bytes are known to differ;
  - a byte of 80h, which no class takes either way.
- **The arrival check.** `arrival.py check`: 126 files, 0 differences. The unit's files are this project's own; no arrived file changed.

## Not read

Nothing here is read on any of the systems: the Tree's start on NT 3.5, 3.51 and 4.0 and Windows 95, rdc-winwdm's answers as the Tree reads them, the gateway's opens, the removal, the icon and the window. The readings planned are the record's section 8, in the lane's guest job list for the release's final round.
