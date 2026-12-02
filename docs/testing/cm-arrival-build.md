# The connection manager's arrival: the pin, the arrival check and the first build

What was run for steps 2 to 4 of design record 0017's order of work (section 12), on branch `wt/cmarr`: rdc-usb-core's pin moved, `scripts/arrival-wdm` extended with the connection manager's rows, and `src/wdm/cm` arrived from xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, and built. A build record, read on the build host: nothing built here was loaded on any machine, guest or emulator.

## The commits

| Step | Commit | What |
|---|---|---|
| 2 | `5b7942e` | `src/wdm/core.commit` pins rdc-usb-core `d040af008e99101b7baf84dc6c22f14717bb2a9c` (its `dev`, with tiers A and P and their suites); the candidate's top level unchanged but for its README and manifest |
| 3 | `850e508` | `scripts/arrival-wdm`: the plan's, the map's and the permitted differences' rows; a manifest per plan row; the `same` check; questions 330 to 333 |
| 4 | this record's commit | `src/wdm/cm` and `src/wdm/rdcu_cmnet.h`; `build-wdm.ps1`'s connection-manager stage; the import lists; the settings page, the exemption rows and the check's extension (questions 334 and 335) |

## Step 2: the bus driver at the new pin

| Check | Result |
|---|---|
| `arrival.py check --core <rdc-usb-core at d040af0>` | 63 files, 385 permitted regions, 0 differences; 134 ranges moved, 3,146 field sites |
| `arrival.py --self-test` | 0 failures |
| `scripts/build-wdm.ps1` | the four images of `rdcuxhci.sys` and both flavours of `rdcuhlpr.sys` built; their sizes as at the pin before (x86 release 510,155 bytes, qemu 606,301; amd64 release 564,736, qemu 1,100,800) |
| The import check, release and qemu | every binary within its list |
| The settings check, the text check | passed |
| `tests/run-host-tests.ps1` | 30 suites, 0 failures |

## Step 3: the arrival check

Run as `scripts/arrival-wdm/README.md` gives it, `--core` naming a checkout of rdc-usb-core at the commit `src/wdm/core.commit` pins, `--source-repo` a clone of xHCI98; the files written by `arrival.py make` with the plan's sources named (never a plain `make`, which would write every file of the plan again).

| Check | Result |
|---|---|
| `arrival.py --self-test` | 0 failures, the new cases included (the manifests of a plan, a row in a manifest the plan does not put it in) |
| A trial arrival, `arrival.py check` | 128 files, 624,791 code tokens, 509 permitted regions in 46 files, 93 line rules, 0 differences |
| A token planted outside a comment of an arrived file (`static int cmPlanted;` in `rdcu_cm_thr.c`) | 1 difference, named at its line; a comment planted in the same place, 0 |
| `arrival.py same` on the core's `cm/cm_query.h` and `src/include/rdcu_cm_query.h` | agree in code, the map applied; a `#define` planted in a copy of the second, a difference at its line (exit 1) |
| The names of design record 0017, section 5.2, and question 331's, against `docs/names-to-avoid.md` | no collision |
| xHCI98's provenance record, section 2a | names none of the arriving files; `rdcu_cm_cfgmg.h` carries facts of the Windows 98 SE DDK's headers |

The Stor98 channel's removal (section 3.8): 10 files changed by regions (`cm.h`, `cm_cfgwk.c`, `cm_eject.c`, `cm_ejectos.c`, `cm_entry.c`, `cm_nhi.c`, `cm_oscnt.c`, `cm_reenum.c`, `cm_rirqos.c`, `cm_thr.c`); the other files that name Stor98 in code (`cm_noirq.*`'s binding of a function to `stor98.mpd`, `cm_cfgmg.c`'s record) keep it, not being the channel (questions 330, 332 and 333). A search of the arrived code for `CmNvlink`, `CM_NVLINK`, `cm_nvlink`, `stor98cm`, `STOR98LS` and `cmNv` finds nothing.

## Step 4: `rdcucm.sys` built

`scripts\build-wdm.ps1`, the four flavours, each from the stage `out\wdm\stage\<arch>-<flavour>-cm` (`src/wdm/cm/README.md`, "The build"):

| Image | Bytes | Compiler or linker warnings | Imports (pairs) |
|---|---|---|---|
| x86 release (MSVC 6.0, Windows 2000 DDK) | 644,015 | 0 | 65 |
| x86 qemu | 645,969 | 0 | 66 |
| amd64 release (WDK 7.1, `x64 WNET`) | 696,320 | 0 | 58 |
| amd64 qemu | 1,158,656 | 2: C4996 and C4995 on `ExQueueWorkItem` and `ExInitializeWorkItem` deprecated, in `rdcu_cm_filt.c`, as the bus driver's amd64 qemu build has them | 59 |

For comparison, xHCI98's own build of `xhcicm.sys` at that commit (`xhci98-3.6.0.0-reference-build.md`): x86 release 659,184 bytes, amd64 release 710,144. The difference is the Stor98 channel's two files and its calls, which are not carried.

| Check | Result |
|---|---|
| The core's `cm/cm_query.h` against `src/include/rdcu_cm_query.h` (B3), at each of the four builds | agree in code |
| The import check, release and qemu, against `rdcucm.sys-x86.allow` and `rdcucm.sys-amd64.allow` | every pair in its list, each list's rows all imported: xHCI98's lists less `ExRegisterCallback` and `ExUnregisterCallback`, which only the channel imported |
| `rdcucm.sys-x86.allow` held to the export tables of 98 SE and ME (`systems-9x.list`) | passed |
| The bus driver's four images and the helper, built in the same run | as at step 2 |
| The arrival check | 128 files, 509 regions, 0 differences |
| The settings check | 183 settings, each written by its driver's installation file or exempted by a row with its evidence, and documented; the check's self-tests, its new cases among them, pass |
| The text check | passed |
| `tests/run-host-tests.ps1` | 30 suites, 0 failures (no suite of the connection manager yet: step 5) |
| `tests/test-checks.ps1` | 180 of 182 cases pass; the two that fail are the packages' clean fixtures (`111-pkg-clean`, `113-pkg-next-header-comment`), which lack the EHCI driver's images `make-packages.ps1` has asked for since the EHCI package's merge; this branch touches neither `make-packages.ps1` nor that fixture, and the two were not run on `dev` to compare |

**B2 (no xHCI98 name left in an image or INF), not yet met.** The images carry `xHCI98` once, the XDomain vendor text of tier A (`tbt_icm.c`, `tbt_u4cm.c`, rdc-usb-core's), which rdc-usb-core's arrival kept; and the INFs' comment lines still name xHCI98's files and records, as every arrived file's comments do until they are rewritten (change 7), as the bus driver's were after its arrival. Neither is a name Windows shows or the code uses. Of the comments, only the dates xHCI98's carried (22 lines in 16 files) and one working note's wording were taken out after the arrival, as no tracked file here carries a date; each such row of `src/wdm/cm/ARRIVAL.tsv` says so, and the arrival check, which compares code alone, is unchanged by it.

## After `dev` merged in

`dev` (`abcb03c`) merged into the branch: `src/wdm/core.commit` takes `dev`'s pin, rdc-usb-core `90f20c14f1d5d2fff4d4b87a13dcb10ecbd4ef1c`, of which `d040af0` is an ancestor and whose `candidate/xhci98/cm` and `net` are the same as at `d040af0`. The installer's map (`scripts/arrival-installer/renames-additions.json`) carried five file-name rows and five include guards of the `src/include` headers that `scripts/arrival-wdm/renames-additions.json` now carries too, which its reader refuses as rows twice: the guards are dropped from it, and its file-name rows extend the connection manager's to C strings, the one context they added.

| Check | Result |
|---|---|
| `arrival-wdm` check at `90f20c1`, and its self-test | 128 files, 538 permitted regions, 135 ranges moved, 0 differences; 0 failures |
| `arrival-installer` check | 100 files in 5 folders, 868 permitted regions, 0 differences; guard table 0 differences |
| `arrival-nt` check, the NT plan and the EHCI plan, each at its folder's pin with WINUSB 1.4's mirror | 16 files, 0 differences; 1 file, 0 differences |
| `arrival-vxd` ranges check at `src/vxd`'s pin with WINUSB's mirror, and its self-test | 0 failures; 0 failures |
| `scripts/build-wdm.ps1` | `rdcucm.sys` x86 release 644,015 bytes, qemu 646,001, amd64 release 696,320, qemu 1,158,656, warnings as above; `rdcuxhci.sys` x86 release 512,043, qemu 608,285, amd64 release 566,784, qemu 1,103,872; both helpers; the two `cm_query.h` agree |
| The import check, release and qemu | 5 binaries within their lists, each flavour |
| `tests/run-host-tests.ps1` | 33 suites, 0 failures |
| The settings check, the text check | 183 settings, passed; 816 files, passed |
| `tests/test-checks.ps1` | all 185 cases pass |

## Not run

The host suites of tier B, `test_cm_ports` and what `test_inst` gains (step 5); `RDCUPFW.VXD`, `RDCUPFW.SYS` and the mark service (steps 6 to 8); any reading (steps 11 and 12). xHCI98's own connection-manager build and suites as the reference (step 1) were not re-run here: its images' sizes are those of `xhci98-3.6.0.0-reference-build.md`.

## Kept-child work-item warnings (record 0136)

Built with `scripts/build-wdm.ps1 -Target Cm` at the pin in
`src/wdm/core.commit`, with the Windows 2000 DDK and MSVC 6.0 for x86
and WDK 7.1 `x64 WNET` for amd64. Read the console, each complete
`build*.log` and any `build*.wrn` and `build*.err` files. The baseline
with the pragmas had zero compiler and linker warnings. Removing only
the pragmas reproduced C4996 (`ExQueueWorkItem`) and C4995
(`ExInitializeWorkItem`) in amd64 qemu. Its warning file listed both
and the build's warning check refused publication. The other three
configurations had zero diagnostics. Only the checked WDK invocation
defined `DEPRECATE_DDK_FUNCTIONS`.

| Final image | Bytes | Compiler or linker warnings | Imports (pairs) |
|---|---:|---:|---:|
| x86 release | 694,443 | 0 | 67 |
| x86 qemu | 696,395 | 0 | 68 |
| amd64 release | 716,800 | 0 | 63 |
| amd64 qemu | 1,195,008 | 0 | 64 |

The import check passed for all four images. The final x86 filter
objects match the baseline in 38 code sections (6,428 bytes and 303
relocations per flavour). Both x86 images match after excluding PE
timestamps, checksum and debug metadata. The amd64 images changed
with the work-item migration. The normal WDK console summary counted
eight missing PATH entries per amd64 flavour. Re-running the two
staged WDK builds with the existing `-CleanPath` option removed
those notices and still gave zero diagnostics. The host runner passed the
22 legs named `test_cm*` and `test_trwcm`, including the kept-child
state cases in `test_cm_ports`. No guest was run. Not shown: the amd64
kept-child route runs only on Windows 8.1 x64, and its inline and queued
destruction and the work item allocation failure path were checked in
source only; no guest leg covers 8.1 x64 (record 0136).
