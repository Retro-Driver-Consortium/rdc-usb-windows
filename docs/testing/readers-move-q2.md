# Record 0082: the readers' pair Q2

Working-tree, host-only readings from Windows `a9bf7564` against the core
working tree based at `4d79edd6`. No guest, emulator or real-controller
reading was made; the owner reserves those for the combined regression.

HcdQuirkMsiAvoid retains the settings read and persistent identity/filter
cache updates around core HcdQuirkMsiAvoidRun. The early decision precedes
delivery settlement. HcdCountersStart calls core HcdCountersStartBegin
before settlement, retaining image-wide numbering/address diagnostics.
The core adapter preserves the final nine live MSI-avoid words at its reset;
Windows Keep/PutBack, their two calls, declarations and MsiAvoidKeep[9] are
gone. HcdCtlStartSettings performs neither counter reset nor MSI restore.
The start reader takes core alone. The new core counters unit is built by
sources. No door code or external setting/default changes. Contract remains
0.26; no new host service. The core record with this name details the moved
pinned source lines, tests and part rows.

| Check | Observed result |
|---|---|
| arrival.py check | 160 files, 586617 code tokens, 1430 regions in 79 files, 143 line rules; 0 differences; 230 moved ranges |
| build-wdm.ps1, x86 release | rdcuxhci.sys 571933 bytes, 270 compiler/linker warning lines |
| build-wdm.ps1, x86 qemu | rdcuxhci.sys 669581 bytes, 272 compiler/linker warning lines |
| build-wdm.ps1, amd64 release, native objects | rdcuxhci.sys 644096 bytes, 0 compiler/linker warning lines |
| build-wdm.ps1, amd64 qemu, native objects | rdcuxhci.sys 1214976 bytes, 12 compiler/linker warning lines |
| check-imports.ps1, release and qemu | 12 binaries per flavour within their lists, 0 rejected imports |
| check-surface.py, all four native surfaces | 51 host/68 core objects, 392 release/484 qemu names, 0 unlisted |
| check-state.py with the regenerated part list | 33 files, 6290 accesses, 1392 distinct pairs, 0 outside the part |
| Text and fragments | 1595 files ASCII/CRLF; 35 fragments of 11 shared lists gather |
| Arrival manifest hashes | 15 manifests, 308 rows, 0 stale hashes |
| check-irql.py | 33 files, 1200 functions, 0 missing IRQL/lock statements, 0 gaps |
| check-settings.ps1 | 194 settings pass; 2 not-arrived names and 31 data-name sites remain explicitly listed |

Both architectures and flavours built successfully. The amd64 builds were
repeated with FORCENATIVEOBJECT=1 to expose COFF symbols to the surface check.
The core build also passed its four targets. The mark self-tests reported
239 checks and 0 failures per architecture. The core's focused MSVC 6.0 and
Open Watcom tests passed all eight legs (quirkctl 611, readers 371, adapter
1540 checks per compiler, controller 0 failures). Temporary self-test folders
inherit their parent's permissions, as in Q1; no assertion changes.

The arrival regions and field-site counts follow the moved pinned ranges;
the manifest hashes are refreshed in the branch fragment. Surface/state
lists remove rows only after their last host use, preserving the door and
shutdown statistics. No Q3 or Q4 code is included.

Windows core.commit still pins core Q1 `4d79edd6`. These builds warned about
and used Q2's changed core. The lane must commit core Q2 first and put that
exact commit in core.commit before committing Windows Q2. This record claims
no committed Q2 pair. Intended messages are held outside the repositories.
