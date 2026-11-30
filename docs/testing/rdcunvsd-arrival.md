# `RDCUNVSD.VXD` arrives: the arrival check, the build, the comparison and a reading on 98 SE with NVMENT

**Status: Historical.** The driver and its installer code were removed by question 2020. This record is kept as history.

Design record 0029 (roadmap tasks 9.11 and 9.13; question 762): xHCI98's `S98VSD.VXD` arrived in `src/vxd/vsd` from xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, as `RDCUNVSD.VXD`, claiming NVMENT's port name `nvment9x` alone. Its build and checks were read on the build host; the images were loaded on Windows 98 SE in QEMU. **Every guest reading here is an emulator reading, and each was run once (single).** Nothing here was read on a real machine, on ME, or with the connection manager.

## The arrival check

| Check | Result |
|---|---|
| `scripts/arrival-wdm/arrival.py check` | 160 files, 656,301 code tokens, 597 permitted regions in 61 files, 100 line rules, 0 differences |
| `scripts/arrival-wdm/arrival.py --self-test` | 0 failures |
| `scripts/arrival-installer/arrival.py check` (the suite `test_vsd_list`) | 109 files in 5 folders, 1101 permitted regions, 3 line rules, 0 differences; the guard table 0 differences |
| `scripts/check-arrival-sha.ps1` | 12 manifests, 286 rows, each SHA-256 its file's |

## The build

`scripts/build-vsd.ps1`, Open Watcom 2 and the Windows 98 SE DDK's `LINK.EXE` 5.12: both images passed every check.

| Image | Bytes | SHA-256 | `callcheck` |
|---|---|---|---|
| `out\vxd\x86\RDCUNVSD.VXD` | 6,870 | `67e91fdbd7b6983bbd983f49bea935fea7d92f4cc80a0ce55f558628caea51cf` | 13 calls, 33 fixups, 0 mismatching |
| `out\vxd\x86\qemu\RDCUNVSD.VXD` | 7,874 | `b8c65875b54f8c9bae1f36d8924a60a303923309e1b5cfb5fb058a5e6f9e2798` | 41 calls, 64 fixups, 0 mismatching |

Built again from a copy of the sources in another folder, both images have the same SHA-256. `check-vsd.ps1` on each: the DDB `RDCUNVSD`, two services, each listed and each listed one called, the stamp `RDCUNVSD.VXD 0.1.0.0`, every LE fixup inside its object, the claim's string `nvment9x` present and neither `stor98` nor `nvme2k`; in the release image no write to port `E9h`. The import check reads two service calls in each image, each in `rdcunvsd.vxd-x86.allow`; the names check, the two images named, finds no name of xHCI98's parts.


These are the images of `DDB_SDK_Version` `040Ah`. Since design record 0029, section 8.7 (question 1611), the version is `0400h` and the images are `f71db59410b4af9450ea1e027c712f4a961933124dbe1cb56c2c053d337d0637` (release) and `d9a378fb676b9d87f27c8a68042c3375154712946b78e7e46942103244d74f6a` (test), of the same sizes; the reading below was of the `040Ah` images and is to be made again with these.

## The code compared with xHCI98's

xHCI98's `src\vsd\build.cmd` at that commit, unchanged, in an export of the commit, gave the release image of 6,878 bytes, SHA-256 `6401d19abd5a251558c21b18299c92415c836cabab13a8f1bd5403499d2ae792`, the released `S98VSD.VXD`'s (`nvment-connection-manager.md`, "The VSD"); its test image 7,882 bytes, `f3707dabbcea1f689cebd4c58872eb938653196a808280fa5f27797823f88442`. Each object disassembled by `wdis`, against the reference's, routine by routine with the labels masked, in both flavours:

| Object | Result |
|---|---|
| `rdcu_vsd` | every routine's instructions the same (13 routines release, 17 test) |
| `rdcu_vsd_list` | every routine the same but `VsdClaimTest`: the comparison of eight bytes where xHCI98's compared six and then a NUL (`cmp ebx,6` and `cmp byte ptr 6[esi],0` became `cmp ebx,8`), with the register use that follows from it |
| `rdcu_vsd_data` | the same five data items, the device block's two pointers the same; the export named `RDCUNVSD_DDB` for `S98VSD_DDB`; the DDB's name, the registration name and the stamp are the names of design record 0029, section 5 |

## A check is shown to stop the build (B4)

In a copy of the tree, each change alone from the passing sources, with an image of an earlier run placed in each flavour's output first:

| Change | Stopped by |
|---|---|
| a port read added to `rdcu_vsd_list.c` | "rdcu_vsd_list.obj has a port instruction in the release build" |
| a write to port `E9h` added to `rdcu_vsd.c` outside `VSD_DEBUGCON` | "rdcu_vsd.obj has a port instruction in the release build" |
| a service row never called added to the list | "a row never called: VXD!0001.0001" |
| the row of `_CopyPageTable` made a comment | "int 20h service 0x00010061 is not in scripts\imports\rdcunvsd.vxd-x86.allow" |
| the DDB's name `S98VSD  ` | "the DDB's name is 'S98VSD  ', not 'RDCUNVSD'" |
| the stamp misspelt | "no stamp 'RDCUNVSD.VXD 0.1.0.0'" |
| the claim's string made `stor98` | "the string 'stor98', another driver's port name, is in the image" and "no claim string 'nvment9x'" |
| a string `nvme2k` added beside the claim | "the string 'nvme2k', another driver's port name, is in the image" |
| a compile fault in the test build's code alone, the release image built first | `wcc386` failed; the release image taken back too |
| one DDK header (`BLOCKDEV.H`) one byte longer, in a copy of the kit | "has SHA-256 ..., not 541ee548..." |

After each, no `RDCUNVSD.VXD` was left in either flavour's output (the earlier run's images removed), and no `VSDNEW.VXD`, `link.exe` or `mspdb50.dll` under `out\vxd`.

## The host suite

`tests/run-host-tests.ps1 -Rebuild`, MSVC 6.0 with `/Za`, WDK 7.1 for the amd64 legs: every suite passed; `test_vsd_list` 432 checks, 0 failures (the claim's cases are design record 0029, section 7).

## The reading on 98 SE

**Labelled as what it is: an emulator reading, QEMU, each phase run once.**

| Item | Value |
|---|---|
| Emulator | the one of `nvment-connection-manager.md`: `qemu-system-x86_64.exe` SHA-256 `4959a9ab5f0b8bddb327cab6ef5951843d35d3843ae6ac3ff35920ba2a2a4674`, q35, TCG, one processor, 512 MB |
| Guest | an overlay of xHCI98's q35 base of 98 SE, `ab1d4d65d562ae6d326f3af209861b22c3ad9184021113f5366e23f29abe5c8a`, read only; no USB controller |
| Drive | QEMU's `nvme` on the root bus, `mdts=9` (2 MiB), over an overlay of the 128 MB FAT test disk the earlier reading used; E: in the guest |
| NVMENT | 3.3 as released (`NVMENT-v3.3.zip`, SHA-256 `9db60830761821744aade1327d2564e194ecb78e45c5a693af695a90bb0b782f`): `nvment9x.inf` `5e19b331224734f091f850b5c0b6fd970d137c79b5a81082631bbbbee49dfc61` and `nvment9x.mpd` `e9e9c83b0d0398870e3e03c1dd9a66fcb54ce5e4d59c0ac8bce6d090df2bf729`, installed under its own file name by the Add New Hardware wizard from the INF (one restart); "nvment9x NVMe Storage Controller" |
| The layer | copied to `SYSTEM\IOSUBSYS` as `RDCUNVSD.VXD` by hand, then a cold start: the test image for phase 2, the release image for phase 3 |
| Load | `RDSZ`, a test program of this reading, not tracked: for each buffer offset into a page (0, 512 and 3,584 bytes) and each request size (64 KiB to 2 MiB), a 4 MiB file written unbuffered and write-through, then read back unbuffered and every dword compared in the guest; each dword holds its file offset XORed with a value of the size, the offset and the phase. Three seconds of quiet between each write and read |
| Commands | QEMU's trace events `pci_nvme_read` and `pci_nvme_write`, grouped at the quiet gaps |

| Phase | Layer | The guest's compare | The files on the host |
|---|---|---|---|
| 1 | none | 0 dwords differ, 36 transfers | not compared (overwritten by phase 2) |
| 2 | test image | 0 dwords differ, 36 transfers | the 18 files extracted from the drive after the shut down, 0 dwords differ |
| 3 | release image | 0 dwords differ, 36 transfers | the 18 files, 0 dwords differ |

The host compare was shown to find a fault: the phase 2 files held to phase 1's values gave every dword different.

**The commands the drive received, per 4 MiB file**, data commands alone (each write burst also carried two of 4,608 bytes or one to three of 512 bytes, the file system's own). The three buffer offsets gave the same counts, reads and writes alike:

| Request size | Without the layer (phase 1) | With the layer, test image (phase 2) | With the layer, release image (phase 3) |
|---|---|---|---|
| 64 KiB | 64 of 64 KiB | 64 of 64 KiB | 64 of 64 KiB |
| 128 KiB | 64 of 63 KiB and 32 of 2 KiB | 32 of 128 KiB | 32 of 128 KiB |
| 256 KiB | 64 of 63 KiB and 16 of 4 KiB | 16 of 256 KiB | 16 of 256 KiB |
| 512 KiB | 64 of 63 KiB and 8 of 8 KiB | 8 of 512 KiB | 8 of 512 KiB |
| 1 MiB | 64 of 63 KiB and 4 of 16 KiB | 4 of 1 MiB | 4 of 1 MiB |
| 2 MiB | 64 of 63 KiB and 2 of 32 KiB | 2 of 2 MiB | 2 of 2 MiB |

**The test image's lines** (its debug console, phase 2): five DCBs left as logical (`left dcb/why ... 00000001`, their port names empty); `registered 00000001`; one DCB claimed, `claimed dcb/dmd e2e9d640 00000609`, and no line `phys_sgd still demanded`; the calldown chain printed; the most runs in one request 4, for 2 MiB; no refusal line and no `phys_sgds came` line. The claimed DCB's port name is not printed by the test build (it prints the port of a DCB it leaves); that it reads `nvment9x` is inferred from the claim, which `VsdClaimTest` makes for no other name (the host suite's cases), and is not read directly. The release image writes nothing to the debug console, and its effect was read by the command sizes alone.

Times, per 4 MiB, in the guest's `GetTickCount`, one run each on a shared host (61 to 73 % of its processors busy when each start was checked), order only: 2 MiB reads 78 to 87 ms without the layer, 40 to 50 with the test image and 31 to 52 with the release image.

## Not run

- ME, which record 30 reads as the same `IOS.VXD` code; 95; a real machine.
- NVMENT behind the connection manager with the layer, and a removal with a request in flight (design record 0029, section 3.4).
- A request through IOS's double buffer (a buffer not dword aligned), and a pass-through (IOR function `0Fh`).
- The installer's part and the packages (design record 0029, section 8).
