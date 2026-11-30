# Whole-build package reading for RDCUPFW and RDCUQUAL

A single host reading on 64-bit Windows 11 Pro (10.0.26300) for
roadmap tasks 8.1 and 13.6 and
[design record 0099](../design/0099-release-package-build-inputs.md).

## What was run

- rdc-usb-windows at `f2c6d50a04979e0e570072d72271d80d3fc6f383`, in a
  scratch tree with the release build input changes from `68169287` applied.
- rdc-usb-core at the Windows tree's pin,
  `d8c327fc8ff03b784dd09b33924b0e78a22187e4`.
- rdc-usb-function-drivers at
  `ff11b3296a373f40a273272a12ade2299b640ff1`.

`scripts\build-all.cmd -CoreDir <core-checkout> -BootInputs <boot-inputs> -SkipSelfTests`
ran from clean output folders with complete BOOT inputs. The environment
named Open Watcom 2.0 beta in both `RDCU_WATCOM` and `WATCOM`, the Windows
98 SE DDK (LINK 5.012.8181.0) in `RDCU_W98DDK`, NASM 3.02 in `RDCU_NASM`
and the function-driver checkout in `RDCU_FUNCTION_DIR`. The VxD build
requires a Watcom kit through one of the two variables or `tools/watcom`.
With none of those configured it stops before RDCUQUAL can use its own
kit detection.

## What was observed

The entry point exited 0. It built both flavours of `RDCUPFW.VXD` and
built `RDCUQUAL.EXE` from the pinned core before package assembly. The
core's host suites and the Windows build's import, names, path and key
checks passed. Packaging assembled fresh release and QEMU packages and
base downloads, checking each download's `SHA256.TXT` and zip against the
package bytes (165 files for release and 162 for QEMU). The built VxD and
EXE matched the staged package and zip entries byte for byte. Both
packages also carried the pinned guide as `tools/rdcuqual/RDCUQUAL.TXT`.

| Flavour | File | Bytes | SHA-256 |
|---|---|---:|---|
| Release | `98-me/cm/RDCUPFW.VXD` and `winwdm/RDCUPFW.VXD` (each) | 11989 | `23f16d6088ffef98e83c5d4b8d8f662aae9c1c0d7474375ff1a41427d82918f4` |
| QEMU | `98-me/cm/RDCUPFW.VXD` and `winwdm/RDCUPFW.VXD` (each) | 13061 | `01d41243a85a9a83f1ad972fd4864bd0e4ada3651e806967f546dbfd4a033e43` |
| Both | `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `49f881addd14cc189754ccddf772e8218a6ac38aa8b1149171c280c95fdd6448` |
| Both | `tools/rdcuqual/RDCUQUAL.TXT` | 41261 | `1a5c29b4df67f1711413e4f7f539a79fefca55278168421d930a73b3063174c7` |
| Release | `rdcu-release.zip` | 17910430 | `60fa1b25b8465f6de28852f7e372966b932538f941dfc4f90a3d49dc4b577106` |
| QEMU | `rdcu-qemu.zip` | 17038709 | `0dbe884c36acfdeaf7bfb67dd96db51360939b791cc8457a0f6c03f2e8581b95` |

The package run covers build and download assembly on the host.
