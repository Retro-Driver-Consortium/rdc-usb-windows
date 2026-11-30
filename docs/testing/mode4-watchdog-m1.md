# Record 0082, mode 4, pair M1

Host-only readings of the neutral partition. No guest or real-machine
reading was made. Pair M2 has not been implemented.

## The move

The core now owns `XhciMsg4Window`, `XhciMsg4ShareValue`,
`XhciMsg4MaxMembers`, `XhciMsg4Bdf`, `XhciMsg4Refused`,
`XhciMsg4RefusalAdd`, `XhciMsg4RefusalCount`, `XhciMsg4StrayStep`,
`XhciMsg4JudgeReset`, `XhciMsg4JudgeStranded`, `XhciMsg4JudgeDrain`,
`XhciMsg4JudgeTick` and `XhciMsg4PackReasons`, in
`src/xhci/xhci_msg4.c` and `.h`. Windows includes the new core header
from its residual `rdcu_msg4.h` and links the new unit. The decision,
resource decoder, platform gates, record serialization, library lifetime
and judge storage remain in Windows. There is one definition of each
moved helper; the raw judge is still host-called, as M1 requires.

The original source is https://github.com/yeokm1/xhci98 at
`044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`. The controller map moves
`src/xhci_msg4.c` 118-137 and 245-416 (192 lines), and
`src/xhci_msg4.h` 49-54, 104-111 and 161-266 (120 lines).
Window and its declaration are explicit insertions, carried from the
Windows implementation added for record 0009, rather than invented
upstream ranges. Every original line is placed once with the core or host.

The core test map `scripts/arrival/msg4-test-ranges.json` partitions
`test/test_msg4.c`: 157-185, 187-223, 457-474, 476-570, 572-585 and
714-728, 208 source lines. It is separate from the controller map because
the Windows driver arrival plan does not hold the test manifest. The
Window vectors are an explicit insertion. The two suites have separate
entry points. A source date in one assertion label is removed by a pinned
edit; its assertion is unchanged.

Contract 0.30 is assigned to record 0082, feature M, after 0.29 for
feature E. The original M1 readings below used the branch's earlier
contract assignment.
The version comment and compile assertion follow it. No service, setting,
layout, default, OS format or host state moves in this pair. Both hosts
and the off image link the same pure unit; no new host name is requested.

The regenerated part lists contain 474 entries and 798 state rows:
13 new helper rows, zero removed entry/state/off rows. The state inventory
also exposes the existing host read of `Hc.IoSpaceLength`, adding its row;
M1 adds no new host state access. All host judge and counter readers remain.
The inventories name the base commits with the M1 working changes present,
not a claim that the base commits already contain this pair.

## Checks read

| Check | Observed result |
|---|---|
| Core controller ranges | 17 sources, 431 ranges, 1790 edits; 0 failures, every destination 0 differences |
| Core neutral test ranges | 1 source, 12 ranges, 3 edits; 0 failures, 0 differences |
| Core source comparison | 107 files, 403156 code tokens, 88 regions (81 adaptations); 0 differences |
| Core test comparison | 60 files, 718644 code tokens, 273 script lines, 27 regions (25 adaptations); 0 differences |
| Core full host suites, MSVC 6.0 and Open Watcom | 139 legs each, 278 successful, 0 failed; neutral suite 93 checks per compiler, 0 failures; adapter 1513 checks per compiler, 0 failures |
| Core contract matrix | 22 successful legs, 0 failed |
| Core build-usb | NT 4.0 DDK, Windows 2000 DDK, WDK 7.1 and Open Watcom compile and link checks pass, including all four xHCI contract images |
| Core rule check | 202 source files, 0 violations; existing stdarg.h pending exception retained |
| Windows arrival | 160 files, 586139 code tokens, 1447 regions in 79 files, 143 line rules; 0 differences; 17 moved sources, 3 moved whole, 232 moved ranges |
| Windows full host suites | 114 successful legs, 0 failed; residual test_msg4 237 checks, 0 failures |
| Windows normal images | x86/amd64, release/qemu: all four built; warning lines 270, 272, 0, 12 |
| Windows native amd64 images | FORCENATIVEOBJECT=1, release/qemu: both built; warning lines 0, 12 |
| Windows imports, normal and native | release and qemu each 12 binaries within their lists; no unlisted import |
| All four surface inventories | each 51 driver and 68 core objects; release 408 names, qemu 499 names; 0 not listed |
| Part lists regenerated and compared | 474 entries, 798 state rows; 0 inventory differences |
| Windows IRQL/lock check | 33 files, 1202 functions, 0 missing tags, 0 missing lock statements, 0 gaps |
| Windows settings | 194 settings, 0 failures |
| Comparator self-tests | core 96 checks, 0 failures; Windows 0 failures |

The core source comparator takes the plan/range fragment fix from commit
6371e909. The Windows move reader likewise gathers fragments against the
core root, rather than the Windows root. Without that correction it read
15 sources and missed this pair. Neither change relaxes token comparison.

Temporary test directories use the scratch TEMP/TMP directory. Python's
restrictive temporary-directory permissions caused access failures in the
source comparator and inventory self-tests. Repeating those checks with
directory creation inheriting parent permissions passed; test logic and
source under comparison were unchanged.

Six altered copies of the actual core body were compiled and run on both
compilers. All twelve were rejected: exact Window size refused (3 failures),
share default zero (2), refusal latch ignored (4), brake saturation late
(1), deadline equality delayed (3), packing shift halved (3). The counts
are the same on both compilers. These are deliberately failing copies,
not failures of the final body.

The first build attempt caught an omitted closing brace at the range end;
the pinned boundary was corrected from 415 to 416 before the passing runs.
An in-process PowerShell build invocation also stopped on routine native
stderr; the prescribed separate powershell -File invocation completed.
Normal amd64 objects use intermediate language, so their surface cannot
be read; the additional native builds supply both amd64 inventories.

No object-identity claim is made. External pinned DOS, VxD/9x-boot and
function-driver builds were not run from these two assigned worktrees;
their validation is outstanding. Final guests remain the lane's one final
regression set, as section 6 requires.

## Remaining work and deviation

M2 remains: private judge/generation/baseline/look state, all reset and
notification wrappers, the backstop/DPC/lifecycle/PCI cutover and tests.
Section 6 orders M1-M2 after the poller, BOT, queue/staging and resume
prerequisites. M1's pure partition uses none of their new seams. M2 is
stopped at that boundary rather than designing an alternative order.
This base still has `HcdBotFlags`, `HcdBotLatch` and `HcdBotReopen` in
`xhci_enumctl.c`, `HcdPdoRkeepFlags` at its resume observation, and no
`RdcuSvcRetryFacts` service of record 0078. The predecessor branches and
R1 are not present. No predecessor feature is implemented by this job.
