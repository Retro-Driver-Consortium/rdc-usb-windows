# 0125 - The F6 image's USB 3 driver runs at an interrupt every millisecond

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Changed in the driver. The reporter's next measurement tells the speed on their PC.

## What was reported

Windows XP started as BartPE, with `rdcuxhci.sys` 0.2.2.0 loaded from the F6 image on an ASMedia ASM1042: a USB 3 disk read at about 33 MB/s.

Two USB Tree reports from that PC say: the interrupt line works, nothing is polled; `RdcUsbXhciImodInterval250ns` was not read; the interval in force is 4000 x 250 ns, 1 ms. Each 64 KB of a Bulk-Only read took 1.94 ms.

## Cause

`txtsetup.oem` loads the driver without its INF, and only the INF writes the value. Without it the core takes the controller's own reset value, 4000. It is supposed that a Bulk-Only read waits for two such intervals, for its data and for its status, which agrees with the 1.94 ms.

## What was done

Where the value is absent, the driver gives the core 160 (40 us), the number every INF writes (`HCD_IMOD_ABSENT`, `src/wdm/rdcu_hcd_ctl.c`). A driver key that cannot be opened counts as absent. A value that is there is taken as before: one that is not a DWORD or four bytes of binary data, or is outside 10 to 4000, gives 4000. This holds on every system, since all of them read the value in the same place; an installed driver has it from its INF and does not change.

The report still says that the value was not read, and prints the interval in force. Only the raw copy of the driver's memory, exported at the highest log level, holds the 160 as if it had been read. With an older driver the USB Tree prints 4000 there.

The core is unchanged. `rdcuehci.sys` has no such value: its core sets the controller's interrupt threshold to one microframe (125 us) at every start.

Host suite: `test_xhci_imod`, the driver's own read and reports with the pinned core's choice.

## Read in guests

Windows XP SP3's text-mode Setup in QEMU, a qemu-xhci with a USB keyboard and a USB stick, a test build of the driver loaded with F6 from the floppy, so with no INF. The emulator logged what the driver writes to the interval register (24h of the runtime registers):

| Driver | Written at its start |
|---|---|
| this change (two runs, the register logged in one) | 000000A0, 160 |
| before the change (one run) | 00000FA0, 4000 |

In each run the USB keyboard worked and the list of partitions was reached with the stick on it. No transfer was timed.

## Open

The rate on the PC of the report with this driver. An emulated controller keeps the interval and does not act on it, so a guest cannot show the difference.
