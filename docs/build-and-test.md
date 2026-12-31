# Build and test

Toolchains, how to build, the checks a change must pass, and how tests are run (roadmap task 0.1).

The code of the folders in the first table below is here and builds with `scripts/build-all.cmd`. This document says which toolchain each folder builds with, where each is fetched, and what each folder's build calls. A row marked "As read" is a toolchain read from the maintainers' copy; how far a build or a check has been run is in `docs/testing/`, not here.

## The rule

Each part keeps its source project's toolchain (maintainers; `roadmap.md`, "Decided for every RDC repository"): the WINusb code its Open Watcom 2 and NASM (no WINusb code is built here since the Windows 95 host was retired, roadmap task 25.9; the toolchain stays listed), xHCI98's the ones its own build documents name. One stated departure (maintainers: "MSVC 6.0 + NT 4.0 DDK"): code for NT 3.1 to 4.0, WINUSB 1.4's host until it was retired and the shim since, is built with MSVC 6.0 and the NT 4.0 DDK, not with the NT 4.0 DDK and Visual C++ 4.0 WINUSB 1.4 names, and a driver so built is read in an NT 3.1 guest first (`testing/test-plan.md`). Each operating-system folder builds with that system's own toolchain and uses only what that system provides (`AGENTS.md`).

No toolchain is tracked. Kits and compilers go in `tools/`, reference source in `external/`; both are git-ignored except their `README.md`, which records each file's name, version, SHA-256 and where it is fetched. Every value in the tables below that is marked "as read" was read from the maintainers' copy; a row marked "to fetch" is not yet on the maintainers' build host.

## Toolchain of each folder

| Folder | Code it starts from | Toolchain | State |
|---|---|---|---|
| `src/wdm` | xHCI98 | 32-bit drivers: MSVC 6.0 (`cl` 12.00.8804) with the Windows 2000 DDK (5.00.2195). 64-bit drivers: WDK 7.1 (7600.16385). xHCI98 also builds two of its 32-bit drivers with WDK 7.1: the helper `xhcihlpr.sys` (its `WXP` environment) and the NDIS 6.20 miniport `xhcinet6.sys` (its `WIN7` environment). | As read |
| `src/vxd` | xHCI98 (`XHCIPFW.VXD`, with the driver it serves) | xHCI98's VxDs: Open Watcom 2's 32-bit compiler with no runtime, linked by the Windows 98 SE DDK's `LINK.EXE` 5.12, against headers of that DDK, with Python 3 for the link checks. The Windows 95 host, built with NASM, was retired. | Open Watcom 2, Python 3 and the Windows 98 SE DDK as read |
| `src/wdm/pages` | Windows 95 Device Manager pages | The Windows 95 DDK (INC16 and LIB) and the 16-bit compiler. Set `RDCU_W95DDK` to the extracted kit, or use `scripts/build-pages.ps1 -Ddk95 <path>`. | See record 0095 |
| `src/installer` | xHCI98 (`xhciinst`, `xhcicln`) | 32-bit programs: MSVC 6.0. 64-bit programs: WDK 7.1's amd64 compiler. The Windows 98 SE and ME device-install helper: Open Watcom 2's 16-bit compiler against the Windows 98 SE DDK's `setupx.h` and `setupx.lib`. The installer for Windows 3.x (task 23.8) has no toolchain named yet. | As read |
| `src/tree` | xHCI98 (`xhcitr`) | 32-bit: MSVC 6.0. 64-bit: WDK 7.1's amd64 compiler. | As read |
| `tests` | xHCI98's host tests; rdc-usb-core's host tests (task 0.6) | Host tests: MSVC 6.0 for x86 and WDK 7.1's amd64 compiler, as xHCI98's runner uses them. Guest tests: QEMU, with 7-Zip to stage files. Scripts: Python 3. rdc-usb-core's host tests build with what rdc-usb-core names. | As read |
| `scripts` | | Windows PowerShell 5.1 and git, nothing installed for them (`scripts/README.md`). | Written: the build's entry point, each folder's build and the checks (`scripts/README.md`) |

Windows 3.0 and 3.1x in 386 enhanced mode are to be served by a VxD host of this project's own (roadmap question 82; design record 0010), which needs nothing of WINWDM (below). Its folder, `src/win3`, and its toolchain, Open Watcom 2 and NASM, are adopted for the work and not yet agreed (task 23.3; `roadmap.md`, question 28). Dropped by roadmap question 141 (maintainers: "rdc-usb-dos only (Recommended)"): Windows 3.x in 386 enhanced mode is carried by rdc-usb-dos's Phase 7 and this repository has no driver for it; the text above stands as history.

## Where each toolchain is fetched

Each row gives the file, its version as read from the file or its installer, its SHA-256, its source, and where it goes. The SHA-256 values were computed with `sha256sum` over the maintainers' copy, or, for NASM, Python 3, QEMU and 7-Zip, over the copy the package manager kept and, where the row says so, a copy fetched again; what was recomputed for this document is in `testing/toolchain-files.md`. The same values are in `tools/README.md`, which is the list kept up to date. The Windows NT 4.0 DDK has no Microsoft download established: its row gives the maintainers' own media and its hash.

| File | Version | SHA-256 | Source | Goes to |
|---|---|---|---|---|
| `MSVC600.zip` (47,050,976 bytes) | Visual C++ 6.0, `cl` 12.00.8804 (its banner) | `a4c46a05039cc8f512043728c8132a830a04ffd68d6f038df100413ae6c21061` | https://github.com/itsmattkc/MSVC600, as xHCI98 records | `tools/MSVC600` |
| `WIN2KDDK.EXE` (68,905,688 bytes) | Windows 2000 DDK, 5.00.2195 (`inc/ntverp.h`) | `e81728f182a278fc749abe32a366ae6726f15ca5f2c9e43912672707a4df2213` | The repository https://github.com/KunYi/WDK_DDKArchive, the file `WIN2KDDK.EXE` with the SHA-256 beside it, from that repository's releases page; the repository as xHCI98 records it | `tools/ntddk` |
| `GRMWDK_EN_7600_1.ISO` (649,877,504 bytes) | WDK 7.1.0, 7600.16385 (`inc/api/ntverp.h`) | `5edc723b50ea28a070cad361dd0927df402b7a861a036bbcf11d27ebba77657d` | https://www.microsoft.com/en-us/download/details.aspx?id=11800 ("Windows Driver Kit Version 7.1.0") | `tools/WinDDK71` |
| `win98se_ddk.exe` (26,377,712 bytes) | Windows 98 Second Edition DDK | `08318354cbac0b17d2e976a70b901ceb336947e76e4af8c869efdc6327a6a5dc` | https://archive.org/download/win98se_ddk.exe/win98se_ddk.exe, as xHCI98 records | `tools/`, its cabinets extracted into `tools/win98ddk-extracted`; for `scripts/build-pfw.ps1` alone, its files placed as the kit's INFs place them, in `tools/win98ddk`, will do as well |
| `wdksetup.exe` (989,480 bytes; Microsoft's web bootstrapper, run with `/layout` to download the kit without installing it) | WDK 8.1, product 8.100.25984 (the payload `Windows Driver Kit-x86_en-us.msi`, SHA-256 `9fb57de1827c332712e7ea6dd55ee90f7ab0d8648dea9ea1599d005a27c9c14d`) | `fba23444286133a963048271f7eb0f65d1bf1df9290b7c73059901ba86632205` | https://download.microsoft.com/download/8/6/9/86925F0F-D57A-4BA4-8278-861B6876D78E/wdk/wdksetup.exe | `tools/wdk81`: only that one MSI, laid out with `msiexec /a <msi> TARGETDIR=...` |
| `ddk/winnt40-ddk-4.00.1381.iso` (164,300,800 bytes) | Windows NT 4.0 DDK, 4.00.1381 (`ddk/inc/NTVERP.H`; volume `WINNT40_DDK`) | `1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17` | The maintainers' own media; no Microsoft download established | `tools/nt4ddk` |
| `nasm-3.02-win64.zip` (641,314 bytes; the archive is not kept on the build host, its folder `nasm-3.02` is unpacked into `tools/nasm`) | NASM 3.02; whether it is the version WINusb's build names is read when its code arrives (task 1.3) | `161d0bfaff53c2f9e9f3e69fd0672323ebabafd1268976a5cec11be92a19aee7` | https://www.nasm.us/pub/nasm/releasebuilds/3.02/win64/nasm-3.02-win64.zip; fetched from there again and its SHA-256 is the one recorded (`testing/toolchain-files.md`) | `tools/nasm` |
| Open Watcom 2 | The installed snapshot (maintainers: "The installed snapshot"): the build made from commit `384387dcd4e58e7ad0f447fc2d89678274f1e810` of https://github.com/open-watcom/open-watcom-v2; identified also by the SHA-256 of its compilers, linker and assembler (`tools/README.md`); each reports "Version 2.0 beta" for 64-bit Windows, its banner's build stamp aside | Of the whole tree: not recorded, since an installed tree cannot be hashed as one file. Of `binnt64/wcc386.exe`, `wcc.exe`, `wlink.exe` and `wasm.exe`: in `tools/README.md`. Of the release's files: `open-watcom-2_0-c-win-x64.exe`, 128,145,854 bytes, `d4e496c593ef2acbc54d1eaeb31b31d9c62f86e39a09e61ada411ef34feaa01a`, the Windows x64 installer; the x86 installer and the snapshot archive are in `tools/README.md`. Which installer was run is not stated; the installed tree has `binnt64`, which fits the x64 one | The repository https://github.com/open-watcom/open-watcom-v2, the build made from commit `384387dcd4e58e7ad0f447fc2d89678274f1e810` (maintainers: "I used this build of open watcom"), its files fetched from that repository's releases page | Open Watcom's install folder, named by the `WATCOM` environment variable; xHCI98's build scripts read the same variable, with a default of their own when it is unset. The VxD builds (`scripts/build-vxd.ps1`, `build-pfw.ps1`, `build-vsd.ps1`) take `tools/watcom`, a link to that folder, when no `-Watcom`, `RDCU_WATCOM` or `WATCOM` names one (roadmap question 1311) |
| `python-3.14.4-amd64.exe` (30,310,128 bytes) | Python 3.14.4 (`python --version`); the 64-bit Windows installer | `b571567bd11ea98fd7a2cf85791d2c8557a63b1e04e9d1dae665a275cac87f1b` | https://www.python.org/ftp/python/3.14.4/python-3.14.4-amd64.exe; the copy Scoop kept for the installed version and a copy fetched from there again have this SHA-256 (`testing/toolchain-files.md`) | Installed; on `PATH`; the Microsoft Store's `python.exe` alias does not count, as xHCI98's build notes |
| `qemu-w64-setup-20260811.exe` (206,615,928 bytes) | QEMU 11.1.0 (`qemu-system-i386 --version`), the 64-bit Windows installer, installed with Scoop (`scoop install qemu`) | `f98a8aeb5f7faea9765b6dee28316c266cd179d80354a2fed8e50176f9a2e59f`; its SHA-512, `5bcf9eed634e8575a37b74f445af41a2fe4106da512d0c30c368301d4c105037fdfab40a5287367a28a957624cddebbc8c07e16c88ab6634f554cdf3d16bf543`, is the one published beside it | https://qemu.weilnetz.de/w64/2026/qemu-w64-setup-20260811.exe (its SHA-512 file: the same address ending `.sha512`); the copy Scoop kept has the published SHA-512, and the download's size at that address is the same; not fetched again (`testing/toolchain-files.md`) | On `PATH` |
| `7z2601-x64.msi` (2,002,432 bytes) | 7-Zip 26.01 (`7z`), the 64-bit Windows package, installed with Scoop (`scoop install 7zip`) | `a47ea8dcf8bc08e6de474cae77c828e031fa22cb528f6095defffebf11cd02f2` | The releases page of https://github.com/ip7z/7zip, the file `7z2601-x64.msi` (project page https://www.7-zip.org/); the copy Scoop kept and a copy fetched from there again have this SHA-256 (`testing/toolchain-files.md`) | Installed; on `PATH` |

The WDK 8.1 row is for reading only (task 14.2, task 2.1): the payload MSI holds the kit's headers, import libraries, KMDF 1.9, 1.11 and 1.13 and Inf2Cat, and no compiler (WDK 8.1 builds with Visual Studio 2013, which is not held), nor the Windows SDK 8.1's `sdkddkver.h`; no build here uses it. What it declares for streams is in `gap-analysis/streams.md`, section 1.6.

The NT 3.51 DDK and the NT 3.1 DDK are also on hand, for reading what those systems provide (the gap analysis, task 14.1); no build named here uses them. Their files and hashes are in `tools/README.md`.

Open Watcom 2 is pinned to the installed snapshot, identified by its repository, https://github.com/open-watcom/open-watcom-v2; the commit the build was made from, `384387dcd4e58e7ad0f447fc2d89678274f1e810`; the name, size and SHA-256 of each of its release files, as the releases page publishes them (the installer `open-watcom-2_0-c-win-x64.exe`, 128,145,854 bytes, `d4e496c593ef2acbc54d1eaeb31b31d9c62f86e39a09e61ada411ef34feaa01a`, and the others in `tools/README.md`); and the SHA-256 of the installed compilers, linker and assembler (`tools/README.md`). Its release tag is not cited: a source is identified by its repository, commit and file hashes (maintainers; `AGENTS.md`, "Maintainers decide"; `roadmap.md`, question 29).

## usb4-emu: optional, for the Thunderbolt 3 and USB4 readings

usb4-emu (https://github.com/yeokm1/usb4-emu) is a QEMU fork with Thunderbolt 3 and USB4 host, device-router, enclosure and dock models. It may be used for this project's readings, and this project may request changes of its models (roadmap question 27, maintainers: "Yes, and rdc may request usb4-emu changes"). It is needed only for the readings of Phases 9, 10 and 18 and for readings that need a controller behind a tunnel (a dock's xHCI, a controller that leaves under a running guest); no build here uses it.

- **No copy here.** Nothing of usb4-emu is tracked, fetched by a script or written by this project. It is built in its own checkout with its own toolchain (its `README.md` and `docs/TOOLCHAIN.md`); a reading uses an executable already built there, read in place. A model change a reading needs is made in usb4-emu, on a branch of its own under its own `AGENTS.md`, and is reported, never carried here. A harness that links this project's code with usb4-emu's model sources stays local and is never committed (roadmap question 27, maintainers: "Local only, not committed").
- **Composite fixture patches.** For task 11.27, design record 0098 keeps the RDC-authored fixture and Windows install-tree fallback patches in [`tests/qemu/`](../tests/qemu/README.md). The fixture instructions convert the CRLF patches to LF in the scratch build folder and apply those copies to a separate QEMU tree. The usb4-emu source tree, binary and firmware remain external.
- **Two environment variables**, beside `RDCU_QEMU`: `RDCU_USB4EMU` names the fork's `qemu-system-x86_64.exe`, and `RDCU_USB4EMU_SHARE` its firmware folder (QEMU's `-L`). The fork's executable needs the run-time libraries of the toolchain it was built with on `PATH`. No tracked file names a default path; a script that needs the emulator takes it from these variables or an argument and refuses to run without one.
- **What each record names**: the usb4-emu commit, the commit of its QEMU tree, the SHA-256 of the executable and of the firmware image used with `-bios`, the machine (`q35` or `pc`), the host profile or model and the device lines, with paths replaced by placeholders. Each reading is an emulator reading on a model by the author of the connection manager it is compared with (design record 0017, section 11.4), named so.
- **The fork's own SeaBIOS.** The fork carries a patched `bios-256k.bin` (SeaBIOS with the q35 S3 resume fix, usb4-emu's `docs/Q35-S3-RESUME.md`); without it no q35 guest resumes properly from S3. A reading that sleeps on q35 passes it with `-bios`; its SHA-256 is recorded with the reading.
- **A fixed host identity.** The host router's UUID (`usb4-host` property `uuid=`) is set the same on every run of a guest that records device identities (approval, marks, tunnel ports), so that the guest sees the same devices from one run to the next.
- **No unrelated xHCI behind a matching root port.** Once the connection manager's filter INF is installed, no xHCI of the guest's own sits behind a QEMU root port or bridge whose id that INF lists (`1B36:000C`, `1B36:0001`): the guest's own USB controller goes on the root bus (design record 0017, section 11.4).

## WINWDM: not a dependency

WINWDM was named an external dependency for Windows 3.x before roadmap question 82 (`AGENTS.md`, "Purpose", which stands as written). Under question 82 the Windows 3.x host needs nothing of it: nothing of it is fetched for the build or the tests, installed, bundled or tracked, and no copy of it is kept in this repository's folders. What was read of version 1.0, with the SHA-256 of the files read, is in `roadmap.md`, Phase 23. Dropped by question 141: carried by rdc-usb-dos's Phase 7.

## Setting up a build host

The toolchains were read on a Windows 11 x64 host. From a fresh clone:

1. Fetch each file in the table above into `tools/` under the name given, and check its SHA-256 (`certutil -hashfile <file> SHA256`, or `sha256sum`).
2. Unpack each into the place given. xHCI98's procedure applies until this repository's scripts carry it (task 0.2):
   - `MSVC600.zip` unpacks in place to `tools/MSVC600`; `cl.exe` runs from `tools/MSVC600/VC98/BIN` once `tools/MSVC600/Common/MSDev98/Bin` (which holds `MSPDB60.DLL`) is on `PATH`. No setup program is run.
   - `WIN2KDDK.EXE` is a cabinet self-extractor; its cabinets are extracted into `tools/ntddk` (`bin/setenv.bat`, `inc`, `libfre`, `libchk`), with a local `tools/ntddk/bin/ddkvars.bat` that points the DDK at `tools/MSVC600`. No installer is run.
   - The Windows 2000 DDK's `bin/setenv.bat` writes into the kit's own folder each time it runs: its line `%BASEDIR%\bin\MkCDir %BASEDIR%` makes the `dirs` files of the kit's sample tree again (twelve files, at the kit's root and under `src`, in the kit as unpacked here), so every 32-bit build of `src/wdm` gives those files and their folders a new time, whatever their contents were. A kit folder that must stay as it is, as one shared with another project, cannot serve this build: name a copy of it with `RDCU_W2KDDK`. Read on a full build: the twelve `dirs` files and their twelve folders carried the time of that build's 32-bit `src/wdm` step, and nothing else under the kits did.
   - WDK 7.1's payload MSIs are laid out with `msiexec /a <msi> TARGETDIR=...` (an administrative install, which registers nothing) into `tools/WinDDK71`.
   - The Windows 98 SE DDK is extracted into `tools/win98ddk-extracted`; xHCI98's builds copy the members they use from there, held to recorded hashes. `scripts/build-pfw.ps1` (`RDCUPFW.VXD`) also takes the kit with its files where its INFs place them, in `tools/win98ddk` (`bin/LINK.EXE` and `bin/MSPDB50.DLL`, as `BINS_DDK.INF`'s `[DestinationDirs]` gives them), when there is no `tools/win98ddk-extracted`, or named by `-W98Ddk` or `RDCU_W98DDK`; the two members are held to the same SHA-256 in either layout (roadmap question 1310). Open Watcom 2 emits i386 COFF directly with `-eoc`. LINK 5.12 links the staged `RDCUPFW.VXD` under that name and places its code and data in separate LE objects (design record 0135). It needs no MSVC. The other builds that use the kit read it in the flattened layout alone.
3. Install Open Watcom 2 from one of its release files (`tools/README.md` gives each file's size and SHA-256), set the `WATCOM` environment variable to its install folder (or, for the VxD builds, link that folder as `tools/watcom`), and check its four files against the SHA-256 values of `tools/README.md`.
4. Fetch Python 3, QEMU and 7-Zip by the rows of the table above, check each file's SHA-256, install them (the build host used Scoop, `scoop install python qemu 7zip`) and put them on `PATH`.
5. Clone to a path without a space: the DDK's `setenv.bat` takes its base directory verbatim, and xHCI98's build refuses such a path.

Nothing is installed machine-wide except Open Watcom 2, Python 3, QEMU and 7-Zip.

Set `RDCU_WDK71` to the root of WDK 7.1 when it is outside
`tools/WinDDK71`. BOOT packaging, local X86 Setup media, test signing
and the BOOT host fixtures use `bin/x86/makecat.exe` from that kit.
The packaging, media and signing scripts also accept `-Wdk` to select
a kit for that invocation.

## Building

Each folder's build calls:

| Folder | Build |
|---|---|
| `src/wdm` | The Windows 2000 DDK's `build` in its free environment (`tools/ntddk/bin/setenv.bat`, x86) for the 32-bit drivers, and WDK 7.1's `build` (`tools/WinDDK71/bin/setenv.bat`, `fre x64 WNET`) for the 64-bit ones, as xHCI98's `build-driver.cmd` does. |
| `src/wdm/usbd` | `scripts/build-usbd.ps1`: MSVC 6.0's `cl`, `lib` and `link` with the NT 4.0 DDK's headers and `ntoskrnl.lib`, at 0x200 alignment and marked 3.10; the Windows 98 SE DDK's, the Windows 2000 DDK's and WDK 7.1's USB headers and x86 `usbd.lib` read as checks (design record 0024). |
| `src/vxd` | `scripts/build-vxd.ps1`: `RDCUPFW.VXD` for Windows 98 SE and ME, built with Open Watcom 2 and the Windows 98 SE DDK's linker, its version resource with the Windows 2000 DDK's `bin\rc.exe`. |
| `src/installer`, `src/tree` | A build script per program, as xHCI98's `build.cmd` files: MSVC 6.0 for the 32-bit images, WDK 7.1's amd64 compiler for the 64-bit ones, Open Watcom 2 for the 16-bit helper. |
| `tests` | The host tests, built and run by the build (task 0.6 for rdc-usb-core's). |

The entry point is `scripts/build-all.cmd`, which runs `scripts/build.ps1`: the checks' self-tests, the text, lists, arrival evidence, installer guard, arrival manifest, platform and settings checks, rdc-usb-core's host tests, the VxD, WDM, installer and USB Tree builds, plus `src/bootconv` in full scope, the class drivers' binaries, RDCUQUAL, the packages, then the import, names, path and key checks, and stops at the first failure. A folder that holds anything beside its README and has no build step stops the build. `scripts/README.md` describes the scripts; `scripts/build.ps1` defines their order.

Run the whole build in the scope of the release: `noboot` from 0.1.5.0 on, the scope release 1 cuts use. `98-up` is the narrower developer scope.

```powershell
scripts\build-all.cmd -CoreDir <core-checkout> -ReleaseScope noboot
```

The build makes both flavours of `RDCUPFW.VXD` through `build-vxd.ps1` and
builds `RDCUQUAL.EXE` with the core's `scripts/build-rdcuqual.ps1` when the
commit pinned by `src/wdm/core.commit` contains its field guide. Both steps
run before package assembly. When the pin contains the guide, a missing
guide or builder in the checkout stops the build. Set `RDCU_WATCOM` or
`WATCOM` for both builds, or link the kit at `tools/watcom`. Set
`RDCU_W98DDK` for the VxD if the kit is outside the default locations.
Set `RDCU_FUNCTION_DIR` if the class drivers are outside the default
sibling checkout. The build stages the packages in `out/pkg` and the
base downloads in `out/dl` (design record 0099).

The release candidate collection (`build.ps1 -Rc`, or `scripts/build-rc.ps1` directly after a whole build) runs in an interactive session over that build's `out\` folder. Set `RDCU_DRIVERVER_DATE` (MM/dd/yyyy) before building and use the same date for candidate collection. Before its first step, `build-rc.ps1` creates and immediately removes a throwaway certificate using the guest packager's code-signing parameters and current user My store, including the private key and public CA copy. A failure exits 1 with one message naming the cause and saying to run the `-Rc` step in an interactive session. Use `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-rc.ps1 -PreflightOnly` to check certificate access alone before a whole build; it exits before kit checks or output changes. The collection's arguments and certificate-free host check are described in `scripts/README.md`.

The whole build feeding `-Rc` reads the Windows 98 SE DDK extracted at `tools\win98ddk-extracted`, or the folder named by `RDCU_W98DDK` (`-W98Ddk` on the individual VxD, USB driver and port-filter builds, `-Ddk98` on the installer and class builds); the collection itself reads the built files. A folder or link named `tools\win98ddk` is a fallback for `scripts/build-pfw.ps1` alone; the other builds require the extracted folder and report the missing path or member.

In full scope for release 2 development, `scripts/make-packages.ps1` makes seven required ready Setup images and up to three xHCI images for NT 3.1 to 4.0 per flavour in the base download's `BOOT\IMAGES` (design record 0002, section 9.8). The finalized 1.44 MB FAT12 layout includes each catalog. An oversized EHCI disk fails packaging. NTSETUP.TXT lists present images and any oversized xHCI images. Supply the explicit BOOT inputs through `-BootInputs` or `RDCU_BOOT_INPUTS`. An incomplete input set fails the base download. With no BOOT input directory configured, `scripts/build.ps1` selects developer partial staging and a distinct partial zip through `-NoFloppy`. See `scripts/README.md`, "The download", for the input layout and local Setup media.

### Steps on several processes

`scripts/build.ps1 -Jobs N` runs the steps of the build that do not depend on one another at the same time, at most N at once; `-Jobs 1` runs them one after another, in the order above, as the build always did. Without `-Jobs` (or with `-Jobs 0`) N is half the processors, at least 1 and at most 8. `scripts/build.ps1 -ShowPlan` runs nothing and prints each step's number, kind, prerequisites, start weight and name; `-StepTimes <file>` writes each step's seconds and exit code to a file after a run on several processes.

Each step is serial (S) or parallel (P), as the plan in `scripts/build.ps1` gives it. A serial step starts when every step before it has ended and every step after it starts when it has ended; a parallel step starts when the last serial step before it has ended, whatever the other parallel steps do. A serial barrier follows the source checks and the core's host tests (the checks' self-tests run on beside the builders) and makes the pinned checkouts once, before any builder starts; the WDM, EHCI and class builds name the locks of the kits whose `setenv.bat` they run (the Windows 2000 DDK's rewrites the kit's `dirs` files on every run, WDK 7.1's runs `Makedirs.exe` the first time) and never overlap with another step that names one of them; the barrier publishes the pinned checkouts it made, and a pin it cannot make fails it. The other serial steps of a whole build are the packages and base downloads: it reads what every folder's build and the class and RDCUQUAL builds wrote, and the import, names, path and key checks after it read what it and they wrote. The release candidate step, with `-Rc`, is serial too. Everything else is parallel:

| Steps | Where each writes |
|---|---|
| the self-tests of the checks, and the text, lists, lists lint, suites, DriverVer, release version, F6, arrival and platform and settings checks | nothing in the tree; a scratch folder under the step's own temporary folder, where one is needed; they read the source and the git history |
| rdc-usb-core's host tests | `out\usb-test` in the core's checkout |
| the builds of `src\vxd`, `src\wdm`, the Windows 95 property-page provider, `src\wdm\ehci`, `src\wdm\usbd`, `src\installer`, `src\bootconv`, `src\tree` and `tests\ntwdm` | `out\vxd`, `out\wdm`, `out\pages`, `out\ehci`, `out\usbd`, `out\installer`, `obj\bootconv`, `out\tree` and `out\ntwdm`, each with its own staging folder under it |
| the class drivers' binaries and RDCUQUAL | `out\class`, `out\basic`, `obj\class`, and `out\rdcuqual-build` in the core's checkout |

Each of these builds is one that the release cut already runs side by side with the others (`scripts/build-release.py`).

Each parallel step runs as this script started again with `-RunStep <number>` (the build's own switch, with `-StepDate`), a process of its own whose standard output and error go to one file, so the lines of a step come in the order it wrote them, and whose standard input is NUL. Each such process has its own `TMP` and `TEMP` and its own working folder, a folder under the build's temporary folder, in its environment from its first instruction, so the compilers' temporary files and anything a tool writes in its working folder never meet (the linker of MSVC 6.0 keeps files of fixed names in `TEMP`, and Open Watcom's `wcl386` writes `__wcl__.lnk` in its working folder, which the text check would list as an untracked file); the paths the build was given are made whole first. Each has `GIT_OPTIONAL_LOCKS=0`, so that the steps' reading of git takes no lock. The checkout of a pinned repository under `obj\pins` is made once, by the barrier step, so two steps never make one clone (design record 0248). The build's log is written by the build's own process: a step's lines are written whole, when the step and every step before it have ended, so it reads as a run one step after another, with the same headers, the same last line (`BUILD PASSED`) and the same exit code. A step that has failed ends the run at the first failing step in the order of the steps: the steps before it have all ended and been written, nothing after it is written, and the steps still running are stopped with their children. A step is not started when a step before it has failed. Steps are started heaviest first among those ready (the builds), which changes the time and not the log. A line a step writes is no longer shown while it runs, but when the steps before it have ended.

Each step's process is created suspended and put in a job object the build owns, which ends every process in it when its last handle closes, and only then let run, so nothing a step starts is ever outside the job; if the job cannot be had, no step starts. When a step fails, when the build is stopped with Ctrl+C and on any other way out, the job is ended and waited for before the build's temporary folder is removed, and if the build's own process is killed, closing the job ends the steps' processes, so no step's program is left running after the build, whatever stopped it.

The release cut runs `build.ps1 -SourceChecksOnly -Jobs 1`, and gives all its workers one budget (`worker_budget` in `scripts/release-cut.py`): the build's pool, the host suites' pool (`run-host-tests.ps1 -Jobs`), the check shards (run with `-Workers 1`), a phase for the checks that need several processes of their own, and the other jobs each weigh what they can have running at once, and the jobs running together never weigh more than `-Jobs` (a job heavier than that runs alone). In `scripts/build-release.py` the targets that run a kit's `setenv.bat` hold one lock for each kit they run, taken together in one order (WDM, EHCI, PFW and class targets, x86 and amd64). A step process writes its lines to a log file as UTF-8, one line feed to a line, and an error it does not catch ends the build with exit code 1 as it does one step after another; each step has a job object of its own, and a program a step leaves running is ended ten seconds after the step's own program has ended. `tests/run-host-tests.ps1` and `scripts/release-run.ps1` keep their own `-Jobs`, and the altered copies of a host suite run on `-AlterJobs` workers (`scripts/altpar.ps1`: half the processors, at least 1 and at most 8, when not given). The checks' self-tests run the build on their scratch trees one step after another (`-Jobs 1`), and have their own cases for a build on several processes (`tests/test-checks.ps1`); `tests/test-stepsched.ps1`, run by those self-tests, holds the cases of the scheduler on stand-in steps and of the build's plan.

## The checks

The build runs the checks for the selected release scope and stops on a failed one (task 0.2). Each check is a script in `scripts/` that also runs on its own (`check-text.ps1`, `check-lists.ps1`, `check-arrival-sha.ps1`, `check-platform.ps1`, `check-settings.ps1`, `check-imports.ps1`, `check-names.ps1`, `check-no-winwdm-ndis.ps1`, `check-paths.ps1`, `check-keys.ps1`; `scripts/README.md`), and `tests/test-checks.ps1` holds their self-tests: faults planted in a scratch tree that each check must catch, and cases it must let through. The native NDIS check also runs during the cut. It reads PE imports from `rdcunet.sys`, `rdcun31.sys` and `rdcun95.sys` in `out\wdm\x86\<flavour>\ndisn\` and scans the network INFs, installer C, header, RC and INX files, and native guest rig for hosted NDIS names. At the cut it requires the release image for each native part carried by the source tree.

The checks, as the roadmap states them:

- **The text check** (task 0.4): source is ASCII with CRLF line endings, with no byte of 0x80 or above and no control byte other than TAB, CR and LF. Documents count as source (maintainers: "Docs count as source").
- **The import check** (task 0.3): an explicit list of the imports each binary may use, checked in the build (`AGENTS.md`, "The rules that define this repository"). For a VxD, an LE image with no import table, the check finds its VMM and VxD service calls and holds them to an allow-list (maintainers: "Write a VxD service reader"; task 0.10); the reader is part of `scripts/check-imports.ps1` (`scripts/README.md`, "How a VxD's service calls are read").
- **The settings check** (task 0.5): every value a driver reads is written by its installation file and documented in `docs/using/`.
- **The names check** (design record 0017, section 11.1, B2; design record 0032, section 11.1, B2): no name of xHCI98's parts (`xhci98`, `xhcicm`, `xhcipf`, `xhcimark`, `xhcinet`, in any case) left in an image, INF or `.def` of the connection manager's parts or of USB4 networking, but the kept strings of `scripts/names/kept.allow`, each with its reason.
- **The lists check** (`scripts/check-lists.ps1`): every sentence "Tasks a, b and c are ticked" in `docs/roadmap.md` and `AGENTS.md` names exactly the tasks the roadmap ticks, in either of its two files (`docs/roadmap.md`, release 1, and `docs/roadmap-release-2.md`); every task number is in the two files once and none is missing from its phase; and a reading task `N.M-R` follows its task directly. The check also rejects duplicate four-digit Markdown filename prefixes within `docs/issues` and within `docs/design`.
- **The arrival snapshot evidence check** (`scripts/check-arrival-evidence.py`) verifies the first Windows copies in `docs/provenance/source-files.tsv` using local Git objects. It checks the xHCI98 rows' permitted-region counts and the permitted line counts for `.rc` and `.manifest` rows against the installer and WDM permitted-differences inventories. It also checks that the WINUSB row in `src/wdm/ehci/ARRIVAL.tsv` records the number of `src/usbdi.c` permitted regions in `docs/provenance/ehci-permitted-differences.json`. For msi4nt, it checks the live copy against its recorded Git blob and both SHA-256 hashes and compares the three local pin records with the expected commit. Verify the upstream branch pin separately.
- **The installer guard check** (`scripts/arrival-installer/check-guard.py`) checks the guard table against the expected guard-name inventory.
- **The arrival manifest check** (`scripts/check-arrival-sha.ps1`; roadmap question 540): every row of every `ARRIVAL*.tsv` names a file that is there with the recorded hash.
- **The platform check** (`scripts/check-platform.ps1`; design record 0025): every use of `IoIsWdmVersionAvailable` is a row of `scripts/platform/wdm-version.allow`.
- **The path check** (`scripts/check-paths.ps1`; below, "No build path in an image"): no image under `out\` carries a build path.
- **The key check** (`scripts/check-keys.ps1`; roadmap task 8.6; design record 0049): no private key reaches a tracked file, a package or a log.

Phase 0 is done when, from a fresh clone, following this document, the build runs every check, and an import planted outside a binary's list, or a byte of 0x80 or above planted in a source file, stops it (`roadmap.md`, Phase 0, "Exit").

### The 64-bit test signature

`scripts/sign-test.ps1` test-signs a package's `nt-x64\` folder with this project's test key, after the build and not part of it (roadmap task 8.6; design records 0012, section 5, and 0049). The key is a password-protected `.pfx` kept outside every repository. The password comes from the console, or, for this test key alone, from a password file the caller made, outside every repository and off any synchronised folder (roadmap questions 1344 and 1345):

```
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\sign-test.ps1 -Package out\pkg\<flavour> -Pfx <key>.pfx -PasswordFile <key>.pass -Wdk <WDK 7.1 folder>
```

`make-packages.ps1` makes the build's download tree (`out\dl\base\<flavour>\`) from `out\pkg\<flavour>\`. A download made before signing keeps the unsigned bytes. In full scope, if the ordinary X64 driver is signed, remaking the base download with `make-packages.ps1 -DownloadsOnly` also requires `-BootSignedX64 <folder>` pointing to a ready `BOOT\SETUP-NT\X64` folder copied from the unsigned base download and signed separately with `sign-test.ps1 -BootX64`. See `scripts\README.md`, "The download", for the full sequence. From 0.1.2.0 the cut produces one release ZIP with a root readme and its SHA-256 sidecar. `make-packages.ps1 -ReleaseZip -ReleaseScope noboot -Payload <signed payload> -Readme <readme.txt> -ZipOut <new folder> -ReleaseDate <yyyy-MM-dd>` makes that ZIP directly (the scope defaults to `full`, which expects `BOOT`), with `readme.txt`, `INTEGRATE.TXT` and the licenses at its root (up to 0.1.8.0 also `otherpkgs.txt`; from 0.1.9.0 the list is not in the zip, and `SETTINGS.TXT`, the hand-written settings reference `docs/using/settings-download.txt`, is; `scripts/md2txt.py --check` checks that it names every setting `docs/using/settings.md` and `settings-ehci.md` name, and the cut runs that check and reads the file under the scope) and a `SHA256.TXT` for all of it.

In `-ZipOut`, `-ReleaseZip` writes `rdc-usb-windows-<version>.zip` and its `.sha256` file. From 0.1.9.0 it also writes `rdc-usb-f6-2kxp-x86-<version>.img` and `rdc-usb-f6-xp-x64-<version>.img` (`rdc-usb-f6-2kxp-x64-<version>.img` up to 0.2.0.0), each with its own `.sha256` file. `-CheckReleaseZip` verifies the existing ZIP's inventory, its `SHA256.TXT` member hashes and the download SHA-256 sidecars. It checks the F6 images against the corresponding files in the archive and runs `check-version.ps1 -ReleaseFiles` to verify the release version and date. `-ReleaseZip` runs those checks after writing the outputs. The pack step also compares ZIP member bytes with the original inputs and checks ZIP metadata. The cut makes its download in this way from the signed payload. See [the release directory index](../releases/README.md).

Release signing never uses the password file or the test key; it is a separate step the maintainers take by hand. `tests/test-sign-test.ps1 [-WorkDir <dir>] [-Wdk <WDK 7.1 folder>]` holds the option's cases, on a throwaway key the run makes in a scratch folder of its own: a password file inside the repository, reached through a junction, missing, with a second hard link, a folder, the `.cer`, empty, not one line of ASCII, or longer than 1,024 bytes, each refused; a `.cer` that is a symbolic link to the password file refused, where the run may make one; the key made and opened under the file's password; a wrong password stopping the signing; and, with `-Wdk`, a small image and its catalog signed. In every case the password is absent from the script's output, whole or with its white space taken out, and no certificate of the test subject is left in the current user's `My` or `CA` store.

### The release gates

Before it builds, the cut checks that the release readme names no folder, and claims no system family (Windows 95, NT 3.1 to 4.0, USB boot), that the chosen release scope strips; from 0.1.5.0 the download's `INTEGRATE.TXT` (source `docs/using/integrate.txt`, required at its root by the repack and the zip check) is read under the same scope; the package's other text files are checked after packaging. Each release is bound to a scope (0.1.5.0: `noboot`); another scope needs `-AllowScopeStrip` and `-ScopeStripReason`, recorded in the release README section. See `scripts/README.md`, "Release scope".

Before every release is uploaded, run the three suites (stress, upgrade and install) on the signed release download of the cut, built from the Windows commit being cut. `scripts\release-guest-gates.ps1` does this in one step and `scripts\release-run.ps1` runs it after the cut (see the release checklist below); the commands that follow are what it runs for each suite. Use the shared guest queue and give each suite a fresh round name and output directory. Use `--place <leg>=box2` to move a selected WHPX-capable leg to the remote WHPX host. See [the site settings](../tests/guests/gate/README.md#site-settings).

```text
python -B -I tests/guests/stress/gate.py submit --candidate <candidate.zip> --candidate-commit <windows-commit> --unsigned-payload <unsigned-base-download> --out <stress-out> --site <site.json> --queue <queue> --round <stress-round> --release-blocking
python -B -I tests/guests/upgrade/gate.py submit --candidate <candidate.zip> --candidate-commit <windows-commit> --unsigned-payload <unsigned-base-download> --out <upgrade-out> --site <site.json> --queue <queue> --round <upgrade-round> --release-blocking
python -B -I tests/guests/install/gate.py submit --candidate <candidate.zip> --candidate-commit <windows-commit> --unsigned-payload <unsigned-base-download> --out <install-out> --site <site.json> --queue <queue> --round <install-round> --release-blocking
python -B -I tests/guests/stress/gate.py collect --out <stress-out> --queue <queue>
python -B -I tests/guests/upgrade/gate.py collect --out <upgrade-out> --queue <queue>
python -B -I tests/guests/install/gate.py collect --out <install-out> --queue <queue>
```

Use `run` with the same submission options to wait and collect in one command. With an unsigned base-download out folder as the candidate, submit and run can compute the payload inventory directly from the folder.

- The stress suite installs the candidate fresh on single-CPU Windows 98 SE and XP. It uses hubs on RDC xHCI and EHCI controllers and covers hot-plug, Bulk-Only and UAS copies, Safely Remove, USB Tree report and quick save, and Restart Controller. The default stress selection includes the required Windows 98 SE loads (`98se-load` and `98se-load-clean`) and the required XP load (`xp-load`). The load runs for at least 30 guest minutes. The `98se-load` leg forces UAS detach during active load, re-plugs the disk and requires a fresh copy and compare. The `98se-load-clean` leg uses Safely Remove before UAS detach. See [the stress suite](../tests/guests/stress/).
- The upgrade suite defaults to every required xHCI98 3.6.0.0 bridge leg in plan, submit and run. With `--previous <previous.zip>` it also selects the four native legs `98se-upg`, `98se-uas`, `xp-upg` and `7x64-uas`, which are then required. An omitted required leg leaves the gate INCOMPLETE unless another required leg fails. `--release-blocking` sets queue priority metadata. See [the upgrade suite](../tests/guests/upgrade/) and [the xHCI98 upgrade legs](../tests/guests/upgrade/x98/).

| Guest | Required upgrade legs |
| --- | --- |
| Windows 98 SE | `x98-98se-present`, `x98-98se-late`, `x98-98se-x98gone-late` |
| Windows ME | `x98-me-present`, `x98-me-late` |
| Windows 2000 | `x98-2000-present` |
| Windows XP | `x98-xp-present`, `x98-xp-late` |
| Windows 7 x64 | `x98-7x64-present` |

Use `--legs` to select optional shakedown legs. The native legs
(`98se-upg`, `98se-uas`, `xp-upg`, `7x64-uas`) are required whenever
`--previous <previous.zip>` is given; without it they are not selected, and
selecting one with `--legs` needs `--previous`. The optional `10x64-restage`
leg also needs `--previous`, and the release runner requires it. The route
comes from the previous release (`previous_route` in plan.json and in each
leg's run result): `control` for the unpublished RDC 0.1.1.0 package on
`98se-upg`, `setup-binds` when Setup binds the listed drivers, `probe-bind`
when the leg binds them by probe (`xp-upg`, or a `98se-upg` controller INF
with a missing or unparsable DriverVer), and `none` for legs with no previous
binds (`98se-uas`, `7x64-uas`). The optional `x98-10x64-present` uses the
bridge.

- The install suite (roadmap task 13.15) installs the signed download fresh on Windows ME, 2000, XP x64, Vista, 7 x64, 8.1 x64 and 10 x64 (the Windows 10 leg keeps the inbox USBXHCI under default Setup), with Windows 98 SE and XP x86 covered by the stress suite. The required `me-uas`, `2000sp4-uas` and `xp-x64-uas` legs install with `/uas`, cold boot, write and read back 64 MiB on a SuperSpeed UAS disk, and verify SHA-256 from the disk image. Each leg records the archive and its SHA-256, the guest Windows version and architecture, the install path and the result. After the gates pass the cut writes these rows as `docs/testing/release-install-<version>.md` in its record patch and links it from the release's section of `releases/README.md`. See [the install suite](../tests/guests/install/README.md). Earlier readings: [7 x64 installer readings](testing/installer-first-installs.md) and [10 x64 installer readings](testing/installer-first-installs-more-systems.md).
- Previous release upgrade legs: with `-PreviousZip <previous release ZIP>` the gate script adds the native upgrade legs (`98se-upg`, `98se-uas`, `xp-upg`, `7x64-uas`, `10x64-restage`) to the upgrade suite and requires each of them to pass. They install the previous release, bind devices, install the candidate over it and check that the old drivers are replaced (roadmap task 13.17).

Read each output's `verdict.json`. The top-level `verdict` is the suite decision, `legs` gives the required flag, checks, flakes and evidence for each leg, and `counts` tallies all leg verdicts. FLAKE-PASS means the leg recorded an allowed flake and all its required checks passed. INCOMPLETE means the evidence is missing or the reading is unfinished or invalid. Rerun the named legs under a new round and keep the original evidence intact. A release verdict must cover every required leg.

Exit codes are 0 for PASS (or success from plan or submit), 1 for a required product check failure, 2 for incomplete required evidence, and 3 for command, input or staging errors that prevent the gate from producing a verdict. A queue or evidence-fetch fault affecting one leg leaves otherwise passing evidence INCOMPLETE. Ship the release only when all three suites say PASS on the signed release ZIP and each `candidate.commit` equals the cut commit. Each `candidate.payload_sha256` records the gated build's unsigned payload hash, which `record-gates` compares with the cut's own, and `candidate.sha256` is the SHA-256 of the package the gate used, which it compares with the signed ZIP's. Builds are deterministic: every PE image carries the commit's time in place of the link time (`scripts/stamp-pe.py`, applied by `scripts/build-release.py`), so any build of a commit gives the same payload and a gate on any build of it names the cut's unsigned payload hash.

The scripted cut in roadmap task 13.18 calls the three suite entry points offline.

```text
python -I tests/guests/<suite>/gate.py judge --out <judge-out> --evidence <gate-evidence>/<suite>
```

For the scripted cut (`scripts\release-cut.ps1`, roadmap task 13.18), `release-guest-gates.ps1` copies each `<suite-out>/evidence` as `<gate-evidence>/<suite>/`. By hand, copy `<stress-out>/evidence` as `<gate-evidence>/stress/`, `<upgrade-out>/evidence` as `<gate-evidence>/upgrade/` and `<install-out>/evidence` as `<gate-evidence>/install/`, then pass the folder to `scripts\release-cut-gates.ps1` after the cut, as in the release checklist below. Each suite's `<suite-out>/evidence` folder contains `gate-inputs.json` with its candidate commit, unsigned payload hash, input hashes and queue states, plus the leg directories with `result.json`, the raw evidence used by the judge, and the wrapper logs.
The guest stress, upgrade and install suites must all pass on the signed download before every release. The upgrade suite includes the [xHCI98 to RDC guest legs](../tests/guests/upgrade/x98/README.md).

### Reuse of test programs

While a change is iterated on, a host suite is not built again when its inputs are unchanged. The reuse is for iteration only: a result that is recorded comes from a run that builds every suite, `tests/run-host-tests.ps1 -Rebuild` or `RDCU_REBUILD=1` in the environment. A newly built program is a new file, which the build host may hold for minutes before it runs, and MSVC 6.0 and Open Watcom stamp the build time into every image, so a rebuild of an unchanged test costs that wait again.

So `tests/run-host-tests.ps1` writes, beside each test image, a stamp: a SHA-256 over the bytes of the test's sources and of every file they include, whatever its name, followed through each file it includes in turn; a quoted include is looked for beside its includer, beside each file that encloses the includer (as MSVC looks), in the compiler's working folder, in the include folders and in the folders of every `*_INCLUDE` and of `INCLUDE`, an include in angle brackets in the working folder and those folders, and every file found in any of them is stamped, so the one the compiler takes is among them (a quoted include found nowhere adds every file of the folders it was looked for in, the system folders aside); the bytes of every file in the compiler's folder and the toolchain's other folders on its `PATH` (its passes, linker, DLLs and configuration files); the bytes of every file in the folders of `LIB`; the compiler's path and working folder, the variables that steer the compiler and linker (`INCLUDE`, every `*_INCLUDE`, `LIB`, `LIBPATH`, `CL`, `_CL_`, `LINK`, `WATCOM`, `WCL`, `WCL386`, `WCC`, `WCC386`, `WLINK`, `FORCE`) and the command line. Every file is read again for every stamp; nothing is remembered between stamps. The compiler runs in a child `cmd` with the toolchain's own `PATH`, `INCLUDE` and `LIB` (`scripts/build-programs.psm1`, `Invoke-ToolCmd`), and those are the ones stamped (`Get-ToolEnvTable`), not the variables of the process that runs the script.

A suite gets no stamp, and is built every time, when what it reads cannot be known from that scan: an include of a macro (`#include NAME`); a preprocessor line the scanner does not read with confidence as an include (a comment between `#` and `include` or before the name, a trigraph or digraph for `#`, `#import`, `#include_next`, `#pragma include_alias`; line splices are joined first, as the preprocessor joins them); a response file (`@file`) or a forced include (`/FI`, `-fi=`) in the command line or in a variable that steers the compiler; a `FORCE` variable.

A suite's image is moved after its run to `obj/testcache`, outside `out/`, where the import check reads every binary, with its stamp beside it. When the image and a stamp that matches are there, the suite is not compiled or linked and the image is run from there, the output saying `reused (inputs unchanged)`; otherwise the suite is built as before. The stamp holds the inputs' SHA-256 and the image's, and a reuse checks both, so an image another build wrote since is not taken for this one. It is written only after a build that made the image, the compiler's exit code 0 and the image written after the build began, so an older image that a failed build could not replace is a failed build and is never stamped; it is written under a temporary name and renamed into place. A lock beside the cached image (`<image>.lock`, opened alone and deleted by the system when its holder ends; one nobody holds is taken over) is held from the reuse check through the build, the run and the stamp, a reused image's run too, so two runners never build or stamp one image at once, and the image a runner checked or built is the image it runs, never one another runner put in its place. `tests/testcache.ps1` holds the functions; `tests/test-testcache.ps1` holds their cases, on a stand-in toolchain (each kind of change above, the force switch, `RDCU_REBUILD=1`, each case that gives no stamp, the compiler's own environment, toolchain bytes replaced with their length and time kept, an image or log not the stamp's, the stamp after a failed build, and the lock), which clear `RDCU_REBUILD` and the variables that steer the compiler themselves, and which `tests/test-checks.ps1` runs with `RDCU_REBUILD=1` inherited, beside its cases of `Get-ToolEnvTable`.

The reuse's limits, which a recorded run's rebuild does not have: includes are read by a scan of the text, not by preprocessing, so a file named by a construct the scanner does not model, beyond those that give no stamp, is not stamped (an include in a branch never taken is stamped all the same: a rebuild too many, never too few); a file the compiler or linker reads only through its own configuration, outside the folders hashed, is not stamped; a comment before the `#` (`/* c */ #include X`) hides the directive from the scan; a relative include folder is resolved against the folder of the process that stamps, even when the compiler runs in another (the suites' are made absolute against the stage first); a toolchain or header changed while a suite is being built may leave a stamp of the bytes read before the change; and every stamp reads the whole of the toolchain's and the libraries' folders, under a second for MSVC 6.0.

## How tests are run

In outline: host tests run on the build host as part of the build; driver tests run in QEMU guests and on real machines, each system and machine as the test plan names it. A reading on an emulator is called that, and a single reading is called single (`AGENTS.md`). The systems, guest images, machines and cases are in the test plan (`docs/testing/test-plan.md`, task 0.8); what was run and read is recorded in `docs/testing/`.

### QEMU's accelerator: `RDCU_QEMU_ACCEL`

Design record 0030. `start_qemu` in `tests/guests/qemuguest.py`, and in its copy in `tests/guests/rdcu-nt/`, chooses between TCG, QEMU's own emulation of the processor, and WHPX (the Windows Hypervisor Platform). When it uses WHPX it puts `-accel whpx` before the run's own `-accel` options; those stay after it as the fallback QEMU is to try when WHPX does not start, and a run that gave none gets `-accel tcg` as its fallback. A guest that fails once WHPX has started is not caught by it.

- **Unset or empty: WHPX on the vetted profiles.** A run whose profile key, the `--guest` that `run_e0.py` and `rdcu-nt/run_rdcu.py` pass to `start_qemu` as `guest`, is one of `xp`, `vista`, `7`, `764`, `10pc` and `1064pc` (`ACCEL_VETTED`) uses WHPX; every other profile, and every caller that names none, uses TCG. These are the profiles whose bases reached their desktops under WHPX in `docs/testing/whpx-boot-times.md`. The key is the profile, not the base image: a profile run on another base gets the same choice.
- **`RDCU_QEMU_ACCEL=tcg`** forces TCG on every run.
- **`RDCU_QEMU_ACCEL=whpx`** asks for WHPX on any run, vetted or not. Options may follow the name, as `whpx,kernel-irqchip=off`. Any other value is refused before QEMU starts.
- **Only `qemu-system-x86_64`.** It is the only emulator of the installed QEMU 11.1.0 with WHPX (`qemu-system-x86_64 -accel help` lists `tcg` and `whpx`; `qemu-system-i386 -accel help` lists `tcg` alone). A run started with `qemu-system-i386`, as the NT 3.1 to 4.0 readings of `tests/guests/nt` are, stays under TCG.
- **Never with `-icount`.** A run that passes `-icount` counts instructions, which TCG alone does; such a run stays under TCG.
- **Only through `start_qemu`.** The scripts that start QEMU themselves do not follow any of this: `tests/guests/rdcu-9x/vm9x.py` (and `rdcu-vxd`, which runs through it), `tests/guests/ntwdm`, `tests/guests/nt/ntvm.py` and `tests/guests/bases/baseimg.py`. `ctllen/ctl.py`, `detect/detect_9x.py`, `pcihp/run_pcihp.py` and `w2k-stick/run_stick.py` call `start_qemu` without a profile key, so they follow `RDCU_QEMU_ACCEL=whpx` and `=tcg` but get no vetted WHPX default. The PCI hotplug rig supplies `-accel tcg,thread=multi`, which remains the fallback if a hand run requests WHPX. Its queue wrapper sets `RDCU_QEMU_ACCEL=tcg`.
- **What each start records.** Beside `cmdline-<start>.txt`, which holds the line QEMU was given, each start whose QMP answers writes `accel-<start>.txt`: the accelerator the running QEMU names in QMP's `query-accelerators` (`not read` when the query fails), and why: `applied` (the variable), `vetted default (<profile>)`, `tcg forced`, or the reason WHPX was not used. A start that ends before QMP answers writes none. A record of a reading says which accelerator it ran under.
- `python -I tests/guests/qemuguest.py --self-test` runs the cases of the choice; the build does not run it.

## No build path in an image

No image carries the folder it was built in, or any folder of the machine it was built on. Two things put one there:

- **The program database's name.** The DDK's linkers write the `.pdb`'s full path into a driver's debug record. The builds take the folder off it after the link (`scripts/pe-paths.py pdb`, called by `common.psm1`'s `Set-ImagePdbName`): the record, which a debugger matches the `.pdb` by, stays, with the file's name alone, and the image's checksum is made again. An image signed is signed after it.
- **`__FILE__`.** The Windows 2000 DDK's remove-lock macros and the checked kits' `ASSERT` take it, and the kit's `build.exe` compiles by full path. The C files of the images that use one are staged with `#line 1 "<file>"` before their first line (`Copy-NamedSource`), which keeps their line numbers; the tracked files are unchanged. WDK 7.1's own `wdm.h`, whose checked `ASSERT` in inline routines takes it too, is staged the same way for the three test images it reached (`New-NamedKitHeaders`), first on the compiler's include path by the variable `CL`; the kit is not changed.

`scripts/check-paths.ps1`, run by the build last, reads every image under `out\` but a stage's, narrow and wide, for the tree's root, the core's and the user's folder, each component by its name or by an 8.3 alias (`RDC-US~1`), and for any path with a drive letter that ends as a source, header, object, library or `.pdb` does. `scripts/paths/kept.allow`, whose rows let a path through in a test build alone, has none.

## Release checklist

1. Prepare the approved download readme for the candidate version and
   cut date. Make the candidate commit available through its release tag.
2. Set the kit variables for the build host. Run the one release script
   from the release tag. It cuts, signs, repacks and verifies the download,
   then runs the guest suites on the signed ZIP and records them (steps
   3 and 4 below are its two halves; run them separately only to repeat one).

   ~~~powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\release-run.ps1 -Tag <tag> -ReleaseDate <yyyy-MM-dd> -Readme <file> -Out <empty-folder> -CacheDir <cache-folder> -Jobs <count> -ReleaseScope noboot -Site <site.json> -Queue <guestq-folder> -PreviousZip <previous-release.zip> -Sign Release
   ~~~

   0.1.5.0 and later are cut with `-ReleaseScope noboot` (the `95\` and `nt3-4\` folders, no USB boot). The cut refuses another scope for 0.1.5.0 and later unless `-AllowScopeStrip -ScopeStripReason <text>` is also given; the reason is recorded in the release README section. The cut also refuses a readme or package text (USBDRV texts included) that names a folder or claims a system family the scope strips.

   The cut prepares detached pinned trees and runs, in parallel, the
   sharded check self-tests, the source checks, the host suites (cached by
   source hash) and the shipped-variant installer and driver build. Then
   come the release checks. The script then stops and asks for the release
   key password: signing is the maintainers' step, and nothing before it
   needs the key (a missing key file stops the run before the build). It
   signs, repacks, verifies the download again and fills the release record,
   writing the gates as `GATES PENDING`. The record names the source by the
   Git trees of `src`, `scripts` and `docs/using`, not by the cut's commit: the pull
   request is squashed, and the squashed commit has the same trees. A rehearsal takes
   `-Commit <full-hash> -DryRun -Sign Test -SignerThumbprint <test-cert-sha1>`
   with the test key and password file, or `-Commit <full-hash> -DryRun -Sign None`
   for an unsigned rehearsal. It plans the guest suites without queueing any
   guest. `RELEASE-RUN-REPORT.txt` in the output gives the seconds of each
   phase and `CUT-REPORT.txt` those of each cut step. (`release-cut.ps1`
   alone is the cut without the guest suites; its `-GateEvidence <folder>`
   still judges evidence made earlier: a failing suite, or evidence that
   does not match the cut, refuses the cut.)
3. Run the three guest gate suites on the signed ZIP
   (`<Out>\downloads\rdc-usb-windows-<version>.zip`, with
   `--unsigned-payload` the unsigned base download the cut kept under
   `src\windows\out\dl\base\release`). `release-run.ps1` does this; by itself:

   ~~~powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\release-guest-gates.ps1 --out <Out> --site <site.json> --queue <guestq-folder> --previous <previous-release.zip>
   ~~~

   It submits the stress, upgrade and install suites together (each with
   its own round, `--release-blocking`), collects them, requires every
   required leg and every native upgrade leg to pass, copies each suite's
   evidence to `<Out>\gate-evidence\<suite>` and records them against the
   cut (`release-cut-gates.ps1` does the last part alone, for evidence made
   by hand: `-Out <Out> -GateEvidence <gate-evidence>`). Exit 0 means all
   three suites passed on that exact ZIP (the evidence names the cut commit,
   the cut's unsigned payload hash and the signed ZIP's SHA-256): the
   release record is rewritten to say so and carries the install legs record
   (the earlier one stays as `record-pending`). Any other result means
   recut; nothing is shipped.
4. Read CUT-REPORT.txt in the cut output. Review the generated
   record\release-record.patch and the downloaded file inventories.
   Publish the verified ZIPs and their checksums, and from 0.1.9.0 the two
   F6 images `rdc-usb-f6-2kxp-x86-<version>.img` and
   `rdc-usb-f6-xp-x64-<version>.img` (`rdc-usb-f6-2kxp-x64-<version>.img`
   up to 0.2.0.0) with their `.sha256` files beside
   the ZIP, and apply the record through the release review.

See [the release tooling](../scripts/README.md#cutting-a-release) for
the optional inputs and standalone shipped build.

## Release scope

Release 1 cuts use `-ReleaseScope noboot` from 0.1.5.0 on: the full package
without USB boot, with the `95\` and `nt3-4\` folders. `-ReleaseScope 98-up`
is the narrower developer scope. It stages the native 98 SE and ME,
NT x86 and NT x64 families with Setup for Windows 98 SE, ME, 2000, XP,
Server 2003, Vista, 7, 8, 8.1 and 10 on the supported architectures.
Windows 95, Windows 98 First Edition (4.10.1998) and NT 3.1 through 4.0
receive the release 2 refusal where the installer can load. See
[record 0115](design/0115-release-1-installer-system-gate.md).

The default, `-ReleaseScope full`, builds the historical Windows families
and keeps USB boot for release 2 development. Use full scope for the boot
converter, BOOT inputs, ready BOOT Setup media and local F6 assembly
using the BOOT route. To assemble an ordinary 32-bit F6 image locally,
use `make-f6-floppy.ps1 -Package <nt-x86 folder> -CdI386 <CD I386 folder>
-Out <image>` with the ordinary `nt-x86` folder from any scope. The build
runs the F6 source check
(`scripts/check-f6-oem.py`) in full and noboot scopes; in every scope the
packaging checks the two family files `nt-x86\txtsetup.oem` and
`nt-x64\txtsetup.oem` with `check-f6-oem.py --package` (question 2259). The 98-up build skips the
boot converter and its checks. The 98-up base download omits BOOT and WinWDM
and uses the complete base ZIP name. Packaging reports that it ignores
`-BootInputs` (or `RDCU_BOOT_INPUTS`), `-NoFloppy`, `-CdI386` and
`-BootSignedX64` when supplied in this scope. The native installer and
package completeness checks run during base assembly and
`-CheckDownloads`, independently of `-Release`.

Pass the same scope when calling `build-installer.ps1`, `build-class.ps1`,
`make-packages.ps1` (including `-CheckDownloads`), `check-imports.ps1`
or `build-rc.ps1` directly. The 98-up class build skips WinWDM class
outputs. The 98-up RC step skips the NT 4.0 DDK, `usbd\x86`, and the
winwdm-usbd and RDCUMSG rigs. The full build requires the NT 4.0 and
Windows 95 DDKs.

A full-scope candidate built without BOOT inputs collects
`rdcu-<flavour>-partial.zip` for each base download. For standalone
`build-rc.ps1` over a full-scope build made with BOOT inputs, pass
`-BootInputs` or set `RDCU_BOOT_INPUTS` as for the build. The 98-up
candidate collects `rdcu-<flavour>.zip`.

The installer defaults to `out\installer` for full or
`out\installer-98-up` for 98-up. If the standalone 98-up installer
build uses `-Out`, pass the same directory to `make-packages.ps1`
with `-ScopedInstallerOut`, including for download verification. The
packages and ZIPs share output paths across scopes. Copy the verified
artifacts before changing scope in the same checkout.
