# IRQL and lock tags of the USB4 networking driver, the connection manager's two stubs and the platform word

A comments-only change for roadmap tasks 10.3 (`src/wdm/net`), 9.15 (the two amd64 stubs of `src/wdm/cm/rdcu_cm_oscos.c`) and 2.10 (the files of `src/wdm` that stand clear of the controller logic's move). Host-only; not visible in a guest: no code changed, so no image differs in its behaviour, and a guest cannot show a comment.

## What was added

Each function that had no statement of its own got one in the form its neighbours have, `IRQL: ...` with the lock the function takes or the caller holds, each written from the function's body and its callers in the tree (the callers named where the statement depends on them).

| File | Functions tagged |
|---|---|
| `src/wdm/net/rdcu_net_upq.c` | all 17 (the queue is pure; the caller's UpLock covers the calls after initialisation, NetUpqInit running before the queue is shared; `NetUpqStop` has no caller in the driver, only the host suite) |
| `src/wdm/net/rdcu_net_cmif.c` | `netCmIfZero`, `netCmIfDone` |
| `src/wdm/net/ndis5/rdcu_n5_data.c` | `netDgUpcall`, `netDgAccept`, `netDgComplete`, `netDgRxState`, `netUpLink`, `netUpSet`, `netUpReset`, `netUpcalls`, `netCompleteList`, `netDetach`, `netResetDone` |
| `src/wdm/net/ndis5/rdcu_n5_main.c` | `netLiveSet`, `netIsLive`, `netFreeAdapter` |
| `src/wdm/net/ndis5/rdcu_n5_cm.c`, `src/wdm/net/ndis6/rdcu_n6_cm.c` | `NetCbStats`, `Net6CbStats`: the word `IRQL:` put in front of the statement they already had |
| `src/wdm/net/ndis6/rdcu_n6_data.c` | `net6PauseDrained`, `net6Detach`, `net6PushHead`, `net6StopStatus`, `net6CanSend`, `net6RxStore` |
| `src/wdm/net/ndis6/rdcu_n6_oid.c` | `net6Query`, `net6Set` |
| `src/wdm/cm/rdcu_cm_oscos.c` | the two amd64 stubs, `CmOscInit` and `CmOscHandover`: "takes no lock" (the third, `CmOscReport`, had it) |
| `src/wdm/rdcuplat.c` | `RdcuPlatPathForm`, `RdcuPlatDecide`, `RdcuPlatInit`, `RdcuPlatIsVmm`, `RdcuPlatIsNt`, `RdcuPlatFacts` (all six of the file's exported functions), from the statements `rdcuplat.h` makes |

The gap was counted with a throwaway script that lists a function definition whose preceding comment lacks the word `IRQL` (it also lists `NetCopy` and `NetZero`, which carry the word in a comment of their own just above, so they are not gaps). The repository has no tag checker; the count is that script's, read by hand.

Not tagged: `src/wdm/rdcu_mark_core.c`, the pure half of a user-mode service (its header says it is a function of its arguments: no Windows header, no device), which has no IRQL. The `rdcu_hcd_*.c` files are not touched (the controller logic's move cuts them). Task 2.10 stays unticked for them.

## The lock statements (task 10.3's second part)

The second count (the function definitions in `src/wdm/net` whose preceding comment holds none of the words lock, held, spin, serialise or "takes no") was 103 after the first commit: `ndis5/rdcu_n5_cm.c` 8, `ndis5/rdcu_n5_data.c` 25, `ndis5/rdcu_n5_main.c` 17, `ndis6/rdcu_n6_cm.c` 6, `ndis6/rdcu_n6_data.c` 21, `ndis6/rdcu_n6_main.c` 12, `ndis6/rdcu_n6_oid.c` 4, `rdcu_net_cmif.c` 10. Each was read against its body and its callers and given the lock it takes (and where it releases it) and what its callers hold; pure helpers say "pure, takes no lock". The read-only review then found six more whose comments held one of those words without stating a lock (`NetUpInit`, `netUpQuiesce`, `netReadMtu`, `netHalt`, `net6ReadMtu`, `net6PowerWork`); they now state it. The count is now 0, and the review found no other definition without both statements. Task 10.3 is ticked on that count: both counts are 0, host-only, not visible in a guest. The counts are the word counts of a throwaway script, not a checker; the statements themselves were read.

## What was run

| Check | Result |
|---|---|
| Comments-only: each of the eleven changed C files (the ten above and `rdcuplat.c`) compared with its parent with comments and white space removed | identical in all eleven |
| `scripts/refresh-arrival-sha.ps1` | the row of every changed file refreshed in the four manifests that hold them (`src/wdm/cm`, `src/wdm/net`, `ndis5`, `ndis6`) after the last edit; `rdcuplat.c` has no row |
| `scripts/check-arrival-sha.ps1` | OK: 16 manifests, 315 rows |
| `scripts/arrival-wdm/arrival.py check` (bus driver and connection manager plan, and `--plan scripts/arrival-wdm/net-xhci98.json`), with `--source-repo` and `--core` given | 0 differences both (162 files and 21 files) |
| `scripts/check-text.ps1` | OK: ASCII with CRLF |
| `scripts/check-lists.ps1` | OK |
| `tests/run-host-tests.ps1 -Rebuild` with MSVC 6.0 and WDK 7.1 on the second machine, rdc-usb-core at 16f81a9 (the pin), this branch's last commit | 58 suites `OK`, 0 failures, among them `test_net_upq` 1453 checks (compiles `rdcu_net_upq.c`) and `test_plat` 37 checks and `test_plat-amd64` 32 checks (compile `rdcuplat.c`); `test_csvc` and `test_csvc-amd64` do not build (`test_csvc.c(442)`, warning C2220), the same two failures on the parent commit, so not from this change; the run's exit code is 1 for that reason |
| `test_net_upq` also built with gcc -m32 from a staged copy of the files, after the first commit | 1453 checks, 0 failures |

Not run: the whole build (left to the batch).
