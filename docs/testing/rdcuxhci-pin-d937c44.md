# rdcuxhci.sys on rdc-usb-core d937c44: the contract at 0.13

Branch `wt/xadapt3w` moves `src/wdm/core.commit` from rdc-usb-core `687bc2f` to `d937c44`, the commit of rdc-usb-core's branch `wt/xadapt3` that builds the first part of its design record 0061's step 3 and closes that record's gap T1: `src/include/rdcuhost.h` at 0.13, with a fourth lock of the contract, the timer lock (`RdcuSvcTimerLock`, `RdcuSvcTimerUnlock`), innermost and created before `RdcuCtlCreate`, which the xHCI core's table of logical timers takes on a host of the contract through the core's adapter (`src/xhci/xhci_adapt.c`); and `RdcuCtlClose` deferred or work context, any before. The two commits are one pair, reviewed together (that record, section 7). Host-only; not visible in a guest.

## What this bus driver takes

- **Nothing to define.** This driver links no unit of the adapter (`src/wdm/sources` names the core's units one by one, and `xhci_adapt.c` is not among them) and none of its code calls the two new services, so it defines neither; its own timer table lock stays the interim seam's `HcdTimerLock` and `HcdTimerUnlock` over its own spin lock (`rdcu_hcd_svc.c`). It recompiles for the new minor, as `rdcuhost.h` asks of a host, and calls no `RdcuCtlClose`, whose context the minor narrows.
- **What else moves with the pin**, under the folders `scripts/build-wdm.ps1` checks the core against (`src/xhci`, `src/include`, the kept transfers' helper, `src/usb4`): the core's record 0061, step 2 in `src/xhci/xhci_xferio.c` and `xhci_ctl.c` (a transfer's own `Pages` or `DevAddr`, which this driver's transfers never name, and the abort's wait counting a held record as settled, a fix of this driver's `ABORT_PIPE` and the waits through `hcdWaitCancelledOne` after an unproven halt; rdc-usb-core's `docs/testing/xhci-adapt-steps.md`, step 2, "What rdc-usb-windows takes from this step"); the contract at 0.12 (rdc-usb-core's record 0059: `rdcutbt.h`'s hot plug part and the optional `RdcuSvcPciWriteAt`, with `src/usb4/tbt_pcihp.c` and `rdcupcihp.c`, which no `sources` of this repository names); and the files of the core's `dev` merged between the two commits.

## What was run

On the build host, single readings:

- `python scripts/arrival-wdm/arrival.py check --core <rdc-usb-core at d937c44> --source-repo <xHCI98 at 044021d>`: 162 files, 584070 code tokens compared, 564 permitted regions in 70 files, 133 line rules, 0 differences; the moves into rdc-usb-core 15 sources, 3 moved whole, 227 ranges moved; 13 field moves, 2 record moves.
- `python scripts/arrival-wdm/arrival.py --self-test`: 0 failures.
- `scripts/check-text.ps1` and `scripts/check-lists.ps1`.

## Not run

The build of `rdcuxhci.sys` at the new pin with the four kits, and the object comparison of the images before and after the move: these are the batch's whole build. No guest: nothing a guest can show changes with the minor, and the readings of step 2's shared fix are left to the final round on the release candidates (rdc-usb-core's record 0061, section 8).
