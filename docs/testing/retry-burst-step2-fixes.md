# Retry burst, core record 0078 step 2 fixes

Host-only readings; no guest or physical-controller reading.

The build adds xhci_retryentry.c beside xhci_retryburst.c. No controller
logic moves in this correction and no part entry/state row is removed.
The unused HCD_RETRY_NOT_SAMPLED alias is removed, with its pinned-source
region; injection context comments name XhciRetrySweep in the core. The
input provider's continuation alignment and the evidence block's extra
blank line are corrected. Changed manifest rows carry record 0078.
The contract remains 0.27.

| Check | Result |
|---|---|
| Windows arrival | 160 files, 585953 tokens, 1412 regions in 79 files, 143 line rules, 0 differences |
| Moved-range inventory | 15 source files, 3 moved whole, 229 core ranges; 12 field groups, 239 fields, 1415 sites |
| build-wdm.ps1 | All four rdcuxhci images linked against the paired core working tree |
| Imports | 12 binaries within their lists in each of release and QEMU |
| Settings | 194 settings, 2 not-arrived names, 31 data-name sites |
| IRQL/locks | 34 files, 1197 functions, 0 missing tags, 0 missing lock statements, 0 gaps |
| Fragments | 25 fragments of 10 shared lists gather |
| Text | 1575 files, ASCII and CRLF |

| rdcuxhci.sys | Bytes | Warning lines |
|---|---:|---:|
| x86 release | 568509 | 270 |
| x86 QEMU | 666189 | 272 |
| amd64 release | 625152 | 0 |
| amd64 QEMU | 1213952 | 12 |

The paired core's selected suites rebuilt on MSVC 6.0 and Open Watcom 2:
retryburst and QEMU 320 each, retry 592, retryctl 69 and adapter 1591 per
compiler, 10 legs with 0 failures. Four new altered copies failed on both
compilers; the core's retry-burst-step2-fixes.md gives their counts.

The surface/state self-tests still cannot create their subfolders under
the requested scratch TEMP (access denied). Neither scan passed. The old
step 2 commit-status paragraphs are removed. At build time the pin named a4fb1a82;
the build used the changed core sources and is not a reading of that pinned
commit. Steps 3 and 4 and final guest readings remain.
