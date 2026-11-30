# xHCI98 3.6.0.0's bus driver, built unchanged: the reference build

A build record, not a test of the driver: nothing built here was loaded on any system. It is the driver half of step 2 of the order of work in design record 0001 (section 11: "xHCI98's own host suites and build run ... with this repository's toolchain, unchanged, as the reference"). The host suites of that step are recorded with rdc-usb-core, where the core files go, and are not run here. What is recorded is what the arriving, renamed `rdcuxhci.sys` is to be compared with: the commands, the tools' versions, the warnings, the images and their headers, whether a second build gives the same bytes, the imports, xHCI98's own gates, and the images xHCI98 published.

## What was built

- **Source**: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5` (`044021d01` below). In the maintainers' clone `git rev-parse HEAD` gave that commit and `git status --short src scripts` gave nothing: no file under `src` or `scripts` was modified.
- **Tree built**: the tracked files at that commit, exported with `git archive 044021d01` into a scratch folder outside the clone (`<scratch>` below). The clone was not built in and not changed. The export's files are CRLF, as a checkout's.
- **Toolchains**: the maintainers' copies, not copied: each folder of the clone's git-ignored `tools` was reached from `<scratch>\tools` by a directory junction, since xHCI98's build finds every kit under its own `tools`. Open Watcom 2 was found at its install folder (xHCI98's default when `WATCOM` is unset).
- **Not run**: xHCI98's `scripts\build-driver.cmd` as a whole. It opens its run by noting the commit and the tree's state for its gated build record (`scripts\package\write-gated-manifest.ps1 -RunStart`), which needs a git work tree, and it also builds Stor98 and `S98VSD.VXD`, which are not carried (`README.md`; design record 0001, 4.5). Instead each build line it runs was run as it writes it, and then each gate it runs on that image (below).

## Toolchains, as their banners print them

| Leg | Compiler | Linker | Kit |
|---|---|---|---|
| x86, the bus driver, UAS, connection manager, NDIS 5 miniport | `tools/MSVC600`: "Microsoft (R) 32-bit C/C++ Optimizing Compiler Version 12.00.8804 for 80x86" | `tools/ntddk/bin/link.exe`: "Microsoft (R) Incremental Linker Version 5.12.8181" (first on the path the DDK sets, before MSVC 6.0's own); resources by `tools/ntddk/bin/rc.exe`, "Version 5.00.2134.1 - Build 2134" | `tools/ntddk`, the Windows 2000 DDK, `setenv.bat <ddk> free|checked w2k x86`; its `bin/ddkvars.bat` points it at `tools/MSVC600` (setenv prints "Installation of MSVC not detected!!!" and goes on) |
| amd64, the bus driver, UAS, connection manager, NDIS 5 miniport; with `x64 WIN7 no_oacr`, the NDIS 6.20 miniport | `tools/WinDDK71/bin/x86/amd64/cl.exe`: "Microsoft (R) C/C++ Optimizing Compiler Version 15.00.30729.207 for x64" | `tools/WinDDK71/bin/x86/amd64/link.exe`: "Microsoft (R) Incremental Linker Version 9.00.30729.207" | `tools/WinDDK71`, WDK 7.1, `setenv.bat <wdk> free|checked x64 WNET no_oacr` |
| x86, the helper `xhcihlpr.sys` and the NDIS 6.20 miniport `xhcinet6.sys` | `tools/WinDDK71/bin/x86/x86/cl.exe`: "Version 15.00.30729.207 for 80x86" | 9.00.30729.207 | WDK 7.1, `x86 WXP no_oacr` (helper), `x86 WIN7 no_oacr` (NDIS 6.20) |
| `XHCIPFW.VXD` | Open Watcom 2, `binnt64/wcc386.exe` (`tools/README.md`) | The Windows 98 SE DDK's `LINK.EXE`, staged from `tools/win98ddk-extracted` by xHCI98's `src\vsd\stage-ddk.ps1`, held to its hashes there | Python 3.14.4 for its link checks |
| `XHCIPFW.SYS` | As the x86 leg | As the x86 leg | `tools/ntddk` |

## The flavours, and how each is built

`src\sources` knows two flavours and refuses any other: release (`BUILD_ALT_DIR=fre`, the DDK's free environment, `-DXHCI_FLAVOUR_RELEASE` and `NTNOFPO=1`, which keeps frame pointers on the MSVC 6.0 build) and qemu, the test build (`BUILD_ALT_DIR=chk_qemu`, the checked environment, `-DXHCI_DBG_LIVE -DXHCI_DBG_E9 -DXHCI_FLAVOUR_QEMU`). A value of `XHCI_EXTRA_DEFINES` is refused. On x86 `LINKER_FLAGS=-merge:.rdata=.text`; amd64 keeps `.rdata`.

There is no checked "debug" flavour: xHCI98 retired it, and the checked environment's own `BUILD_ALT_DIR=chk` is refused. Read here: `build -cZ` under `setenv.bat <ddk> checked w2k x86` with `BUILD_ALT_DIR` left as setenv sets it stopped at `sources(171) : U1050: BUILD_ALT_DIR is "chk" and this tree knows exactly two flavours`, linked nothing, wrote no `.err` file, and `build` still exited 0. So the absence of the image, not `build`'s exit code, says that a build failed; xHCI98's wrapper tests for the `.err` file and for the image.

Each build is one child `cmd`, since `setenv.bat` is not idempotent across flavours; `BUILD_ALT_DIR` is set after `setenv.bat`, so that the libraries stay those of the environment (`libfre`, `libchk`) while the objects go to `objfre` or `objchk_qemu`. The lines, as xHCI98's `scripts\build-driver.cmd` writes them, with `<repo>` the tree's root, which may hold no space, and `<ddk>` and `<wdk>` passed unquoted:

```
x86 release:   cmd /c "call "<ddk>\bin\setenv.bat" <ddk> free w2k x86 && set "BUILD_ALT_DIR=fre" && cd /d "<repo>\src" && build -cZ"
x86 qemu:      cmd /c "call "<ddk>\bin\setenv.bat" <ddk> checked w2k x86 && set "BUILD_ALT_DIR=chk_qemu" && cd /d "<repo>\src" && build -cZ"
amd64 release: cmd /c "call "<wdk>\bin\setenv.bat" <wdk> free x64 WNET no_oacr && set "BUILD_ALT_DIR=fre" && cd /d "<repo>\src" && build -cZ"
amd64 qemu:    cmd /c "call "<wdk>\bin\setenv.bat" <wdk> checked x64 WNET no_oacr && set "BUILD_ALT_DIR=chk_qemu" && cd /d "<repo>\src" && build -cZ"
```

with `<ddk>` = `<repo>\tools\ntddk` and `<wdk>` = `<repo>\tools\WinDDK71`. The other drivers take the same lines with `cd /d` to `src\uas`, `src\cm`, `src\net\ndis5`, `src\hlpr` (WDK 7.1, `x86 WXP no_oacr`) and `src\net\ndis6` (WDK 7.1, `x86 WIN7 no_oacr` or `x64 WIN7 no_oacr`). The x86 and amd64 builds write the same log names in `src` (`buildfre.log`, `buildchk_qemu.log`), so they were run one after the other, never at once in one tree, as xHCI98's tree lock enforces. Output: `src\objfre\i386\xhci98.sys`, `src\objchk_qemu\i386\`, `src\objfre\amd64\`, `src\objchk_qemu\amd64\`.

## The bus driver, `xhci98.sys`

Each flavour was built twice from a clean output folder (the amd64 release three times).

| Build | Files compiled | Warnings | Size (bytes) | SHA-256 of the first build |
|---|---|---|---|---|
| x86 release | 79 | 289: C4090 144, C4024 144, C4761 1 | 490,765 | `ecdec1574faa809b32079012311bd28a6330b3236020c16ea6b0e46c800bebf2` |
| x86 qemu | 79 | 291: C4090 145, C4024 145, C4761 1 | 585,218 | `3237755259fcf9cc4f39f716d8ce6f147f4124de562d3dc5c44232bb08c8eb62` |
| amd64 release | 81 | `build` reports 8; none is the compiler's (below) | 543,232 | `9f79ccc84b1a8520b44c99d6e656c2cfdba51572192fc2d350ea10125b54c18b` |
| amd64 qemu | 81 | `build` reports 16: the same 8, and the compiler's 8, C4995 4 and C4996 4 (`ExInitializeWorkItem`, `ExQueueWorkItem` deprecated, in `hcd_power.c`, `hcd_hubfdo.c` and `hcd_susp.c`) | 1,067,520 | `22a834ae9afacea23f6c8ce8a004f1265c68de5219ef576c30fa0660019df68c` |

The x86 warnings are the same in both builds of a flavour (`buildfre.wrn` byte-identical); the most are in `hcd_io.c` (30 of each of C4090 and C4024), `hcd_urb.c` and `hcd_susp.c` (28 each), all of C4090 "different 'volatile' qualifiers" with its C4024. WDK 7.1's `build` counts as a warning each of its "path contains nonexistant ..., removing" notices: 3 for folders WDK 7.1's own setenv names that the administrative install does not hold (`tools\sdv\bin`, two under `tools\pfd`), and the rest for folders of the host's own `PATH`. So the count on amd64 depends on the host's `PATH`, and the amd64 release build had no compiler warning.

The SHA-256 of each image is not a reference: it changes on every build (below) and with the folder built in.

### PE headers

| | x86 release | x86 qemu | amd64 release | amd64 qemu |
|---|---|---|---|---|
| Machine | i386 (0x014C) | i386 | AMD64 (0x8664) | AMD64 |
| Optional header | PE32, linker 5.12 | PE32, 5.12 | PE32+, linker 9.00 | PE32+, 9.00 |
| Subsystem | Native (1) | Native | Native | Native |
| OS version | 5.00 | 5.00 | 6.01 | 6.01 |
| Subsystem version | 5.00 | 5.00 | 5.02 | 5.02 |
| Image version | 5.0 | 5.0 | 6.1 | 6.1 |
| Image base | 0x10000 | 0x10000 | 0x10000 | 0x10000 |
| Characteristics | 0x010E | 0x010E | 0x0022 | 0x0022 |
| Size of image | 444,448 | 535,168 | 573,440 | 1,093,632 |
| Debug directory | MISC (272 bytes), FPO (45,968), CodeView NB10 with the PDB's path | MISC, FPO (49,696), CodeView NB10 | CodeView RSDS with the PDB's path | CodeView RSDS |

### Sections

Virtual size / raw size, in bytes.

| Section | x86 release | x86 qemu | amd64 release | amd64 qemu |
|---|---|---|---|---|
| `.text` | 418,988 / 419,008 | 504,944 / 504,960 | 507,714 / 507,904 | 1,019,508 / 1,019,904 |
| `.rdata` | merged into `.text` | merged into `.text` | 15,088 / 15,360 | 8,012 / 8,192 |
| `.data` | 14,212 / 14,240 | 15,228 / 15,232 | 15,224 / 512 | 16,248 / 512 |
| `.pdata` | | | 13,632 / 13,824 | 32,316 / 32,768 |
| `INIT` | 1,938 / 1,952 | 1,962 / 1,984 | 2,126 / 2,560 | 2,146 / 2,560 |
| `.rsrc` | 976 / 992 | 976 / 992 | 976 / 1,024 | 976 / 1,024 |
| `.reloc` | 7,590 / 7,616 | 11,328 / 11,328 | 1,020 / 1,024 | 1,116 / 1,536 |

### Reproducibility

Not byte-identical: two builds of the same flavour in the same folder differ, every time, in the same fields and nowhere else (each pair compared byte by byte, each differing byte named by the PE field it lies in):

- x86 (both flavours): 6 bytes: the file header's time stamp, the checksum, the time stamp of each of the three debug directory entries, and one byte of the CodeView NB10 record's signature, which is the link time.
- amd64 (both flavours): 20 or 21 bytes: the time stamp, the checksum, the debug directory entry's time stamp, and the 16-byte GUID of the CodeView RSDS record.

Every section's content is otherwise the same. The CodeView record holds the full path of the PDB as built (`<repo>\src\objfre\i386\xhci98.pdb` and the like), so the image also changes with the folder it is built in, and its length with that path's length (below).

### Imports

Read with this repository's import check, `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-imports.ps1 -Path <image> -Report` (at this repository's commit `2353a287a6e27362e19293dfec9c8c06f861491a`):

| Build | Pairs | `HAL.dll` | `ntoskrnl.exe` | Against xHCI98's list for it, the rows for that flavour |
|---|---|---|---|---|
| x86 release | 74 | 7 | 67 | `scripts/import-gate/xhci98-imports.allow`, 74 rows `all`: identical |
| x86 qemu | 75 | 8 | 67 | the 74 and `HAL.dll!WRITE_PORT_UCHAR` (`qemu`): identical |
| amd64 release | 65 | 2 | 63 | `scripts/import-gate/xhci98-imports-amd64.allow`, 65 rows `all`: identical |
| amd64 qemu | 66 | 2 | 64 | the 65 and `ntoskrnl.exe!RtlAssert` (`qemu`): identical |

Identical means: every pair the image imports has a row for its flavour, and every row for its flavour is imported. Every row of both lists is marked `required` by xHCI98. The x86 lists' 31 denied names and the amd64 list's 7 are imported by neither image. No delay-load table is present.

### xHCI98's gates on these images

Each run as `build-driver.cmd` runs it, from `<repo>`:

| Gate | Command | Result |
|---|---|---|
| Frame pointers (x86 release only) | `scripts\check-frame-pointers.ps1 -Log src\buildfre.log` | Passed: "frame pointers kept (/Oy-)" |
| Import gate | `scripts\import-gate\check-imports.ps1 -Image <image> -Flavor release|qemu -Arch x86|amd64` | Passed, all four. Its evidence was present and authenticated: the Windows 2000 kernels and HALs, 22 Windows 98 SE drivers and `ntkern.vxd`'s names, and on amd64 the NT 5.2 amd64 kernels and HAL. Its rule on the object files that may hold a restricted pair: x86 10 pairs, release 10 references and qemu 11, over 78 objects; amd64 11 pairs, 12 references, by a source scan over 78 LTCG objects |
| Flavour marker | `scripts\check-flavour-marker.ps1 -Image <image> -Flavour release|qemu` | Passed: exactly `XHCI98_FLAVOUR_RELEASE` in each release image, `XHCI98_FLAVOUR_QEMU` in each qemu image |
| INF gate | `scripts\inf-gate\check-inf.ps1 -Arch x86`, `-Arch amd64` | Passed: x86 47 sections, 162 models; amd64 34 sections, 10 models |

Not run: xHCI98's text checks; the self-tests of its step runner, import gate, INF gates, packager, QEMU launchers and VM matrix; its tool builds; the host suites (recorded with rdc-usb-core); the UAS, connection manager, networking, Stor98 and `txtsetup.oem` INF gates; the source stamp and the gated build record. Each reads git, belongs to a part not carried, or is not about the bus driver's image.

## Compared with the images xHCI98 published

The images in `releases/3.6.0.0` at `044021d01` (`98-me/xhci98.sys` and `nt-x86/xhci98.sys` are one file):

| | Published | Built here |
|---|---|---|
| x86 `xhci98.sys` | 490,763 bytes, `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f` | 490,765 bytes |
| amd64 `xhci98.sys` | 544,728 bytes, `df1bc165a3633180324fcc925dc671635151e5d29ba3e4672ca786d626d2c9a8` | 543,232 bytes |

How they were compared: each image's headers, section table and debug directory were parsed; each section's raw bytes were compared with the same section of the other image, and each byte that differs was named by the field or record it lies in. The import tables were read with this repository's check, `-Report`, as above.

- **x86**: the same headers but for the time stamp and the checksum; the same section table; every section byte-identical but for 10 bytes of the debug directory (the three entries' time stamps and the CodeView entry's size), which lies in `.text`; the MISC and FPO debug data identical. The CodeView record is 77 bytes here and 75 in the published image: it names the PDB by the path it was built at, which is 2 characters longer here. That is the whole size difference. The same 74 imports.
- **amd64**: `.text`, `.data`, `INIT`, `.rsrc` and `.reloc` byte-identical. `.rdata` differs in the debug directory entry (time stamp, size), in the CodeView RSDS record (its GUID, and the PDB's path, longer here), and after that record only by the position of what follows: the unwind data after it lies 4 bytes later here, and with that shift it is byte-identical. `.pdata`'s 1,136 entries are the same but for their unwind data addresses, each 4 more. The published image carries an Authenticode signature (a 1,496-byte certificate table, data directory 4) that this build has not: that is the size difference. The same 65 imports.

So the code and data built here are those xHCI98 published, but for the time stamp, the checksum, the debug record of the build's path and, on amd64, the signature.

## The other binaries of the build

Built with the lines above, release and qemu, and each held to its own import list (`check-imports.ps1 -AllowPath scripts\import-gate\<name>-imports[-amd64].allow`, with `-GateProfile net98` for `xhcinet.sys` on x86, `net6` for `xhcinet6.sys`, `hlprx86` for the helper) and to the flavour marker. All built; every gate passed. Not compared beyond size with the published images: each x86 image here is the published size or 2 bytes larger (the PDB path), each amd64 image 1,496 bytes smaller (the signature).

| Image | x86 release (bytes) | amd64 release (bytes) |
|---|---|---|
| `xhciuas.sys`, the UAS driver | 48,482 | 61,952 |
| `xhcicm.sys`, the connection manager | 659,184 | 710,144 |
| `xhcinet.sys`, NDIS 5 | 20,392 | 22,528 |
| `xhcinet6.sys`, NDIS 6.20 | 17,920 | 23,040 |
| `xhcihlpr.sys`, the helper (x86 only) | 13,568 | |
| `XHCIPFW.VXD` (`src\pfw\build.cmd`, and `qemu`) | 11,961, byte-identical with the published `98-me/cm/XHCIPFW.VXD` (`5af61b879ab09b7a68ca6626589fe31f897077a8908ee4ed3d9d9e93b474b2a7`); its link checks passed | |
| `XHCIPFW.SYS` (`src\pfw\nt\build.cmd`, and `qemu`) | 13,717 (published 13,715); its import gate passed | |

## What the arrival's import lists are derived from

`docs/testing/reference/rdcuxhci-x86.allow.proposed` and `rdcuxhci-amd64.allow.proposed` are the proposed lists of `rdcuxhci.sys`, in the format of `scripts/imports/README.md`, for `scripts/imports/` when the bus driver arrives (design record 0001, section 7). Each carries every row of xHCI98's list for `xhci98.sys`: 75 rows on x86 (74 `all`, `HAL.dll!WRITE_PORT_UCHAR` `qemu`), 66 on amd64 (65 `all`, `ntoskrnl.exe!RtlAssert` `qemu`), with xHCI98's evidence as notes and its citations of its own tasks and records left out. Both were checked with this repository's import check against the four images built here, named as the list expects, with `-ListDir` and `-Flavour`: each image passes with its own flavour, and each qemu image fails as `release` on its one test-build import.

**What the MSI4NT decision removes from them: no row.** Design record 0001, section 7.1, does not carry `msi4nt.h`, `hcd_msgnt.c` (but for `HcdMsgNtFindRoutine` and its lock, open as its question Q17), `hcd_msg4.c` and `xhci_msg4.c`. How it was read: the symbol table of each object of the x86 release and qemu builds (MSVC 6.0's `dumpbin /symbols`, the undefined `__imp_` symbols), set against each imported pair. Every pair the x86 images import is referenced by at least one object outside `hcd_msgnt.obj`, `hcd_msg4.obj` and `xhci_msg4.obj`; 24 of them are referenced by those objects as well as others. `ntoskrnl.exe!DbgPrint`, called without an import thunk, was not in the objects' `__imp_` symbols; it is called by `hcd_log.c` and `xhci_dbg.c`. The amd64 objects are LTCG objects, with no symbol table to read, so the seven pairs only the amd64 image imports were read in the source: `KeAcquireSpinLockRaiseToDpc` and `KeReleaseSpinLock` (the spin lock macros' amd64 form), `KeBugCheckEx` (the /GS failure report), `RtlAssert` (the checked headers' ASSERT), `MmMapLockedPagesSpecifyCache` (`hcd_stage.c`), `MmGetSystemRoutineAddress` (`hcd_msi86.c`: `IoConnectInterruptEx` on Vista and later and `ExSetTimerResolution`, both carried) and `ZwCreateKey` (`hcd_ctl.c`, the Intel port switchover, carried); none is used only by the files not carried.

Not established: whether an import is used only inside the regions of mode 4 that section 7.1 removes from files that are carried (`hcd_ctl.c`, `hcd_entry.c`, `hcd_msi86.c` and the rest). The objects were read whole, so such an import would show as used by a carried file, and it is kept by these lists. The image built after the removals, read with `-Report`, says whether any row is left unused.

## What this record does not show

That any image built here loads or works: none was loaded. That the build is the same from another folder: only the debug record's path is expected to differ, and that was read only against the published images. The host suites: recorded with rdc-usb-core.
