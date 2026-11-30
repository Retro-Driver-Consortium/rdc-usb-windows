# The contract's services of the engine move's pair 6

This records what was run and read for the Windows half of rdc-usb-core's record 0050, section 5, pair 6 ("the contract's names"). It covers the services `rdcuhost.h` at 0.11 asks of a host and that this bus driver did not define before: `RdcuSvcWakeWork`, `RdcuSvcMemAlloc` and `RdcuSvcMemFree`, the five presentation upcalls, `RdcuSvcSerialHold` and `RdcuSvcSerialUnhold`, and the port reset's three upcalls. The core's half of the pair renames its calls from the interim names to these. That half is not part of this branch: until it lands, nothing in the image calls the new definitions. Every reading here is host-only and not visible in a guest. Nothing was read in a guest or on a real machine.

## The commits

| Piece | This repository (branch `wt/xmovep6-w`, from `dev` at `d5e85405`) | rdc-usb-core |
|---|---|---|
| The pin | `17cc0b67`: `src/wdm/core.commit` pins `3bf6ecb` | `wt/xmovep6` at `3bf6ecb` (`rdcuhost.h` at 0.11) |
| The services, their suite and this record | `0e8021f7`; the readings of the second build host added after it | `3bf6ecb` |
| The review's fixes: the wake in any context, the IRQL statements, the altered copies' table | `9e6441d2` | `3bf6ecb` |
| The pin moved to rdc-usb-core's `dev` | the commit after `9e6441d2`, with these readings | `16f81a9`, `dev` with `wt/xmovep6` at `3bf6ecb` merged; nothing under its `src/` or `scripts/arrival/` changed since `3bf6ecb` |

## What was added

All the services are in one file of this repository's own, `src/wdm/rdcu_hcd_csvc.c` (question 1122). The image builds it from a line of `src/wdm/sources` that the line rule of `rdcu_hcd_svc.c` in `scripts/arrival-wdm/permitted-differences.json` now adds. Each service rests on the host function that the core's moved code calls by its interim name today (record 0050, section 4). So until the core's half removes the interim names, both names answer alike. Where the contract's form differs from the interim one, the adapter makes the difference here and nowhere else.

### The work entry woken

`RdcuSvcWakeWork(host)` serves any context, as the contract says (question 1123):

- **At `DISPATCH_LEVEL` or below**, it calls `HcdThreadWake` (`rdcu_hcd_ctl.c`), which sets the controller's work event.
- **Above `DISPATCH_LEVEL`**, where a kernel event may not be set, it calls `HcdThreadWakeRaised`, new in `rdcu_hcd_ctl.c`. That function sets an owed word, `WakeOwed` (new in `HCD_CONTROLLER`, `rdcu_hcd.h`), then queues the ISR's DPC through the DPC's own admission (`hcdQueueDrain`, whose calls are the ones `hcdIsr` makes at DIRQL).
- **The DPC**, `hcdIsrDpc`, exchanges the word to 0 first and sets the event when it was set. A wake asked while the DPC is already queued is seen by that run. One asked after its exchange queues it again.
- **After the stop.** Once the DPC is closed, nothing is queued; the stop has then ended the thread. The DPC's count keeps the extension until it has run.

These changes to `rdcu_hcd_ctl.c` and `rdcu_hcd.h` are arrival regions with their reasons, below. As first written, this service was limited to `<= DISPATCH_LEVEL`, as `RdcuSvcKick` is. An independent review found that this narrows the contract. The callers in the core at `3bf6ecb` are all at deferred context or below, under the interim seam's statement in `xhci_devev.h`, "any up to deferred". The raised path is held only by the host suite's model and by the build; no caller reaches it today.

### Memory

- **`RdcuSvcMemAlloc(size)`.** It allocates from the host's pool, `HcdPoolAlloc` (`rdcu_hcd_pool.c`), and zeroes the block byte by byte. The pool does not zero, and the contract promises zeroed memory. A size that does not fit the pool's 32-bit count is answered `RDCU_NULL`, and the pool is not asked; this can happen only on amd64.
- **`RdcuSvcMemFree(p)`.** It calls `HcdPoolFree`, which passes over `RDCU_NULL`.

### The presentation upcalls

| Upcall | Rests on | What the adapter makes of the answer |
|---|---|---|
| `RdcuSvcDevPresent` | `HcdDevicePdoCreate` | Any success is `RDCU_OK`; any failure is `RDCU_E_FAILED` (question 1124) |
| `RdcuSvcDevAbsent` | `HcdDevicePdoGone` | The ticket is the PDO group's serial, 0 when nothing is left to wait for |
| `RdcuSvcDevAbsentDone` | `HcdDevicePdoExists` | The inverse of its answer for the same ticket, as record 0050, section 5, pair 6 says; ticket 0 is done |
| `RdcuSvcDevRefunction` | `HcdDevicePdoRepresentFunctions` | `RDCU_OK`; the count it answers is not read, as the interim caller does not read it (question 1126) |
| `RdcuSvcDevDormantAll` | `HcdDevicePdoDormantAll` | None |

### The serial hold

`RdcuSvcSerialHold(host, dev)` calls `HcdSerialHold`, which takes the serial lock and leaves it held. The adapter answers `RDCU_TRUE` for any non-zero answer. `RdcuSvcSerialUnhold(host)` releases the lock through `HcdSerialUnhold`. The contract's pair carries no saved word, so the IRQL the acquire found is kept in one static word beside the lock (question 1127). The lock is one for every controller of this driver (`hcdSerialLock`, `rdcu_hcd_pdo.c`). The word is written after the acquire and read before the release, by the holder alone. A hold and its unhold together are `HcdSerialUnique`.

### The port reset's upcalls

`RdcuSvcDevResetBegin` and `RdcuSvcDevResetEnd` do nothing, and `RdcuSvcDevResetRestore` answers `RDCU_OK` (question 1125). Only `RdcuDevReset` of kind `RDCU_RESET_PORT` calls them, and this host never calls it: its port resets are a PDO's `IOCTL_INTERNAL_USB_RESET_PORT`, queued by `rdcu_hcd_cfg.c` and served by the core's `hcdCfgResetPort`. Nor does this host open a pipe or select an alternate through the device layer. Record 0057, section 7 lists these upcalls as not defined by this host at step 4d. They are defined now so that the image links when a core calls them.

## The suite: `test_csvc`

`tests/host/test_csvc.c` builds `rdcu_hcd_csvc.c` with `RDCU_CSVC_HOST` against the model `tests/host/test_csvc.h`: the kit's types at the kit's widths, and the host functions as recording fakes. It holds the following:

- the wake: its controller passed, the event set directly at `PASSIVE_LEVEL` and `DISPATCH_LEVEL`, and the wake owed to the DPC at IRQL 3 and 28 with no event set (the model's `KeGetCurrentIrql`);
- memory: zeroed to the byte asked and not past it, at 0, 1, 16 and 64 bytes; the pool's failure; `0xFFFFFFFF` bytes asked as they are; on a 64-bit build, 2^32 and 2^32 + 16 refused with the pool not asked; and the free;
- the serial hold:
  - each answer, a non-zero one included;
  - the lock held after the hold and released by the unhold;
  - each unhold given back the IRQL of its own hold, at `PASSIVE_LEVEL`, `APC_LEVEL` and `DISPATCH_LEVEL`;
  - five holds balanced by five unholds, the lock never taken twice;
- the presentation's status for three failures and two successes;
- the ticket of the withdrawal;
- `RdcuSvcDevAbsentDone` against `HcdDevicePdoExists` for the same ticket, each polarity, another group's ticket and ticket 0;
- the refunction's answer with none and with three made;
- the dormant keeping;
- the reset's three upcalls calling no host function.

| Run | At `0e8021f7` (the wake at `<= DISPATCH_LEVEL` only) | After the review's fixes (the wake in any context) |
|---|---|---|
| GCC (WSL), `-std=c89 -pedantic -Wall -Wextra -Werror`, `-m32` | 45 checks, 0 failures, exit 0 | 48 checks, 0 failures, exit 0 |
| GCC (WSL), the same, `-m64` | 47 checks, 0 failures, exit 0 | 50 checks, 0 failures, exit 0 |
| `tests\run-host-tests.ps1 -Rebuild`, with MSVC 6.0 (x86, `/Za`) and WDK 7.1's amd64 compiler, on the second build host | `test_csvc` 45 checks and `test_csvc-amd64` 47 checks, 0 failures; all 60 legs reported 0 failures, exit 0 | see "After the review's fixes", below |

The first GCC runs were read from the terminal and their output was not kept. Those after the fixes were kept as logs with this branch's working notes, untracked.

### Altered copies

After the review's fixes there are 26 altered copies of `rdcu_hcd_csvc.c`. Each was built with GCC at both widths and run against the suite, and each fails it (exit 1). The failure counts are given as 32-bit, then 64-bit:

| Altered copy | Failures |
|---|---|
| The direct wake removed | 5, 5 |
| The raised path never taken | 2, 2 |
| The raised path taken at `DISPATCH_LEVEL` too | 3, 3 |
| The raised path also setting the event directly | 2, 2 |
| The raised path removed | 2, 2 |
| The zeroing removed | 3, 3 |
| The zeroing starting one byte late | 3, 3 |
| The zeroing running one byte over | 4, 4 |
| The 32-bit check removed | 0, 2: fails on the 64-bit build alone, where it can apply |
| The free removed | 2, 2 |
| The saved IRQL not stored | 2, 2 |
| The serial answer inverted | 3, 3 |
| The serial answer taken as 1 only | 1, 1 |
| The unhold removed | 7, 7 |
| The unhold releasing to `PASSIVE_LEVEL` | 2, 2 |
| The presentation's success taken as 0 only | 1, 1 |
| The presentation's status passed raw | 4, 4 |
| A presentation failure answered `RDCU_E_NOMEM` | 3, 3 |
| The ticket answered 0 | 3, 3 |
| The absent-done answer not inverted | 5, 5 |
| Ticket 0 not done | 1, 1 |
| The refunction answering its count | 1, 1 |
| The refunction not calling | 2, 2 |
| The dormant keeping not calling | 1, 1 |
| The restore answering `RDCU_E_FAILED` | 1, 1 |
| Begin waking the thread | 1, 1 |

The 22 copies other than the four raised-wake variants were also run at `0e8021f7`, each failing it, before those four were written.

## The checks

| Check | Result |
|---|---|
| `arrival.py check` against rdc-usb-core `3bf6ecb`, at `17cc0b67` | 162 files, 495 regions in 58 files, 128 line rules, 0 differences |
| The same, with `src/wdm/sources`'s added line | Every comparison passes, the line rule included. The one failure is `src/wdm/ARRIVAL.tsv`'s row of `src/wdm/sources`, whose SHA-256 is now stale (see below) |
| `scripts\check-arrival-sha.ps1` at `0e8021f7` | exit 1, on that row alone |
| `scripts\check-text.ps1` and `scripts\check-lists.ps1` at `0e8021f7` | exit 0 each |
| `scripts\build-wdm.ps1` against rdc-usb-core `3bf6ecb`, x86 and amd64, release and qemu, at `0e8021f7` and at `17cc0b67` | Every flavour built, exit 0. The compiler builds `rdcu_hcd_csvc.c` in every flavour (101 files compiled where 100 were on x86; 103 where 102 were on amd64). The warning line counts of `rdcuxhci.sys` are unchanged at 291, 293, 0 and 8 |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` at `0e8021f7` | exit 0 each: no import added |

## The images

| Image `rdcuxhci.sys` | At `17cc0b67` | At `0e8021f7` |
|---|---|---|
| x86 release | 514,461 | 514,429 |
| x86 qemu | 610,749 | 610,781 |
| amd64 release | 567,808 | 567,808 |
| amd64 qemu | 1,110,528 | 1,110,528 |

Nothing in the image calls the new functions of `rdcu_hcd_csvc.c` yet. Whether the linker keeps them was not read from a map, and neither was the cause of the x86 images' 32 bytes either way. The amd64 images stay the same size even after the review's fixes, which add code to `hcdIsrDpc` (below). So these sizes say nothing about which functions the image holds.

**The stale rows.** `src/wdm/ARRIVAL.tsv`'s row of `src/wdm/sources` is stale because of the one added line, `rdcu_hcd_csvc.c`. That line is covered by the line rule of `rdcu_hcd_svc.c` in `permitted-differences.json`. After the review's fixes, the rows of `src/wdm/rdcu_hcd_ctl.c` and `src/wdm/rdcu_hcd.h` are stale too, because of the wake's code there, which the regions below cover. `scripts/refresh-arrival-sha.ps1` was not run on this branch, so the rows are to be refreshed when the branch is merged.

## After the review's fixes

The wake's raised path adds four arrival regions to `permitted-differences.json`:

- `hcd.h`: an insertion at line 1735, `WakeOwed`;
- `hcd.h`: an insertion at line 3232, `HcdThreadWakeRaised`'s declaration;
- `hcd_ctl.c` 3638: the existing region extended, the DPC's owed wake before its closed test;
- `hcd_ctl.c` 4300: the existing insertion extended, `HcdThreadWakeRaised` after `RdcuSvcKick`.

`hcdQueueDrain`'s IRQL statement changed in its comment alone.

| Check | Result |
|---|---|
| `arrival.py check` against rdc-usb-core `3bf6ecb` | 162 files, 497 regions in 58 files, 128 line rules. Every comparison passes. The three failures are the stale rows above |
| `arrival.py --self-test` | 0 failures |
| `tests\run-host-tests.ps1 -Rebuild` at `9e6441d2`, MSVC 6.0 and WDK 7.1, on the second build host | `test_csvc` 48 checks and `test_csvc-amd64` 50 checks, 0 failures; all 60 legs reported 0 failures, exit 0 |
| `scripts\build-wdm.ps1` against rdc-usb-core `3bf6ecb`, the four flavours, at `9e6441d2` | Every flavour built, exit 0. The warning line counts of `rdcuxhci.sys` are unchanged at 291, 293, 0 and 8. Sizes: x86 release 514,493, x86 qemu 610,813, amd64 release 567,808, amd64 qemu 1,110,528 |
| `scripts\check-imports.ps1`, both flavours; `check-text.ps1`; `check-lists.ps1`, at `9e6441d2` | exit 0 each: no import added |
| `scripts\check-arrival-sha.ps1` at `9e6441d2` | exit 1, on the three stale rows alone |
| `arrival.py check` and `--self-test` against rdc-usb-core `16f81a9`, the pin moved | 497 regions; every comparison passes, the three stale rows the only failures; self-test 0 failures |
| At `849e272b` against rdc-usb-core `16f81a9`, on the second build host: `tests\run-host-tests.ps1 -Rebuild`; `scripts\build-wdm.ps1`, the four flavours; `check-imports.ps1`, both flavours; `check-text.ps1`; `check-lists.ps1`; `check-arrival-sha.ps1` | `test_csvc` 48 and `test_csvc-amd64` 50 checks, 0 failures, all 60 legs 0 failures, exit 0. Every flavour built, exit 0, with warning line counts 291, 293, 0 and 8 and the sizes of `9e6441d2`. Imports, text and lists exit 0. The manifest check exit 1, on the three stale rows alone |

## The core's half: its record 0061, section 12

rdc-usb-core's record 0061 planned that record's pair 6 again (its section 12, questions 1294 and 1295 there). Its branch `wt/pair6b` makes the xHCI core call `RdcuSvcWakeWork`, `RdcuSvcMemAlloc`, `RdcuSvcMemFree` (through the core's own `XhciMemFree`, which passes over NULL), `RdcuSvcSerialHold` and `RdcuSvcSerialUnhold` under their own names in every file of its `src/xhci`; the five presentation upcalls stay its interim calls until that record's step 5. This branch, `wt/pair6w` (`dev` with `wt/xadapt3w` at `3d637ae8` merged, `643bca37`), is the pair's other commit. Host-only; not visible in a guest.

**What changed here.** `src/wdm/core.commit` pins rdc-usb-core `a69b9cb`, the core's half. The device's handle the core gives is its host part, which the core lays out right after the record (`dev->Host`; `HCD_DEVICE_HOST_OF` in `rdcu_hcd.h`), not the record (that record's question 1267). `rdcu_hcd_csvc.c`'s `RdcuSvcSerialHold`, `RdcuSvcDevPresent`, `RdcuSvcDevAbsent` and `RdcuSvcDevRefunction` cast the handle straight to `PHCD_USB_DEVICE`, which is right only for a handle that is the record; each now takes the record one before it, `rdcuCsvcDevice` (question 1372). `test_csvc` gives each the handle as the core does, one past the model's record, and its checks that each host function was given the record itself are unchanged.

**What the image calls now.** The core's calls of the work wake, the memory and the serial hold reach these definitions, each resting on the function the core called before: `RdcuSvcWakeWork` on `HcdThreadWake` (or `HcdThreadWakeRaised` above `DISPATCH_LEVEL`), `RdcuSvcMemAlloc` on `HcdPoolAlloc` with the block zeroed, `RdcuSvcMemFree` on `HcdPoolFree`, the serial pair on `HcdSerialHold` and `HcdSerialUnhold` with the saved IRQL kept beside the serial lock (question 1127). This driver's own interim definitions stay, for its own callers.

| Check | Result |
|---|---|
| `python scripts/arrival-wdm/arrival.py check --core <rdc-usb-core at a69b9cb>` | 162 files, 584070 code tokens compared, 564 permitted regions in 70 files, 133 line rules, 0 differences; the moves into rdc-usb-core 15 sources, 3 moved whole, 227 ranges moved; 13 field moves, 2 record moves |
| `tests\run-host-tests.ps1 -CoreDir <rdc-usb-core at a69b9cb> -Rebuild`, MSVC 6.0 and WDK 7.1's amd64 compiler, on the build host | 68 legs reported OK, 0 failures; `test_csvc` 76 checks and `test_csvc-amd64` 79 checks, 0 failures |
| `test_csvc` with gcc on the build host's Linux layer (`-m32`) | 76 checks, 0 failures |
| Altered copies of `rdcu_hcd_csvc.c`, gcc (`-m32`) | 5, each failing the suite: the record taken as the handle itself (8 failures); the serial hold's, the presentation's, the absence's and the refunction's cast kept (2 failures each) |
| `scripts\build-wdm.ps1 -CoreDir <rdc-usb-core at a69b9cb>`, x86 and amd64, release and qemu, on the build host | Every flavour built, exit 0; `rdcuxhci.sys` warning line counts 291, 293, 0 and 8, as before; sizes x86 release 525,933, x86 qemu 622,445, amd64 release 578,048, amd64 qemu 1,129,984 |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | exit 0 each: 12 binaries within their lists |
| `python scripts/compare-sections.py compare`, the images of `643bca37` (rdc-usb-core `d937c44`, the earlier pin) against this branch's, both built by `build-wdm.ps1` in the same folder | 22 images compared, 4 differing: `rdcuxhci.sys` in the four flavours; `rdcucm.sys`, `rdcunet.sys`, `rdcunet6.sys`, `rdcuhlpr.sys`, `rdcupfw.sys` and the mark programs the same under the masks |
| `scripts\check-text.ps1`, `check-lists.ps1`, `check-arrival-sha.ps1` | exit 0 each (315 manifest rows) |

The images' differences are not only this pair's: between the two pins rdc-usb-core's `dev` also moved (its batch 16 and record 0061's step 4, the adapter's device layer, which this driver does not build). rdc-usb-core's own object comparison over its pair alone is in its `docs/testing/xhci-adapt-steps.md`, "Record 0050's pair 6".

**Not run.** No guest: each call reaches the host function it reached before ("host-only; not visible in a guest"); the readings stay with the final round on the release candidates.
