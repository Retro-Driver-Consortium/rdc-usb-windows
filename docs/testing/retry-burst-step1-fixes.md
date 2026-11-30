# Retry burst, core record 0078 step 1 fixes

Host-only readings after step 2. No guest or physical controller was
exercised. No Windows body, setting, default, reader or INF changed.
The stale uncommitted-step text in retry-burst-step1.md was removed.
Its historical build did not establish exact committed-source equality;
these current readings supersede it for the build check.

The four images were rebuilt with build-wdm.ps1 against the designated
core working tree: core step 2 at 4305d436 plus the step 1 fixes described
in its retry-burst-step1-fixes.md. The Windows base is 08ce0efe. The core
build-time pin named 4305d436. These readings used changed core sources,
not the pinned commit. No image reading substitutes for guest evidence.

| Check | Result |
|---|---|
| Arrival | 160 files, 585958 tokens, 1411 regions in 79 files, 143 line rules, 0 differences |
| Core moves | 15 sources, 3 whole, 229 moved ranges; 12 field entries, 239 fields, 1415 sites in 21 files |
| x86 release | 568477 bytes, 270 warning lines, linked |
| x86 QEMU | 666221 bytes, 272 warning lines, linked |
| amd64 release | 625152 bytes, 0 warning lines, linked |
| amd64 QEMU | 1213952 bytes, 12 warning lines, linked |
| Imports | Both flavours pass, 12 binaries each; xHCI x86 76/77, amd64 66/67 imports, release/QEMU |
| Settings | 194 pass; 2 not-arrived names and 31 data-name sites listed |
| IRQL and locks | 34 files, 1197 functions, 0 gaps; self-test passes |
| Text | 1574 files, ASCII CRLF, pass |
| Fragments | 25 fragments of 10 lists gather |

No part rows were removed. The contract remains 0.27, with the lane's
resume-entry staging decision recorded in the core. Steps 3 and 4 remain.
