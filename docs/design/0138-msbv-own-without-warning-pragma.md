# 0138 - Build the Own boot VxD without a warning pragma

**Status: Agreed** for the compiler change (maintainers).

## Compiler

Remove the generated `unused.h` and the `/FI` option for
`src/xhci/xhci_hubctl.c` from `scripts/build-msbv-own.ps1`.
rdc-usb-core commit `be818eb1eec6518d6b01169e89a7ebb809c28313`
removed the unused local `q` from `HcdHubPortDisable` in that file.
The core pin `a11ef73e` includes the fix. Keep the other compiler
options, pinned inputs and output checks.

## Link at the release cut

Keep the current link command, including `/IGNORE:4078,4070`, with
`rdcumsbv.def` at the current class pin. The split definition from
rdc-usb-function-drivers record 0080 arrives with the class pin bump
at the release cut (maintainers). That link needs
`/SECTION:LDATA_vxdpn,ERW` and `/SECTION:LCONST_vxdpn,ER` and drops
`/IGNORE`. Require zero linker warnings and check the map and LE
object table for the three expected objects (LCODE, LDATA and LCONST)
with flags `2045h`, `2047h` and `2045h`, accounting for the Own core
sections in the map.

## xHCI98 3.6.0.0

Not applicable. xHCI98 has no such boot VxD. Its VxDs link with
`/IGNORE:4033`, `/IGNORE:4078`, `/IGNORE:4039` and `/IGNORE:4070`
(`src/vsd/build.cmd`, line 89, SHA-256
`9e1166ba6736e20187ed0340bd521189a8d2679d820ecbbaa3163aed6fa40680`,
blob `dd3516118c4fd876d33a1af4860c970b719f1d8d`).

## Checks

Build with MSVC 6.0 at both pins. Check the compiler log for warnings
and verify that `OWN.JSON` records the pins and image hash. Build
again with the script from `38aa9cb5` on the same inputs and compare
the images byte for byte, allowing for a linker time stamp. Run the
Own builder host tests, text check and release warning audit self-tests.
