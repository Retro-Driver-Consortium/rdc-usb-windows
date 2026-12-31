# 0138 - Windows 98 SE: a USB 2.0 stick reads slowly on a USB 3 controller

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open. Cause on the reporter's PC not known; no figure was given. Nothing changed.

## What was reported

GitHub issue 13, release 0.2.3.0, an HP EliteBook 8460p with Windows 98 SE. A USB 2.0 flash drive is shown as removable and reads very slowly. A hard disk behind a USB 3 to SATA bridge is shown as fixed and is fast. The report asks whether removable drives are read synchronously.

The USB Tree report shows the stick (`8640:800F`, high speed) on the USB 3 controller, an NEC uPD720200 at PCI `1033:0194`, which is polled: `IntrDelivery` 2.

## Removable or fixed makes no difference

Windows 98 SE in QEMU, the same stick on the xHCI controller, once as a removable and once as a fixed drive. A test program read four files of 24 MB. The host was busy, so only the comparison counts, not the rates.

| Read | Removable | Fixed |
| --- | --- | --- |
| 64 KB, cached | 4176 KB/s | 2853 KB/s |
| 4 KB, cached | 360 KB/s | 330 KB/s |
| 64 KB, not cached | 5143 KB/s | 4585 KB/s |
| 4 KB, not cached | 384 KB/s | 393 KB/s |

The commands on the wire were the same size in both cases, and as large as the program asked for: 64 KB for 64 KB, 4 KB for 4 KB. In these reads Windows did not read ahead, on either drive. A program that reads in small pieces is therefore slow on both.

## Compared with NUSB

Windows 98 SE with NUSB 3.3's storage driver, the same stick on the same emulated controller, sent commands of the same sizes. The two were read in different guests at different times, both with the host less busy; the RDC controller driver was polled in the RDC reading.

| Read | RDC | NUSB 3.3 |
| --- | --- | --- |
| 4 KB, cached | 1218 KB/s | 1159 KB/s |
| 64 KB, not cached | 18478 KB/s | 16438 KB/s |
| 4 KB, not cached | 1477 KB/s | 1494 KB/s |

Windows ME with its own driver also sent the same sizes in its first run.

## What depends on the port

| 98 SE, removable stick, 64 KB not cached | Rate |
| --- | --- |
| xHCI, interrupt | 5143 KB/s |
| xHCI, polled | 7672 KB/s; 18478 KB/s with the host less busy |
| EHCI, interrupt | 2947 KB/s |
| EHCI, polled | 1057 KB/s |

A polled EHCI controller is slow ([issue 0095](0095-w98se-ehci-bulk-only-throughput.md)). The stick was on the xHCI controller when the report was made.

## The poll on the reporter's PC

The driver asks for a poll every 1 ms while transfers run. Windows 98 SE keeps its own clock, so the poll can come later. The report's counters give the real interval: `TmrObsReleasedCount` 5003, `TmrObsReleasedSumMs` 21325, which is 4.3 ms on average. In QEMU it was 2.1 ms.

A storage command is three transfers: command, data, status. If each waits for a full poll, that is about 13 ms a command. By calculation, not measured: about 4 MB/s for 64 KB commands and about 0.3 MB/s for 4 KB commands. This limit is the same for a hard disk on that controller, which the report calls fast. So it explains the stick alone only if the two were read in pieces of different size, or if the stick itself is slow.

## Not looked at

- A uPD720200, and the stick itself.
- Why the interrupt line is not used on this PC.

## Questions for the reporter

1. How long does copying one large file (100 MB or more) take from the stick, and from the hard disk, both on the same USB 3 port?
2. How long does the same copy from the stick take on one of the USB 2.0 ports, and on another PC?
3. Which program showed the slow reading, and what rate did it show?
