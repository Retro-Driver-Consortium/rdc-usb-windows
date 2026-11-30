# Record 0079 step 3: Bulk-Only keep ownership

HcdBotFlags, HcdBotLatch and hcdBotSleepOn leave rdcu_hcd_bot.c.
The two public declarations leave rdcu_hcd.h; the core's enumctl now calls
its own entries. Windows continues to publish portable sleep class and
resolved setting words, and supplies RdcuSvcDevRequestsIdle under the
controller lock. Reopen still uses the host's private port-cycle helper
until step 4. Boot-storage, identity, setting paths/defaults/ranges,
INFs and user text are unchanged. The contract stays at 0.28.

The core move map transfers pinned hcd_bot.c 460-478 and 480-502.
The permitted regions remove only the decisions now accounted for in
core, and remove the unused host sleep helper. The extension field-move
site count falls from 19 to 15 for this file; executor state sites from
10 to six. The two changed manifest rows are refreshed in the lane
fragment (15 manifests, 308 rows read, two refreshed).

## Checks

- Arrival: 160 files, 585528 code tokens, 1445 permitted regions in
  79 files, 144 line rules, zero differences. Core moves: 16 sources,
  three whole files, 234 ranges. Field moves: 12 entries, 239 fields,
  1403 sites in 21 files; zero record moves.
- build-wdm.ps1 against the paired core working tree: all four images
  build. rdcuxhci.sys sizes: x86 release 572557, x86 QEMU 670205,
  amd64 release 626688 and amd64 QEMU 1217024 bytes; warning line counts
  270, 272, zero and 12 respectively.
- Import allow lists pass, 12 binaries per flavour. Exact pre-step import
  sets match: x86 release 76, x86 QEMU 77, amd64 release 66 and amd64 QEMU
  67 module/name pairs, zero differences in each.
- Native x86 surface: 51 driver and 68 core objects per flavour;
  392 release and 483 QEMU names, zero outside the current contract and
  part entry lists. Core regeneration removes XhciBotKeepable and five
  unused BOT state rows, listed in its matching record.
- State inventory: 33 files, 6266 accesses (4815 read, 1451 write),
  1396 distinct kind/field pairs. Self-test: 139 access, 20 list, six part
  list and one header case pass. The part-state check passes with zero accesses outside the part
  using the regenerated BOT rows. As in step 2, the scratch harness supplies inherited temporary
  directory permissions; it changes no checked assertion or production code.
- IRQL: 33 files, 1191 functions, zero missing IRQL/lock statements,
  zero gaps. Settings: 194 pass; two not-arrived names and 31 data-name
  sites stay on their existing lists. Fragments: 33 of 11 shared lists.
  Final text validation: 1588 ASCII/CRLF files.
- The core's final targeted regression set has 24 passing legs with
  MSVC 6 and Open Watcom, and nine altered copies fail as intended.
  Its four-kit compilation, complete contract-image links and both source
  comparisons pass. The partial link failed on the unreconciled host-name
  list; step 5 corrects that list and repeats the full standalone build.

The lane commits core first, then sets the one non-comment line of
core.commit to that commit for this half, preserving its explanatory
header. These builds use the paired core working tree. No unresolved
design deviation remains. No guest reading was made; the owner reserves
those for the split regression set. Steps 4 and 5 remain in core record 0079.
