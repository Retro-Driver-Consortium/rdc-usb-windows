# tools

Toolchains and third-party utilities used to build and test. Everything here except this file is git-ignored. Which folder builds with which toolchain, and how each is unpacked, is in `docs/build-and-test.md`.

## Files to fetch into this folder

Each SHA-256 was computed with `sha256sum` over the maintainers' copy (what was recomputed, and what fetched again, is in `docs/testing/toolchain-files.md`); each version was read from the file or from what it installs.

| File | Version | Size (bytes) | SHA-256 | Source | Unpacks to |
|---|---|---|---|---|---|
| `MSVC600.zip` | Visual C++ 6.0, `cl` 12.00.8804 | 47,050,976 | `a4c46a05039cc8f512043728c8132a830a04ffd68d6f038df100413ae6c21061` | https://github.com/itsmattkc/MSVC600 | `MSVC600` |
| `WIN2KDDK.EXE` | Windows 2000 DDK, 5.00.2195 | 68,905,688 | `e81728f182a278fc749abe32a366ae6726f15ca5f2c9e43912672707a4df2213` | The repository https://github.com/KunYi/WDK_DDKArchive, from that repository's releases page | `ntddk` |
| `GRMWDK_EN_7600_1.ISO` | WDK 7.1.0, 7600.16385 | 649,877,504 | `5edc723b50ea28a070cad361dd0927df402b7a861a036bbcf11d27ebba77657d` | https://www.microsoft.com/en-us/download/details.aspx?id=11800 | `WinDDK71` |
| `win98se_ddk.exe` | Windows 98 Second Edition DDK | 26,377,712 | `08318354cbac0b17d2e976a70b901ceb336947e76e4af8c869efdc6327a6a5dc` | https://archive.org/download/win98se_ddk.exe/win98se_ddk.exe | `win98ddk-extracted`, its cabinets with flattened names (every build that uses the kit); or `win98ddk`, its files where the kit's INFs place them (`scripts/build-pfw.ps1` alone: `bin/LINK.EXE` and `bin/MSPDB50.DLL`, the same SHA-256 as the flattened members) |
| `wdksetup.exe` (Microsoft's web bootstrapper, run with `/layout`; the files it downloads are 26 MSI and 107 CAB files and a .NET Framework 4.5 installer) | WDK 8.1, product 8.100.25984; for reading only (headers, import libraries, KMDF 1.9 to 1.13 and Inf2Cat; no compiler, no build uses it) | 989,480 | `fba23444286133a963048271f7eb0f65d1bf1df9290b7c73059901ba86632205`; the payload `Windows Driver Kit-x86_en-us.msi` is `9fb57de1827c332712e7ea6dd55ee90f7ab0d8648dea9ea1599d005a27c9c14d` | https://download.microsoft.com/download/8/6/9/86925F0F-D57A-4BA4-8278-861B6876D78E/wdk/wdksetup.exe | `wdk81` |
| `ddk/winnt40-ddk-4.00.1381.iso` | Windows NT 4.0 DDK, 4.00.1381 (volume `WINNT40_DDK`); with MSVC 6.0, the build of `tests/ntwdm`'s test program and of `rdcuusbd.sys` (maintainers: "MSVC 6.0 + NT 4.0 DDK") | 164,300,800 | `1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17` | The maintainers' own media; no Microsoft download established | `nt4ddk` |
| `ddk/winnt351-ddk-3.51.1057.1.iso` | Windows NT 3.51 DDK, 3.51.1057 (volume `WINNTDDK`); for reading only, no build uses it | 290,973,696 | `e7d1e90526cc431ab2dddbf8f211a2c9a2d7f9c1900d74e46cf842ed9981b530` | The maintainers' own media | Not unpacked |
| `ddk/winnt31-sdk-ddk-msdn.iso` | Windows NT 3.1 Win32 SDK and DDK, 3.10 (volume `WIN32SDK`); for reading only, no build uses it | 642,015,232 | `f9ffdd7854302d44170be17b8bf7b185fa9d3327a44225dbdab981b282a50849` | The maintainers' own media | Not unpacked |
| `nasm-3.02-win64.zip` (the archive is not kept; its folder `nasm-3.02` is unpacked) | NASM 3.02; the assembly stubs that come from WINusb used it (the VxD entry, the I/O supervisor port driver's entry and the WDM bridge's service stub), not the cores (maintainers); no build here uses it since the Windows 95 host was retired (task 25.9) | 641,314 | `161d0bfaff53c2f9e9f3e69fd0672323ebabafd1268976a5cec11be92a19aee7` | https://www.nasm.us/pub/nasm/releasebuilds/3.02/win64/nasm-3.02-win64.zip; fetched from there again, same SHA-256 (`docs/testing/toolchain-files.md`) | `nasm` |
| `python-3.14.4-amd64.exe` | Python 3.14.4, the 64-bit Windows installer (`python --version` on the build host) | 30,310,128 | `b571567bd11ea98fd7a2cf85791d2c8557a63b1e04e9d1dae665a275cac87f1b` | https://www.python.org/ftp/python/3.14.4/python-3.14.4-amd64.exe; the copy Scoop kept and a copy fetched again have this SHA-256 | Installed, on `PATH` |
| `qemu-w64-setup-20260811.exe` | QEMU 11.1.0, the 64-bit Windows installer (`qemu-system-i386 --version`), installed with Scoop | 206,615,928 | `f98a8aeb5f7faea9765b6dee28316c266cd179d80354a2fed8e50176f9a2e59f`; SHA-512 `5bcf9eed634e8575a37b74f445af41a2fe4106da512d0c30c368301d4c105037fdfab40a5287367a28a957624cddebbc8c07e16c88ab6634f554cdf3d16bf543`, which is the one published beside it | https://qemu.weilnetz.de/w64/2026/qemu-w64-setup-20260811.exe; its SHA-512 file is at the same address ending `.sha512`; the copy Scoop kept has that SHA-512; not fetched again | On `PATH` |
| `7z2601-x64.msi` | 7-Zip 26.01, the 64-bit Windows package (`7z`), installed with Scoop | 2,002,432 | `a47ea8dcf8bc08e6de474cae77c828e031fa22cb528f6095defffebf11cd02f2` | The releases page of https://github.com/ip7z/7zip (project page https://www.7-zip.org/); the copy Scoop kept and a copy fetched again have this SHA-256 | Installed, on `PATH` |

The three NT DDK images are named by the maintainers' naming scheme and identified by SHA-256, as the install media are (`docs/references/README.md`, "Install media"). `GRMWDK_EN_7600_1.ISO` is Microsoft's download name; the maintainers' copy of the same file (the same SHA-256) is `ddk/wdk-7.1-7600.16385.iso`.

To lay out the WDK 8.1 again: run `wdksetup.exe /layout <folder>` and compare each file with the SHA-256 list of the layout; then expand only `Windows Driver Kit-x86_en-us.msi` with an administrative image, which installs nothing system-wide: a small PowerShell script builds the argument string `/a "<msi>" /qn /L*v "<log>" TARGETDIR=<tools/wdk81>` (every path with a space quoted, the whole string passed to the program in single quotes) and runs it with `Start-Process msiexec.exe -Wait`; the tree `Windows Kits\8.1` appears under the target (3,965 files). A path with spaces left unquoted, or backslashes eaten by a Unix-style shell, makes the extraction fail (error 1606). The other MSIs (debuggers, test target setup, WDTF, MSBuild content, ARM) are not expanded; expand one the same way when a task needs it. Files read for the streams analysis, by path under `Windows Kits\8.1`:

| File | SHA-256 |
|---|---|
| `Include/shared/usb.h` | `7a334bcec5dfb09770a1a3641bf656932c97422f186e621bc63a5275969ba7ef` |
| `Include/shared/usbspec.h` | `cdf07ecf849df402d2e5661e8f53315d2dbd75ca1fdf0501b1f817619972672c` |
| `Include/shared/usbioctl.h` | `8a62ec955bd91d4ad267d99ca88571efe4628964955d096b08ea65ba5ee34bfb` |
| `Include/km/usbdlib.h` | `4f118e47491144260f455c9a83cb9f319e3191897656bff36d30d5db8da0a555` |
| `Include/km/wdm.h` | `cac4c4af00fbb781fd906e5527f49996de4102e2a8bf8e33f5250480b98eaf7d` |
| `Lib/win7/km/x86/usbd.lib` | `586bdf1fad0744ebf83aff5092f45747d829b1aa501236fef203bb577060560d` |
| `Lib/win7/km/x86/usbdex.lib` | `44bdee4f5102cafc8c816459401a532048596186bd25da2aec624a8fb20b99ff` |
| `Lib/wdf/kmdf/x86/1.9/wdfldr.lib` | `0412cb6ae477ea301f45690597b7fb6308e8e74a49651852c00d18240dc67065` |
| `bin/x86/Inf2Cat.exe` | `0a51b4d598ecf9ca4eb82cbb13e89d0eee8e477661616cd942cf0ade57ddaf27` |

The versions were read from: the compiler's banner (`MSVC600/VC98/BIN/CL.EXE`); `inc/ntverp.h` of the unpacked Windows 2000 DDK; `inc/api/ntverp.h` of the unpacked WDK 7.1 and the title of its download page; xHCI98's record of the Windows 98 SE DDK; `ddk/inc/NTVERP.H` (NT 4.0, NT 3.51 and NT 3.1) inside each ISO, with the ISO's volume label.

## Still to fetch

Nothing that a build named here uses.

Not fetched: Visual C++ 4.0, since WINUSB 1.4's code builds with MSVC 6.0 and the NT 4.0 DDK (maintainers: "MSVC 6.0 + NT 4.0 DDK"); and MinGW-w64, which is not used here.

When each is fetched, its file, version, size, SHA-256 and source are added to the table above.

## Installed outside this folder

Recorded by version, as read on the maintainers' build host. Open Watcom 2's release files are recorded below the table; Python 3, QEMU and 7-Zip are in the files table above, each with the SHA-256 of the file the version was installed from.

| Tool | Version | Read by | Source |
|---|---|---|---|
| Open Watcom 2, in its install folder, named by the `WATCOM` environment variable; or linked into this folder as `watcom`, which `scripts/build-vxd.ps1` and `build-pfw.ps1` take when no `-Watcom`, `RDCU_WATCOM` or `WATCOM` names one | The installed snapshot (maintainers: "The installed snapshot"): the build made from commit `384387dcd4e58e7ad0f447fc2d89678274f1e810` of open-watcom-v2, and the SHA-256 of its compilers, linker and assembler (both below); each reports "Version 2.0 beta" and "(64-bit)", its banner's build stamp aside | The maintainers; the banner of each file, run with `-?` | https://github.com/open-watcom/open-watcom-v2, its files fetched from that repository's releases page |

Open Watcom 2's snapshot is identified by these files, since an installed tree cannot be hashed as one file. Each SHA-256 was computed with `sha256sum` over the installed file; paths are relative to the install folder, and only `binnt64` is present in the snapshot.

| File | What it is | Size (bytes) | SHA-256 |
|---|---|---|---|
| `binnt64/wcc386.exe` | Open Watcom C x86 32-bit Optimizing Compiler, Version 2.0 beta (64-bit) | 118,272 | `593d8963a93e544fa60b45b4f2138e5cdb17fc0039c2024cfee0fc0f5894c9d9` |
| `binnt64/wcc.exe` | Open Watcom C x86 16-bit Optimizing Compiler, Version 2.0 beta (64-bit) | 118,272 | `35936e76d3320649e316c1978aace0537e353aa55a3b1d22d5628f3de60fd595` |
| `binnt64/wlink.exe` | Open Watcom Linker Version 2.0 beta (64-bit) | 203,776 | `6a369145ad66069691dd01a7fae45e44223d030fbf8597cbc7d22dde9f7bf50d` |
| `binnt64/wasm.exe` | Open Watcom x86 Assembler Version 2.0 beta (64-bit) | 401,408 | `19f9d643c21fcd0e8702f4c1dc06622c835fe2c335695fb5f3760b8bf3596c63` |

The build of https://github.com/open-watcom/open-watcom-v2 made from commit `384387dcd4e58e7ad0f447fc2d89678274f1e810`, identified by the maintainers as the build they installed (maintainers: "I used this build of open watcom"). Its files:

| File | Size (bytes) | SHA-256 | What it is |
|---|---|---|---|
| `open-watcom-2_0-c-win-x64.exe` | 128,145,854 | `d4e496c593ef2acbc54d1eaeb31b31d9c62f86e39a09e61ada411ef34feaa01a` | The Windows x64 installer |
| `open-watcom-2_0-c-win-x86.exe` | 127,958,462 | `d9d9a8478c5aa1136dc6949e3fde205d7e41c083f8d98abea9df01c3f21ea851` | The Windows x86 installer |
| `ow-snapshot.tar.xz` | 150,225,124 | `89e90b7544cf3ea4a38124ec4c104a5027f31101405d7115c3f833daa465bb48` | The snapshot as an archive |

Each SHA-256 is the one the releases page publishes; each file is fetched from that repository's releases page. Which installer was run is not stated; the installed tree has `binnt64`, which fits the x64 installer. Its release tag is not cited: a source is identified by its repository, commit and file hashes (maintainers; `AGENTS.md`, "Maintainers decide"; `roadmap.md`, question 29). A fresh clone fetches the installer, installs it and checks the four files above.
