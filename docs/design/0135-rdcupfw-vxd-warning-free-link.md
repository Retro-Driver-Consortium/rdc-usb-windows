# 0135. Warning-free RDCUPFW.VXD link

**Status: Agreed** under the maintainers' blanket decision,
an independent review agreeing. Single Windows 98 SE emulator readings
of the release and test images passed. On Windows ME, a single release
emulator reading passed. The two test-image emulator readings had one
no verdict after a guest shutdown stall and one pass.

Keep question 286's Open Watcom 2 compiler and Windows 98 SE DDK LINK
5.12. Use wcc386 -eoc to emit i386 COFF directly. The old OMF inputs
trigger LNK4033 on conversion. Native COFF keeps the release segment sizes
and the qemu map's code and data sizes. A
[build comparison](../testing/rdcupfw-vxd-arrival.md#native-coff-and-separate-code-and-data-objects)
found byte differences in the images linked from objconv output.
A different compiler or linker is unnecessary.

Link in the flavour's work directory as RDCUPFW.VXD to match the name
in the generated export file (LNK4070). Publish the checked image to the
usual output. LNK4039 did not occur in the unsuppressed link.

Place _TEXT in a read/execute LE object (2045h) and _DATA in a
read/write/execute LE object (2047h), both preloaded and nondiscardable.
Apply `/SECTION:LDATA_vxdpn,ERW` to make the DDB-bearing object a VxD
code type while keeping the data writable. Combining their differing
attributes produces LNK4078 even with empty _DATA contributions. The
single-object layout cannot avoid that diagnostic with this toolchain.
Omit the empty CONST and CONST2 declarations. The map and image checks
require exactly the two intended segments and objects. The DDB remains
ordinal 1 and moves to the start of the data object. Driver source,
published names, service allowlist and release and qemu behaviours stay.

A diagnostic LINK 6.00 build of both flavours with a read/write DDB
object (2043h) reported:

```text
LINK : warning LNK4212: Section "LDATA_vxdpn" (00002043) has an unknown VxD section type; image may not load
```

LINK 5.12 is silent for 2043h. Both linkers accept 2047h without
warnings. The DDB's control pointer still refers to code, and code still
refers to data. On Windows 98 SE, the initial 2043h images showed no VxD
activity. Both 2047h images closed the four windows before Windows wrote
its own window registers and produced the expected registry results.
The test image logged Sys_Critical_Init. On Windows ME, the 2047h
release image passed with four ordered early closes, all bridge problems
zero, fresh registry counters and silent E9. The 2047h test image passed
once with E9 agreeing with the PCI trace. Its other reading had no
verdict after the guest stalled during shutdown following the dump. See the
[Windows 98 SE](../testing/rdcupfw-vxd-arrival.md#windows-98-se-emulator-readings)
and [Windows ME](../testing/rdcupfw-vxd-arrival.md#windows-millennium-edition-emulator-readings)
emulator readings.

Retire omfpub.py and omfcheck.py. COFF uses indexed symbol table entries
instead of THEADR, PUBDEF and EXTDEF records, and defines local symbols
directly. The OMF name-length and record-order conversion hazards are
therefore absent. Keep dependency records disabled. The compiler stamps
COFF intermediates with a time and source path. Check that neither affects
the published images by building in two folders. Read COFF DIR32 and REL32
relocations directly and compare their targets with the LINK map and the
LE image. Keep the image, port and import checks.

Build both VxD flavours without suppressions. Compare old and new object
bytes modulo fixup sites, export and device descriptor contents, LE
module fields and all fixups by symbol and offset. Run the checker
self-tests, build fixtures and import check. Record guest readings
separately.

## How xHCI98 links its VxDs

xHCI98 3.6.0.0 builds XHCIPFW.VXD from Open Watcom 2 OMF objects with
Windows 98 SE DDK LINK 5.12 using `/VXD /NOD /NOLOGO
/IGNORE:4033 /IGNORE:4078 /IGNORE:4039 /IGNORE:4070`. xHCI98's PFW build
script credits S98VSD.VXD's toolchain (design record 30, section 6.1).
xHCI98's S98VSD.VXD build uses the same four ignores. xHCI98's PFW
definition places `_TEXT`, `_DATA`, `CONST`, `CONST2` and `_BSS` in
`CLASS 'LCODE'`.

Section 6.1 identifies LNK4033 as the warning LINK emits when reading
Watcom's OMF objects. A search of the xHCI98 tree found no documented
reason for the other three ignores. The LNK4078 and LNK4039 pair matches
the Windows 98 SE DDK sample convention. The `BASE_DDK` member
`SRC_BASE_GENERIC_MAKEFILE`, line 57, passes `-ignore:4078 -ignore:4039`
(SHA-256 `d8411ccd4494f1a4f68705454d2015a040c6e08b3fe1be60c7876c7296e72653`).
In this record's reading, LNK4070 follows from linking to `PFWNEW.VXD`
with `VXD XHCIPFW` in the definition file. This record's own unsuppressed
links of `RDCUPFW.VXD` never printed LNK4039. See the
[VxD build measurements](../testing/rdcupfw-vxd-arrival.md#native-coff-and-separate-code-and-data-objects).

This record keeps the same compiler and linker. Native COFF removes the
OMF conversion, separate code and data objects remove the conflicting
section attributes, and a matching link output name removes the module
name conflict. Section 6.1 also records that Windows 98 SE never loaded
the Open Watcom `wlink ... format windows vxd` image in xHCI98's readings,
another reason to keep LINK 5.12.

The following xHCI98 3.6.0.0 source identities give working-tree SHA-256
hashes and Git blob IDs.

- `src/pfw/build.cmd`, SHA-256 `f2eab0037748e4b3c90da74418b371b6dce3f3062210f31af65c7e09a516203d`,
  blob `ec4c36478156c123ce58e767626c767164886f61`.
- `src/pfw/pfw.def`, SHA-256 `295ed77658aa7ec1574681f9c7d4121967238a3f3b0549c03218d344e3b9047b`,
  blob `1c8e7d712f07e38f15d3caa8d8e4c42881adf287`.
- `src/vsd/build.cmd`, SHA-256 `9e1166ba6736e20187ed0340bd521189a8d2679d820ecbbaa3163aed6fa40680`,
  blob `dd3516118c4fd876d33a1af4860c970b719f1d8d`.
- `docs/contributing/design/30-win9x-large-requests-vsd.md`, section 6.1,
  SHA-256 `7fd5b34bdfd1396adfa0cfd3c15c3269883ad419e7707baac0181f72a8734e80`,
  blob `dae9aca2a786cb8e6b837ae6acd3fc92ba0be50e`.
