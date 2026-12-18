# 0105 - AMD Matisse xHCI refused at the port map: more than four protocol groups

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open. The start-failure record diagnosed the refusal. The core fix and extended start-failure record are on the amd149c branches. The controllers' capability lists were read under Linux and are replayed in the host tests. A reading on the reported machine is owed.

## What was seen

Reports from one Windows 7 SP1 x64 machine (ASRock X570M Pro4, Ryzen 9 5950X, BIOS P3.90), the machine of issue 0083. It has three AMD Matisse xHCI controllers (1022:149C), all xHCI 1.10 with HCCPARAMS1 0278FFE5h: two in the X570 chipset (SUBSYS 14861022 and 148C1022, 10 root ports each: 6 USB 2.0, 4 USB 3) and the processor's own (SUBSYS FFFF1849, 8 root ports: 4 USB 2.0, 4 USB 3), which carries the keyboard and mouse. Microsoft's Windows 8 `USBXHCI` 6.2.9200 backport runs all three. Linux 6.14 starts all three, with no quirk of its own for 1022:149C (quirks 0x10, the flag Linux gives every controller newer than xHCI 0.96).

- **Earlier reports.** Setup 0.1.2.0 stopped on Welcome (issue 0083), so `rdcuxhci.sys` was never installed. xHCI98 3.6.0.0, installed instead, failed with Code 10 on both chipset controllers. That driver keeps no start-failure record and wrote no log, and the USB Tree took no dump, so its failing step is not known. The processor's controller stayed on `USBXHCI`.
- **This report (0.1.8.0).** Setup, with the USB 3 box ticked, staged `rdcuxhci.inf` and left `USBXHCI` on all three controllers, as designed for Windows' own driver on Windows 7. The user then gave the processor's controller (PCI 0F:00.3) this package's driver by hand in Device Manager and restarted, and after that powered the machine off and on. The driver loaded and the controller showed Code 10. The USB Tree's start-failure record: the controller's initialisation failed, status 0xC0000182, initialisation step 6, code 5; memory FC900000, 1 MB; one message-signalled interrupt, vector 96.

## Cause

The record's step is rdc-usb-core's `XHCI_INIT_STEP_PORT_MAP` (6), the preflight walk of the extended capability list, and its code is `XHCI_CAPS_TOO_MANY_PROTOCOLS` (5). That code has one source: `xhciRecordProtocol` in `src/xhci/xhci_caps.c` refused a fifth "USB " Supported Protocol capability with ports, because `XHCI_MAX_PROTOCOLS` was 4. This controller describes its 8 ports in five such capabilities, none overlapping (see the layouts below). The xHCI specification allows several capabilities for one major revision. Linux reads every capability without a limit.

The preflight writes nothing to the controller, so whatever state Windows' own driver left it in (power state, interrupt programming, run state, BIOS or OS ownership) does not reach this step: the capability list is read-only, and a controller not answering its registers is refused earlier, at step 4. A second report, taken right after a full power-off and start with this package's driver still on the controller, shows the same record (step 6, code 5), so the state the earlier driver left is not the cause. That report's driver snapshot, like the first, has no dump: the driver is not loaded after a failed start.

### The controllers' capabilities, as read

Linux's `/sys/kernel/debug/usb/xhci/<device>/reg-ext-protocol:*` files from the same machine show five Supported Protocol capabilities on each of the three controllers, consecutive in the chain:

| Controller | USB 2.0 capability | USB 3.1 capabilities | Speed IDs of each USB 3.1 port |
|---|---|---|---|
| 07:00.1 (SUBSYS 14861022) | ports 1-6 (PORTINFO 00180601h) | four, one port each: 7, 8, 9, 10 (PORTINFO 2000010xh) | 4: 5 Gb/s (00050134h); 5: 10 Gb/s SuperSpeedPlus (000A4135h) |
| 07:00.3 (SUBSYS 148C1022) | ports 1-6 (00180601h) | four, one port each: 7, 8, 9, 10 (1000010xh) | 4: 5 Gb/s (00050134h) |
| 0F:00.3 (SUBSYS FFFF1849) | ports 1-4 (00180401h) | four, one port each: 5, 6, 7, 8 (1000010xh) | 4: 5 Gb/s (00050134h) |

Each is refused by the 0.1.8.0 parser at the fifth capability with code 5, which the host tests replay. All three controllers have the same layout shape, so `rdcuxhci.sys` 0.1.8.0 would refuse the chipset controllers in the same way.

xHCI98 has the same limit at the same step. It may explain the earlier Code 10 on the chipset controllers, which are the same device; with no record from that driver this is not proven.

## What changed

The core's port map follows record 0111 in rdc-usb-core. It keeps up to
sixteen protocol records and counts and logs later groups with usable
ranges as skipped, leaving their ports unmanaged. The count limit never
refuses a start. For USB-named capabilities the parser is at least as
tolerant as USBWIN 1.3's capability handling, subject to readable chain
fields, a bounded walk and at least one managed port. It clamps ranges
to the controller's ports and keeps an earlier group's claim on shared
ports. A later group keeps its first contiguous run of unclaimed ports.

Companion pairing is best effort. Adjacent ranges of one major revision
form a span even when their minor revisions differ, and each port keeps
its own revision, speed information and slot type. A USB 3 span pairs
in port order with the tail of the smallest USB 2 span with enough free
ports (the first in list order on ties). For example, USB 2 ranges 1-4 and 5-8 form one span, so USB 3
ports 9-12 pair with 5-8. If the span cannot fit as a whole, its groups
are tried individually in list order. A group that still cannot fit
uses the tail of the first USB 2 span with the most free ports, and
repeats with its remaining ports. Ports stay unpaired where capacity
runs out, where an overlap cut part of a kept group, or where no
companion is available. With exactly one USB 2 span and one USB 3
group, the original rule still leaves the whole USB 3 group unpaired
when it is larger than the USB 2 span.

On the three controllers above, all five capabilities are kept, none
skipped or cut. The four USB 3.1 ports form one span and pair with the
tail of the USB 2.0 ports: on 07:00.1 and 07:00.3, ports 7-10 with
3-6 (ports 1-2 are USB 2.0 only); on 0F:00.3, ports 5-8 with 1-4. The
host tests replay the three layouts with these results.

The core keeps the raw USB revision, port range, advertised PSIC,
slot type where read, and parser outcome for the first sixteen
USB-named capabilities whose name and range read, with the total,
skipped and trimmed counts (core record 0111). A Windows
start-failure record carries that evidence when the core's
initialization failed at a port-map parse or later. The USB Tree
report shows the reported ranges and their outcomes. For an xHCI
start that the core's own initialization refused it can also show
the identity registers and step observations the core read, and the
time it asked to wait in the failing step (core record 0112 and
Windows record 0261, section 7). It cannot for a start refused
before that initialization begins: a register window too short,
HCSPARAMS2 unreadable, or memory not supplied.

## Related start refusals

A read-only audit of every start refusal, made after this report, found four more refusals that decline a controller Linux or Windows starts. The maintainers chose to tolerate them: a scratchpad count above 64 (rdc-usb-core record 0113), Bus Master Enable clear at start on Windows 95, 98 SE, ME and NT 3.1 to 4.0 (core record 0113 and [record 0271](../design/0271-host-controller-start-refusals.md)), an interrupt line that cannot be connected in automatic mode on every Windows, and `rdcuehci.sys` reporting a working controller when its core failed (record 0271). None of them is this report's cause.

## Owed

- A reading of a test build on the reported machine: the processor's controller started with its 8 ports, keyboard and mouse working, and then the chipset controllers.
