# The build of dev after the merges of wt/installer-2, wt/urb32 and wt/nt-class

What `scripts\build.ps1` and the other checks gave on `dev` at commit `f7dc937`, the head after the merges of `wt/installer-2` (the installer's change sets 7 to 9), `wt/urb32` (design record 0005, step 1) and `wt/nt-class` (design record 0006). Each branch had passed the build on its own; this is the first build of the three together. **Nothing here was read on a guest or a machine**: this record is of the build, the checks and the host suites alone. Run once.

## Answer

- `scripts\build.ps1`, whole, with the checks' self-tests: **BUILD PASSED**, at the first run, with no change to the tree. The merges left nothing to repair.
- The host suites, the four arrival checks and their self-tests passed.
- `out\` was emptied before the build, so every figure below is of this build.

## What it was built against

| Part | Read from |
|---|---|
| rdc-usb-core for `src\wdm`, `src\nt`, the settings check, the host suites and the arrival checks | a detached worktree at `3daf9d1ba44433c23dd98f124872a3025c5aeb5d`, the commit the three `core.commit` files name (`-CoreDir`, `--core`) |
| rdc-usb-class-drivers for `src\nt` | a detached worktree at `3aaa208`, the commit `src\nt\class.commit` names (`RDCU_CLASS_DIR`) |
| rdc-usb-core for `src\vxd`, `src\installer` and `src\tree` | the sibling checkout, at `fdc97bdcba3fe4500d354361dd5d56aad4db9045`: `scripts\build.ps1` hands these three steps no core folder. `git diff --quiet 3daf9d1 HEAD -- candidate src/include src/common src/uhci` in it found no difference, and `build-vxd.ps1` printed the same of its three folders, so what these steps read is the pinned commit's |
| WINUSB 1.4's and WINUSB's sources for the `src\nt` and `src\vxd` arrival checks | the sibling checkout's mirrors `external/USBNT` and `external/WINUSB` (`--source-repo`); a worktree does not hold them |

The pin files were not changed. Toolchains: MSVC 6.0, the Windows 2000 DDK, the NT 4.0 DDK, WDK 7.1, Open Watcom 2, NASM and the extracted Windows 98 DDK, each named by its environment variable (`docs/build-and-test.md`).

## The binaries

| File | Bytes | Imports | SHA-256 |
|---|---|---|---|
| `out\wdm\x86\release\rdcuxhci.sys` | 439,948 | 74 | `e41ded4da4336226452525a8f7b3276e7b4f015cf77e99bc8e67f255a74f3594` |
| `out\wdm\x86\qemu\rdcuxhci.sys` | 535,278 | 75 | `7713f1340484953fff4b6aa5d635c9e7acadd3ec00916fb6d1d7181d8a05b3f2` |
| `out\wdm\amd64\release\rdcuxhci.sys` | 500,736 | 65 | `131418c11809a6d0e6924826ce30e077bf1cb545302fa52c3e69165ff441c12a` |
| `out\wdm\amd64\qemu\rdcuxhci.sys` | 991,744 | 66 | `d0802d6257e6e521f68ad97ed5c1f5c93c8456f4616c53ec1259dc12ad8925ad` |
| `out\wdm\x86\release\rdcuhlpr.sys` | 13,568 | 35 | `a44d2f017664be03a10bb55c5ade7f30156f4231a8336151641dea7f889f44dc` |
| `out\wdm\x86\qemu\rdcuhlpr.sys` | 13,824 | 39 | `3dffd62c4b1ab835f69ba2403c685c3230a3f25e99de1c071e06ed495b7a30ed` |
| `out\nt\x86\rdcuusb.sys` | 205,920 | 67 | `182a45b678cf3f4265a75f7dd1ea60083b8d6206b071f7b2ba4fb1fbf331dc5c` |
| `out\nt\x86\rdculog.exe` | 3,584 | 8 | `2d0657c9c13a2be4a6879f8243574c4afbba50e5d6b7e30d570d239910f89e8b` |
| `out\vxd\x86\RDCUHCD.VXD` | 37,717 | 16 service calls | `f1b3ef6df2b1bb86a62ab7cd7b709d29bf597c9bf6ead273c95a6474546dc468` |
| `out\installer\x86\RDCUINST.EXE` | 581,632 | 112 | `ad3eb425ad7e65b634b4af74add1a7d2bb884fabc0dc2776d07e4e2ebcb80a43` |
| `out\installer\x86\RDCUWIZ.EXE` | 638,976 | 182 | `597064a5e3d506aedc068dcfeb2de8b700cc09a136dfd8bec3be9ee3711095cd` |
| `out\installer\x86\SETUP.EXE` | 49,152 | 50 | `4a6a6578884ee3df39611a08b278c3f4290fcc53456107c8ed15b7c91e001549` |
| `out\installer\amd64\RDCUIN64.EXE` | 864,768 | 128 | `3554c5cc3630e65c57775cf8cf51ed7066a73be8631bcc51a8e7cffb40cf219f` |
| `out\installer\amd64\RDCUWZ64.EXE` | 935,936 | 197 | `3d650e8cb56b19db708dca4a80d87b8b3a40c6baabb9f52e30d643d7a648dcb5` |
| `out\installer\win16\RDCUDI.EXE` | 17,422 | 26 | `edfafefae8de3d8fb6a4215ee31e357d41847bc4ba89acf8a9772db207723d3f` |
| `out\tree\x86\RDCUTREE.EXE` | 700,416 | 219 | `5898eca14cb553db0061604720c2068d6165a93860511b808e19b65fbf4eb2a7` |
| `out\tree\amd64\RDCUTR64.EXE` | 947,712 | 242 | `5092210488e5956ea7e3ce9c4682377eac77c152fec15b4ebf4044e9d33894fe` |

The import check counts 14 binaries in each flavour: the eleven that have no flavour and the three of `out\wdm` of that flavour.

The installation files beside them: `rdcuxhci.inf` x86 47,981 bytes (`c3cd1a59f546c910dcac867f1e5fcb2f7d72ffc7a64740539661d919887c7da3`) and amd64 11,869 bytes (`e0791879dc04f2f6fbef1a233f06d102490058871114b5b0c0379958242ca498`), each the same in both flavours; `RDCUHCD.INF` 1,739 bytes (`c285b91a0f6c578423dbe591a1fffa04555c3366fb78fc18a4730a1d373238a0`). The build stamps `rdcuxhci.inf`'s `DriverVer`, so its hashes are of this run.

`RDCUHCD.VXD` and `RDCUHCD.INF` are byte for byte those of `merge-wdm-vxd-reread.md`; `rdcuusb.sys` has the size the build of `wt/nt-class` gave (205,920 bytes).

Compiler and linker warning lines, as the build counts them: `rdcuxhci.sys` x86 release 281, x86 qemu 283, amd64 release 0, amd64 qemu 8; `rdcuhlpr.sys` 0 in both flavours; `rdcuusb.sys` 0.

## The checks

| Check | Read |
|---|---|
| `tests\test-checks.ps1` (in the build) | All 171 cases passed |
| `scripts\check-text.ps1` (in the build) | 505 files, ASCII with CRLF endings |
| `scripts\check-settings.ps1` (in the build) | 113 settings, each written by its driver's installation file or listed as written by the driver itself, and documented; 63 names of parts not arrived (`scripts\settings\not-arrived.allow`), 18 sites whose value names are data (`scripts\settings\data-names.allow`) |
| `scripts\check-imports.ps1`, flavour release and flavour qemu (in the build) | 14 binaries within their lists, each flavour; the counts are in the table above |
| `tests\run-host-tests.ps1` | 20 suites, 0 failures: `test_wizlay` 208 checks, `test_di` 297, `test_dijob` 89, `test_trpop` 207, `test_trctx` 21, `test_trpsw` 57, `test_tr` 2,030, `test_trreg` 672, `test_trred` 167, `test_trdiag` 196, `test_ej9x` 272, `test_mark` 240, `test_silent` 1,201, `test_silreg` 18, `test_x98` 47, `test_infours` 4, `test_nusb` 1,319, `test_stk` 182, `test_parts` 13, `test_urbx` 40 |
| `scripts/arrival-wdm/arrival.py --self-test`, `check` | self-test 0 failures; 56 files, 321,599 code tokens compared, 146 permitted regions in 24 files, 50 line rules, 0 differences; moves into rdc-usb-core: 7 sources, 1 moved whole, 67 ranges moved; field moves: 4 entries, 150 fields, 2,857 sites in 24 files |
| `scripts/arrival-nt/arrival.py check` | 12 files, 19,965 code tokens compared, 155 permitted regions in 7 files, 11 line rules, 21 rename rows, 0 differences |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; ranges check 0 failures |
| `scripts/arrival-installer/arrival.py check` | 99 files in 5 folders, 764,509 code tokens compared, 776 permitted regions, 3 line rules, 0 differences; guard table: 52 names of the maps, 50 read by `src/installer/rdcu_inst_x98.c`, 2 listed as not read, 0 differences |

After the checks `git status` showed no changed and no new file.

## Not read

- Any image on a guest or a machine; the merged images' readings are those of the branches' own records.
- `wt/installer-3` is not in this tree.
- A build against the cores' later commits; the pins stand as they were.
- A second run.
