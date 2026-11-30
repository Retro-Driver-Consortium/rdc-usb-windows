# Phase 8: rdc-usb-class-drivers' INF-only packages in the family folders

What `scripts/make-packages.ps1` does with the pin of rdc-usb-class-drivers and its six INF-only packages (roadmap tasks 8.8 and 8.9; design record 0012, sections 11.2 to 11.4 and 11.6), read on the build host. Every reading here is a run of the packaging and floppy scripts; no guest read a folder, and nothing here is described as tested on Windows.

## What was read

| | |
|---|---|
| This repository | `wt/clspkg` at `a5d8359`, the commit that adds `src/wdm/class.commit` and the table; the scripts read are that commit's |
| rdc-usb-class-drivers | `74358da0778dcae5aa3ddf4a4a07e0c441f3f0a3`, the commit `src/wdm/class.commit` names, a detached worktree given as `-ClassDir` |
| rdc-usb-core | `c79c482b7e62ec09f6f0bb772b1e138068ddba9d`, the commit `src/wdm/core.commit` names, a detached worktree whose `candidate/xhci98` was given to `scripts/build-wdm.ps1` as `-CoreDir` |
| The build | `scripts/build-wdm.ps1` with the Windows 2000 DDK and WDK 7.1 (`docs/build-and-test.md`): `rdcuxhci.sys` x86 and amd64 and `rdcuhlpr.sys` x86, release and qemu, each passing its own `[SourceDisksFiles]` check. `src/installer` was not built, so the packages hold no `tools\rdcuinst` and say so |
| The packaging | `make-packages.ps1 -Flavour release -ClassDir <worktree>`, exit 0 |

## The release flavour's folders

`out\pkg\release\`, as the script listed it (SHA-256; the class files' source and set are the script's own note):

| Folder | File | Bytes | SHA-256 | From |
|---|---|---|---|---|
| `98-me\` | `rdcuflp9.inf` | 1,332 | `d8236ccb845d184a9b476d75d2f2f6443725ae76d89d34304e14e11afa769738` | rdc-usb-class-drivers `src/inf/rdcuflp9.inf`, class set |
| | `rdcuflpm.inf` | 1,240 | `4f322a76653ee37850faade60ebfb00b796544b0a0da58b180602f01f35886a6` | `src/inf/rdcuflpm.inf`, class set |
| | `rdcuprnm.inf` | 1,114 | `5d2a88db4ee75103d99c6b4dc556a3efeb6c29ef7e7742a69867d0340409c94d` | `src/inf/rdcuprnm.inf`, class set |
| | `rdcuxhci.inf` | 49,195 | `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1` | this build, x86 |
| | `rdcuxhci.sys` | 509,932 | `24d2135da44316cfeda8e14d725278c2b3767d64ecd9f8615d5fea4602f4b4b9` | this build, x86 |
| `nt-x86\` | `rdcucdc.inf` | 10,235 | `d94c904f036ae8f4c4e7a898d053ca4abc84d235258cf9acb2fdde4f30c04e08` | `src/inf/rdcucdc.inf`, class set |
| | `rdcuflpn.inf` | 1,291 | `653f77e513ac6cea19aa86b986090a9088e0f9a9ca2b61226f476197e3d68aca` | `src/inf/rdcuflpn.inf`, class set |
| | `rdcuhlpr.sys` | 13,696 | `2a7d0c6278fc4db5b8dc75bac0506dee5741cfa5eee7ec3982eea2f5819de434` | this build, x86 |
| | `rdcurnds.inf` | 2,873 | `188b767322a9979c9aa5a658c4005b4c9dc2fe6737d5577c738fc8fbf32d676e` | `src/inf/rdcurnds.inf`, class set |
| | `rdcuxhci.inf` | 49,195 | as in `98-me\` | this build, x86 |
| | `rdcuxhci.sys` | 509,932 | as in `98-me\` | this build, x86 |
| | `txtsetup.oem` | 5,562 | `a8cfc617120f7b53585474dbe11018d0b9a0fb0092103d5f7d1de6caf005fddc` | `src/wdm/txtsetup.oem` |
| `nt-x64\` | `rdcucdc.inf` | 10,235 | as in `nt-x86\` | `src/inf/rdcucdc.inf`, class set |
| | `rdcuflpn.inf` | 1,291 | as in `nt-x86\` | `src/inf/rdcuflpn.inf`, class set |
| | `rdcurnds.inf` | 2,873 | as in `nt-x86\` | `src/inf/rdcurnds.inf`, class set |
| | `rdcuxhci.inf` | 12,628 | `e95e415ea5f1827dfaecb0bb913cd3935e615ce9e52c6e9d9637d9a5db7b0b50` | this build, amd64 |
| | `rdcuxhci.sys` | 564,224 | `c58f74f4b2a64cbfc13ef42ef5dee0817cab155562388820e8cd2095326bbe7f` | this build, amd64 |
| | `txtsetup.oem` | 2,452 | `0a5db346503c996c5832972b60dfd2ae074bacd91c551177f6110684d3a81151` | `src/wdm/txtsetup-amd64.oem` |
| (beside them) | `rdcu-f6-x64.img` | 1,474,560 | `8c85c994efdabb5220e2074f9175893d89486a1ef438cc4d1c7502f9444ff8d6` | `make-f6-floppy.ps1`, 3 files |

Each class INF is in the folders of design record 0012, section 11.3, and in no other; each is byte for byte its file at the pinned commit. `rdcu-f6-x86.img` was not made: no `-CdI386` was given, as the build gives none.

## The checks, each with a planted fault

Each fault was planted in a copy of the script outside the tree (a changed row of its table) or in the class worktree's file, run with `-Flavour release -NoFloppy`, and the worktree's file put back afterwards.

| Planted | What the script said | Exit |
|---|---|---|
| A row's name `rdcuflpnx.inf` | `nt-x86\rdcuflpnx.inf: not an 8.3 name`, and the same for `nt-x64\` | 1 |
| A row's name `rdcuxhci.inf` (for `rdcurnds.inf`) | `nt-x86\rdcuxhci.inf: rdc-usb-class-drivers' src/inf/rdcurnds.inf has the name of this repository's out:rdcuxhci.inf in the same folder`, and for `nt-x64\` | 1 |
| Two rows named `rdcuflp9.inf` in `98-me\` | `98-me\rdcuflp9.inf: rdc-usb-class-drivers' src/inf/rdcuflpm.inf has the name of rdc-usb-class-drivers' src/inf/rdcuflp9.inf in the same folder` | 1 |
| A row's set `vendor` | `src/inf/rdcucdc.inf: the set 'vendor' is none of basic, class and manufacturer`, before any folder is made | 1 |
| A row's source that is not there | `nt-x86\rdcucdc.inf: its source ...\src\inf\rdcucdx.inf is not in rdc-usb-class-drivers' checkout`, and for `nt-x64\` | 1 |
| `[SourceDisksFiles]` with `rdcuplnt.sys = 1` added to the worktree's `rdcuflpn.inf` | the warning that the checkout has 1 changed file among those the packages take; `nt-x86: its INF or txtsetup.oem names rdcuplnt.sys, which is not in the folder`, and for `nt-x64` | 1 |
| The SPDX line taken out of the worktree's `rdcuflpn.inf` | the same warning; `nt-x86\rdcuflpn.inf: src/inf/rdcuflpn.inf carries no SPDX-License-Identifier line or no Copyright line`, and for `nt-x64\` | 1 |
| The worktree at `92adcf1`, whose six INFs are the pin's | `rdc-usb-class-drivers is at 92adcf1...; the files the packages take are those of 74358da...`, and the folders made | 0 |
| The worktree at `94f7fc8`, whose six INFs are the pin's (only `src/inf/README.md` differs) | the same, and the folders made | 0 |
| The worktree at `e28cb49`, before `src/inf` arrived | `rdc-usb-class-drivers is at e28cb49..., whose files the packages take (src/inf/rdcuflp9.inf, ...) differ from those of 74358da..., the commit src\wdm\class.commit expects` | 1 |
| `-ClassDir` naming no folder | `no class drivers at ... (the sibling checkout of rdc-usb-class-drivers; -ClassDir or RDCU_CLASS_DIR)` | 1 |

The import check's part of section 11.4 and the qemu flavour's choice of build have nothing to act on: no class image exists yet. `scripts/check-imports.ps1 -Flavour release` over `out\` afterwards: 7 binaries within their lists.

## The F6 floppy

`make-f6-floppy.ps1` now writes `txtsetup.oem`, the files it names on its disk `d1` and the catalog each of those INFs names where the folder holds it (roadmap questions 181 and 197). Each image below was compared with one made by the script as it was before this change (from `dev`) from a copy of the same folder without the class INFs:

| Folder | Images |
|---|---|
| `nt-x64\`, unsigned | both `8c85c994efdabb5220e2074f9175893d89486a1ef438cc4d1c7502f9444ff8d6`, 3 files |
| `nt-x86\`, with `-CdI386` naming a folder of stand-in files with the CD's three names | both `6e2d48824b9f428a064198727d9603017d910ad414d12d701cd06eec47d131f5`, 7 files |
| `nt-x64\` with a stand-in `rdcuxhci.cat` | both `1f00b3562e0563ddbf2e09ee4a67122db08de54df66ba048cf00552aae7980c4`, 4 files |

The signed folder's `rdcutest.cer`, which the earlier script put on the floppy, is no longer put on it; that case was not made, as no test key was used.

## The build's other checks

`scripts/check-text.ps1`: 661 files, ASCII with CRLF endings. `tests/test-checks.ps1`, the checks' self-tests: all 170 cases passed (none of them reaches the packaging, whose fixtures hold no `src/wdm` source).

## Comments and quoted values in INF lines

The packaging and the floppy now read an INF line or a `txtsetup.oem` line without its comment (a semicolon outside a double-quoted string starts one, on a section header as on an entry, by the INF syntax rules; a line beginning with `#` is one in `txtsetup.oem`), and take the surrounding quotes off a value; the `#` rule is applied to `txtsetup.oem` alone, so an INF entry such as `#miss.sys = 1` is a file name the folder must hold. Before this, a header with a trailing comment was not seen as a header, and `CatalogFile="rdcuxhci.cat"` kept its quotes. Read again on the build host, after `src/wdm` was built again with the same pins (its images are new bytes: the build does not give the same bytes twice).

| Planted | What was read | Exit |
|---|---|---|
| None: `make-packages.ps1 -Flavour release` | the same folders and class files as above, each class INF with the SHA-256 above; `rdcu-f6-x64.img` 3 files, the same bytes as the floppy script of `21e798b` makes from a copy of `nt-x64\` without the class INFs | 0 |
| `[SourceDisksFiles.amd64] ; planted` and `rdcuplnt.sys = 1` added to the class worktree's `rdcuflpn.inf` | `nt-x64: its INF or txtsetup.oem names rdcuplnt.sys, which is not in the folder`; `nt-x86\` not faulted, its INF section being `.x86` | 1 |
| `[SourceDisksFiles]`, then `[Strings] ; planted` and `Foo = "x; y"`, added to it | no name of `[Strings]` taken for a file; the folders made | 0 |
| A copy of `nt-x64\` with `CatalogFile = "rdcuxhci.cat" ; planted` and a stand-in catalog | the floppy holds 4 files, the catalog among them, and no class INF | 0 |

Five self-test cases cover the same in `tests/test-checks.ps1`, on a fixture with stand-ins for the build's output and a class repository of its own: the packages from a clean fixture; a missing file named under `[SourceDisksFiles.amd64] ; ...` stopping the packaging; a following `[Strings] ; ...` ending the section; the floppy taking a catalog named by a quoted value with a comment; and a missing `#miss.sys` named under an INF's `[SourceDisksFiles.amd64]` stopping the packaging. Run against the two scripts as they were at `21e798b`, the second to fourth fail and the first passes; the fifth also fails there, as `#` lines were dropped in INFs before this branch too. The whole self-test run: all 176 cases passed. `scripts/check-text.ps1`: 662 files; `scripts/check-imports.ps1 -Flavour release`: 7 binaries within their lists.

## Not read

- No guest read a folder: the installer's three ways for these INFs are task 11.30's, and the readings of design record 0012, section 11.8, on 98 SE, ME, 2000, XP, 7 x64 and 10, are not made.
- The qemu flavour's folders were not made in this reading; the six INFs are the same in both flavours by the table.
- The full build (`scripts/build-all.cmd`), which runs the packaging after every folder's build, was not run; `src/installer`, `src/nt`, `src/vxd` and `src/tree` were not built.
- The signed 64-bit folder and its floppy: no test key was used.
