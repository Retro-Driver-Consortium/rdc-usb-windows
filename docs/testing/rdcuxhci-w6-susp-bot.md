# rdcuxhci.sys's step W6 for selective suspend and the Bulk-Only machine: `rdcu_hcd_susp.c`, `rdcu_hcd_bot.c`, `rdcu_hcd_ustor.c` (design record 0060)

Host-only; not visible in a guest: no line of code changed, so no image differs, and a guest cannot show a list.

## What step W6 asks of these files

Each feature's file reaches rdc-usb-core through the contract (`rdcuhost.h`) and the xHCI part alone (`rdcuxhc.h` and its lists: (a) the names the core asks of a host for a feature, `src/xhci/xhci_adapt_off.c`; (b) the core's functions such a host calls, `scripts/rules/xhci-part-entries.txt`; (c) the fields it reads or writes, `scripts/rules/xhci-part-state.txt`), its names and fields unchanged (questions 1403 and 1404), the surface and state checks holding it. The lists read here are rdc-usb-core's at the commit `src/wdm/core.commit` pins, `693e4f34`, made before the cutover from this repository's `4091cf34`.

## What was found

| File | Core functions it names (a source search, below) | Of them in `rdcuhost.h` | In list (b) | In neither | Distinct fields of the core's records it reaches (`check-state.py`) | Not in list (c), or written where the list says read |
|---|---|---|---|---|---|---|
| `rdcu_hcd_susp.c` | 73 | 0 | 72 | 1: `HcdIoDeferred` | 131 (core 93, device 26, pipe 12) | 27, each reached through a part of the core's state (below) |
| `rdcu_hcd_bot.c` | 31 | 0 | 29 | 2: `HcdTolNow`, `HcdDrainPending` | 49 (core 12, device 28, pipe 9) | 0 |
| `rdcu_hcd_ustor.c` | 1 | 0 | 1 | 0 | 0 | 0 |

**The functions.** The three names in neither list are interim names (`scripts/rules/xhci-host-names.txt` in rdc-usb-core) that this driver defined until the cutover and that the adapter defines since (`docs/testing/rdcuxhci-w3.md`, "Deleted"; `rdcuxhci-w4.md`, "Deleted"); list (b) was made while this driver defined them, so it does not hold them. Question 1601 decides them: the names kept and the files unchanged, the three asked of rdc-usb-core as rows of list (b) at its next making from the cutover's build. Two of the three are named by other files of this step: `HcdTolNow` by `rdcu_hcd_inj.c`, `rdcu_hcd_msg4.c` and `rdcu_hcd_retry.c`, and `HcdDrainPending` by `rdcu_hcd_inj.c`.

**The fields.** The 27 of `rdcu_hcd_susp.c` are found only since the inventory follows a pointer to a record the core holds by value (`check-state.py`'s part roots), which the inventory list (c) was made from did not: a root port's and a hub's words read through a port's or a hub's pointer (`core Ports.Hub`, `Ports.Hub.Index`, `Ports.Number`, `Ports.PortId`, `Ports.Link`, `Ports.ConnectGen`, `Hubs.Device`, `Hubs.Device.Ep0Stuck`, each read only), and selective suspend's two tables of functions that the core decides on, filled by this driver from its PDOs (`hcdSuspRead`, lines 332-350; `hcdSuspIdleBatchLocked`, 1208-1211) and read back after the decision (2282-2317): 15 fields of `SuspFuncs` (written; `ArmNow`, `CompleteD0`, `CompleteDx`, `ToD0` and `WokeHold` read too) and 4 of `SuspIdle` (written). Question 1602 decides them: the fields and the code unchanged, the rows asked of rdc-usb-core at the list's next making from the inventory with its part roots. Every other field the three files reach is a row of list (c) with the access it allows (a field the list marks `r` is not written).

`rdcu_hcd_ustor.c` (the storage helper's dispatch) reaches no field of the core's; its one call of the core is the qemu flavour's `XhciDbgValue` (list (b)) through `XHCI_DBG_VALUE` (line 159), which is nothing in release.

So the step changes no line of the three files: what they reach of the core is within the part once lists (b) and (c) hold the rows of questions 1601 and 1602.

## How it was read

- The fields: `python -I scripts/check-state.py --part-list <rdc-usb-core 693e4f34's scripts/rules/xhci-part-state.txt> --file rdcu_hcd_susp.c` (1 file, 609 accesses, 473 read and 136 write, 151 distinct (kind, field), 27 outside the part, exit 1), and the same with `--file rdcu_hcd_bot.c --file rdcu_hcd_ustor.c` (2 files, 162 accesses, 143 read and 19 write, 51 distinct, 0 outside the part, exit 0); the self-test 139 access cases, 20 list cases, 6 part list cases and a header case, ok. The per-kind counts of the table are from `--accesses` over the three files, the kind controller (this driver's own `HCD_CONTROLLER`, not the part's) left out: 20 of `rdcu_hcd_susp.c`'s 151 pairs and 2 of `rdcu_hcd_bot.c`'s 51.
- The functions: a source search, not the object reading of `check-surface.py`, which needs the build's objects (a lane builds no image; the batch's build reads it). Each file's identifiers, with comments and literals blanked and the macros of `src/wdm`'s, `src/include`'s and `src/xhci`'s headers expanded, met against the external names defined by the objects of the core's files `src/wdm/sources` links (`xhci_*.c` but the off unit, `rdcukept.c`, `rdcufront.c`, `usblogw.c`), as rdc-usb-core's own build at `f14f61e8` (the tree `693e4f34` merges) made them for the Windows 2000 DDK, with the functions those files' sources define with external linkage added (a name that build's flavour did not define, as the qemu flavour's `XhciDbgValue`): 1334 names. A name in that set is a function of the core's the file names; each was held to `rdcuhost.h`'s identifiers and to list (b). It errs towards more names, never fewer, but for a name a macro reaches only through a header outside those folders.

## Not run

`check-surface.py` on the objects (the batch's build); the build; the host suites (no code changed); any guest (host-only, nothing to read in a guest). The IRQL and lock tags of the three files are step W9's.
