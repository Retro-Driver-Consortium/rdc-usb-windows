# Version resources of the programs in the download

Every `.sys`, `.exe`, `.dll` and `.vxd` file of ours in the download carries a version resource whose CompanyName is "Retro Driver Consortium" and whose version is the release's (`src/include/rdcu_version.h`). `scripts/check-maker.py` reads the files and fails on one that does not. `build.ps1` runs it on the download's folder and `build-release.py` on the finished package; `scripts/maker/exempt.allow` names the files it passes over, each with the reason, and a listed file that does name its maker fails the check, so the list cannot go stale.

## What release 0.2.3.0 lacked

Read from the 0.2.3.0 package.

| File | In 0.2.3.0 | Now |
|---|---|---|
| `95\RDCUPFW.VXD`, `98-me\cm\RDCUPFW.VXD` | no version resource | `src/vxd/pfw/rdcupfw.rc` |
| `95\rdcupg.dll` | none | `src/wdm/pages/rdcupgv.rc` |
| `95\cm\tbnet\rdcun95.sys` | none | `src/wdm/net/ndisn/rdcun95.rc` |
| `nt3-4\cm\tbnet\nt31\rdcun31.sys` | none | `src/wdm/net/ndisn/rdcun31.rc` |
| `nt3-4\cm\tbnet\rdcunet.sys` | no ProductName | `src/wdm/net/ndisn/rdcunet.rc` |
| `RDCUFIN.EXE`, `RDCUFN64.EXE` | none | `src/installer/rdcufin.rc` |
| `RDCUDI.EXE` | none | `src/installer/di/rdcudiv.rc` |
| `RDCUMARK.EXE`, `RDCUMK64.EXE` | none | `src/wdm/mark/rdcumark.rc` |
| `hidclass.sys` and `rdcuhdu.sys` for Windows 95 and NT 3.1 to 4.0 | none | exempt until the function-drivers pin brings files that have it |
| `RDCUQUAL.EXE` | none | exempt: a DOS-extender program of rdc-usb-core |

## How a VxD and a 16-bit program get it

A VxD's resource is 16-bit and lies after the linked file, found through the LE header's fields at B8h and BCh, as the Windows 98 DDK's `ADRC2VXD.EXE` writes it. `scripts/vxd-version.py` does the same from the output of the Windows 2000 DDK's `rc.exe`. For `RDCUPFW.VXD` its result is byte-identical to that of the Windows 98 DDK's own 16-bit resource compiler and `ADRC2VXD.EXE`, run in a DOS emulator. With `--payload` it writes the bare 16-bit block, which the two 16-bit programs, `rdcupg.dll` and `RDCUDI.EXE`, take in as resource type 16; Open Watcom's own `wrc` writes wrong block lengths and the build's time.

## The code is unchanged

- `RDCUPFW.VXD` against 0.2.3.0's file: both objects, every page, the tables and the fixups are equal. The only bytes that differ are the two header fields that point at the resource, and 532 bytes are appended (17,185 to 17,717 bytes).
- `rdcunet.sys`, `rdcun31.sys` and `rdcun95.sys`: the code and data sections are the same but for the build stamps in `rdcun31.sys`'s `.rdata`, and `.rsrc` is new or longer.

Setup keeps no digest table for `RDCUPFW.VXD`. It knows the file by the hash it recorded when it copied it, and by the version stamp in it, so a file of an earlier release is replaced.

## Read in a guest

Emulator readings (QEMU, `qemu-xhci`, a USB stick), one per system. Release 0.2.3.0 was installed first and the same release with the new files over it.

| | Windows 95 OSR2 (rdc-winwdm 1.9) | Windows 98 SE |
|---|---|---|
| Setup over 0.2.3.0 | asks for the restart; the new file is put in place by `WININIT.INI` | the same |
| `RDCUPFW.VXD` after the restart | the new file; its results are written to the registry at that start | the new file; the same |
| Controller and stick | the stick is served | the stick is served; Device Manager marks no USB controller |
| Properties, Version | "PCI settings corrected at start (RDC)", 0.2.3.0, Company Name "Retro Driver Consortium" | the same |

The files carried 0.2.3.0 because the version had not been raised when they were read. Not read in a guest: the version pages of the other files (their resources were read from the files, and `rdcupg.dll`'s through the version functions of Windows 95).
