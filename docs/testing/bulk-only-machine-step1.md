# Record 0079 step 1: portable Bulk-Only boundary

This records the Windows half of the core's record
0079 step 1. RdcuSvcDevRequestsIdle observes HcdIoUrbsIdle and the negation
of HcdCfgDeviceQueuedLocked without dropping or retaking the controller
lock. The EHCI host conservatively refuses this optional observation;
it has no Bulk-Only keep observer. HcdCtlStartSettings republishes the
three resolved setting words through Values after start reset. The
suspend path supplies the portable sleep mask before RdcuCtlSuspend,
outside its controller hold. xhci_botctl.c is added to sources. The
existing helper and orchestration bodies remain for their later pairs.
The enlarged RDCU_XHCI_XFER is rebuilt with the header; the new BOT flag
is not set until observation ownership moves.

## Readings

- run-host-tests.ps1: 114 legs pass, 0 failures. test_csvc: 98 checks on
  x86, 101 on amd64, 0 failures. Both active-URB and slow-queue conditions
  are tested independently, together, and clear; handle conversion is
  checked. Three MSVC altered copies fail: URB condition omitted (1
  failure), slow queue condition omitted (1), handle conversion omitted
  (4). Baseline: 98 checks, 0 failures.
- Arrival comparison: 160 files, 587395 code tokens, 1428 permitted
  regions in 79 files, 144 line rules, 0 differences. Core move inventory
  unchanged: 15 sources, 3 whole files, 227 ranges; 12 field entries,
  239 fields, 1421 sites in 21 files; 0 record moves.
- Final-source build-wdm.ps1 completes, exit 0, against the core step 1
  commit 74efde2a. All four rdcuxhci.sys images link: x86 release 572013
  bytes (270 warning lines), x86 QEMU 669629 (272), amd64 release 625664
  (0), amd64 QEMU 1214976 (12). These match the sizes and warning counts
  of the initial build before the input-wrapper relocation; no byte
  equivalence comparison is claimed.
- Final-image imports: 12 binaries pass in each flavour, release and
  QEMU. No pre-move image import comparison was read.
- Settings: 194 pass; 2 not-arrived names and 31 data-name sites remain
  on their existing lists. No setting name, path, default, range or INF
  changes in this pair.
- IRQL check repeated: 33 files, 1203 functions, 0 missing IRQL statements,
  0 missing lock statements, 0 gaps.
- Fragment and text checks repeated: 33 fragments of 11 shared lists pass. Final text check:
  1586 files, ASCII with CRLF endings.

## Remaining evidence limits

The lane's exact fragment-reading correction resolves the core's earlier
whole-file comparison deviation: 107 files, 403156 tokens, 88 regions,
0 differences. The Windows arrival comparison repeats at 160 files,
587395 code tokens, 1428 regions in 79 files, 144 line rules and
0 differences. Its core move and field inventories are unchanged.

check-state.py and check-surface.py each stop in their self-test with
WinError 5 while creating a child directory in the lane scratch TEMP
folder; TMP names the same folder. Neither completed check is claimed.
No list regeneration or removal is made by this correction. No guest
or real-device reading was made. Steps 2 to 5 remain.

The pin is the committed core step 1, 74efde2a. The correction changes
only the core comparator and these testing records; the lane updates the
paired pin when it commits the correction, before step 2.
