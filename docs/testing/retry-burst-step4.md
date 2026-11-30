# Retry burst bridge, core record 0078 step 4

Host-only readings. No guest or physical-controller reading. The lane owner
runs the split guest regression set once at the end.

HcdRetryResumeLatched keeps the power gate and its short controller-lock
holds. It asks RdcuXhciRetryResumeAdmitLocked in the initial hold, runs
message re-arm without the controller lock, latches either re-arm failure
and returns without Commit, clears the message bar in a separate hold,
clears SuspendHaltProven, then asks RdcuXhciRetryResumeCommitLocked in the
final hold. The outer lifecycle exclusion spans the sequence. The door
uses RdcuXhciRetryStatusLocked under its existing whole-reply hold.

The old resume input calculation and writes are removed here. The private
system-time helper and status function are deleted; RdcuSvcClockUnits
remains the sole elapsed provider. The host header drops the status
prototype. All arrived source changes are covered by pinned permitted
regions, and the extension/core field-move counts drop only at the moved
sites. The refreshed arrival rows cover the retry bridge, door and header.

The contract stays at minor 26, completing its two staged resume entries.
The source comparison is against the step 4 core working tree. At build
time core.commit pins b4231744, and build-wdm.ps1 explicitly builds the
working-tree changes. The lane must commit the core half and replace this
pin with that new commit before committing the Windows half; no step 4
commit or build of the unchanged parent pin is claimed here.

| Check | Result |
|---|---|
| Arrival comparison | 160 files, 584070 tokens, 1416 permitted regions in 79 files, 143 line rules; 0 differences |
| Mapped core moves | 15 sources, 3 moved whole, 236 ranges moved; 12 field groups, 239 fields, 1384 sites in 21 files |
| build-wdm.ps1 | x86 and amd64, release and QEMU, all four images built |
| Imports | 12 binaries in each flavour, all imports within their existing lists |
| Settings | 194 settings; 2 not-arrived names and 31 data-name sites; pass |
| IRQL and locks | 34 files, 1190 functions, 0 missing IRQL or lock statements, 0 gaps |
| Fragments | 25 fragments of 10 lists gather |
| Text | 1577 files, ASCII/CRLF |
| Surface inventories | Both architectures and flavours: 52 host and 69 core objects each; 375 release and 466 QEMU names, 0 unlisted |
| Full host state inventory | 34 files, 6213 accesses (4781 reads, 1432 writes), 1368 distinct pairs; 0 outside the regenerated part |
| Actual resume bridge, recording providers | 24 checks on each compiler, 0 failures |

| rdcuxhci.sys | Bytes | Compiler or linker warning lines |
|---|---:|---:|
| x86 release | 568733 | 270 |
| x86 QEMU | 666381 | 272 |
| amd64 release | 625152 | 0 |
| amd64 QEMU | 1214464 | 12 |

The native amd64 symbol inventory uses additional staged compiles with
whole-program optimization disabled. Image builds retain their original
flags. The state and surface self-tests run through a scratch launcher
that inherits the temporary directory ACL; the restricted token cannot
use the private 0700 ACL requested by the default temporary-directory
creator. Every self-test remains enabled; no tracked scanner is changed.

The scratch bridge harness compiles this file's actual function with
recording message and core providers. It checks no message delivery,
successful re-arm, both failure reasons, query/removal refusal, re-arm
outside the controller lock, no commit after failure, bar clearing and
halt-proof clearing. Four altered host copies fail on both compilers:
re-arm failure ignored (4 failures), re-arm under lock (3), bar clearing
omitted (1) and halt-proof clearing omitted (2), each out of 24 checks.
The core companion record holds its 282-leg full host run and the seven
altered core copies. Guest regression remains deferred by the lane owner.
