# Retry burst, core record 0078 step 2

Host-only. No guest or real-controller reading.

The controller's seven retry evidence fields leave the host header. Setup,
managed-port map, observer feed, break and sweep are core-owned. Settings
call `RdcuXhciRetrySetup(hc->Ctl, ...)` with the existing categories and
scale. The host step forwards its sweep/break; lock-held forwarders publish
and consume the private evidence-break word. The input provider stays here
until step 3. Recovery, resume, status and named injection providers remain
for the later steps. There is one implementation of every moved body.

## Checks

| Check | Reading |
|---|---|
| Windows arrival | 160 files, 585958 code tokens, 1411 permitted regions in 79 files, 143 line rules, 0 differences |
| Moved ranges | 15 source files, 3 moved whole, 229 core ranges; 12 field-move groups, 239 fields, 1415 sites |
| WDM build | Four rdcuxhci images linked; the follow-up readings are in retry-burst-step2-fixes.md |
| Imports | 12 binaries within their lists in release and 12 in QEMU |
| Settings | 194 settings written/documented or explicitly listed; 2 not-arrived names, 31 data-name sites |
| IRQL/locks | 34 files, 1197 functions, 0 missing tags, 0 missing lock statements, 0 gaps |
| Fragments | 25 fragments of 10 shared lists gather |
| Text | 1573 tracked files, ASCII and CRLF |

| rdcuxhci.sys | Bytes | Warning lines |
|---|---:|---:|
| x86 release | 568477 | 270 |
| x86 QEMU | 666221 | 272 |
| amd64 release | 625152 | 0 |
| amd64 QEMU | 1213952 | 12 |

The core suites were rebuilt with MSVC 6.0 and Open Watcom 2: retryburst
282 checks, retryburst QEMU 282, retry 592, retryctl 69, adapter 1517 per
compiler, all 10 legs with zero failures. The core testing record gives
the four deliberately altered copies, each detected by both compilers.

The surface and state commands were attempted, with TEMP and TMP directed
to scratch. Both stopped in self-tests because subfolder creation was
denied. No successful surface or state scan is claimed. Existing legacy
entry/state rows remain; four temporary core forwarding entries are added.
The five named injection seams have neutral off answers, and the obsolete
setup off provider is removed. Full surface regeneration is step 4.

Steps 3 and 4 and the final guest readings remain.
