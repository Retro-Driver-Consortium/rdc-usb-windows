# 0139 - Windows NT family: controller registers above the kernel's reach are mapped at another address

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Changed: the drivers check the mapping before they use it and fail the start (design record 0271, section 3.1). Host tests only; no guest or machine with such a controller has been read. 0.2.3.0 and earlier have the fault.

## What was observed

`MmMapIoSpace` on an NT kernel does not refuse a physical address its page tables cannot hold. It drops the upper bits and maps another address. Read in QEMU guests by the message library's project (its design record 04, section 3) with a probe driver, not with a controller of this package; the last column is what `MmGetPhysicalAddress` gave for the mapping:

| Kernel | Mapped as asked | Mapped elsewhere |
|---|---|---|
| XP SP3, PAE | up to 3FFFFFFFFFh (256 GB) | 4001100000h at 0001100000h; 6001100000h at 2001100000h |
| XP x64 SP2, Server 2003 x64 SP1 | up to FFFFFFFFFFh (1 TB) | 10001100000h at 0001100000h; 16001100000h at 6001100000h |

`MmMapIoSpace` refused none of them. Of two pages across the limit the first was right and the last was not. 32-bit Windows without PAE has no bits above 4 GB to keep.

## Why it matters

Newer firmware places the 64-bit BARs of USB controllers that high ("Above 4G Decoding"). A driver that takes the mapping writes another device's registers, or memory, instead of its controller's.

## Where the drivers had it

| Driver | Mapping | State |
|---|---|---|
| `rdcuxhci.sys` | the register window, any 64-bit BAR | had the fault on NT, x86 and x64; checked now |
| `rdcucm.sys` | the host interface's BAR0, any 64-bit BAR | the same; checked now |
| `rdcuehci.sys` | the register window | a raw address above 4 GB was already refused on every system; a translated one alone was not on NT, which no known PC gives; checked now |
| `rdcuxhci.sys` | the MSI-X table and 64-bit ACPI table addresses, by the message library | the library's own: not checked up to its version 1.1.1, checked from 1.1.2 |
| `rdcucm.sys` | 64-bit ACPI table addresses, by the message library (it asks for MSI alone, so no MSI-X table is mapped) | the same |
| `rdcuhlpr.sys`, `RDCUPFW.SYS`, the networking miniports | none | map no registers |

The drivers' own mappings from 32-bit addresses (RCBA, ACPI tables, ECAM pages) cannot reach above 4 GB.

## What is not proven

- No guest here has a controller above 4 GB on a kernel that cannot reach it, so the refused start, its Code 10 and its log lines have been seen in host tests alone.
- That `MmGetPhysicalAddress` answers for a mapping as it did in those three guests is assumed on the other versions. If it did not, a controller above 4 GB that works today would be refused; one below 4 GB is never asked about.
- The limit of the other versions was not measured. The drivers hold no number.

## Left open

The USB Tree shows no detail line for this refusal by `rdcuehci.sys`: its text for step 7, detail 8 is for `rdcuxhci.sys` alone. The record holds the step, the detail and the address.

On Windows 98 and ME `rdcucm.sys` maps BAR0 with no check of a high address, as before; `rdcuxhci.sys` and `rdcuehci.sys` refuse one there (design record 0271, section 3). Whether VMM truncates it is unknown.
