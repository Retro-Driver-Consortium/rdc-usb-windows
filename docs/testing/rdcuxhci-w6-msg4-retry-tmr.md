# rdcuxhci.sys's step W6 for mode 4, the retry's burst and the finer timer (design record 0060)

Host-only; not visible in a guest: no file of the driver changed, and a guest cannot show a check script.

## What step W6 asks of these files

Record 0060's step W6 (section 12) asks each feature's file to reach the core by the xHCI part alone, its names and fields unchanged (questions 1403 and 1404), held by the surface and state checks of step W1. This note is that step for four of the ten files: `rdcu_hcd_msg4.c` and `rdcu_hcd_msgnt.c` (mode 4's watchdog), `rdcu_hcd_retry.c` (the retry's burst) and `rdcu_hcd_tmr.c` (the finer timer). The part is rdc-usb-core's `src/include/rdcuxhc.h` at the pinned commit (`src/wdm/core.commit`, `693e4f34`, contract 0.21), with its list (b), `scripts/rules/xhci-part-entries.txt`, and its list (c), `scripts/rules/xhci-part-state.txt`, made from this repository's inventories before the cutover.

No line of the four files changed. Each takes from the core only names that `rdcuhost.h`, `rdcuxhc.h` or list (b) declare, but `HcdTolNow`, and reads and writes only fields that list (c) holds, but those below; under questions 1601 (a name the adapter defines that the part does not list) and 1602 (a field the state check finds only through a pointer to a part of the core), each such name and field stays as it is, its code unchanged, and is asked of rdc-usb-core as a row of its list at the list's next making. The tag gaps of these files are step W9's.

## What the checks needed

- `scripts/check-state.py` did not follow a pointer to a record the core holds by value: `PXHCI_EXTENSION ext = &hc->Core->Hc;` then `ext->PollService`, or `c = &hc->Core->Counters;` then `c->Msi86State`, were no access (its "not followed" list said so). Each of these files reaches the core through `ext`, and `rdcu_hcd_retry.c` through `PXHCI_TOL_RETRY r` as well. The check now takes thirteen such types (`PART_PLACES`: `XHCI_EXTENSION` at `Hc`, `XHCIHC_COUNTERS` at `Counters`, `XHCI_TOL_RETRY` at `Hc.Retry` and ten others, from rdc-usb-core's `xhci_core.h`, `xhci.h` and `xhci_counters.h` at the pinned commit) as core roots whose paths begin at their place, a type held at two places giving a path at each. Containers this driver's own records hold too (list entries, events, rings, TRBs, deadlines, reset records) are not taken. It also reads list (c) itself (`--part-list`, a write held to a row with `w`, a read to a row with `r`, a host part's field refused, the controller's own fields free) and reads named files alone (`--file`).
- `scripts/check-surface.py` compared an object's symbol names with the list as they stand; an x86 object decorates them (`_HcdTolNow@4`) and list (b) holds C names, so every x86 name failed. A taken name now passes when it is listed, or, taken by an x86 object (by its COFF machine), when its undecorated form is; an amd64 object's names are held as they stand.

## What was run

| Check | Result |
|---|---|
| `python -I scripts/check-state.py --self-test` | ok, 139 access cases, 20 list cases, 6 part list cases, 1 header case |
| `check-state.py`'s altered copies | 9 of 9 fail the self-test: parts not followed (9 failing cases), a part at its first place alone (1), the place dropped from the path (9), no write held to a row with `w` (1), no read held to a row with `r` (1), host parts not refused (1), the list's `r` and `w` read as `rw` (2), the controller's fields held to the list (1), a part's value type not a record type (1) |
| `python -I scripts/check-surface.py --self-test` | ok, with 10 new cases: 8 of undecorated names, and the whole check on an x86 object and on an amd64 object each taking `_XhciCtlStart` against a list of `XhciCtlStart` (x86 passes, amd64 fails) |
| `check-surface.py`'s altered copies | 9 of 9 fail the self-test: no undecoration (4), undecoration whatever the machine (2), every object read as x86 (1), no object read as x86 (1), no `__fastcall` form (1), no `__stdcall` form (1), no `__cdecl` form (2), a decoration matched as a prefix (1), any name cut at its first `@` (1) |
| `python -I scripts/check-state.py` (the inventory of `src/wdm`) | before: 31 files, 5542 accesses, 1128 distinct pairs; after: 31 files, 6117 accesses, 1355 distinct pairs |
| `scripts/build-wdm.ps1 -Arch x86` | exit 0; x86 release 546,733 bytes, x86 qemu 643,917 bytes; its objects read below, the images for nothing else |
| `scripts/check-text.ps1` | OK |

The state check on each file, `python -I scripts/check-state.py --part-list <list (c) at 693e4f34> --file <file>`, with the core's fields outside list (c) before and after the part roots (before: list (c) held by a script of the lane's over the old inventory, which saw no part's pointer):

| File | Distinct pairs, before / after | Core fields outside list (c), before / after |
|---|---|---|
| `rdcu_hcd_msg4.c` | 59 / 63 | 0 / 4 |
| `rdcu_hcd_msgnt.c` | 60 / 64 | 0 / 2 |
| `rdcu_hcd_retry.c` | 36 / 69 | 0 / 26 |
| `rdcu_hcd_tmr.c` | 32 / 41 | 0 / 8 |

Over the four files together these are 39 fields (`Hc.RecoveryRequested` is written by two of them): 33 that list (c) has no row for and 6 that it lists with too little (the file's line in brackets), each asked of rdc-usb-core's list under question 1602:

- `rdcu_hcd_msg4.c`: `Hc.Msg4NoLine` w (313), `Hc.NoOpWitnessFired` r (344); listed `r`, written: `Hc.ControllerFailed` (516), `Hc.RecoveryRequested` (517).
- `rdcu_hcd_msgnt.c`: `Hc.EventRing` r (237), `Hc.EventRing.Base` r (236).
- `rdcu_hcd_retry.c`: `Hc.PortMap.PortCount` r, `Hc.ResetControllerCalls` r, `Hc.SavedStateValid` w, `Hc.Tol.Window` r, and of `Hc.Retry`: `Armed`, `BackoffEnds`, `Burst`, `LastBurstAttempts`, `LastCause`, `LastWait`, `LatchWait`, `Leave`, `Level`, `ReleaseProved`, `SampleOff`, `State`, `StormRefused`, `Tries`, `Value` r, `ReleaseState` w, `Episodes`, `LastEpisodePort`, `ResumeFailed` rw; listed `r`, written: `Hc.HcInfoStatus` (521), `Hc.RecoveryRequested` (525); listed `w`, read: `Hc.Retry.LeaveGen` (225, 259, 265).
- `rdcu_hcd_tmr.c`: `Counters.Msi86State`, `Msi86Looks`, `Msi86Status`, `Msi86Refusal`, `Msi86HelperVersion` w (172 to 176), `Hc.PollService` r (224); listed `r`, written: `Counters.HlprMsiVerdict` (177), `Counters.HlprTimerVerdict` (178).

The surface check on each file's object, `python -I scripts/check-surface.py check --driver <the file's object alone> --core <the core's 66 objects> --allow <list>`, the list the names `rdcuhost.h` and `rdcuxhc.h` declare and list (b)'s rows at `693e4f34`, 616 names:

| File | Names taken from the core, x86 release / qemu | Not listed |
|---|---|---|
| `rdcu_hcd_msg4.c` | 13 / 13 | `HcdTolNow` |
| `rdcu_hcd_msgnt.c` | 3 / 4 | none |
| `rdcu_hcd_retry.c` | 32 / 32 | `HcdTolNow` |
| `rdcu_hcd_tmr.c` | 10 / 10 | none |

Before the undecoration, every one of the 47 names the four objects take (x86 release) failed the list. `HcdTolNow`, which the adapter defines since step W3, is question 1601's: kept, and asked of list (b). The whole image's 46 driver objects take 390 names, 7 not listed (`HcdDrainPending`, `HcdEnumSettleClock`, `HcdIoDeferred`, `HcdSvcConfigSpace`, `HcdTolNow`, `HcdTscRead`, `XhciPipeIsoLength`); the files other than these four are their own lanes'.

Not run: the amd64 objects (their names carry no decoration, the same C names), the host suites (no code changed), the arrival check (no arrived file changed), any guest.

## Open

- Step W6 is met for these four files once rdc-usb-core's lists hold the 39 state rows and `HcdTolNow`; until then each check counts them as above.
