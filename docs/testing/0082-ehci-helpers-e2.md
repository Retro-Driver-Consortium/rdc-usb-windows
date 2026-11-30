# Record 0082 E2: EHCI window consumers

This records the Windows half of core record 0082 E2, host-only.
The paired core's `docs/testing/0082-ehci-helpers-e2.md` holds the moved
body comparison, provenance, specification references and full counts.
No guest or real-machine reading was made.

RdcuEhciHcWindow's body/declaration and RDCU_EHCI_WIN_* definitions are
gone. HcIsOwned calls shared RdcuHcWindow, reached by actual FindHc ->
FindWalk discovery. Every former window-kind consumer, including owned
tables, port admission, resource pick, header restore, class-to-type,
PnP paths and test vectors, now uses the existing RDCU_WINDOW_* values.
The host runner stages rdcuhcwin.c/.h and links test_ehci with it; the
EHCI sources file links it through the existing common-folder staging.
E2 uses the same minor as E1 (0.29 at integration). No xHCI part row is
removed. The helper originated in Windows and requires no xHCI98 range or
permitted region.

During the pre-integration E2 run, both pins named the E1 core HEAD.
The scripts built the uncommitted E2 source with dirty-tree warnings.

## Pre-integration readings

| Check | Observed result |
|---|---|
| `tests/run-host-tests.ps1 -CoreDir <core> -Rebuild` | 114 legs passed; test_ehci 2327 checks, zero failures |
| Arrival comparison | 160 files, 587314 code tokens, 1428 regions in 79 files, 143 line rules, zero differences |
| `scripts/build-wdm.ps1 -CoreDir <core>` | four xHCI images built, warnings x86 release/qemu 270/272, amd64 release/qemu 0/12; native objects |
| `scripts/build-ehci.ps1 -CoreDir <core>` | both x86 images built, zero warnings; release 228477 bytes, qemu 230237 bytes |
| Imports, release and qemu | 13 binaries each within unchanged lists, zero violations |
| Settings | 194 settings pass |
| IRQL/locks | 33 files, 1202 functions, zero gaps |
| Fragments | 33 fragments across 11 lists, all gather |
| Four xHCI surfaces | 51 host/67 core objects each, release 395 names/qemu 486, zero unlisted; four self-tests passed |

No setting, default, INF, import permission or divergent string/settings
helper changed. No amd64 EHCI or Windows object-identity claim is made.
External pinned-host builds and final guest regression remain with the
lane. Final text: 1593 files, ASCII with CRLF. Lists: 164 ticked tasks, 207
task numbers each once. Path check: 24 images, zero build paths and zero
exemptions; its self-test passed. The unchanged state deviation follows.

DEVIATION: the Windows state check still reports core Hc.IoSpaceLength at
unchanged rdcu_hcd_msg4.c:320 missing from the unchanged part-state list:
33 files, 6347 accesses (4884 read/1463 write), 1403 distinct pairs, one
outside the part. Its self-test passed 139 access, 20 list, six part-list
and one header case. This is the same E1/base deviation; no unrelated row
is added or removed. E2 introduces no new deviation.

E1 and E2 complete this job's helper moves. The other four features of
record 0082 remain outside this job. The lane still owns paired commits,
repinning both Windows pins, external pinned-host builds and final guests.

## Earlier integration with record 0078

Windows 69cf21b4 includes record 0078's Windows half. Both core pins name
ed535b7f. The EHCI start path uses RDCU_WINDOW_IO and retains the VMM
take-over deferral, cancellation and hub publication paths.

| Check | Observed result |
|---|---|
| WDM build | 22 binaries built. The four xHCI images had 270 and 272 warning lines on x86 and 0 and 12 on amd64, in release and QEMU order |
| EHCI build | x86 release and QEMU built at 230877 and 232637 bytes with zero warnings |
| Imports | 13 binaries passed per flavour. Exact import names matched the pre-run binaries for all four xHCI and both EHCI images |
| Arrival | 160 files, 583771 code tokens, 1513 permitted regions in 79 files, and 143 line rules. Zero differences. The sibling-core fragment self-test passed |
| Arrival hashes | All 308 rows matched across 15 manifests with 12 fragments gathered |
| IRQL and locks | 34 files, 1184 functions, zero gaps |
| Text | 1698 files passed |
| Fragments and lists | 56 fragments across 12 lists gathered. 164 ticked tasks and 209 unique task numbers checked. Zero lint findings |
| Settings | Three inherited findings: stale exemptions for RdcUsbUasFastReset and RdcUsbUasNoAtaPassThrough, and unread RdcUsbPrinterResetOnCancel |

The historical dev collision on question 1920 was resolved when record
0081's questions were renumbered. The gathered roadmap defines question
1920 once. The DDK builds used native output redirection and
FORCENATIVEOBJECT=1. The arrival self-test used a scratch temporary
directory with inherited access. These are host-only readings.
