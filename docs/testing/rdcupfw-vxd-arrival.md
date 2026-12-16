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
| `rdcu_pfw_data` | the same but for the module's name, the stamp, the DDB's name and the exported name; the DDB now also points at the mailbox |
| `rdcu_pfw` | the instructions the same, in the same order (219 release, 410 test; the labels, which number the strings, masked); the strings renamed, and placed in another order by the compiler. The current listing also includes the mailbox initialization call |

The initial comparison above records the arrival. Later link and mailbox changes are recorded below.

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

## Native COFF and separate code and data objects

Host build and image comparison for design record 0135, against base
0aa52a47. Open Watcom 2 and the Windows 98 SE DDK LINK 5.12 produced
both flavours with zero warnings under the command audit. The version
stamp built from these sources is RDCUPFW.VXD 0.1.1.0.

| Flavour | Code bytes | Data bytes | LE fixups | Image bytes | SHA-256 |
|---|---:|---:|---:|---:|---|
| Release | 1294h | BE4h | 59 | 12,353 | 8db71c0edbaea4427a01e3e1207b032a82c08fb1a86c7ce87f2fb7b2d03d0d0a |
| Qemu | 16C2h | BE4h | 114 | 13,377 | f57caccabf6530f50f7032e85570b44ea01dd3980cf330242d03d3e3eb19f740 |

In a single-object probe, OMF objects converted to COFF with objconv
were linked with LINK 5.12. Compared with the baseline OMF-linked
images, 18 release bytes and 68 qemu bytes differed within the common
range of the mapped LE object, measured from the data-page start.

The old images put data at zero and code at BE4h in one LE object. The
initial split puts code and data at zero with flags 2045h and 2043h,
respectively. The segment bytes compare equal, including the bytes at
the fixup sites. Every LE fixup has the same source and target by map
symbol plus offset. LINK resolves 54 COFF REL32 references in each
flavour with no mismatches. Watcom resolves additional same-file
branches itself, so LINK saw more relative references with OMF.

The resident and non-resident names, ordinal 1 and DDB fields agree.
The ordinal now names object 2, offset zero. The DDB's control fixup
still names PfwControl_, the init order is 16300000h, both SDK fields
are 0400h, and the LE module flags are 28000h. The MZ stub locates the
LE header at B0h instead of C0h. The old qemu object included two CCh
padding bytes after the final segment. The new LE object table, page
map and fixup records express the split layout.

Two builds in different folders gave the SHA-256 values above. The
link and image self-tests passed, and both images passed the VxD import
check with the five allowed services. [Design record 0135](../design/0135-rdcupfw-vxd-warning-free-link.md) describes the VMM
loading risk and the checks for the separate guest reading.

## Code type for the DDB object

Diagnostic links with MSVC 6.0 LINK 6.00.8447 produced LNK4212 for the
2043h object of each flavour. LINK 5.12.8181 produced the same images
without that warning. Adding `/SECTION:LDATA_vxdpn,ERW` made the
DDB-bearing object read/write/execute (2047h). Both linkers then produced
byte-identical images with zero warnings. LINK 5.12 remains the build
linker. See [design record 0135](../design/0135-rdcupfw-vxd-warning-free-link.md).

| Flavour | Image bytes | LE fixups | SHA-256 |
|---|---:|---:|---|
| Release | 12,353 | 59 | 63f9e83b145fb5e8ac2f635bf166436f04f510ef3805b184219fd00c9ece9dd7 |
| Qemu | 13,377 | 114 | 740c9da005c12472255899a99b5fc0f4605890f5ede5259729f666e80f48539f |

Against the initial split, only file offset 194h changed, from 43h to
47h in object 2's flags. The code and data bytes, names, DDB at ordinal
1 (object 2, offset zero) and all fixups match. Against the earlier
single-object host build, segment bytes and fixup source and target
symbols plus offsets still match. Both flavours passed the layout, call,
port and import checks, and builds in two folders gave the same hashes.

## Windows 98 SE emulator readings

QEMU 11.1 under TCG, `-cpu pentium3 -m 256`, with the high bridge layout
(four firmware-opened 64-bit prefetchable windows above 4 GB). The Windows
98 SE base image SHA-256 was
`4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`.
The scratch rig is untracked. Its package manifest SHA-256 for the scored
runs was `b61ea0be0eff2bb4aad96f46f525b2238b242d8bfde0e12547adb8d8efa51ed2`.
The rig installed the VxD using real-mode `REGEDIT` on the first boot,
then scored a cold boot.

In the earlier single emulator readings of the initial split (2043h
data object, hashes under [Native COFF](#native-coff-and-separate-code-and-data-objects)),
neither image ran. The PCI traces showed no VxD close writes and the
test image's E9 log was empty. The published single-object image did
run and made four close writes. That run stopped at a wizard screen on
the first boot. The separate no-VxD control and both initial split
runs lost QMP on the second boot.

All four cold-boot jobs passed their checks, with a single scored
emulator reading per image and a single no-VxD control reading.

| Image | SHA-256 | Cold-boot result |
|---|---|---|
| No VxD | | The window at bridge 02:01.0 stayed open. The bridge reported problem 12. |
| Published single-object `RDCUPFW.VXD` | `df61d628fe2874325c23005f98f16fb54832cd8b10c9134b5a7555d106705ea7` | Four early closes, all bridges problem 0 |
| Two-object release (2047h data object) | `63f9e83b145fb5e8ac2f635bf166436f04f510ef3805b184219fd00c9ece9dd7` | Four early closes, all bridges problem 0 |
| Two-object test (2047h data object) | `740c9da005c12472255899a99b5fc0f4605890f5ede5259729f666e80f48539f` | Four early closes, all bridges problem 0, full E9 log |

Each VxD trace showed four ordered close writes with readbacks before
Windows wrote its own window registers. Each VxD recorded
`RdcUsbPfwResult` 1, `RdcUsbPfwClosed` 4, `RdcUsbPfwRefused` 0,
`RdcUsbPfwParked` 0, `RdcUsbPfwFunctions` 11 and
`RdcUsbPfwVersion` "RDCUPFW.VXD 0.1.1.0". The test image's E9 log
showed `Sys_Critical_Init`, the four bridge closes, `Device_Init` and
a successful registry log write.

## Windows Millennium Edition emulator readings

QEMU 11.1 under TCG used the same four-bridge high layout as Windows
98 SE. The Windows ME base image SHA-256 was
`4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2`.
The scratch rig (rig17) is untracked. Its package manifest SHA-256 was
`7c82efbfb2cc08cb3e1e4e9d9db1084f1eb64012d88f1bb1cc2e2f2b640277da`.

At S01, the rig answered three Add New Hardware bridge wizard
intro/finish pairs and the restart prompt. A Startup batch installed the
VxD at S02. On the scored cold boots with a VxD, ME showed the wizard for
the previously uninstalled bridge 02:01.0 and an Ethernet wizard. The
rig answered both using verified screen templates.

Rig17 recorded a single emulator reading each for the control, published
image and two-object release image, and two for the two-object test image.
Run IDs start with `buildclean-pfw98-me-`.

| Image | SHA-256 | Run ID suffix | Cold-boot result |
|---|---|---|---|
| No VxD | | `ctl-r7` | PASS. Bridge 02:01.0 reported problem 12 and its window stayed open. |
| Published single-object `RDCUPFW.VXD` | `df61d628fe2874325c23005f98f16fb54832cd8b10c9134b5a7555d106705ea7` | `old-r7` | PASS. Four early closes and all bridge problems zero. |
| Two-object release (2047h data object) | `63f9e83b145fb5e8ac2f635bf166436f04f510ef3805b184219fd00c9ece9dd7` | `var-A-rel-r7` | PASS. Four ordered early closes with readbacks, all bridge problems zero, fresh registry counters, and silent E9. |
| Two-object test (2047h data object) | `740c9da005c12472255899a99b5fc0f4605890f5ede5259729f666e80f48539f` | `var-A-test-r7`, `var-A-test-r8` | r7 had no verdict. r8 passed with E9 agreeing with the PCI trace. |

The first test-image run reached `DUMPED` with the complete E9 sequence
and four ordered PCI closes with readbacks. The ME guest stalled after
the dump and timed out at the deadline without sending a power-off
request. The shutdown stall did not recur in r8.

Earlier ME attempts with a VxD stopped on rig issues involving wizard
templates or the ME install batch, before a complete image reading.
The earlier r6 no-VxD control passed with a different rig manifest.

## Resident mailbox callbacks

Built both flavours with Open Watcom 2 and the Windows 98 SE DDK's
`LINK.EXE` 5.12 using `scripts/build-pfw.ps1`. Both passed the link,
port, and image checks with zero build warnings.

| Flavour | Image bytes | SHA-256 | REL32 references | LE fixups |
|---|---:|---|---:|---:|
| Release | 12,957 | `624acce9573b90d8de8195bc7695f449044a9a67936d4788517cdef1d3706fa5` | 55 | 65 |
| QEMU | 14,493 | `ce318cd9b3e1f19ea97806c721aa9d17ab473f0a899e9058cf0488f76000c6e5` | 55 | 120 |

In both images the DDB reference at 2Ch points to object 2, offset BE4h.
The 464-byte mailbox starts there and the 140-byte forwarding table
starts at DB4h. Its header lies in the same page as the last mailbox
byte. The Watcom disassembly shows all four entry points pop their
stdcall arguments, pass the real callback arguments on the stack, and
use locked increment and decrement instructions for the active count.

The 32-bit GCC and MSVC 6 host suites exercised layout, callback
forwarding and a detach between the increment and second attachment
check. The fake publisher also called Receive after the claimant
orphaned the slot and freed the edge. These were host readings.
