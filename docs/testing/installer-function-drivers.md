# Installer function-driver host tests

Task 11.30, Windows tree at `2d2a95a4dbb11e2aed670567a4ec06dccee383d6`.
The function-driver pin was
`ff11b3296a373f40a273272a12ade2299b640ff1`. See design record 0002,
section 9.7, design record 0012, section 11.5, and design record 0072.

- The Windows repository's host suites completed 140 runs with 190,966
  checks and zero failures. The pinned UAS INF cases ran without skips.
  The rdc-usb-core host suites passed 318 runs.
- `tests/test-checks.ps1` passed all 783 cases. The installer and WDM
  arrival checks each reported zero differences across 125 installer
  files and 153 WDM files respectively.
- `scripts/make-packages.ps1` passed for both release and QEMU flavours
  with `-NoFloppy`. The `-CheckDownloads` check verified the base zip
  and its SHA256.TXT for each flavour. Each carried 111 files, including
  eight pinned UAS files: the driver INF and image in each of
  `98-me`, `nt-x86` and `nt-x64`, and the bridge INF and PDR in
  `98-me`.

The host cases covered UAS package validation, the amd64 catalog gate,
owned and foreign unversioned UAS images, recovery of the two UAS CLASS
files, and retries after a Realtek retirement read error. The
[external-driver test record](older-external-drivers.md) describes
these installer fixtures.

No guest reading was made of Windows build `2d2a95a4` with
function-driver pin `ff11b329`. Readings of the later rebuild are in the
[task 11.30-R emulator record](installer-function-drivers-emulator.md).

## First NT OEM staging on a fresh transaction

For [design record 0104](../design/0104-nt-oem-first-stage.md),
`test_ext_eng` exercised the real UAS, manufacturer, and shared NT
staging routes against registry and SetupAPI fixtures. The fresh-key
cases failed before the fix. After the fix, the suite passed 714 checks.
The fixture covered a missing key and value, denied opens and queries,
invalid data, and pending records before and after OEM publication.
The full rebuilt Windows suite passed 140 runs and 191220 checks with
zero failures and zero skips. The rebuilt installer's XP and Windows 7
verification is in the [task 11.30-R emulator record](installer-function-drivers-emulator.md).

## Windows Me withdrawal and UAS reuse preview

A single Windows Me QEMU lifecycle reading of installer d45c9456
reported UAS removed after an untick. The after snapshot still listed
the resident SYS, published INF, IOS bridge and Placed9x value. The
following start still showed the UAS and IOS bindings. Single QEMU
repeat readings on Windows 2000 SP4 and Windows 98 SE showed the same
UAS Selection before and after the repeat. The preview said the row
would be copied, staged and bound in both cases.

The host fixtures in test_ext_eng exercise the installer routes in
design record 0107. They cover Me untick with stale UAS and IOS entries,
an owned queued replacement, a conflicting WININIT.INI entry, a present
IOS device and an unverifiable resident image. A hash-matched published
INF and its PNF are removed. A different hash or a provably unrelated
unreadable INF is kept, and an unreadable candidate that could match
stops withdrawal. The host controller and inbox BOT files are retained.

The fixtures read back placement-value deletion failure after the SYS
has gone, retry with only a completed Selection, and refuse an unreadable
Selection. They also check that a held owned SYS is queued for restart
with the placement hash retained, and that queue failure keeps the
Selection. The repeat cases exercise the log and Summary on Windows
2000 and 98 SE with a changed package image and a different CLASS
destination. The corrected installer has no guest reading in this record.

The Windows 9x host rerun cases use the WININIT.INI text left by the UAS
untick. Before the fix, reselecting UAS reported a conflict and uninstall
stopped at the same entry. With the exact owned deletion recorded,
reselecting asks for a restart before placing the image, and uninstall
continues with the deletion pending. A second entry naming the image
or staging file still blocks both paths. The fixtures also cover an
unreadable or overlong WININIT.INI, a pending UAS Intent in /list, and
the log's path and SHA-256 for a retained published INF.

With these cases, test_ext_eng passed 1,512 checks. The Windows host
suites passed 154 runs and 218,264 checks without skips. The 98 SE
untick evaluator rejects a snapshot that still contains the rdcuas
service key. The change and retry phases take independent fixture
arguments. The 98 SE untick reading with this evaluator is owed under
task 11.30-R.

The Windows 9x pending-deletion fixtures cover the preflight refusal
before the package copy and its exit 1, UAS blocked by the group or INF
guard, and a deletion discovered during placement that stops the helper.
The uninstall cases check the placement value with the deletion pending
and with the image already gone. They also check withdrawal of an
unreferenced staging file. Withdrawal reports an unmarked deletion and
omits an unrelated readable INF from the retained UAS INF log. The
journal cases exercise insertion, duplicate refusal, case, section,
adjacency and path matching directly.

The full host run passed 154 runs and 218,299 checks with zero skips.
On the merged tree, the fdset rig collected 67 self-tests. It passed 65
and skipped two built-package checks because no package was supplied.
Its Windows 98 SE
uninstall evaluator rejects missing, changed and extra PNF entries in
the root and OTHER folders against the stock snapshot. The corresponding
guest reading is owed under task 11.30-R.

## Final NT uninstall and retry

The host fixture in test_ext_eng exercises a class INF withdrawal
refused by SetupAPI on Windows XP. Final uninstall leaves the INF in the
store, forgets its staging record and reports a manual step with the
decimal error. Untick on XP and a refused file deletion on Windows 2000
leave the staging record for retry.

A refused final UAS withdrawal on XP with no Selection leaves the staged
INF and its record. A successful retry removes both with Selection still
absent. The fn_remove_all cases cover skipping separately handled UAS
and reporting a failed NT row removal. The own_remove_in cases cover
both Setup cleanup passes after a class staging failure. The first pass
removes the console copy and keeps the wizard copy. The final-window
pass preserves both copies when the failure persists.

## Select all (task 11.45)

The Function drivers host fixtures used Windows 98 SE and XP x86 models.
They checked that UAS follows the USB choice in wizard and unattended
runs, and that the other offers start clear. They applied /allclass after
individual and group clears, checked that turning Select all off restored
those clears, and checked refusal with USB out of the run. The engine
fixture checked that Select all is unavailable and stays clear when no
offers are eligible. The wizard fixture used a stub for that eligibility
result and exercised both clicks, the Components UAS control, the disabled
Select all control and the eligible UAC1 row. The engine fixture also ran
the rdc-winwdm gate with the host reported present and confirmed /allclass
refusal on NT 3.x and 4.0.

The 98 SE fixture walked the selected USBDRV files and composed DevicePath
from the resulting copy list. It checked the served and unread webcam
cases, the viewer's copy path, the UAC1 copy and its withdrawal line in the
plan and Summary, the earlier floppy withdrawal, and the line for a
ticked Realtek offer missing from the package. It checked both DevicePath
limits, the browsing instructions and the Finish steps heading.
UAS placement used the actual local USBDRV path with different bytes at
the older flat path. The XP fixture passed the Basic floppy INF from its
flat family folder into the staging transaction. Task 11.45-R tracks the
guest readings.

## Locked Bulk-Only storage upgrades and interrupted Realtek retirement

For design record 0130, the MSVC 6.0 host suites passed 75 journal
checks and 8347 installer engine checks. The journal fixture accepts
a REG_SZ that fills its buffer including the NUL, supplies an omitted
NUL when it fits, and rejects oversize values, a full value without
a NUL, and embedded NUL bytes. The engine fixture writes and reads a
64-digit OldHash using the production reader and the host registry
seam.

The Windows 98 SE host model held rdcumsc.sys locked during an upgrade.
Undo reached the registry reader, restored the old pair and cleared
the intent. The fixture verified the IN$ side image and WININIT.INI
rename, simulated the rename, and retried Setup. The single emulator
reading of the original failure is recorded in
[issue 0066](../issues/0066-w98me-locked-storage-upgrade.md).
A guest replay with the fix is pending.

For interrupted Realtek retirement on NT, separate failed and truncated
scan cases kept the row available and retained the journal and old CLASS
folder during the move. A complete scan retried retirement. The
existing read-error cases continued to block recovery until both files
were readable.

0.1.3.0: the window no longer shows a Select all box; each page's tri-state
header does the same for its page, and /allclass stays on the command line.
Under Other manufacturer drivers the window lists each manufacturer driver
that is eligible for the running Windows and has no device present, one
indented box each (98 SE and ME: rdcupad, rdcurtsm; 2000 x86: rdcupad,
rdcucdcm; XP and Vista: rdcupad; 7 to 10: none, the page skipped), and the
header is tri-state over them. The wizard's own self-test and `test_wizchoices`
cover the lists and the skip.
