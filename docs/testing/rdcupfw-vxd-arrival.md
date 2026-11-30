# `RDCUPFW.VXD` arrives: the arrival check, the build and the comparison

Step 6 of design record 0017, section 12 (roadmap task 9.9), on branch `wt/pfwvxd`, from `dev` `9aae154`: xHCI98's `XHCIPFW.VXD` arrived in `src/vxd/pfw` from xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, and built. A build record, read on the build host: the image was loaded on no machine, guest or emulator.

## The reference

xHCI98's `src\pfw\build.cmd` at that commit, unchanged, in an export of the commit, with Open Watcom 2 and the Windows 98 SE DDK's linker (`LINK.EXE` 5.12, SHA-256 `62a80af374052f78c82d7e1407b662646fc80425aa38b63ea6d67ee0ff3cd259`): the release image is 11,961 bytes, SHA-256 `5af61b879ab09b7a68ca6626589fe31f897077a8908ee4ed3d9d9e93b474b2a7`, the published one's (`xhci98-3.6.0.0-reference-build.md`); the test image's SHA-256 is `a1b0b7b098bada5c4a2e059401523a81083daa428915938ffe66b1770a42e5e2`. `callcheck`: 94 calls and 59 fixups in the release, 120 and 114 in the test build, 0 mismatching.

## The arrival check

| Check | Result |
|---|---|
| `arrival.py check`, before the arrival | 136 files, 641,871 code tokens, 579 permitted regions, 0 differences |
| `arrival.py check`, after it | 146 files, 648,270 code tokens, 580 permitted regions, 0 differences |
| `arrival.py --self-test` | 0 failures |
| `scripts/arrival-installer/arrival.py check`, which reads the same map | 102 files, 868 permitted regions, 0 differences, as before |
| `scripts/check-arrival-sha.ps1` | 265 rows of 10 manifests, each SHA-256 its file's |

The one region is the DDB name `RDCUPFW`, spelt a character at a time. The rest are rows of the map: the file names, the include guards, the 15 registry values, the key, `RDCUPFW.VXD`, the test build's line prefix and the exported name `RDCUPFW_DDB`.

## The build

`scripts/build-pfw.ps1`, the same kits: both images passed every check.

| Image | Bytes | SHA-256 | `callcheck` |
|---|---|---|---|
| `out\vxd\x86\RDCUPFW.VXD` | 11,989 | `f92a596768e254674cfff14e03f0487bd79ed4c5259098ba9e69346cf7b00473` | 94 calls, 59 fixups, 0 mismatching |
| `out\vxd\x86\qemu\RDCUPFW.VXD` | 13,061 | `658e7d0dff051e36f7bd5e788354f9edea325220eda63d790fa958b4ff7616ee` | 120 calls, 114 fixups, 0 mismatching |

Built again in another folder from a copy of the sources, both images have the same SHA-256. The checks of each: no EXTDEF after its PUBDEF and no static-symbol record (`omfcheck.py`), every resolved call and fixup held to the object that asked for it (`callcheck.py`), no port instruction outside `rdcu_pfw_io.obj` in the release image, that object's ports CF8h and CFCh alone, and `check-pfw.ps1`: the DDB `RDCUPFW `, five services, each listed and each listed one called, the stamp `RDCUPFW.VXD 0.1.0.0`, no write to port `E9h` in the release image, every LE fixup inside its object.

## The code compared with xHCI98's

Each object disassembled by `wdis`, against the reference's, in both flavours:

| Object | Result |
|---|---|
| `rdcu_pfw_scan`, `rdcu_pfw_line`, `rdcu_pfw_io`, `rdcu_pfw_ids` | the listing the same, byte for byte, but for the module's name |
| `rdcu_pfw_data` | the same but for the module's name, the stamp, the DDB's name and the exported name |
| `rdcu_pfw` | the instructions the same, in the same order (219 release, 410 test; the labels, which number the strings, masked); the strings renamed, and placed in another order by the compiler |

So the code is xHCI98's and only the names and the version differ.

## A check is shown to stop the build (B4)

In a copy of the tree, each change alone, the build run, then the change taken back. Each stopped the build with no image left in the output:

| Change | Stopped by |
|---|---|
| a port read added to `rdcu_pfw_scan.c` | "has a port instruction in the release build" |
| the data port of `PfwCfgWrite` made `CF4h`, and made `80h` | "loads a port other than CF8h and CFCh" |
| a service row never called added to the list | "a row never called" |
| the row of `_RegSetValueEx` made a comment | "int 20h service 0x00010152 is not in" the list |
| the DDB's name `XHCIPFW ` | "the DDB's name is 'XHCIPFW '" |
| the stamp misspelt | "no stamp" |
| a write to port `E9h` added to `rdcu_pfw_scan.c` | "has a port instruction in the release build" |
| a compile fault in the test build's code alone, the release image built first | `wcc386` failed; the release image taken back too |

After the failures after a link read again (the row never called, the write to `E9h`, the compile fault) and after a build that passes, nothing of the linker and no `PFWNEW.VXD` is left under `out\vxd`. `build-vxd.ps1` stopped by a missing NASM, both images of an earlier run there: both removed.

A `static` put before `PfwPresent` did not stop it: the compiler writes no static-symbol record for it, so there is no mislink to refuse, and `callcheck.py` found every call as it should be.

## The repository's checks

| Check | Result |
|---|---|
| `scripts/build-vxd.ps1`, rdc-usb-core at `c14f4fa` (`src/vxd/core.commit`) | `RDCUHCD.VXD` and both images of `RDCUPFW.VXD` built |
| The import check over `out\vxd`, release and qemu | 2 and 3 binaries within their lists |
| The names check, the two images and `rdcupfw.def` named | no name of xHCI98's parts left. The full scan needs every folder's build and was not run |
| The settings check | 199 settings, each written or listed and documented; 8 names of parts not arrived |
| The text check | 890 files |
| `tests/test-checks.ps1` | 236 cases passed |

## Not run

- The whole build, `scripts/build.ps1`: its other folders are not changed here.
- The host suite `test_pfw`: it needs `RDCUPFW.SYS`'s `pfw_ntdec.*`, step 7's.
- E4 of design record 0017, section 11.3 (98 SE and ME on a board with a window above 4 GB), step 11's. The image has not been loaded.
- The packages: step 10's.

## Built from the kit as its INFs place it (questions 1310 and 1311)

On branch `wt/pfwvxd2`, from `085cd8e1`. A build record, host-only: a change to where a build script finds its kits, which no guest can show. `scripts/build-pfw.ps1`, run alone with no switch, on a host whose `tools/` held the Windows 98 SE DDK as `tools/win98ddk`, its files where `BINS_DDK.INF` places them (`bin/LINK.EXE` and `bin/MSPDB50.DLL`, each with the SHA-256 the script holds it to), no `tools/win98ddk-extracted`, and Open Watcom 2 linked as `tools/watcom` (its `binnt64/wcc386.exe` with the SHA-256 of `tools/README.md`). That the run took both from `tools/` was shown after it by two runs of the script, each with one link renamed away: each stopped before any compile with the place it had looked, `no Open Watcom 2 at '<tree>\tools\watcom'` and `no BIN_LINK.EXE under <tree>\tools\win98ddk`, so no switch or variable named either; each left no image under `out\vxd`. Both images of the build passed every check of the script:

| Image | Bytes | SHA-256 | `callcheck` |
|---|---|---|---|
| `out\vxd\x86\RDCUPFW.VXD` | 11,989 | `23f16d6088ffef98e83c5d4b8d8f662aae9c1c0d7474375ff1a41427d82918f4` | 94 calls, 59 fixups, 0 mismatching |
| `out\vxd\x86\qemu\RDCUPFW.VXD` | 13,061 | `01d41243a85a9a83f1ad972fd4864bd0e4ada3651e806967f546dbfd4a033e43` | 120 calls, 114 fixups, 0 mismatching |

Each the same SHA-256 as the image of question 710's stamp in `rdcupfw-win95.md`, the release image also the one `cm-packages.md` records in `98-me\cm\`; what the build compiles (the `.c`, `.h` and `.def` files of `src/vxd/pfw` and `src/include/rdcu_version.h`) is unchanged since that commit, `b22b226e`. That record finds its release image differing from the arrival's above at the two SDK version fields alone, so the comparison with xHCI98's code above holds for these images too. The import check: the release run 1 binary, the qemu run 2, 5 service calls each, every one in its list. The path check: 2 images, no build path, none let through.
