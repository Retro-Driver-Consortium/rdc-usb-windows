# Record 0079 step 2: Bulk-Only observer boundary

The matching core record moves admission, completion and slow-event
protocol decisions into xhci_botctl.c. HcdBotAdmitLocked and HcdBotSlowEnd
leave this host; the four slow-dispatch sites now supply portable events
and outcomes. HcdBotXferEnd retains bounded byte capture, outcome
translation and the MDL-flags diagnostic. Its call is before piece undo,
while bounced, staged or mapped bytes can still be read, once per accepted
piece rather than again at the final URB end. HostEnd selects the temporary
callback observation route; the core owns its once-only bit. Invalid or
unreadable host admission attempts use AdmitOutside. Budget, keep, latch,
internal-transfer and reopen bodies remain for their later steps.

arrival.py now gathers the move map using the supplied core root. Its
self-test creates a separate core map with its own fragment and checks
both the source inventory and moved lines. The old broad BOT permitted
region is split around the five exact moves; the host's normalization and
capture keep their own permitted regions. Four manifest rows are refreshed.
The core contract remains 0.28; its step 2 part declarations and lists are
rebuilt with both hosts.

## Checks

- Arrival comparison: 160 files, 585908 code tokens, 1448 permitted regions in 79 files, 144
  line rules, zero differences. Move inventory: 16 sources, three whole
  files, 232 ranges. Field inventory: 12 entries, 239 fields, 1411 sites
  in 21 files; zero record moves.
- Arrival self-test: zero failures, including the new core-fragment cases.
  State self-test: 139 access, 20 list, six part-list and one header case
  pass. Surface self-test passes.
- The Python temporary-directory mode triggers access denied in this
  restricted environment. These self-tests and inventories run through an
  untracked scratch harness which gives temporary directories inherited
  permissions instead of mode 0700. TEMP and TMP both name the lane's
  scratch tmp folder. No production code or checked assertion is changed.
- Native x86 surface inventory: 51 driver and 68 core objects in each
  flavour; 393 release and 484 QEMU names, zero outside the combined
  contract and part lists. The core regenerates the BOT entry/state rows
  from these outputs and the state inventory. Seven unused protocol
  entries and BotConfigured are removed, three boundary entries added;
  the missing existing Hc.IoSpaceLength read row is repaired too.
- State inventory: 33 files, 6289 accesses (4835 reads, 1454 writes),
  1401 distinct kind/field pairs. The part-list check passes after that
  missing row is repaired.
- IRQL check: 33 files, 1194 functions, zero missing IRQL or lock
  statements and zero gaps. Settings: 194 pass; two not-arrived names and
  31 data-name sites remain on their existing lists. Setting paths,
  defaults, ranges, INFs and user text do not change.
- build-wdm.ps1 with the paired core worktree: x86 and amd64, release and
  QEMU, all four images link. Import lists: 12 binaries per flavour pass.
  Separately rebuilt pre-step images use the committed step 1 sources
  over copies of the same staged builds. Their imported module/name sets
  compare equal to step 2 in all four images: 76 x86 release, 77 x86 QEMU,
  66 amd64 release and 67 amd64 QEMU; zero differences each.
- Fragment validation: 33 fragments of 11 shared lists gather. Text
  validation: 1587 ASCII/CRLF files. Core deterministic
  tests, altered copies and standalone builds are recorded in its
  matching step 2 testing record.

The lane commits the core half first and sets core.commit to that commit
for the Windows half. The checks above use the paired core working tree.
No guest or real-device reading was made; the split regression set owns
those readings. Steps 3 to 5 remain in the core record.

Final-source image sizes are 572509 bytes (x86 release), 670189 (x86
QEMU), 626688 (amd64 release) and 1216512 (amd64 QEMU). Their warning
line counts are 270, 272, zero and 12. The x86 release build was repeated
after the diagnostic restoration; the other three final-source stages
already include it. Final import checks and exact import-set comparison
pass again, as do both native x86 surface checks. No unresolved design
deviation remains.

The remaining step 1 findings are now accounted for. Its whole-file
comparison is zero after the previous core correction. The four images
build, exact pre-step import comparison passes, and the state/surface
checks complete with the documented scratch permission harness. The
core.commit explanatory header is restored around its pin. The core
clarifies both context statements without changing compiled tokens.
The EHCI idle service already explains its conservative refusal of an
optional observation rather than claiming to have queued requests.
The pin explanation and final context wording are comment-only edits
after the image builds; their compiled tokens are unchanged.
