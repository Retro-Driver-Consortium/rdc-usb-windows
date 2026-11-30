# Function-driver pin a1509943

Roadmap task 8.8 and design record 0012, section 11.2. The Windows package
pin moves from `c3e51af5a7af0857bb6e6f9a92b285e980740677` to
`a15099437fce593d9a9f78c762e57aad2f8222bc`. The Windows branch includes
dev at `1f01e2b25bd7125406b569d7db68ab32c50d52ed`. The earlier
[pin reading](function-driver-pin-c3e51af5.md) describes the driver
changes already carried by the branch.

The function-driver range changes design and test records, the NT 3.51
installed USB boot rig and the XP RNDIS rig. In a function-driver
checkout, `git diff --name-status c3e51af5 a1509943 -- src scripts`
lists only `scripts/roadmap-last.txt`. The UAS source lookup and x86
storage import list from the earlier pin still apply. No arrival rows,
permitted differences or package file declarations are required by
this range.

The function-driver repository records the release 1 exclusion of
`NOAUD98.INF`, which the Windows package table already follows. Its
Windows XP SP3 RNDIS reading used the corrected QEMU usb-net model and
the existing `rdcurnds.inf`. The NT 3.51 storage lane changes the rig's
Run dialog handling. These changes supply no new package payload.

## BOOT ownership probe

`scripts/build-msbv-own.ps1` rebuilt the W9X ownership probe with core
pin `d8c327fc8ff03b784dd09b33924b0e78a22187e4`. Its `OWN.JSON`
records the new class pin. The 603569-byte `RDCUMSBV.VXD` matches the
probe in the earlier release archive byte for byte, with SHA-256
`8768246d708aa68ba0e29cb2d747d3e11549c21c4401c53ed1b385e31c549186`.

## Whole build and package comparison

`scripts/build.ps1` passed on 64-bit Windows 11 Pro (10.0.26300)
with complete BOOT inputs. Its integrated checks and the standalone
`tests/test-checks.ps1` each passed all 780 cases. The text and lists
checks passed. The build checked 300 arrival rows and the import lists
of 152 release and 153 QEMU images. The optional function-driver import
check against a sibling rdc-winwdm tree was skipped because that
checkout was absent. The Windows import checks passed, including the
56 imports of the x86 storage image.

Both base archives passed the comparison of their zip entries and
`SHA256.TXT` against the staged files. The comparison with the archives
from Windows `aeef4bcc` found 165 release entries and 162 QEMU entries
in each build. Every path and INF matched. SHA-256 changed for 78 release
entries and 75 QEMU entries. Each rebuilt function-driver PE image that
changed differed only in its COFF timestamp and PE checksum, with an
export timestamp difference in `hidclass.sys` and `rdcuprmn.dll`.
The storage IOS bridge and W9X ownership probe matched byte for byte.

The Windows dev merge brings the installer journal recovery for an
existing floppy selection and the NT boot provider's keyboard handling.
The byte differences include the installer, the NT BOOT providers,
catalogs, floppy images, rebuilt host binaries and checksum files. The
package comparison is a host reading. No guest ran for this pin.

The pin was later moved to 559f79a6. See the
[follow-up pin reading](function-driver-pin-559f79a6.md).
