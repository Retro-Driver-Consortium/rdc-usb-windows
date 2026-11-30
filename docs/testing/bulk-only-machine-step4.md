# Record 0079 step 4: Bulk-Only transport ownership

BudgetStart, BudgetSpent, Sleep, the port-cycle helper, internal transfer,
command and medium check, Restore, Reopen and Retired leave rdcu_hcd_bot.c.
The three public orchestration declarations leave rdcu_hcd.h. The file
shrinks from 531 to 19 lines: the MDL unreadability diagnostic stays, using
the core's already captured byte count. The core moves 433 pinned source
lines, removes the three off definitions and converts enumctl, xferio and
devev callers. The contract stays at 0.28.

Accepted Windows transfers now set HostEnd to zero. RdcuSvcXbufMap exposes
an active bounce buffer while it is live, with the requested range checked;
otherwise the existing direct/MDL/window paths apply. The core observes
before hcdUxDone, whose copy-back and piece unmap still follow. The callback
keeps its host diagnostic but feeds no machine event. The temporary
RdcuXhciBotEnd bridge is gone; SlowEnd and AdmitOutside still have callers.
Boot-storage, identity, setting paths/defaults/ranges, INFs and user text
are unchanged. Windows' absent-setting keep default remains host policy.

Arrival regions inside the moved pinned ranges are removed. Existing
regions for the final transfer route and header are reconciled; the bounce
window change has its own region. Four manifest rows are refreshed (15
manifests, 308 rows read). All four hcd_bot.c field-move site entries are
removed because no controller field remains in this host diagnostic.
The core map accounts for the controller-owned tag and contract services.

## Checks

- Arrival: 160 files, 582839 code tokens, 1429 permitted regions in
  79 files, 144 line rules, zero differences. Core moves: 16 sources,
  three whole files, 238 ranges. Field moves: 12 entries, 239 fields,
  1378 sites in 20 files; zero record moves.
- build-wdm.ps1 against the paired core working tree: all four images
  build. rdcuxhci.sys sizes: x86 release 572077, x86 QEMU 669725,
  amd64 release 626176 and amd64 QEMU 1215488 bytes; warning line counts
  270, 272, zero and 12. The x86 release leg was repeated after final
  context-comment cleanup; the other final legs already include it.
- Import allow lists pass, 12 binaries per flavour. Exact pre-step import
  sets match: x86 release 76, x86 QEMU 77, amd64 release 66 and amd64 QEMU
  67 module/name pairs; zero differences in each.
- Native x86 surfaces: 51 driver and 68 core objects per flavour;
  375 release and 468 QEMU names, zero outside the current contract and
  part entry lists. Surface self-tests pass. Regeneration removes nine
  BOT entry rows and eleven BOT state rows, and narrows BotLatch to w;
  the core record lists each row. No source use of a removed entry remains.
- State: 33 files, 6192 accesses (4749 read, 1443 write), 1382 distinct
  kind/field pairs; zero outside the part. Self-test: 139 access, 20 list,
  six part-list and one header case pass. The scratch harness supplies
  inherited temporary-directory permissions and changes no assertion.
- IRQL: 33 files, 1181 functions, zero missing IRQL/lock statements and
  zero gaps. Settings: 194 pass; the existing two not-arrived names and
  31 data-name sites stay on their lists. Fragments: 33 of 11 shared lists.
  Text: 1589 ASCII/CRLF files.
- The core's 24 targeted suites pass with both compilers (48 legs);
  thirteen altered copies fail. Its four-kit compilation and complete
  contract-image links pass; both source comparisons have zero differences.
  The partial link failed on the unreconciled host-name list; step 5
  corrects that list and repeats the full standalone build.

The lane commits core first and changes only the non-comment pin line to
that commit before committing this half. These builds use the paired core
working tree. No unresolved design deviation remains. No guest reading
was made under the owner's final split-regression instruction. Step 5's
integration audit remains in core record 0079.
