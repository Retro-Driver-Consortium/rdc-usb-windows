# 0140 - USB 3 driver: blue screen 0xD1 when a program reads a device's descriptor

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Fixed in 0.2.4.0. Every release from 0.1.1.0 to 0.2.3.0 has it. Seen on Windows 10 x64 only, in emulators; the source is the same for every supported Windows.

## What was seen

Windows 10 x64, QEMU, a hub and a keyboard on the xHCI controller, the second start after Setup had replaced xHCI98 3.6.0.0: Windows restarted by itself after about 70 seconds. One of 43 such starts with 0.2.3.0. The kernel dump: stop 0x000000D1, a read at DISPATCH_LEVEL, in `rdcuxhci.sys`:

`HcdDoorService` > `hcdDoorServeOne` > `hcdDoorReadDescriptor`, interrupted by `hcdIsrDpc` > `XhciXferDonePass` > `xhciAdaptBotEnd` > `RdcuSvcXbufMap`

None of 46 starts of the first 0.2.4.0 package failed, but one run of the row `x98-10x64-late` with it restarted in the same start. It left no dump, so whether it was this fault is not known.

## Cause

`HcdIoUxOfClient` (`src/wdm/rdcu_hcd_io.c`) tells whether a transfer is a Windows request's own. It read the signature of a URB's transfer, 264 bytes into the object that the transfer's `Context` names. The hub interface's descriptor read has a smaller object there (`HCD_DOOR_READ`), so the read went past its end. Normally the memory behind it is mapped and nothing happens. When the object ends with its page and the next page is not mapped, Windows stops.

It takes a program that asks a hub of this driver for a device's descriptor, as RDC USB Tree does. Which program asked in the start above is not known.

## Fix

The transfer's completion routine is asked first. Only a transfer that completes in `hcdUxDone` has the larger object.

| 10 x64 with Driver Verifier's special pool for `rdcuxhci.sys` | Starts | Stopped with 0xD1 |
|---|---:|---:|
| 0.2.3.0 | 3 | 3 |
| the first 0.2.4.0 package, not released | 3 | 3 |
| the fix, a test-signed build | 24 | 0 |
| the fix, the signed download | 24 | 0 |

With the fix and the special pool on, a Bulk-Only stick and a UAS disk were written, read back and compared equal, with the USB Tree open. The driver's record of the stick, read from the guest's memory, was valid, the 13 status bytes of its last transfers with it (2 GB of memory; with 4 GB see below). `tests/host/test_xhci_work.c` asks the function with an object that ends before a page without access; with the old line it stops with an access fault on x86 and x64.

No second place with the pattern was found in the drivers or the core.

## Found beside it, not changed

- With 4 GB of memory the driver loses its record of a Bulk-Only stick at the first command, with and without the fix. With 2 GB it does not. The record decides whether the stick is kept across standby; reading and writing are not affected. The reason is not established.
- With `RdcUsbDmaStaging` on (off by default) the descriptor read ends with an error, by reading the source.
