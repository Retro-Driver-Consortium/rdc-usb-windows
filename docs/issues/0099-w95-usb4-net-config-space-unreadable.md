# Windows 95, USB4 networking: the connection manager cannot read the host router's configuration space

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open. The host side is fixed in rdc-winwdm 1.5. The remaining causes are addressed by [design record 0275](../design/0275-rdcupfw-windows-95-line-pass-and-mailbox.md) and [issue 0106](0106-w95-usb4-nhi-line-and-mailbox.md); their guest readings are owed (task 25.13-R).

## What was observed

The emulator run `full-w95osr2-r79` used kit `c5a0bab7f`. The full, late-attach and cycle r80 legs used kit `2de78ed38`. The queue logs for the full, late-attach and cycle legs of both runs contain only `GUESTQ-PID` lines. The markers below come from the saved `read-w95r79/start3-debugcon.log` guest console trace. The r80 outcome is unverified.

Under rdc-winwdm's Windows 95 host, `rdcucm` reaches `AddDevice 00000000` and `START_DEVICE 00000000` after the `CM_NHI` extension split (`4ceedc109`) and the unnamed net PDO change (`c5a0bab7f`). The connection manager goes inert with `cm.inert=00000005` (`CM_INERT_CONFIG`, configuration space unreadable). The trace shows `cm.irq.value=00000000` and `cm.irq.resource=00000000`. The BusRelations query ends with `BusRelations c00000bb, 0 device(s)` (`STATUS_NOT_SUPPORTED`). No net PDO reaches `rdcun95.sys`, so no adapter comes up.

## Cause as far as read

`rdcucm` sends `IRP_MN_READ_CONFIG` to the NHI's PDO from `rdcu_cm_thr.c`. In rdc-winwdm's `src/kernel/vxd_pnp.c`, lines 1420-1428, the Windows 95 host accepts PCI configuration reads only for nodes marked `PciKnown`. It returns `STATUS_SUCCESS` only when `WkPciRead` returns the full requested length. Otherwise it returns `STATUS_INVALID_PARAMETER`.

The host's trace labels the `rdcucm.sys` node `not PCI`. This suggests that `PciKnown` is clear and that the host rejects the NHI's read. The trace does not record the read's return status. The missing interrupt resource fits the same gap, but its cause is unconfirmed.

## Follow-up options

These were the options when the issue was opened; rdc-winwdm 1.5 and record 0275 are the follow-ups taken.

1. Add a Windows 95 configuration-read path in `rdcucm`. The 9x code in `src/wdm/cm/rdcu_cm_cfgmg.c` already calls PCI.VXD's `_PCI_Read_Config` through a VMM dynalink. `CmCfgmgPciOpen` guards that route and `CmCfgmgPciRead` reads one DWORD at a time. NHI startup currently uses the PDO request.
2. Have rdc-winwdm's Windows 95 host answer `IRP_MN_READ_CONFIG` and assign an interrupt for the NHI node. This would be raised in rdc-winwdm for its maintainers to decide.

## Relation to other records

[Design record 0267](../design/0267-native-ndis-usb4-networking.md), section 4.3, records deferred Windows 95 enumeration in rdc-winwdm. `src/kernel/vxd_hio.c` forwards the BusRelations invalidation, and `src/kernel/vxd_pnp.c` queues enumeration for later. In the r79 trace the host issues the query and gets zero children.

## rdc-winwdm 1.5: the host side fixed

rdc-winwdm's issue 0032 and design record 0174 (v1.5) give the cause of the configuration-space failure. Windows 95 names a PCI function that sits behind a PCI-to-PCI bridge by its bridge path: `PCI\VEN_8086&DEV_15BF\0000004000` holds the function's device and function byte, then each bridge's, up to the root bus, then the root bus number. It does not use `BUS_xx&DEV_xx&FUNC_xx`. rdc-winwdm 1.4 parsed only the second form, so the NHI and the router's USB 3 controller were "not PCI": `IRP_MN_READ_CONFIG` and `IRP_MN_WRITE_CONFIG`, `GetBusData`, and the start's Command register were all refused. rdc-winwdm 1.5 follows the bridges' secondary bus numbers from the root bus to the function and serves it as PCI.

Emulator readings with rdc-winwdm 1.5's `WINWDM.386` (QEMU, Windows 95 OSR2, this repository's kit and pair rig):

- `rdcucm` reads the NHI's configuration space (`cm.cfg.ids=15BF8086`, `cm.bus-master=00000001`). It reaches the ICM and does not go inert. The XDomain peer is seen on both sides.
- `rdcuxhci.sys` starts the router's USB 3 controller (`START_DEVICE 00000000`, IRQ 10). Under 1.4 it failed with `c0000182`.

Two causes remain, both in this repository:

1. **No interrupt for the NHI.** `RDCUPFW.VXD`'s line pass (`RdcUsbPfwNhiLine`, default 1) writes FFh into the NHI's Interrupt Line at `Sys_Critical_Init` (`rdcupfw line ... before 0000000b after 000000ff`). Windows 95's PCI enumerator then allocates the NHI no IRQ, and the host passes on what was allocated. With `RdcUsbPfwNhiLine` 0, the line stays 0Bh, the configuration manager allocates IRQ 11, and `rdcucm` receives it at START_DEVICE (`cm.irq.resource=00011001`).
2. **No network adapter.** With its net PDO made (`cm.net.pdo=00000001`), `rdcucm` logs `cm.net.mbox.none=00000000`: the mailbox lookup gave no usable mailbox for slot 0. That note is logged for a missing device block, a block with no reference data, and a header that does not match alike. So `rdcucm` never publishes slot 0 and never invalidates the NHI's BusRelations. The host's only BusRelations answer for the NHI stays `c00000bb, 0 device(s)` from before the PDO existed, and `net-binding` fails.

rdc-winwdm's issue 0032 reads `cm.net.mbox.none` as a mailbox that was found and refused. The note cannot show that: the code logs it when the lookup finds no device block, finds one without reference data, or finds a mailbox whose header does not match (`cmNetMboxGetBox`, `cmMboxSlot` and `cmMboxWhy` in `src/wdm/cm`). Which of the three happened needs a new trace with `cm.net.mbox.why` (record 0275); the traces read so far do not carry it.

The deferred Windows 95 enumeration of design record 0267, section 4.3, is not a cause: the host serves every BusRelations request it is given, and none came after the first.

State: the host part is fixed in rdc-winwdm 1.5. Causes 1 and 2 are addressed here, readings owed (task 25.13-R), by [design record 0275](../design/0275-rdcupfw-windows-95-line-pass-and-mailbox.md) ([issue 0106](0106-w95-usb4-nhi-line-and-mailbox.md)). `RDCUPFW.VXD` makes no line pass on Windows 95, and it writes its mailbox address into its device block at `Sys_Critical_Init`; `rdcucm` logs `cm.net.mbox.why` with the reason for a failed lookup. Their guest readings are task 25.13-R.

## Read on the code of 0.2.3.0

One emulator run on Windows 95 OSR2 with rdc-winwdm: neither cause shows. `rdcucm.sys` is given an interrupt resource (`cm.irq.resource=00011001`), its BusRelations answer lists one device, and Windows shows "New Hardware Found" for "USB4 and Thunderbolt Network (RDC)". The run then stood at Windows' own box for the computer name. That the network driver starts and passes traffic is not shown; USB4 networking on Windows 95 stays unsupported until it is.
