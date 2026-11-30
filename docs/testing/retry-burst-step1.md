# Retry burst, core record 0078 step 1

Host-only; no guest reading. The Windows retry bodies and all callers stay
in place. The core handle entries forward to HcdRetryStart and
HcdRetryStatusLocked. rdcu_hcd_rsvc.c supplies ClockUnits using the existing
system-time query and shifts, and RetryFacts using only current host state.
No setting, default, reader or INF changed. No part list row was removed.

| Check | Reading |
|---|---|
| Arrival | 160 files, 587198 code tokens, 1405 regions in 79 files, 143 line rules, 0 differences |
| x86 release rdcuxhci.sys | 568365 bytes, 270 warning lines, linked |
| x86 qemu rdcuxhci.sys | 666077 bytes, 272 warning lines, linked |
| amd64 release rdcuxhci.sys | 625152 bytes, 0 warning lines, linked |
| amd64 qemu rdcuxhci.sys | 1213952 bytes, 12 warning lines, linked |
| Imports, release and qemu | 12 binaries per flavour, all within their lists |
| Settings | 194 settings pass |
| IRQL and lock statements | 34 files, 1202 functions, 0 gaps |
| Text | 1571 files pass after this record and pin update |
| Fragments | 24 fragments of 9 shared lists gather |

The table records the original working-tree build. Its exact source equality
with core commit 6371e909 was not established by that reading. The lane
subsequently committed step 1 as core 6371e909 and Windows e25a0557, with
the Windows pin naming 6371e909. The earlier uncommitted-step note is
superseded. Current four-image verification is recorded separately in
retry-burst-step1-fixes.md against the step 2 base and these fixes.
No image reading substitutes for a guest reading.
