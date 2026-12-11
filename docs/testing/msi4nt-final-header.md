# Final msi4nt 1.0.0 header and NT routine service

## Publication candidate

Design record 0009, sections 13.1 and 13.2. The header tested in this
section was msi4nt commit
3596f53eca054efd59d9f7c5d50eed71ebf9c04a, blob
b886cb9897dcfb9edf1c6ef2e09ab33c7b0b06e7, unchanged except CRLF.
Its CRLF SHA-256 is
ecd4bdb0ea91333f40cfa333c55b21b856734fb2a366f94c4bd22f18fc03dbc6.

The x86 release build with scripts/build-wdm.ps1 completed against the
core pin 071261317850e7d4d52f7e13863fa22da8f0842c. The controller image
has 76 imports, all permitted by scripts/check-imports.ps1. The named
earlier sample-rig package has 77: no added name, WRITE_PORT_UCHAR
removed. This comparison is with an earlier package, not a rebuild of
the previous header in the same tree. The controller build printed 270
compiler or linker warning lines; the helper printed none.

The host runner completed 114 suites, 172716 checks, zero failures.
The separate tests/test-m4resolve.py run completed 18 checks, zero
failures. It extracts and executes the actual helper and HCD resolver
bodies with service doubles: both native registry addresses, both
WDMHOST overrides, unknown names forwarded, exact Unicode name matching,
a missing lookup, and a non-NT platform refusing every name. It also
holds the helper's query reply to the wrapper being exercised.
These are host observations, not a guest reading of an NT kernel.

The text, lists, platform, arrival hashes and fragments checks pass.
The WDM arrival comparison reads 160 files and 587469 code tokens,
with zero differences. The platform list counts all three WDM 1.10
uses in the unchanged upstream header. The settings check fails on two
existing stale exemptions in scripts/settings/not-arrived.allow:
RdcUsbUasFastReset and RdcUsbUasNoAtaPassThrough. Their installation
files are already present; neither exemption was changed by this work.

No rdcuxhci guest row was run for this change. The separate classic and
default sample rows use QEMU's edu device and do not exercise this
project's xHCI core. They cannot close the controller rows in
untested-release-1.md.

## First published header retake

Design record 0009, section 13.3. This retake used msi4nt commit
27358712b5a392bfb32a09a8f9015cb961737b24, blob
7415b113e1657361f878db95db2024b0d96ffa2d, with CRLF SHA-256
00d5353ea8b096eff4a52209a037c706a0070af625b636c5e40d44aa27c67900.
The default WDM PCI configuration path uses driver-owned IRP_MJ_PNP
requests to avoid the NULL StartingOffset crash on NT 3.51 and 4.0.
The HCD and connection manager select MSI4NT_HOSTED, which excludes
that path.

The x86 release build with scripts/build-wdm.ps1 passed with core
sources matching pin 0f6bc5bdfa53dde72d930cbfae2417f9c38d9e48. The xHCI
build reported 270 compiler or linker warning lines. The helper passed
the WXP target and image checks. All seven built binaries passed the
import check, including rdcuxhci.sys (76 imports), rdcuhlpr.sys (35)
and rdcucm.sys (68).

The host runner passed all 123 suite runs, including test_msi (440
checks), test_msg4 (330), test_m4gate (266) and test_hlpr (9).
The separate tests/test-m4resolve.py run passed all 18 checks.
The WDM arrival comparison read 153 files and 569955 code tokens
with zero differences. The arrival manifest check verified 300 rows.
The text, lists and platform checks passed. No guest readings were
made for the retake.

## Published header with ISA claims built in

Design record 0009, section 13.4. The header is msi4nt commit
80bea216567b0bda031a2d66f5adc72cc8aef39e, blob
acf79bf70c9cc843df8ffc9f19749040e82c7d0d, unchanged except CRLF.
Its CRLF SHA-256 is
60a71434a131a45d15f3d770508555aa73fdaf44dc06e474dcc7307a50400362.

The HCD and connection manager kept MSI4NT_HOSTED, MsgIrqInitialize
and their explicit claim and release. The HCD's own-line route sets
NO_ISA. Its msi4nt resolver withholds IoReportResourceUsage so that
the new fallback cannot enable a spare-line claim on hosted older NT.

The release builds with scripts/build-wdm.ps1 used core sources
matching pin d8c327fc8ff03b784dd09b33924b0e78a22187e4. The x86
rdcuxhci build reported 270 compiler or linker warning lines. The
amd64 rdcuxhci build and both rdcucm builds reported zero. The x86
rdcuhlpr build passed the WXP target and image checks and reported
zero warnings. All 12 built binaries passed the import check.
rdcuxhci imports numbered 76 on x86 and 66 on amd64, rdcucm imports
68 on x86 and 61 on amd64, and rdcuhlpr imports 35 on x86.

The host runner passed all 139 suite runs (190384 checks), including
test_msi (440), test_msg4 (237), test_m4gate (266) and test_hlpr (9).
The resolver test passed all 25 checks, including the exact legacy
resource-reporting name and the registry lookups passed to the host.

The WDM arrival comparison read 153 files and 541123 code tokens with
zero differences. Its self-test passed. The arrival manifest check
verified 300 rows in 14 manifests with 28 fragments. The text, lists
and platform checks passed. The fragment check gathered 125 fragments
of 16 shared lists in memory, and all 36 fragment tests passed.
No guest readings were made for this retake.

## Published source pin after the 98 SE and ME sample install fix

Design record 0009, section 13.5. Both msi4nt commits
80bea216567b0bda031a2d66f5adc72cc8aef39e and
d50f3dab105a3172ea6587314197f3f0fbe5ee2a hold the same header,
blob acf79bf70c9cc843df8ffc9f19749040e82c7d0d. The vendored header
matches that blob after CRLF conversion. Its CRLF SHA-256 is still
60a71434a131a45d15f3d770508555aa73fdaf44dc06e474dcc7307a50400362.

The release build used core sources matching pin
d8c327fc8ff03b784dd09b33924b0e78a22187e4. rdcuxhci and rdcucm built
for x86 and amd64, and rdcuhlpr built for x86 and passed its WXP target
and image checks. The x86 rdcuxhci build reported 270 compiler or
linker warning lines. The other four images reported zero. All 12
binaries passed the import check. rdcuxhci imports numbered 76 on x86
and 66 on amd64, rdcucm imports 68 on x86 and 61 on amd64, and rdcuhlpr
imports 35 on x86.

The host runner passed all 140 suite runs (190446 checks). The
separate tests/test-m4resolve.py run passed all 25 checks. The WDM
arrival comparison found zero differences across 153 files and
541123 code tokens. Its self-test reported zero failures. The
arrival hash check verified 300 rows in 14 manifests with 28
fragments. The text, lists and platform checks passed. The fragment
check gathered 132 fragments of 16 shared lists in memory, and all
36 fragment tests passed. Controller guest readings remain under
25.3-R.

## Source pin (unpublished development commit) after the NT 3.1 WDMHOST sample fixes

Design record 0009, section 13.6. The header at msi4nt 1.0.0 commit
19f96a148b5dd2e3104569ea6056e425ee246be3 is blob
881dd615280e08e51bb3dea440c897efd8ae3a14. The headers at
these sample fixes and at the preceding 13.5 pin (blob
acf79bf70c9cc843df8ffc9f19749040e82c7d0d) differ only in the
WDM version comments near MsgIrqpSystemClass
(10 lines added, 17 removed). The vendored file matches the later
blob after CRLF conversion. Its CRLF SHA-256 is
6b27e3454fa83921caaf0fd72f5c42ee99d6451ed62450cbf600a3337ae88c0a.

Upstream's `docs/RESULTS.md` at that commit records two QEMU
sample runs on NT 3.1 Standard PC under WDMHOST. One used ISA IRQ 3
claimed by the sample worker and the other used the device's own
line. Each delivered 1000 of 1000 messages. Those runs used the
upstream sample privilege and PIT lock fixes.

The sample-fix commit is unpublished. The exact header read here is
available as `src/wdm/msi4nt.h` at Windows commit `01011f2e`.

The release build used core commit
d8c327fc8ff03b784dd09b33924b0e78a22187e4. rdcuxhci and rdcucm built
for x86 and amd64. rdcuhlpr built for x86 and passed its WXP target and
image checks. The staged header matched the vendored header in all
four hosted driver builds. The x86 rdcuxhci build reported 270
compiler or linker warning lines. The other four images reported zero.
All 12 binaries passed the import check. rdcuxhci imports numbered 76
on x86 and 66 on amd64, rdcucm imports 68 on x86 and 61 on amd64,
and rdcuhlpr imports 35 on x86.

The host runner passed all 140 suite runs (190984 checks). The
separate tests/test-m4resolve.py run passed all 25 checks. The WDM
arrival comparison found zero differences across 153 files and
541174 code tokens. Its self-test reported zero failures. The arrival
hash check verified 300 rows in 14 manifests with 29 fragments. The
text, lists and platform checks passed. The fragment check gathered
158 fragments of 20 shared lists, and all 36 fragment tests passed.
Controller guest readings remain under 25.3-R.

## Source pin (unpublished development commit) after the header date refresh

Design record 0009, section 13.7. The msi4nt 1.0.0 header at commit
`ae42369270d85565ea6025da57eeb5837485a82d` is Git blob
`a74f601cf5b8be8814275f144b5cd401250cd96a`. The local msi4nt clone
identified that commit as 1.0.0 at the time of the build. Its header
differs from the previous pin in the Last edited comment and the
MSI4NT_DATE macro.
The checked-out Windows copy matched the source after CRLF conversion.
Its SHA-256 is
`4a81e085b92340781a28fb13566fa4b9169738775b26d5fce6bb4c988abc9114`.

The date-refresh commit is unpublished. The published 1.0.0 header at
commit `9cf07c86a61efe3e4380369954021089bed6934b` has the same Git blob.

The arrival evidence check passed for 322 Windows Git objects. The
manifest check passed for 300 rows in 14 manifests.

The WDM build at the pinned core commit built rdcuxhci and rdcucm for
x86 and amd64 in release and QEMU flavours. All eight staging copies
of msi4nt.h matched the Windows copy. The import check passed for all
12 WDM binaries checked per flavour. The resolver passed 25 host checks.

## msi4nt 1.0.0 header build comparison

The previous header at Windows commit 01011f2e and the header at
unpublished msi4nt commit 225c8aa463dca287512695ab736d39243d4dbd48 were built
with the same Windows sources and core pin d8c327fc8ff03b784dd09b33924b0e78a22187e4.
Both rdcuxhci.sys and rdcucm.sys built for x86 and amd64 in the release
and QEMU build configurations.

Compared byte for byte, the eight driver images and 788 objects differ
only in generated timestamps, PE checksums and debug database identifiers
where present. The four amd64 objects that include msi4nt.h also differ
in the debug source checksum for that header. The stored checksums equal
the MD5 of each CRLF header. The header diff contains only the Last edited
comment and MSI4NT_DATE changes. All 800 artifacts match after accounting
for those fields. This was a build-host reading.

## msi4nt 1.1.1 platform handoff

The msi4nt `1.1.0` branch contains commit
`5f2dc4f6f6919c8a1cfd89cfb242707d3b88aead`, which supplies the header
(design record 0009, section 13.9). Git
resolves its `src/include/msi4nt.h` to blob
`253856c7a653ec2e4549ea113ad303fbf5b7a2ee`. Its CRLF checkout matches the Git
object after LF-to-CRLF conversion. The CRLF SHA-256 is
`ba66013ebd515f0907b3e273d723b108aaccf8de8dc99819173f1561ecae332d`.

The mirrored header has one (1, 0x10) call in `MsgIrqpWdm110` and one
(6, 0) call in `MsgIrqpSystem`. Both hosted callers fill the zeroed
table with their platform answer.

The build host compiled rdcuxhci.sys and rdcucm.sys for x86 and amd64
in the release and QEMU flavours, against core commit
`d3d0edf6ee32174c917945015434dc88ed1f86a0`. All eight staged
headers had the mirror's CRLF SHA-256. Import checks passed for
those images and the x86 helper, five images per flavour.

The platform check found 31 WDM-version calls, all listed. The arrival
checks passed for 313 live rows in 14 manifests and 397 historical Git
objects. The platform host suites (`test_plat`, `test_platp`,
`test_platctl` and `test_platxhci`) and MSI host suites (`test_msi`,
`test_msg4` and `test_m4gate`) passed. The mode-4 resolver ran 63
checks with zero failures and caught all 15 altered copies.
Controller guest readings remain under 25.3-R.
