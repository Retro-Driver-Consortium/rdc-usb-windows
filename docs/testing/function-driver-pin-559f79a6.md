# Function-driver pin 559f79a6

Roadmap task 8.8 and design record 0012, section 11.2. The Windows package
pin moves from `a15099437fce593d9a9f78c762e57aad2f8222bc` to
`559f79a66624ce9ccafd31af409fe0168b951709`. The
[previous pin reading](function-driver-pin-a1509943.md) records the
comparison baseline.

The function-driver storage front end handles hosted NT SRB FLUSH and
SHUTDOWN in write order, issuing SYNCHRONIZE CACHE(10) after accepted
writes. It also improves late NT 3.51 and 4.0 disk discovery and drive
letter assignment when the native disk class needs to be loaded.
Function-driver design record 0029 describes both changes. The NT boot
rig sets BootDiskWaitMs to 25000 and checks that WDMHOST supports it.

The shared x86 storage image adds `ntoskrnl.exe!ZwLoadDriver`. The
rdc-winwdm record 0055 and commit
`7d86fa9b5afe149de93731ff1078ae89889c231d` provide the Windows 95
WINWDM.386 binding in `WkWdmExports` in `src/kernel/vxd_wdm.c`. The
binding returns STATUS_NOT_IMPLEMENTED. The native kernel supplies the
import on NT 3.1 to 4.0, as recorded in
`docs/gap-analysis/usbnt-exports.csv`. The Windows import allowlist
and hosted export evidence cover this additional name.

The W9X ownership build records the new function-driver pin in
`OWN.JSON`. Its 603569-byte `RDCUMSBV.VXD` matches the previous
pin's probe. Complete BOOT staging uses the existing WDMHOST.SYS
release pinned in `docs/legal-provenance.md`. That image lacks the
marker the new NT boot rig requires.

## Whole build and package comparison

`scripts/build.ps1` passed on 64-bit Windows 11 Pro (10.0.26300) with
complete BOOT inputs, using Windows `d2aede39` plus the pin changes.
All 780 integrated cases passed, including the BOOT packaging and
media fixtures. The import checks read 152 release and 153 QEMU
images. The function-driver build checked the 57 x86 storage imports
against the WINWDM.386 source, and the Windows allowlist check passed.

The baseline archives from `d2aede39` matched their recorded hashes.
Release has 165 entries and QEMU has 162. Every path and INF matches
the baseline. The build checked each staged file against SHA256.TXT
and the corresponding zip entry. Hashes differ in 78 release and 75
QEMU entries.

In both archives, `98-me/rdcumsc.sys` and `winwdm/rdcumsc.sys` are
copies of the new 156032-byte x86 storage image, up from 150464
bytes. Each NT BOOT provider contains that same storage payload.
The BOOT media, catalogs, source manifests and checksum lists were
regenerated. The storage IOS bridge and the W9X ownership probe
match byte for byte. The rebuilt amd64 storage image differs in
its PE timestamp and checksum and is outside these base archives.
The other packaged function-driver images that differ have changes
in COFF timestamps and PE checksums, plus export timestamps in
`hidclass.sys` and `rdcuprmn.dll`. The package comparison and the
import checks are host readings. No guest ran for this pin.

The pin was later moved to fc06f70b. See the
[follow-up pin reading](function-driver-pin-fc06f70b.md).
