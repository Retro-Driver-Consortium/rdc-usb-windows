# Windows Me starts counted for issue 0112

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

Emulator readings for [issue 0112](../issues/0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md) and [issue 0021](../issues/0021-me-kernel32-fault-at-start-with-ehci.md): cold starts of Windows Me 4.90.3000, each on a new overlay of one prepared image, read for the blue text screen "Error: 0E".

## Rig

- QEMU from the USB4 model build (`usb4-emu`), TCG, `-machine pc -cpu pentium3 -m 256`, one virtual processor, on the third guest machine under its usual shared load.
- 150 s a start; every 10 s a screen dump, and a text-mode screen read for "0E".
- Through QEMU's gdb stub, a breakpoint where the VMM's page-fault handler gives up on a fault it cannot resolve (`VMM.VXD` object 1, offset `0x10012`, linear `C0011012`): every such fault is logged with CR2, the page directory and table entries then, and the client frame. A second breakpoint after the copy in the VMM routine that copies a cache block through a remapped window without a TLB invalidation (object 1, offset `0xCAFB`; the routine the patcher9x project names `FlushMappedCacheBlock`) compares the copy with its source.
- Arms: **U**, the disk of a USB4 networking pair guest after its install and settle starts (`xdpepoch-mectl-old-2`, guest a: the RDC package with `rdcucm.sys` and `rdcunet.sys`), on the USB4 model with the peer port plugged but no peer; **H**, the stock base on the same USB4 model, no RDC driver; **N**, the stock base on a plain PC.

## Counts

| Arm | Starts | Blue screens | Starts with an unresolved page fault | Window copies (starts with any) | Copies that differ from the source |
|---|---|---|---|---|---|
| U | 100 | 0 | 15 | 336 (38) | 0 |
| H | 50 | 0 | 0 | 1304 (13) | 0 |
| N | 50 | 0 | 0 | 225 (25) | 0 |

Every start reached the desktop. Thirteen of U's fifteen starts with unresolved faults show ring 0 faults on a kernel stack's guard page (`C16xxFFC`), which Windows then handles. Two (U starts 6 and 10, about 12 s after power-on) show ring 0 code at `C02A3B93` writing a new thread's user stack at `0050FEDC` and `0050FFB8` while the current context had no page table for that region; both starts went on to the desktop. `0050FFB8` is the stack address the platform drivers' reading recorded at the `BFF62170` fault, the first stack frame of a new Win32 thread.

## What this says

- With the package installed and settled, 0 blue screens in 100 later starts (95 % upper bound about 3 %). The pair rig's faults all came in the starts right after the install (`s3`, `sw2`, `sw3`), while Windows installed the new devices; those starts are not covered here.
- The cache-block copy without an invalidation ran 1865 times with no wrong copy, so these readings give no support to that defect as the cause on this rig.
- Without any RDC driver: 0 in 100 starts here, and xHCI98's earlier counts on this emulator found the same screens with nothing of its own installed (1 to 3 %). The fault is not shown to need an RDC driver.

## Still to read

- The starts right after the install, repeated from one image taken after the installer's start: the condition in which the pair rig met the fault.
