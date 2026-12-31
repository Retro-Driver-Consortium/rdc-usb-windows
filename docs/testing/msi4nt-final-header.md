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

## The released msi4nt 1.1.1 header

Design record 0009, section 13.10. The header at msi4nt commit
`52e02bc038ea14e01b257165e5d8d5011c54decf`, its release 1.1.1, is Git blob
`24b0ca2f9e0f8d378604f2a941b1aad6fc563a10`, its CRLF checkout SHA-256
`fba8f8598c43d9a2955f9211703bc03b80201f161a6003eab1471ec1cbd933ed`. All
eight build stages that hold `msi4nt.h` held it with that SHA-256.

`scripts/build-wdm.ps1` built the same Windows sources twice, once with
the header of the section above and once with this one, against core
commit `8695a4d6c54cc54c3123ed33fa9cf67ad5d99dfb`, x86 (Visual C++ 6.0 and
the Windows 2000 DDK) and amd64 (WDK 7.1), release and QEMU flavours. The
26 `.sys` images of the two builds have the same sizes. Compared byte for
byte, they differ only in the time stamp and checksum of the PE header,
the time stamps of the debug directory, and the identifier of the debug
database. No byte of code or data differs. The images that do not include
the header differ in the same fields, which is what any second build
changes. The images that include it are `rdcuxhci.sys` and `rdcucm.sys`:

| Image | Bytes | Previous header, SHA-256 | Released header, SHA-256 |
|---|---|---|---|
| `rdcuxhci.sys`, x86, release | 648,733 | `68dee2e2f65219e37acebad54108da6dcdf7f959de3d68095368dab6f5e0439f` | `c680237596c13ead6f3ba28d4853f5969488f7adb1f98dfdb65144d395482876` |
| `rdcucm.sys`, x86, release | 706,571 | `88cac3b4e3f44e1b930acd7f1701215738590b8f7022ce6a7002621f381d5d0d` | `31a4c913f1765b5e5b4927dd8984719bd78acbfa5dce8b9cc209b1921bd23979` |
| `rdcuxhci.sys`, x86, qemu | 747,165 | `deeb709dc6501932c5dfa0825707dc9fe40b38f464c0103d9505d5a7e3cec0ea` | `2199a4dd2f628f3486843647498a568483772d8f5667d08cc4aa01a0f374a803` |
| `rdcucm.sys`, x86, qemu | 708,683 | `723c35c90825b3764cfd6e9d4173df35f97c05d7ee0eafdadff83426611edd18` | `320e448c1dfcb97afa52e5cd723c798328fb7f03a908a581f757f7e29a9ce21a` |
| `rdcuxhci.sys`, amd64, release | 731,648 | `b05b000c6cd13807a3908bac66aff5b030db9baa57a9cfca176f54be4a2fc936` | `c650d22ad79b06397c29751dbc09c24400a3840ae5c9e509ee667faa9d106d96` |
| `rdcucm.sys`, amd64, release | 725,504 | `bf14129252c192e1aae8083912b25cad82f4b9139a8b3886ae708f4e522fc2d3` | `20948218b3f7a1cbb4b2ed17ef704e37efdd08bf5d483ca84554f0d9a110555f` |
| `rdcuxhci.sys`, amd64, qemu | 1,380,352 | `4dc66faae39cd20f2d360b0633beec61f36794859d1745f6b0b34232a7cea110` | `aa84519ea0a2163e5192d89f9390a7baeed143c52e6ef1da8d16ff74d4dac46f` |
| `rdcucm.sys`, amd64, qemu | 1,209,344 | `2efdd4d371a84c4314dff65a3c92370b3b17c67bcff8ab4c59932f603084dc99` | `d0c1efe7295b7380d2b67d4933bd5ed0fec383e7f0ce4649cf2de26895fada4c` |

The package carries one x86 `rdcuxhci.sys` for Windows 95, 98 SE and ME,
2000, XP and later, and NT 3.1 to 4.0, and one amd64 image. The earlier
readings of Mode 4 therefore stand for this header.

The arrival evidence check read 424 Windows Git objects with no findings.
`test_msi`, `test_msg4`, `test_m4gate` and the four platform suites
passed, the mode-4 resolver ran 63 checks with zero failures and caught
all 15 altered copies, and the import check passed for the 15 WDM
binaries it reads.

One reading in QEMU 11.1.0 (`qemu-xhci`, two processors) on Windows XP SP3
x86 with `tests/guests/rdcu-nt/run_rdcu.py`, the x86 QEMU flavour image of
the table and `RdcUsbInterruptMode` 4 set in the INF. The start after the
install was refused (reason 26, status C0000182), as every earlier reading
on XP found. The two starts that followed connected a message (delivery 4,
reason 21, status 0). On them the keyboard typed its token and the mouse
and tablet moved. A 1 MiB file was copied to the stick at 5 Gbit/s and,
on the next start, at 480 Mbit/s; each compared equal in the guest, and
the SHA-256 of both read back from the stick image equals the source's.
The uninstall completed. The rig's added check of the `intr.delivery` log
line failed, since the driver logged none; the delivery above is read from
the start record of the test build (`M86 S`), as in the earlier readings.

## The released msi4nt 1.1.2 header

Design record 0009, section 13.11. Header at msi4nt commit
`f7643a89c69e0505fec7b9307c9ae0fc3065a545`, its release 1.1.2, Git blob
`22ffd07f845b2f323c9436ac1713e1774f36970b`; core commit
`ab0877b0b7f7fbc1d6bc427bc82669e53bcb8aa2`. QEMU guests, one run each. Two
package builds were read. Every `.sys` file of the two is equal byte for
byte, so a reading of a driver on one stands for the other.

**`RdcUsbInterruptMode` 4.**

| System | Read | Result |
|---|---|---|
| NT 3.1, NT 3.5, Standard PC | Two starts: message connected, keyboard, stick, serial adapter and printer, 3 copies to the stick, uninstall | pass |
| NT 3.51, Standard PC, local APIC on | the same | pass |
| NT 4.0, `halapic.dll`, one processor | the same, 40 copies | pass |
| NT 4.0, `hal.dll` | the same | pass |
| NT 4.0, the value set through Setup's `/set` | the same | pass |
| 2000 SP4 | Install, removal and installation of the controller again, all device checks | pass |
| XP SP3 | Stress row on xHCI | pass |
| XP SP3 | Standby and resume with a stick | pass |
| XP SP3 | Message connected (delivery 4, status 0) in both starts after the first restart | pass; the start right after the install refused (reason 26), as in every earlier reading on XP |

- **The System log of NT.** With the header of the section above, NT 4.0 with
  `hal.dll` had an entry of an IRQ conflict with the floppy drive after each
  start. With this header no entry comes from the drivers of this project on
  any row of the table.
- **NT 3.51 without a local APIC.** The first run used a processor whose
  local APIC is switched off. Mode 4 was refused
  (`MSGIRQ_STATUS_HAL_UNSUPPORTED`) and the controller did not start, as
  intended.
- **XP with a second serial port.** Mode 4 found no free IRQ and was refused
  (`MSGIRQ_STATUS_NO_VECTORS`): the port at 2F8h holds IRQ 3. XP records
  IRQ 3 for a port at that address even when the port uses another line.

**`RdcUsbCmRingInterrupt` 2**, connection manager on an Alpine Ridge model.

| System | Read | Result |
|---|---|---|
| NT 4.0, `halapic.dll` | Two starts: message connected, the driver's own test of it passed, USB devices on the xHCI controller, uninstall, System log | pass |
| XP SP3 | The USB Tree shows the ring interrupt on, by message; a USB4 device plugged in was accepted | pass; one keyboard check after the cold start was not made |

**Default settings**, where the library is not called: the install, update
and stress rows are in
[0.2.4.0 builds and rows](release-0.2.4.0-builds-and-rows.md).
