# rdcuxhci.sys's move onto rdc-usb-core's contract: the cutover's test record (design record 0060, step W10)

This is the record that design record 0060, section 11, asks for. It gathers what steps W3 to W9 recorded (`rdcuxhci-w3.md`, `rdcuxhci-w4.md`, `rdcuxhci-w6-susp-bot.md`, `rdcuxhci-w6-msg4-retry-tmr.md`, `rdcuxhci-w6-inj-quirk-log.md`, and the checks of `rdcuxhci-contract-checks.md`), the tag counts after step W9, and what ticks which task. Nothing of the cutover has been read in a guest: every reading below is a host reading, a build, or a check run on the build host. A step whose change a guest cannot show is host-only and says so.

The tree read: `wt/batch26` at `58fb0901` (step W9's three groups merged over `dev` at `bcc2c3a5`, which holds steps W3 to W6), rdc-usb-core at the commit `src/wdm/core.commit` pins, `693e4f347d1db446a9875eec782d8fce12b30286` (contract 0.21).

## What the cutover is

Steps W3, W4 and W5 changed the image in one merge (record 0060, section 2): the front and the adapter linked and the lifecycle on the contract's entries (W3, with its power remainder); the transfer object, its split, bounce block, cancel and the three host parts' deletion (W4); the device layer and the presentation's upcalls (W5). Step W6 brought each feature's file to the part's header alone (questions 1403, 1404, 1601, 1602), and changed one behaviour, the qemu flavour's trace on port 0xE9 (question 1605). Step W9 tagged the files the cutover and W6 changed, comments only.

## What was run, by step

| Step | Built | Host suites | Arrival check | Notes |
|---|---|---|---|---|
| W3 | every object in four flavours; the link failed only on 23 names W4 and W5 delete (`rdcuxhci-w3.md`) | 79 suites, 0 failures; `test_wsvc` 400 checks, five altered copies each caught | 160 files, 0 differences | the power path's order, the hand-back, the cancel word's raised path and the MSI-avoid keep run only in the kernel and are not exercised by any host suite |
| W4 (merged with W5 for the build) | every object in four flavours; the image's C files linked as x86 release with the Windows 2000 DDK, no unresolved or duplicate name; 77 imports, each on the allow list (`rdcuxhci-w4.md`) | 79 suites, 0 failures; `test_wsvc` 449 checks; 19 of 19 altered copies caught | 160 files, 0 differences | |
| W6 (ten files) | `scripts/build-wdm.ps1 -Arch x86` exit 0 for the checks' objects | `test_dbg_sinks` in `test_wsvc` 471 checks on gcc and MSVC 6.0; 6 of 6 altered copies caught | 0 differences | only `rdcu_hcd_log.c` and `rdcu_wsvc_pure.c` changed; the others changed no line |
| W9 | comments only | not asked | `ARRIVAL.tsv` rows refreshed | host-only; not visible in a guest |
| Batch 25's whole build (`dev` at `bcc2c3a5`) | build, host suites, both arrival checks and `check-imports` passed | | | made with steps W3 to W6 in |

The checks of step W1 (`check-state.py`, `check-surface.py`, `check-irql.py`) each have self-tests both ways; the W6 changes to the first two (part roots, undecorated x86 names) have nine altered copies each, all caught (`rdcuxhci-w6-msg4-retry-tmr.md`).

## The three checks after step W9

`python -I scripts/check-irql.py --root <tree>` (the tag check, over `src/wdm`):

| When | Functions | Without an IRQL tag | Without a lock statement | Gaps |
|---|---|---|---|---|
| Step W1's first count | 1165 | 309 | 532 | 604 |
| Step W4's branch | 1151 | 260 | 476 | 539 |
| Tree after step W9's groups a to c | 1161 | 24 | 28 | 30 |
| This tree, after step W9's group d | 1158 | 0 | 0 | 0 |

Group d tagged the functions of `rdcu_hcd_msi86.c` and the check no longer reads a preprocessor line such as `#if defined(` as a function head, so the tree is at 0 gaps. The count before group d is kept as it stood: of its 30 gaps, 28 are in `rdcu_hcd_msi86.c` (22 functions without an IRQL tag, 26 without a lock statement, not counting the false positive below: `hcdMsiNt6` to `HcdMsiFilter`, listed by `--list`), a file step W3 changed and that none of step W9's groups a to c took. The other two, `defined` in `rdcu_hcd_msi86.c` line 674 and in `rdcu_hcd_power.c` line 617, are not functions: the check reads `#if defined(...)` as a definition. Every other file is at 0.

`python -I scripts/check-state.py --root <tree> --part-list <rdc-usb-core 693e4f34's scripts/rules/xhci-part-state.txt>` (the state inventory against the part's list (c)): 31 files, 6117 accesses (4693 read, 1424 write), 1355 distinct (kind, field) pairs, 246 outside the part. The 246 are fields the check finds only now that it follows a pointer to a record the core holds by value, plus rows the list lacks or lists with too little access (for example `Counters.HlprMsiVerdict` listed `r` and written). Under question 1602 they are asked of rdc-usb-core's list at its next making; the code and names are unchanged.

`scripts/check-surface.py` on the batch's image (x86): 7 names taken from the core that the part does not list (`HcdDrainPending`, `HcdEnumSettleClock`, `HcdIoDeferred`, `HcdSvcConfigSpace`, `HcdTolNow`, `HcdTscRead`, `XhciPipeIsoLength`), asked of rdc-usb-core under question 1601. It was not run again on this tree: a lane builds no image. On the amd64 objects it could not be read then: the check stopped with "symbol table runs past the file's end"; it now reads regular and `/bigobj` amd64 objects and says so of one compiled with `/GL`, which holds no symbol table.

## What each task takes (design record 0060, section 11)

- Task 2.3: not met. The surface check is not at 0 (7 names on x86; the amd64 objects are to be read from a native build); the state check is not at 0 (246 fields); and the release round's install-and-use smoke on the minimal set has not been read in a guest (listed in `untested-release-1.md`). Not ticked.
- Task 2.11: not ticked by this move, as the record says. The transfer model, the records' split and the three host parts are gone; what is left is the features' controller logic, each listed in the xHCI part with the rdc-usb-core record that would move it.
- Task 2.10: the tag check is at 0 gaps after step W9's group d (30 before it, 28 of them real, all in `rdcu_hcd_msi86.c`). Not ticked by this record.

## What stays open

- The core's deferred function release and the request path's call gate (`rdcuxhci-w3.md`, "Open"): the core's thread service can free a device's pipes before this driver's gate closes. The fix is in rdc-usb-core on `wt/relgate` (its batch 27); this repository's side is on `wt/relgatew`, not merged.
- The 7 names and the 246 fields above are in rdc-usb-core's remade lists (`wt/partlists`, its batch 27).
- `check-surface.py` on the amd64 objects of a native build (`FORCENATIVEOBJECT=1`): one compiled with `/GL` cannot be read.
- `check-irql.py`: its handling of an apostrophe is weak; the fix is in lane `ds-irqlfix`, not yet merged.
- Question 1605: under rdc-winwdm on NT 3.1 to 4.0, `WDMHOST.SYS` takes the image's `DbgPrint` and writes it to port 0xE9, so each qemu-flavour trace line is still there twice. Recorded, left as it is.
- Step W4's open items: slow IRPs of a device kept by an unproven halt with staging off complete at the stop's end; with staging on the adapter still asks a mapped page list; the unproven stop with staging notes `stage.parked.released` twice.
- Record 0060's section 9 reading (the cutover's package against the package before it, on issue 0002's leg, at least three tries each) and the release round's smoke: not read; in `untested-release-1.md`.
- Issue 0002, the Windows 98 SE hang after an unplug during a write: open. Its diagnosis lane is still running; no conclusion is drawn here (`docs/issues/0002-*.md`).

## Not run

Any guest. `check-imports` and the whole build on this tree (the batch's). `check-surface.py` on the amd64 objects.
