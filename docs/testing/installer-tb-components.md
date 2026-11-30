# The Thunderbolt and USB4 parts as the installer's components: host suite, altered copies and build

What was run for design record 0002, section 9.4 (roadmap task 11.3; questions 1278 to 1283), and what was observed. Host-only so far: nothing here was read in a guest.

## What was read

The components arrived with the installer and none was changed: the Thunderbolt and USB4 box (`inst_tb_box_default`), the XHCIPFW box (`inst_pfw_box`: shown only where the package carries its file, open only while the Thunderbolt and USB4 support is in the run), the Thunderbolt networking box (`inst_tbnet_decide`), the mark service installed at the run's end on 2000 to 10 (`mk_end_of_run`, `inst_mk_system`), their switches and their uninstall. In the arrived package check, read in `check_package`, `vxd_check_package`, `pfwsys_check_package` and `mk_install` of `src/installer/rdcu_inst_eng.c`: the connection manager is all or none by presence; `RDCUPFW.VXD` and `RDCUPFW.SYS` are checked for this release's stamp when present and are no error when absent; `tools\rdcumark\` is read only by `mk_install`, which says the package has no mark service and installs none. The package of task 9.14's whole build (`testing/cm-packages.md`) holds each of them: `98-me\cm\RDCUPFW.VXD`, `nt-x86\cm\RDCUPFW.SYS`, `tools\rdcumark\RDCUMARK.EXE` and `RDCUMK64.EXE`. In that build's local package (`out\pkg\release` of `wt/pkg914`), `RDCUPFW.VXD` holds the text `RDCUPFW.VXD 0.1.0.0` and `RDCUPFW.SYS` the text `RDCUPFW.SYS 0.1.0.0`, the stamps the two checks look for with the installer's version `0.1.0.0`, and the file versions of `rdcucm.sys` in each family folder and of `RDCUPFW.SYS` are `0.1.0.0`, read on the build host.

## What was changed

`src/installer/rdcu_inst_parts.c`: `INST_PART_PFW` and `INST_PART_MARK`, both carried; `inst_part_tb_file`, their files by family folder and the program's architecture; `inst_part_tb_verdict`, all with the connection manager and none without it; their refusals (wording approved in roadmap question 30, `scripts/arrival-installer/drafts.json`). `src/installer/rdcu_inst_eng.c`: one region in `check_package`, after the connection manager's count, which reads each part's files under the package's root and refuses before any change, naming the first file missing or, with no connection manager, the first file there (`scripts/arrival-installer/permitted-differences.json`, set `0002`). `tests/guests/installer/make_pkg.py`: `--cm` (question 1282).

## What was run

Each run below was made on the files committed as `43920899` on `wt/tb113` (the record's own wording and section 9.4's corrected after it), with the command and the line it printed as given here; the transcripts are kept outside the repository and are not cited by path.

| What | Where | Result |
|---|---|---|
| `tests/host/test_parts.c` with `rdcu_inst_parts.c` and `rdcu_inst_core.c`, GCC, `-std=c89 -Wall -Wextra -pedantic -DXHCI_HOST_TEST`, address and undefined behaviour sanitizers | the build host, under WSL | 55 checks, 0 failures; no warning from `rdcu_inst_parts.c` or the suite (104 from the arrived `rdcu_inst_core.c`, unchanged) |
| The same suite on the tree before the change (`e9ca1e71`) | the same | with that tree's `rdcu_inst_parts.c` and `.h` it does not build (`INST_PART_PFW` and `INST_PART_MARK` undeclared); with the new parts files and that tree's `rdcu_inst_eng.c`: 55 checks, 1 failure (the order in `check_package`) |
| `tests/run-host-tests.ps1 -Rebuild` with MSVC 6.0, rdc-usb-core at `16f81a9` (the commit `src/wdm/core.commit` names) | the build host | exit 0: 64 suites, each reporting 0 failures, the amd64 legs with WDK 7.1 among them; `test_parts: 55 checks, 0 failures` |
| `scripts/build-installer.ps1 -Arch x86`, then `-Arch amd64` | the build host | exit 0 each: `RDCUINST.EXE` 737,280 bytes, `RDCUSCR.EXE` 716,800, `RDCUWIZ.EXE` 811,008, `RDCUFIN.EXE` 167,936, `SETUP.EXE` 49,152; `RDCUIN64.EXE` 1,104,384, `RDCUSC64.EXE` 1,074,176, `RDCUWZ64.EXE` 1,198,592, `RDCUFN64.EXE` 221,184 (`RDCUDI.EXE`, `-Arch win16`, not built: no file it compiles changed) |
| `scripts/check-imports.ps1` | the build host | exit 0 after each architecture's build: "5 binaries within their lists" (x86), "4 binaries within their lists" (amd64); no list changed |
| `scripts/arrival-installer/arrival.py check` | the build host | 1340 permitted regions, 0 differences; guard table 0 differences (after `scripts/refresh-arrival-sha.ps1` refreshed `rdcu_inst_eng.c`'s row of `src/installer/ARRIVAL.tsv`) |
| `scripts/check-text.ps1`, `scripts/check-lists.ps1` | the build host | `OK: text check: 1239 files, ASCII with CRLF endings`; `OK: lists check: 31 ticked tasks, every summary sentence agrees` |
| `tests/guests/installer/make_pkg.py --cm` on `wt/pkg914`'s `out` | the build host | the folders as the docstring lists them: `98-me\cm\` three files, `nt-x86\cm\` five, `tools\rdcumark\RDCUMARK.EXE`; the folder deleted after |

## What the suite holds

The two parts carried. XHCIPFW: `98-me\cm\RDCUPFW.VXD` and `nt-x86\cm\RDCUPFW.SYS`, each equal to the family folder's name and its row of `instPkgFiles` (`inst_pkg_rel`), none for `nt-x64\` and no other row of the table for either name; the program's architecture does not choose it. The mark service: `tools\rdcumark\RDCUMARK.EXE` for the x86 program in `nt-x86\` and `RDCUMK64.EXE` for the 64-bit program in `nt-x64\`, none for `98-me\`, none for a family and architecture that do not go together; one file each; nothing for the UAS driver, an unknown part or an unknown family. The verdict: with the connection manager, all there, one missing, and none to read (`nt-x64\`'s XHCIPFW); without it, none there and one there; not carried, there and not there. The three refusals word for word, none where the package is whole, and no note of their own. In the engine's source: `mk_exe`'s two names and `mk_install`'s `tools\rdcumark`; in `check_package`, the connection manager's count, then the parts' files, the verdict and the refusal, all before the arrived note that the run goes on without the connection manager.

## Altered copies

Fourteen altered copies of `rdcu_inst_parts.c`, each built with the unchanged suite (GCC, WSL), each failing it: XHCIPFW not carried (1 failure); the mark service not carried (1); `98-me\` given `RDCUPFW.SYS` (2); `nt-x86\` given no XHCIPFW (2); `nt-x64\` given `RDCUPFW.SYS` (2); 98 SE and ME given the mark service (1); the mark service by family alone (1); by architecture alone (1); the index not read (2); the verdict without the connection manager (2); the verdict with either (2); the two missing texts swapped (4); no text for a file without the connection manager (1); the UAS driver taken as one of these parts (2). Fourteen of fourteen caught. The region of `rdcu_inst_eng.c` is held by the suite's reading of its order; the tree before the change fails that check (above).

## Not read

No guest. The readings still to make, as question 1283 lists them: the package check with each part removed, the Components page and the Thunderbolt and USB4 page, the install with the box ticked though QEMU has no controller, the update and the uninstall, on 98 SE, ME, 2000, XP, 7 x86, and 7 x64 and 10 x64 test-signed; and under usb4-emu with a controller found. Their rig is `tests/guests/installer/inst_run.py --tb` and `tb_9x.py`, host-tested only ([installer-tb-rig.md](installer-tb-rig.md)). The upgrade from an xHCI98 with its Thunderbolt part is unchanged and still stops (question 1281).
