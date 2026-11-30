# Record 0079 step 5: final host boundary audit

No driver function body moves in this pair. Contract 0.28 and the paired
core sources are unchanged from step 4. The pin retains its explanation;
the lane changes only its non-comment line after committing the core
half. The final provenance entry covers the completed transport move:
734 original hcd_bot.c lines in eleven core ranges and 108 in seven host
ranges, all at the map's pinned xHCI98 commit. No source is newly copied.

## Lists and policy

The final Windows build and state inventory regenerate the core's part
lists: 443 entries and 777 state rows, existing annotations preserved.
Six unused entries and four unused state paths disappear, and PortCycle
and ScratchTainted narrow to their observed access modes. The core testing
record names each row. No Windows C caller uses a removed entry. The
remaining declaration of HcdIoDeviceIdleLocked is unused. All required
surface names and state accesses remain covered.

AdmitOutside, SlowEnd, SleepClass, Values and XhciBotKeepDefault retain
their host callers. The slow queue still clears BotLatch before dispatch.
The pure protocol and transport machinery has no Windows observer caller;
End's temporary bridge is gone and HostEnd remains zero on this route.
The diagnostic HcdBotXferEnd feeds no protocol event.

Against the pre-record Windows tree, rdcu_hcd_ustor.c, rdcu_hcd_pdo.c,
all INFs, docs/using and README.md have zero changes. The resolved-setting
body is unchanged: the ctl.c addition only republishes its three words
through Values after start reset. The suspend boundary translates the
Windows power state to the existing portable keep mask. Setting paths,
names, defaults, ranges, identity policy and user wording stay the same.

## Checks

- arrival.py: 160 files, 582839 code tokens, 1429 permitted regions in
  79 files, 144 line rules, zero differences. Core moves: 16 sources,
  three whole files, 238 ranges. Field moves: 12 entries, 239 fields,
  1378 sites in 20 files; zero record moves. Self-test: zero failures.
- build-wdm.ps1 against the paired core completes all four images.
  rdcuxhci.sys sizes: x86 release 572077, x86 QEMU 669725, amd64 release
  626176 and amd64 QEMU 1215488 bytes. Warning line counts: 270, 272,
  zero and 12. No source change follows these builds.
- check-imports.ps1: 12 binaries within their lists per flavour. Exact
  pre-observer-move import parity: x86 release 76, x86 QEMU 77,
  amd64 release 66 and amd64 QEMU 67 module/name pairs, zero differences
  each. The saved baseline is before step 2's ownership cut, with step 1's
  portable inputs already present.
- Native x86 surfaces: 51 driver and 68 core objects per flavour,
  375 release and 468 QEMU names, zero outside the contract and the final
  part entry list. Surface self-tests pass. The generated rows exactly
  match the retained entry keys and state modes, annotations aside.
- State: 33 files, 6192 accesses (4749 read, 1443 write), 1382 distinct
  kind/field pairs, zero outside the final part list. Self-test: 139 access,
  20 list, six part-list and one header case pass. The scratch harness
  supplies inherited temporary-directory permissions without changing
  assertions.
- IRQL: 33 files, 1181 functions, zero missing IRQL/lock statements and
  zero gaps. Settings: 194 pass; the existing two not-arrived names and
  31 data-name sites remain on their lists. Fragments: 33 of 11 shared
  lists gather. Text: 1590 ASCII/CRLF files.
- Core: the full MSVC 6/Open Watcom run passes 282 legs, zero failures;
  all four-kit standalone build checks and both source comparisons pass.
  The core audit reconciles five stale BOT seam names and the portable
  adapter accessor required by its raw partial link; its complete image
  resolves that accessor and still asks only contract services.

The step 1 findings are covered by the fragment-aware comparisons, the
completed final-source images, exact baseline import comparison, completed
surface/state checks and preserved pin explanation. The idle service's
EHCI refusal remains conservative, as its comment explains; this host has
no BOT observer. Step 2 clarified the contract context wording. No
unresolved design deviation remains.

The lane commits core first, then pins and commits this half. No guest
reading is run or claimed: the owner reserves those for the final split
regression set. Record 0079's implementation is complete through step 5;
that final evidence remains with the lane. The host slow-queue cut belongs
to record 0080. No roadmap task is ticked here.
