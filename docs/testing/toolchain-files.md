# Toolchain files: the hashes read again

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

What was read to close the missing part of roadmap task 0.1: the filename, version, SHA-256 and URL of each tool of `docs/build-and-test.md`, "Where each toolchain is fetched". Host-only; not visible in a guest: a document and file hashes, nothing built and no guest read. Each hash below was computed with `sha256sum` over the file named, on the maintainers' build host, for this record. A free download made to confirm a hash was kept in a folder of its own, outside the repository, and deleted afterwards.

## Read again, the files held

| File | Size (bytes) | SHA-256 computed | Equal to the recorded one |
|---|---|---|---|
| `MSVC600.zip` (the copy in xHCI98's `tools` folder) | 47,050,976 | `a4c46a05039cc8f512043728c8132a830a04ffd68d6f038df100413ae6c21061` | yes |
| `WIN2KDDK.EXE` (the copy in xHCI98's `tools` folder) | 68,905,688 | `e81728f182a278fc749abe32a366ae6726f15ca5f2c9e43912672707a4df2213` | yes |
| `GRMWDK_EN_7600_1.ISO` (the maintainers' copy named `ddk/wdk-7.1-7600.16385.iso`) | 649,877,504 | `5edc723b50ea28a070cad361dd0927df402b7a861a036bbcf11d27ebba77657d` | yes |
| `win98se_ddk.exe` (the maintainers' copy named `win98ddk.exe`) | 26,377,712 | `08318354cbac0b17d2e976a70b901ceb336947e76e4af8c869efdc6327a6a5dc` | yes |
| `ddk/winnt40-ddk-4.00.1381.iso` | 164,300,800 | `1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17` | yes |
| `ddk/winnt351-ddk-3.51.1057.1.iso` | 290,973,696 | `e7d1e90526cc431ab2dddbf8f211a2c9a2d7f9c1900d74e46cf842ed9981b530` | yes |
| `ddk/winnt31-sdk-ddk-msdn.iso` | 642,015,232 | `f9ffdd7854302d44170be17b8bf7b185fa9d3327a44225dbdab981b282a50849` | yes |
| `open-watcom-2_0-c-win-x64.exe` | 128,145,854 | `d4e496c593ef2acbc54d1eaeb31b31d9c62f86e39a09e61ada411ef34feaa01a` | yes, and the same as the SHA-256 the releases page publishes |
| `binnt64/wcc386.exe`, `wcc.exe`, `wlink.exe`, `wasm.exe` of the installed Open Watcom 2 tree | 118,272; 118,272; 203,776; 401,408 | `593d8963a93e544fa60b45b4f2138e5cdb17fc0039c2024cfee0fc0f5894c9d9`, `35936e76d3320649e316c1978aace0537e353aa55a3b1d22d5628f3de60fd595`, `6a369145ad66069691dd01a7fae45e44223d030fbf8597cbc7d22dde9f7bf50d`, `19f9d643c21fcd0e8702f4c1dc06622c835fe2c335695fb5f3760b8bf3596c63` | yes, all four |

The Open Watcom 2 installer for x86 Windows and the snapshot archive are not held on this host; their values in `tools/README.md` are the ones the releases page publishes, not computed here.

## Fetched again, and not kept

| File | Fetched from | SHA-256 computed | Equal |
|---|---|---|---|
| `nasm-3.02-win64.zip` (641,314 bytes) | https://www.nasm.us/pub/nasm/releasebuilds/3.02/win64/nasm-3.02-win64.zip | `161d0bfaff53c2f9e9f3e69fd0672323ebabafd1268976a5cec11be92a19aee7` | yes: the recorded value, so the address is confirmed |
| `python-3.14.4-amd64.exe` (30,310,128 bytes) | https://www.python.org/ftp/python/3.14.4/python-3.14.4-amd64.exe | `b571567bd11ea98fd7a2cf85791d2c8557a63b1e04e9d1dae665a275cac87f1b` | yes: the copy Scoop kept for 3.14.4 has the same value |
| `7z2601-x64.msi` (2,002,432 bytes) | the releases page of https://github.com/ip7z/7zip | `a47ea8dcf8bc08e6de474cae77c828e031fa22cb528f6095defffebf11cd02f2` | yes: the copy Scoop kept for 26.01 has the same value |

## Read from the copy Scoop kept

`qemu-w64-setup-20260811.exe`, 206,615,928 bytes as Scoop kept it for QEMU 11.1.0 (the size the address below answers with), SHA-256 `f98a8aeb5f7faea9765b6dee28316c266cd179d80354a2fed8e50176f9a2e59f`; its SHA-512, `5bcf9eed634e8575a37b74f445af41a2fe4106da512d0c30c368301d4c105037fdfab40a5287367a28a957624cddebbc8c07e16c88ab6634f554cdf3d16bf543`, is the value in the file https://qemu.weilnetz.de/w64/2026/qemu-w64-setup-20260811.sha512 beside the installer at https://qemu.weilnetz.de/w64/2026/qemu-w64-setup-20260811.exe. The installer was not downloaded again (206 MB); the SHA-256 is of the kept copy, and the SHA-512 match ties that copy to the published file. The installed `qemu-system-i386.exe` reports QEMU 11.1.0.

## What is not recorded, and why

- The Windows NT 4.0 DDK, NT 3.51 DDK and NT 3.1 SDK and DDK are Microsoft's commercial media, held as the maintainers' own; no download is established, so each is recorded by product, version, volume and the SHA-256 of the image the project used, with no URL.
- Open Watcom 2's release page address has no file path: a release tag is not cited in this repository (`AGENTS.md`, "Maintainers decide"), so the files are named by repository, filename, size and SHA-256 and fetched from that repository's releases page.
- Which Open Watcom 2 installer the maintainers ran is not stated; the tree has `binnt64` only, which fits the x64 installer.
- A fresh-clone whole build was not run for this record; the one the task cites is `whole-build-at-pins.md`.
