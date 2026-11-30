# The xHCI transfer layer's split: slice 1, the record's request read from its transfer

What was run and read for rdc-usb-core's design record 0047, slice 1, on this host: the pipe engine's cancel marks (rdc-usb-core's `xhci_xferio.c`, `hcdCancelAllOne` and `HcdIoPipeMarkAll`) read the record's `Client`, the contract's transfer this host sets exactly while a record holds a request, in place of asking this host through `HcdXferHasRequest`, which goes. No guest was read: by the invariant below the test is the same, and the record's question 257 (here question 353) has no reading for this slice. Nothing here was read on a real machine. The plan is rdc-usb-core's record 0047; the executor note's section 15 says what it changes here.

## The commits

| Step | rdc-usb-core (branch `wt/move-4b`, from `48c434c`) | This repository (branch `wt/move-4b`, from `12357c4`) |
|---|---|---|
| The plan | `34b9c1e` (record 0047) | `4131ff7` (the note's section 15, questions 350 to 353) |
| Slice 1 | `6c2a80b` | `08cb869`, then this record |

`src/wdm/core.commit` pins `6c2a80b`. Before it, it pinned `90f20c1`, whose `candidate/xhci98` and `src/include/rdcuhost.h` are those of rdc-usb-core's `48c434c` (between them only `src/include/usbnt.h` changed, which this driver does not build).

## What changed

- **rdc-usb-core.** The two tests `x->State != HCD_XFER_FREE && HcdXferHasRequest(x)` read `x->State != HCD_XFER_FREE && x->Client != NULL`; `HcdXferHasRequest` is gone from `xhci_xferio.h`. Its map (`hcd-ranges.json`): the edits of `hcd_io.c` lines 2495 and 2558 take the new text and reason, the header's text and reason lose the call.
- **Here.** `HcdXferHasRequest` is gone from `rdcu_hcd_io.c` (its region keeps the 1 ms wait, `HcdIoWaitTick`, alone). The invariant is said at `HCD_XFER_HOST.Xfer` (`rdcu_hcd.h`): `Client` and `Irp` are set together and cleared together. They are, unchanged: `hcdTakeRecord` sets `Irp` to the claiming IRP and `Client` to the host part's transfer in one hold of the controller lock, its callers passing an IRP that is never NULL (`HcdIoSubmit`'s and `hcdWaitingStart`'s, the second after `hcdWaitingTake` answered one); `hcdRecordRelease` sets `Irp` to the next waiting IRP or NULL and `Client` to the transfer or NULL by the same test; `HcdIoPipeInitCount` makes every record free with `Client` NULL, its host part zeroed with the pipe or the device record at their allocation (`rdcu_hcd_cfg.c`, `rdcu_hcd_enum.c`); nothing else writes either. A record that serves no request (EP0's for the thread's own transfers, the hub's and Bulk-Only's own) never has `Client` set; the register-free check's two probe records are no pipe's, so no cancel walks them.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (175 files, 59 permitted regions), `apply_renames.py --check-map`, `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 differences, 0 failures |
| `find_citations.py` over `xhci_xferio.c` and `xhci_xferio.h` | 0 citations |
| rdc-usb-core: every candidate `xhci_*.c` compiled alone at `/W3 /WX /Za` with no kit header, MSVC 6.0: as a host unit with and without `XHCI_SUSP`, and with the test build's and debug build's defines (`XHCI_FLAVOUR_QEMU`, `DBG=1`, `XHCI_DBG_LIVE`, `XHCI_DBG_E9`) | 54 files, no warning, no error |
| rdc-usb-core's candidate host suites (`run-host-tests.cmd`, MSVC 6.0 and WDK 7.1's amd64 compiler) | "Host tests PASSED", 2,338 checks, 0 failures |
| rdc-usb-core `scripts/test-usb.ps1 -Rebuild` (MSVC 6.0 and Open Watcom 2): forty host tests with `test_xhci_xfermark`, and the seventeen suites of `candidate/xhci98/test` | every one exit 0 on both compilers; `test_xhci_xfermark` 0 failures and 0 build warnings on both |
| `test_xhci_xfermark`'s mutants of the moved test, built with both compilers: the request's test dropped at both sites; dropped in `hcdCancelAllOne` alone; in `HcdIoPipeMarkAll` alone; the claim's test dropped (a free record with a transfer left set); the request's test inverted | each caught: 24, 11, 13, 4 and 54 failures, the same on both compilers |
| rdc-usb-core's text check | pass, 535 files |
| This repository's `arrival.py check --core` at the pin, and `--self-test` | 0 differences (389 regions); 0 failures |
| The four images, `scripts\build-wdm.ps1 -CoreDir` with the core's worktree at the pin | built; warning lines as before (295, 297, 0, 8) |
| Each image's imports, `scripts\check-imports.ps1 -Report`, against the four images built from `12357c4` with rdc-usb-core at `90f20c1` | the same, each import of each image, release and qemu |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass: 3 binaries within their lists, each flavour |
| The text and settings checks (`check-text.ps1`, `check-settings.ps1 -CoreDir`) | pass, 730 files; pass, 130 settings |
| This repository's host suites (`tests\run-host-tests.ps1`) | 31 suites, 0 failures |

## The images

| Image | Before (`12357c4`, core `90f20c1`) | After |
|---|---|---|
| x86 release | 510,210 | 510,125 |
| x86 qemu | 606,356 | 606,303 |
| amd64 release | 564,736 | 564,736 |
| amd64 qemu | 1,100,800 | 1,100,800 |

The helper `rdcuhlpr.sys` is unchanged (13,696 and 13,952 bytes). The x86 images are smaller by the function gone and its two calls, each now a load and a compare; the amd64 images are the same size, their sections' alignment absorbing the change.

## Brought up to date with dev

Both branches were merged with their dev: rdc-usb-core's at `825f8e0` (merge `216afa7`; the conflicts the roadmap's open questions, kept in number order, and `scripts/README.md`'s host-test line, which keeps this branch's count and dev's line on the time limit), this repository's at `abcb03c` (the roadmap's open questions, in number order). dev changed nothing of rdc-usb-core's `candidate/xhci98`, `src/include/rdcuhost.h` or its maps since this branch's base (only `src/include/usbnt.h`, which this driver does not build), so `src/wdm/core.commit` pins the merge `216afa7`, whose built files are those of `6c2a80b`, and the images were built again with this repository's dev in them.

| Check | Result |
|---|---|
| rdc-usb-core at `216afa7`: `strip_compare.py`, `apply_renames.py --check-map`, `ranges.py check` on `hcd-ranges.json` | 0 differences, 0 failures |
| rdc-usb-core `scripts/test-usb.ps1 -Rebuild` (MSVC 6.0 and Open Watcom 2) | 57 programs on each compiler, every one exit 0, `test_xhci_xfermark` among them; the text check passes |
| This repository's `arrival.py check --core` at the pin, and `--self-test` | 0 differences (414 regions, dev's included); 0 failures |
| The four images and the helper | built; warning lines 295, 297, 0, 8; x86 release 511,997, x86 qemu 608,239, amd64 release 566,784, amd64 qemu 1,103,872 bytes (dev's DMA ledger in them) |
| The import check of both flavours; the text and settings checks; the host suites | pass; pass; 33 suites, 0 failures |
