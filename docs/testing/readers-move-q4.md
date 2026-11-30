# Record 0082: the readers' pair Q4

Working-tree readings based at Windows `b64c38bd`, core `e78e8bce`.
No guest reading was made; the owner reserves guests for final regression.

The log's portable publication and drain now belong to the core's
xhci_logx.c, with private readiness facts in xhci_quirkctl.c and the
adapter. Windows retains HcdLogEmit's DebugView sink, the six ordered
HcdLogHostWordsLocked append positions, HcdLogFlush's context gate,
actual-power grants, shutdown tickets/events/waits and statistics. The
worker passes HcdLogFlush's returned accepted-byte count directly to the
ack, after the power gate has been released. A zero-byte run cannot ack;
an old run only acknowledges its captured ticket, never a newer request.
Shutdown statistics are updated under controller lock, then republished
outside it. The door and its wire layout do not change.

The pin remains the committed Q3 core while these working-tree builds use
CoreDir explicitly. The lane must commit core Q4, replace core.commit with
that exact commit, then commit Windows Q4. Contract 0.26 remains this
record's minor. No setting, INF default or user-visible text is changed.

| Check | Result |
|---|---|
| Arrival comparison | 160 files, 582586 code tokens, 1616 regions in 79 files, 143 line rules; 0 differences; 15 sources, 3 whole moves, 238 moved ranges |
| Remaining Windows host suites, rebuilt | 114 legs OK, 0 failures |
| x86 release, native objects | rdcuxhci.sys 572141 bytes, 270 warning lines |
| x86 qemu, native objects | rdcuxhci.sys 669725 bytes, 272 warning lines |
| amd64 release, native objects | rdcuxhci.sys 644096 bytes, 0 warning lines |
| amd64 qemu, native objects | rdcuxhci.sys 1216000 bytes, 12 warning lines |
| Imports, release and qemu | 12 binaries each, all imports within their lists |
| Settings | 194 settings, all written/documented or explicitly listed |
| Text and fragments | 1597 ASCII/CRLF files; 35 fragments of 11 shared lists gather |
| IRQL and lock statements | 33 files, 1198 functions, 0 missing IRQL tags, 0 missing lock statements, 0 gaps |
| State | 33 files, 6014 accesses (4582 read, 1432 write), 1275 distinct pairs, 0 outside the part |
| Native object surfaces, all four flavours | 51 host/68 core objects; 389 release/481 qemu names, 0 not listed |
| Publication byte oracle | Both flavours, 3 comparisons each against preceding Windows publication, 0 differences |
| Context wrapper body on fakes | 6 checks, 0 failures: wrong-context refusal, lock release, accepted-byte return |
| Shutdown ticket bodies on fakes | 8 checks, 0 failures: nonempty/empty, later ticket while old run completes, stale ack, locked statistics and unlocked republish |

The four-image native build exits 0. The core's readers-move-q4.md gives the portable suites, the seven altered
copies and the exact state rows removed. State self-tests pass 139 access,
20 list, 6 part-list and 1 header case; all four surface self-tests pass.
Temporary fixture directories use inherited scratch permissions.
No external embedding build or Windows byte identity is claimed.
Q4 completes this feature; other features and the final guests are the
lane's remaining work. No design deviation was required.
