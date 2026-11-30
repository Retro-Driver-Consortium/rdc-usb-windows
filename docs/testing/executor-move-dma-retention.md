# The xHCI core's DMA retention

What was run and read for rdc-usb-core's record 0034, step 5, on this host: the DMA retention, `HcdSvcDmaNotStopped`, made the core's, the host told through the contract's `RdcuSvcDmaKeep`. The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-timers.md` (steps 1 to 3).

## The commits

| Step | rdc-usb-core (branch `wt/dmakeep`, from `8090c86`) | This repository (branch `wt/dmakeep`, from `7008cbe`) |
|---|---|---|
| Step 5: the DMA retention | `572ac55` | `3666273`, this record |
| Step 5 with step 3 merged (dev, the timers in deadline order) | `d13b575`, then `90f20c1`, the pin | the merge of dev, this record |

## What changed

- **rdc-usb-core.** `HcdSvcDmaNotStopped` moved from this repository's `rdcu_hcd_svc.c` into its `candidate/xhci98/xhci_staging.c`, beside staging's admission close, taking the core's state (`XhciCoreFromExt`); its name and its callers are unchanged (the core's `XhciFailClosedDma`, this repository's `hcdContain`, the stop's test-build path and `HcdEnumService`'s unproven invalidation). It sets the core's pin (`CommonBufferPinned`), closes staging's admission and kicks its pass once, and only then tells the host through `RdcuSvcDmaKeep`, at each call: the contract has the core close its own admission before that notice. Its context is stated: deferred or work, the controller lock not held (the contract does not list `RdcuSvcDmaKeep` among the services called under that lock). Its map: `hcd_svc.c` lines 848 to 861 placed in `xhci_staging.c` with three edits.
- **Here.** `RdcuSvcDmaKeep` is defined in `rdcu_hcd_svc.c`: it sets a word of this host's own, `DmaKept` (`rdcu_hcd.h`), which `HcdDmaOpen` clears with the pin; the frees that give memory back (`hcdDmaFree`, `HcdDmaClose`) read it in place of the core's pin, so every block of the start, and the adapter, is kept for the run from the notice. The other readers of the pin (the records kept at the drain, the map quarantine, the power and suspend paths, the PDO's hold) are the transfer layer's and stay on the core's pin; the two words are set together, the pin first, so the behaviour is the one before.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (154 files; 57 regions, 50 of them adaptations), `ranges.py check` | 0 differences, 0 failures |
| `find_citations.py` over the changed core files | 0 citations |
| rdc-usb-core: every candidate `xhci_*.c` compiled alone at `/W3 /WX /Za` with no kit header, as a host unit and with the qemu flavour's defines | no warning |
| rdc-usb-core's candidate host suites (`run-host-tests.cmd`, MSVC 6.0 and WDK 7.1's amd64 compiler) | "Host tests PASSED" |
| rdc-usb-core `scripts/test-usb.ps1` (MSVC 6.0 and Open Watcom 2), with `tests/host/test_xhci_dmakeep.c`: no controller named, the first retention and its order (the pin and the closed admission in place when the host is told, the kick before the notice, the controller lock not held), a second retention (told again, no second kick), admission closed earlier by a drain | every suite exit 0; `test_xhci_dmakeep` 0 failures and 0 build warnings on both compilers; five mutants of the moved function (the notice before the close, no notice, no pin, the notice before the pin, no close) each caught (3, 8, 6, 5 and 7 failures) |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED |
| This repository's `arrival.py check` and `--self-test` | 0 differences (389 regions); 0 failures |
| The text, import and settings checks; this repository's host suites (`tests\run-host-tests.ps1`, 28) | pass; the imports as before; 0 failures |

## The images

| Image | Before (step 3) | After |
|---|---|---|
| x86 release | 510,092 | 510,109 |
| x86 qemu | 606,238 | 606,287 |
| amd64 release | 564,736 | 564,736 |
| amd64 qemu | 1,100,800 | 1,100,800 |

Warning line counts unchanged (295, 297, 0, 8).

## Brought up to date with step 3

dev took step 3 (`executor-move-timers.md`: the timers' split and the core's run in deadline order), so both branches were merged with their dev. In rdc-usb-core the conflicts were text only (record 0034's sections 6 and 7, the roadmap's task 4.6, the scripts' and the host tests' READMEs, and `scripts/test-usb.ps1`'s table, which keeps `test_xhci_dmakeep` beside dev's `test_kept` and `test_fakehost`), merged at `d13b575`; rdc-usb-core's dev then moved on (task 5.5's connection-manager suites, `test_kept` on the fake host), merged again at `90f20c1`, the scripts' README the one conflict. Here only `src/wdm/core.commit` conflicted; it pins `90f20c1`, which holds both steps. The code of both trees is the two steps together: the merge's change against dev in rdc-usb-core's `candidate/xhci98`, and here in `src/`, is step 5's change line for line, and the change against step 5 is step 3's, the pin aside; the second merge of rdc-usb-core changed no file of `candidate/xhci98` that the images build. So the guest reading above was not repeated; step 3's own reading is `executor-move-timers.md`'s.

| Check | Result |
|---|---|
| rdc-usb-core at `d13b575` and at `90f20c1`: `strip_compare.py`, `apply_renames.py --check-map`, `ranges.py check` on `hcd-ranges.json` | 0 differences, 0 failures |
| rdc-usb-core `scripts/test-usb.ps1` (MSVC 6.0 and Open Watcom 2) at `90f20c1`: thirty tests, `test_xhci_dmakeep` and `test_xhci_timers` among them, and dev's seventeen suites of `candidate/xhci98/test` | every one exit 0 on both compilers; `test_xhci_dmakeep` 0 failures and 0 build warnings; the text check passes |
| rdc-usb-core's candidate host suites (`run-host-tests.cmd`, MSVC 6.0 and WDK 7.1's amd64 compiler) | "Host tests PASSED" |
| This repository's `arrival.py check` against the pin, and `--self-test` | 0 differences (389 regions); 0 failures; `ARRIVAL.tsv` unchanged |
| The four images and the helper | built; every import as before, each in its list |
| This repository's host suites (`tests\run-host-tests.ps1`, 30 with dev's two) | 0 failures |
| `tests\test-checks.ps1` | 180 of 182 cases pass; the two that fail, the packages made from a clean fixture and a following section header with a comment, fail the same way on dev before this merge (the fixture has no EHCI image, `rdcuehci.inf` and `rdcuehci.sys` not there), not from this step |
| The text and settings checks | pass |

| Image | Step 5 | With step 3 merged |
|---|---|---|
| x86 release | 510,109 | 510,205 |
| x86 qemu | 606,287 | 606,351 |
| amd64 release | 564,736 | 564,736 |
| amd64 qemu | 1,100,800 | 1,100,800 |

Warning line counts unchanged (295, 297, 0, 8).

## The guest reading

The test build: `x86\rdcuxhci.sys` SHA-256 `a434de6f590aa006a08e004330e3c1c040b24ba7b6b677a3f40665bcb2e9344e`, 606,287 bytes; `rdcuxhci.inf` `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1`. Windows 98 SE with the method of `executor-move-transfer-path.md`, on a qcow2 overlay of its base, which was only read; a new 1 MiB file of random bytes on the medium. The reading is aimed at the path the step moves: a stop whose halt is not proven, which QEMU's controller never gives on its own, so the test build's `RdcUsbQemuStageFault` bit 0 reports the stop's quiesce not proven (with `RdcUsbDmaStaging` 1, the setting that fault is meant for). That path had not been read in this repository before, so there is no earlier reading of it to compare with; the proven stops before and after it compare with the readings of `executor-move-timers.md`. The 64 MiB copy, the injected failure and the unplug during a write were not read: the step changes none of them.

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys`; a restart asked |
| The driver loads | `RDCUXHCI.SYS` 606,287 bytes; "init complete", the No Op self-test matched; the keyboard, mouse and stick each found by the wizard (`hiddev.inf`, `usbstor.inf`, the CD for `hidclass.sys`) |
| Keyboard, mouse | token `K835208` arrived; `info mice` named the USB mouse current; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass |
| Removal, proven stop | removed with no restart asked; the release in the order of the readings before (poller, interrupt, DPC, timers, DMA, BAR); "dma.alloc: made, freed, kept, left" 2 blocks of 0x66 pages made, 2 freed, 0 kept, 0 left; "dma.ledger: after the release, live/kept" 0, 0 |
| Refresh with staging on and bit 0 | "RdcUsbDmaStaging, effective=00000001"; the self-test matched; the devices found again; 1 MiB pass; token `K499952` |
| Removal, the stop not proven | removed with no restart asked; "quiesce: halted" read, then reported not proven by the fault; the release in the same order; "dma.alloc": 0x2C blocks of 0x2A2 pages made, 9 freed (0x2C pages) before the stop's notice, while the devices were dropped, 0x23 kept (0x276 pages), 0 left; "dma.ledger: after the release, live/kept" 0, 0x276000: every block of the start that was still held kept, none freed after the notice |
| Refresh with the settings removed | "RdcUsbDmaStaging, effective=00000000"; the self-test matched; the devices found again; 1 MiB pass; token `K446726` |
| Removal and Refresh again, proven | every block freed (2 of 0x66 pages, 0 kept); Refresh: the self-test matched, 1 MiB pass, token `K952374` |
| Shut down | the shutdown's halt and suspend as before ("quiesce: halted", "SuspendController: halted") |
| Read back on the host | `W1.BIN` to `W4.BIN` equal to their source |
| Trace | 1,935 lines in the second boot over four starts (487, 562, 467 and 417 lines with each start's release or shutdown); no failure, refusal or time-out line with a counter other than zero |
| Reading | about 45 min |

**Seen, not a change of this step.** After the stop that kept its memory, the next start's "dma.ledger: at the start, live/kept" read 0, 0, not the 0x276000 kept, and that start's later removal printed the unload's line (`msg4.uninit`), which the removal that kept did not. The kept charge is in the static ledger of the image whose `DriverUnload` the keep cleared; the start after it ran in an image whose ledger began at zero, so on Windows 98 SE the ledger's cap does not count memory an earlier image kept. The keep itself is unchanged by this step (`hcdLedgerKeep`, `HcdDmaKeepImage`); this reading is the first in this repository of a stop that kept its memory.
