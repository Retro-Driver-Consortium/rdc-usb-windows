# Record 0082 E1: EHCI clock callers

This records the Windows half of core record 0082 E1, host-only.
See the paired core's `docs/testing/0082-ehci-helpers-e1.md` for the actual
accumulator vectors, mutation counts, comparisons and object deviation.
No guest or real-machine reading was made.

The static Clock is RDCU_CLOCK. OsInit checks RdcuClockInit by returning
its Boolean result to DriverEntry, which returns STATUS_UNSUCCESSFUL on
failure before publishing the host. At remains sampled inside TimeLock;
resolution and both wait consumers use RdcuClockStep without changing the
clock source or lock order. The old clock type and three bodies are gone.
The EHCI sources file links rdcuclock.c; build-ehci's existing common-folder
staging supplies it. The host runner stages the unit/header in corecom and
links test_ehci with coreinc/corecom include paths. No setting, default,
INF or import list changes. For the pre-integration E1 builds, both pins
named the core base HEAD and the builds warned about the uncommitted
core source.

## Pre-integration readings

See [the E2 record](0082-ehci-helpers-e2.md) for the merged-tree readings.

| Check | Observed result |
|---|---|
| `tests/run-host-tests.ps1 -CoreDir <core> -Rebuild` | 114 legs passed; test_ehci 2327 checks, zero failures |
| `python scripts/arrival-wdm/arrival.py check --core <core> --source-repo <source>` | 160 files, 587314 code tokens, 1428 regions in 79 files, 143 line rules; zero differences; 15 moved sources, 227 moved ranges, 12 field entries/239 fields/1421 sites |
| `scripts/build-wdm.ps1 -CoreDir <core>` | four xHCI images built; warnings x86 release/qemu 270/272, amd64 release/qemu 0/12 |
| `scripts/build-ehci.ps1 -CoreDir <core>` | both x86 images built, zero warnings; release 228509 bytes, qemu 230237 bytes |
| `scripts/check-imports.ps1 -Flavour release` and qemu | 13 binaries each within existing lists, zero violations, including both EHCI images |
| `scripts/check-settings.ps1` | 194 settings pass; 2 not-arrived names and 31 data-name sites retained |
| `python scripts/check-irql.py` | 33 files, 1202 functions, zero tag/lock gaps |
| `python scripts/gather-fragments.py check` | 33 fragments across 11 lists, all gather |
| Text | 1592 files, ASCII and CRLF |
| xHCI surfaces, four flavours | 51 host and 67 core objects each; release 395 names, qemu 486, zero unlisted |

For surface inspection the amd64 builds were repeated with
FORCENATIVEOBJECT=1: both passed, release 643072 bytes and qemu 1214464
bytes, warnings 0/12. The final imports checks read those images. Objects
were partitioned by the staged source's exact bytes against core sources;
the allow set is the declared contract functions, RdcuCoreXhci, and the
unchanged part-entry list. All four surface self-tests passed.

DEVIATION: `check-state.py --part-list <core>/scripts/rules/xhci-part-state.txt`
finds existing Hc.IoSpaceLength at rdcu_hcd_msg4.c:320 absent from the part
list: 33 files, 6347 accesses, 1403 distinct pairs, one outside the part.
Both that source and the core list are unchanged from the bases. No part
rows were removed or unrelated additions made. Core object identity also
has the contract-version deviation documented in the paired record.

Temporary-directory access and ordinary BUILD stderr required the launch
workarounds recorded in the paired core record. The first host run's lone
failure was its old source-string check of the unchecked OsInit call;
the final full rebuild checks the failure return. E2 remains for the next
pair. No amd64 EHCI build or Windows object identity is claimed. External
pinned-host builds and final guest readings remain with the lane.
