# The connection manager's packages: cm\ folders, tools\rdcumark and the check of instPkgFiles

Step 10 of design record 0017, section 12 (roadmap task 9.14), with task 13.6's packaging step (RDCUQUAL), on branch `wt/pkg914` at `78fed8a2`. Host-only: built and checked on the build host; nothing of the package has been read in a guest yet (section 11.3's E1 to E7 wait for step 11).

## What was changed

`scripts/make-packages.ps1` writes, in each flavour's package, each part when its source is in the tree:

| Folder | Files | Source |
|---|---|---|
| `98-me\cm\` | `rdcucm.inf`, `rdcucm.sys`, `RDCUPFW.VXD` | `out\wdm\x86\<flavour>\cm\`; `out\vxd\x86\` (qemu: `out\vxd\x86\qemu\`) |
| `nt-x86\cm\` | `rdcucm.inf`, `rdcucm.sys`, `rdcucmf.inx`, `rdcuhlpr.sys`, `RDCUPFW.SYS` | `out\wdm\x86\<flavour>\cm\`, `out\wdm\x86\<flavour>\`, `out\wdm\x86\<flavour>\pfw\` |
| `nt-x64\cm\` | `rdcucm.inf`, `rdcucm.sys`, `rdcucmf.inx` | `out\wdm\amd64\<flavour>\cm\` |
| `tools\rdcumark\` | `RDCUMARK.EXE`, `RDCUMK64.EXE`, `README.TXT` | `out\wdm\mark\<arch>\`, `src\wdm\mark\README.TXT` |
| `tools\rdcuqual\` | `RDCUQUAL.EXE`, `RDCUQUAL.TXT`, `QUALREP.BAT` | the core at `src\wdm\core.commit`, only once it holds `rdcuqual\hardware-testing.md` (questions 1183 and 1184); `QUALREP.BAT` is read from that commit with `git show` and written with CRLF line ends |

`nt-x86\cm\rdcuhlpr.sys` is the one file added to record 0017, section 7.2's list (question 1181). Each `cm\` folder is held to its INFs (every file their `[SourceDisksFiles]` sections name, the `.inx` included; 98 SE and ME read no helper) and to `instPkgFiles`, read from `src\installer\rdcu_inst_core.c`: every file of the folder a row for its family but that helper, every row of the family under `cm\` in the folder but `cm\tbnet\` and the catalogs, which must be the ones the folder's INFs name; a catalog an INF names must also be a row. `scripts/build.ps1` passes the pinned core to it and builds RDCUQUAL with the core's `scripts\build-rdcuqual.ps1` only when that core holds the field guide. `src\wdm\mark\README.TXT` was submitted under question 707 (wording approved in roadmap question 30; `legal-provenance.md`).

## The self-tests

`tests/test-checks.ps1` gains 16 cases: the repository's table found; a clean fixture with every part (12 distinct paths of the three families' rows under `cm\` checked; the 13 rows of those families under `cm\` but `cm\tbnet\` give 12 paths, two of nt-x86's naming `cm\rdcucm.sys`), with no `cm\tbnet\` and no catalog made, and `98-me\cm\` without the helper or the filter INF; a `cm\` file with no row; a row under `cm\` the package lacks; a catalog row no INF names; a 64-bit INF whose catalog key is decorated for x86 alone (refused) and one whose `CatalogFile.NTamd64` overrides the bare key (accepted), the precedence `sign-test.ps1` reads; a file the filter INF names missing; a mark image missing; a table row the check cannot read; RDCUQUAL carried from a stand-in core with the guide, refused when that core's `rdcuqual\` has changed, refused when its head differs from the pin in an input of the build outside `rdcuqual\` (the core's `build-rdcuqual.ps1` also copies `src/xhci/xhci_pirq.c`, `xhci_pirq.h`, `xhci_types.h` and `src/include/rdcutypes.h`, which the check holds to the pin with the script itself), refused when its program is not built. Run first with the package cases alone on the first build host (25 cases, 0 failed), then within the whole build: 332 cases passed.

## The whole build

`scripts\build.ps1 -CoreDir <core>` at `78fed8a2` on the second build host, rdc-usb-core at `16f81a9` (the commit `src/wdm/core.commit` names), rdc-usb-class-drivers at `de093b8` (the packaged files those of `334f105`, the commit `src/wdm/class.commit` names): exit 0 in 1,200 s, its last line `BUILD PASSED`, every step run, the self-tests included. The packaging step's lines, release flavour:

| File | Bytes | SHA-256 |
|---|---|---|
| `98-me\cm\rdcucm.inf` | 17,562 | `bc34af715b8b056a8b190a09fdfbfbb7871568fb2c4c50028dbb0afb15d5952e` |
| `98-me\cm\rdcucm.sys` | 662,539 | `e45ae17e7f7675311820660da7dc479411cc025590a4f200bbb5b50273a0eb24` |
| `98-me\cm\RDCUPFW.VXD` | 11,989 | `23f16d6088ffef98e83c5d4b8d8f662aae9c1c0d7474375ff1a41427d82918f4` |
| `nt-x86\cm\rdcucm.inf` | 17,562 | `bc34af715b8b056a8b190a09fdfbfbb7871568fb2c4c50028dbb0afb15d5952e` |
| `nt-x86\cm\rdcucm.sys` | 662,539 | `e45ae17e7f7675311820660da7dc479411cc025590a4f200bbb5b50273a0eb24` |
| `nt-x86\cm\rdcucmf.inx` | 11,538 | `bee549e1d41f3a8c282d84037024b9fb12ef376b43f8ae558d97c6368a1ad0b4` |
| `nt-x86\cm\rdcuhlpr.sys` | 13,696 | `db37079d287332143a122fb48733e97d7614f7c962160eee996126d950f0abe3`, the same as `nt-x86\rdcuhlpr.sys` |
| `nt-x86\cm\RDCUPFW.SYS` | 13,564 | `0e1c68bdcc122001c8b420c20760092062a0587ead7b7e6b9ed580cb687e1dd1` |
| `nt-x64\cm\rdcucm.inf` | 13,255 | `8738734e21fe5f42ee6dc48ff20f8b399f4fefc1d65fd47797675903b73651e9` |
| `nt-x64\cm\rdcucm.sys` | 713,216 | `763b3a0e28daed1dff75f23fdcc20d82b6a0085ab25a84cb43aa4d4fd6d79714` |
| `nt-x64\cm\rdcucmf.inx` | 10,468 | `6ab76000fd2557e4aa20cfb829f9ceab9b9d33a1fed8e291c7539afcd119f63b` |
| `tools\rdcumark\RDCUMARK.EXE` | 184,320 | `4f06a6427ca4a25a37c3a1a2a9f7e054f303b009039979fa8c93c4ee581b676e` |
| `tools\rdcumark\RDCUMK64.EXE` | 211,968 | `1ad0dfc85304b6d2276ddf42530bf353da9a0ea57b28c21b7085de853e694794` |
| `tools\rdcumark\README.TXT` | 4,559 | `a214dde829fca21d7447b67b2a635dd4a92fb91aeac29f9d3f70b7886cf4bcb4` |

Each flavour printed `OK: the cm\ folders of 98-me, nt-x86, nt-x64 held to instPkgFiles: 12 row(s) under cm\, every file of each folder a row`, and `tools\rdcuqual is not made`, the core at the pin having no `rdcuqual\hardware-testing.md`. The qemu flavour's folders hold the same names, with the test builds' images (its `nt-x86\cm\rdcuhlpr.sys`, 13,952 bytes, again the same as its `nt-x86\rdcuhlpr.sys`). No `.cat` and no `cm\tbnet\` is in either package (the listing of `out\pkg`, 84 files). The import, names, path and key checks after the packages passed.

## The whole build again, after the review's fixes

At `001fbee3` (the RDCUQUAL inputs held to the pin, the 64-bit catalog read as `sign-test.ps1` reads it, the count's wording), `scripts\build.ps1 -CoreDir <core>` on the first build host, rdc-usb-core's checkout at `c15e95d` (the folders the builds stage taken from `16f81a9`, the commit `src/wdm/core.commit` names), rdc-usb-class-drivers at `de093b8`: exit 0 in 1,181 s, its last line `BUILD PASSED`; the self-tests 334 cases passed (the three new cases among them; the case of a probe folder under `-WorkDir` runs only when that folder is made, and was not made in this run). Each flavour printed `OK: the cm\ folders of 98-me, nt-x86, nt-x64 held to instPkgFiles: 12 distinct path(s) of the families' rows under cm\, every file of each folder a row` and `tools\rdcuqual is not made`. The listing of `out\pkg` holds the same 84 names and sizes as the first build's; the INFs, the `.inx` files and `README.TXT` have the same SHA-256 as in the table above, and `RDCUPFW.VXD` has the same SHA-256 in both flavours across the two builds; the other linked images have different hashes and were not compared further. In each flavour `nt-x86\cm\rdcuhlpr.sys` is again the same bytes as `nt-x86\rdcuhlpr.sys`.

## Not done

- No signed package: `scripts/sign-test.ps1` was not run on it (it asks for the key's password at the console). By its rule it signs `nt-x64\cm\rdcucm.sys` and makes `rdcucm.cat` and `rdcucmf.cat` there, the two catalog rows the check holds to the INFs; that is not read yet.
- The installer's table names `RdcUsb-test.cer` in `nt-x64\`, `sign-test.ps1` writes `rdcutest.cer`: left as they stand (question 1182).
- RDCUQUAL is not in the package: the core at the pin holds no field guide (question 1183) at the pin of these builds; the pin has moved since to a core that holds it (`rdcuqual-pin.md`). Task 13.6 stays open.
- Readings: none. Record 0017's E1 to E7 on this package are listed for the guest round; not read yet in a guest.
