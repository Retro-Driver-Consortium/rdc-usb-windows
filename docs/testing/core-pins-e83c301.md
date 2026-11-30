# The core pins of src/wdm and src/wdm/ehci moved to rdc-usb-core e83c301

Both pins, `src/wdm/core.commit` (`31421af`, pair 6's core half; `executor-move-pair6-services.md`) and `src/wdm/ehci/core.commit` (`d3a3a82`; `core-pins-d3a3a82.md`), now name rdc-usb-core `e83c301f1f6c9d9a67bf50791630c83a7eea4b4f`, the merge of the core's batch 21. Both older commits are ancestors of it. Between `d3a3a82` and it the core merged its batches 18 to 21: the contract from 0.15 to 0.18 (`rdcuhost.h`; its records 0063, the isochronous slice, 0064 and 0065), the isochronous slice on the UHCI, OHCI and EHCI cores (`hcuhci.c`, `hcohci.c`, `hcehci.c`, with `src/common/usbiso.c` and `rdcuiso.c`) and on the xHCI core (its step 2x), and the xHCI core's lap guard, `src/xhci/xhci_frameax.c`. Host-only; not visible in a guest.

## What the two drivers take

- **`rdcuxhci.sys`, the packets' lengths** (rdc-usb-core's question 1374; question 1500). The xHCI core reads each isochronous packet's `Length`, the owner's, and no longer writes it (`hcdIsoPackets`, `src/xhci/xhci_xferio.c`). The fill, `hcdXferOfRequest` in `src/wdm/rdcu_hcd_io.c`, wrote each `Length` 0; it now writes `XhciPipeIsoLength` over the URB's packet table with the request's length: up to the next packet's offset, the last up to the buffer's length, the lengths the core's admission derived before. `hcdIsochRequest` (`rdcu_hcd_urb.c`) holds that table to `XhciPipeIsoCheck` first, the rule `XhciPipeIsoLength` asks for. Without the change every packet would be sent with no bytes.
- **`rdcuxhci.sys`, the lap guard** (rdc-usb-core's question 1373). `xhci_init.c`'s `XhciFrameRead` and `XhciFrameSample` call `XhciFrameaxAdvance`, so `src/wdm/sources` lists `xhci_frameax.c` after `xhci_init.c`, a line rule of the wdm arrival (the lane's fragment of `scripts/arrival-wdm/permitted-differences.json`). The unit calls nothing; the import lists are unchanged. The clock it reads is `RdcuSvcClockMs`, which this driver defines already (`rdcu_hcd_svc.c`).
- **`rdcuehci.sys`**: `src/wdm/ehci/sources` links `usbiso.c` and `rdcuiso.c` of the core's `src/common`, which its device layer (`rdcudev.c`, `UsbIsoInfo`) and the three cores (`UsbIsoFrameNow`, `RdcuIsoPlace`) call at `e83c301`. Its own code changes nothing: its URB layer already fills each packet's `Length` from the offsets (`usbdi.c`), and rdc-usb-core's record 0065, section 9, says this driver needs nothing new of 0.18.
- **What else moves with the pin, unchanged here**: the contract's 0.16 to 0.18 entries (`RdcuCtlFrame`, `RdcuPipeIsoInfo`, `RdcuXferCancelOne`, `RDCU_PRESENT_DEFERRED`, `rdcuxhc.h`), which neither driver calls yet; `rdcuxhci.sys` links no unit of the core's adapter, so `xhci_adapt*.c` do not reach it, and record 0065's steps for it come with its own record 0060. `XHCI_CORE` gains `FrameClockMs` at its end. The core's `src/usb4` gains `cm_status.*`, `cm_statb.h`, `cm_oscs.*` and `rdcutbv.*`, no C source or header file name of which matches one in `src/wdm/cm`; their pair change is left to a lane of its own (question 1501).

## What was run

On this build host, single readings, `--core` a detached checkout of `e83c301`, at the branch's head before this record:

| Check | Result |
|---|---|
| `scripts/arrival-wdm/arrival.py check`, `--source-repo` xHCI98 at `044021d` | 162 files, 584179 code tokens compared, 567 permitted regions in 70 files, 135 line rules, 0 differences |
| the same with `--plan net-xhci98.json` | 21 files, 22405 code tokens, 2 permitted regions, 135 line rules, 0 differences |
| `scripts/arrival-wdm/arrival.py --self-test` | 0 failures |
| `scripts/arrival-nt/arrival.py check`, `--plan ehci-usbnt.json` and the default plan | 1 file, 22803 code tokens, 130 permitted regions, 0 differences; 16 files, 34881 code tokens, 335 permitted regions, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 115 files, 952578 code tokens, 1506 permitted regions, 3 line rules, 0 differences; guard table 0 differences |
| `scripts/check-arrival-sha.ps1`, `scripts/check-lists.ps1` | 315 rows, each its file's; 36 ticked tasks, the fragments gather |
| `test_isofill` built with GCC as a 32-bit C89 program | 81 checks, 0 failures |
| altered copies, eight | each fails `test_isofill` (below) |

On the second build host, from a clone of the branch at `17723594` (this record's code; nothing after it but documents) and rdc-usb-core at `e83c301`, the kits of `docs/build-and-test.md`:

| Step | Result |
|---|---|
| `scripts/build-wdm.ps1`, both architectures, both flavours | exit 0: `rdcuxhci.sys` x86 release 527,581 bytes, x86 qemu 624,749, amd64 release 579,584, amd64 qemu 1,133,056; with it `rdcuhlpr.sys`, `rdcucm.sys`, `rdcunet.sys`, `rdcunet6.sys`, `rdcupfw.sys` and the mark service |
| `scripts/build-ehci.ps1`, both flavours | exit 0: `rdcuehci.sys` release 196,365 bytes, qemu 197,997, 0 warning lines |
| `scripts/check-imports.ps1` | 13 binaries within their lists |
| `tests/run-host-tests.ps1 -Rebuild`, MSVC 6.0 and WDK 7.1 | exit 0, 75 suites each 0 failures; `test_isofill` 81 checks |
| the same two builds at `dev` (`44d5efe6`, the pins `31421af` and `d3a3a82`) | exit 0; each image's warning count the same as at the new pin (x86 release 291, x86 qemu 293, amd64 release 0, amd64 qemu 8) |

The images' sizes at the new pin against `dev`: `rdcuxhci.sys` x86 release 527,581 against 527,229, x86 qemu 624,749 against 624,365, amd64 qemu 1,133,056 against 1,132,544, amd64 release 579,584 both (its bytes differ); `rdcuehci.sys` release 196,365 against 193,869, qemu 197,997 against 195,501. The growth is inferred to be the lap guard and the fill in `rdcuxhci.sys` and the two isochronous units and the cores' slices in `rdcuehci.sys`; no object comparison was made.

A first build on the second host, before the fix in this branch, failed `rdcuxhci.sys` amd64 release: WDK 7.1 refused the transfer's `RDCU_SIZE` length passed as a `ULONG` (C4242 as an error, `rdcu_hcd_io.c`). The fill gives the request's `ULONG` length since, the one the dispatch checked the table against.

## The altered copies

Each a copy of `rdcu_hcd_io.c`, or of the core's `xhci_pipe.c` in the suite's stage, with one fault, run through `test_isofill` with GCC; the unaltered tree passes (81 checks, 0 failures):

| Copy | Fault | Failures |
|---|---|---|
| a1 | each `Length` written 0, as before | 3 |
| a2 | the packet count the list's room, not the URB's | 2 |
| a3 | packet i given packet i + 1's length | 2 |
| a4 | the client's `Length` passed as the buffer's | 2 |
| a5 | a second write of 0 after the fill | 4 |
| a6 | the fill's line taken out | 3 |
| p1 | the last packet one byte short | 15 |
| p2 | every length one byte long | 38 |

## Not run here

No guest. What the change does is seen only by an isochronous transfer on each driver, owed to the final round on the release candidates:

- `rdcuxhci.sys`: an isochronous stream (a USB audio device, or QEMU's `usb-audio`, which plays through isochronous OUT) on XP and on 10, packets sent with their bytes; the frame number across a long idle (the lap guard).
- `rdcuehci.sys`: the same through an EHCI controller with a full-speed device behind its companion, and a high-speed isochronous device; a URB of more packets than a core takes (`EISO_DESC`, 128, on the EHCI core) is now refused by the core.
- Both: a smoke of install and use on one system each, as for every pin move.
