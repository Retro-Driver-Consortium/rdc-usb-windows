# 0106 - Windows 95 USB4 networking: the NHI loses its IRQ, and the mailbox is not found

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open. The changes are in [design record 0275](../design/0275-rdcupfw-windows-95-line-pass-and-mailbox.md). Guest readings are owed (task 25.13-R).

## What was seen

These are emulator readings from the rdc-winwdm USB4 networking rig on Windows 95 OSR2 under QEMU, with `WINWDM.386` of rdc-winwdm v1.5, this package's `RDCUPFW.VXD` and `rdcucm.sys`, and native-client mode (`RdcUsbCmNet` `2`). No real machine was read.

- With `RdcUsbPfwNhiLine` `1`, the value Setup writes, `RDCUPFW.VXD` wrote `FFh` into the NHI's Interrupt Line. The configuration manager gave the NHI no IRQ, and `rdcucm.sys` got no interrupt resource.
- With `RdcUsbPfwNhiLine` `0`, the line stayed `0Bh`. The configuration manager gave IRQ 11, `WINWDM.386` passed it raw and translated, and `rdcucm.sys` logged `cm.irq.resource=00011001`.
- `rdcucm.sys` logged `cm.net.mbox.none=00000000`. The NHI thread publishes the network table and asks for BusRelations only after it finds the mailbox, so the network adapter was never listed.

## Cause

- **The line.** The pass is xHCI98's fix for a 98 SE board whose firmware put the NHI and its port on an IRQ an ISA device held, with steering disabled. There, neither function's interrupt was used. On Windows 95 the configuration manager routes the firmware's line, and `rdcucm.sys` under `WINWDM.386` uses the IRQ it gets. `FFh` takes that IRQ away.
- **The mailbox.** This cause is not yet confirmed by a reading. `cm.net.mbox.none` is logged for a missing device block, a device block with no reference data, and a header that does not match, so the trace cannot tell them apart. One hypothesis is that the VMM loader writes the device block's `DDB_Reference_Data` from the real-mode initialization's result. `RDCUPFW.VXD` has no real-mode initialization, so the loader may write `0` over the mailbox address (record 0275, section 1.3); that is not confirmed. A layout mismatch is unlikely: the two sides are checked against each other at build time, and both are 464 bytes.

## Systems affected

Windows 95 only. On 98 SE and ME the line pass is wanted, and nothing looks up the mailbox, because Setup writes `RdcUsbCmNet` `1` there.

## Read on the code of 0.2.3.0

One emulator run on Windows 95 OSR2 with rdc-winwdm: neither cause shows. `rdcucm.sys` is given an interrupt resource (`cm.irq.resource=00011001`), its BusRelations answer lists one device, and Windows shows "New Hardware Found" for "USB4 and Thunderbolt Network (RDC)". The run then stood at Windows' own box for the computer name. That the network driver starts and passes traffic is not shown; USB4 networking on Windows 95 stays unsupported until it is.
