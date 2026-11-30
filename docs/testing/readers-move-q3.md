# Record 0082: the readers' pair Q3

Working-tree readings based at Windows `50c8a14e`, core `5b153b06`.
No guest reading was made; the owner reserves guests for final regression.

The controller mirror and portable traces move out of HcdCountersPoll to
the core's XhciCountersPoll. Failure and stop call it directly. The work
pass reaches it through the core pre-pass; adapter release also polls.
HcdCountersHostTrace retains only ghost-PDO and short-header URB diagnostics,
after Work and power gate release, and after explicit failure/stop polls.
Image-wide start numbering and address diagnostics stay in Windows.
The door and wire layout do not change. Contract 0.26 does not change.

The core range map takes pinned xHCI98 hcd_log.c 659-691, 33 lines.
Explicit permitted regions retain the trace wrapper and convert calls;
field-move counts follow the retained source, without a broad exemption.

| Check | Result |
|---|---|
| Arrival comparison | 160 files, 586405 code tokens, 1434 regions in 79 files, 143 line rules, 0 differences; 15 sources, 3 whole moves, 231 moved ranges |
| Remaining Windows host suites | 114 legs OK, 0 failures |
| x86 release rdcuxhci.sys | 571917 bytes, 270 warning lines |
| x86 qemu rdcuxhci.sys | 669565 bytes, 272 warning lines |
| amd64 release rdcuxhci.sys, normal build | 625664 bytes, 0 warning lines |
| amd64 qemu rdcuxhci.sys, normal build | 1214976 bytes, 12 warning lines |
| amd64 native-object rebuild, release and qemu | 644096 and 1214976 bytes; 0 and 12 warning lines |
| Imports, release and qemu | 12 binaries each, all imports within their lists |
| Settings | 194 settings, all written/documented or explicitly listed |
| IRQL and locks | 33 files, 1200 functions, 0 missing IRQL tags, 0 missing lock statements, 0 gaps |
| Native object surfaces, all four flavours | 51 host/68 core objects; 390 release/482 qemu names, 0 not listed |
| Text and fragments | 1596 ASCII/CRLF files; 35 fragments of 11 shared lists gather |
| State | 33 files, 6268 accesses (4832 read/1436 write), 1375 distinct pairs, 0 outside the part |

State self-tests passed 139 access, 20 list, 6 part-list and 1 header case;
all four surface self-tests pass. Temporary fixtures inherit the scratch
directory permissions; no test assertion is changed. The core record
readers-move-q3.md holds the reader/adapter/controller tests and altered
copies. Native objects are used to read surfaces; no Windows byte identity
is claimed. No external embedding or guest build/reading is claimed.

Q3 remains uncommitted for the lane. The pin names the committed core Q2
base; the builds explicitly use the changed core tree. Commit core Q3,
replace core.commit with its exact commit, then commit Windows Q3.
Q4 remains; the door has no move.
