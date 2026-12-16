# Windows 95, USB4 networking: the connection manager cannot read the host router's configuration space

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, deferred until after 0.1.8.0. Setup in 0.1.8.0 still offers Windows 95 networking. The user docs list USB4 networking on Windows 95 as a known limit because it does not work yet.

## What was observed

The emulator run `full-w95osr2-r79` used kit `c5a0bab7f`. The full, late-attach and cycle r80 legs used kit `2de78ed38`. The queue logs for the full, late-attach and cycle legs of both runs contain only `GUESTQ-PID` lines. The markers below come from the saved `read-w95r79/start3-debugcon.log` guest console trace. The r80 outcome is unverified.

Under rdc-winwdm's Windows 95 host, `rdcucm` reaches `AddDevice 00000000` and `START_DEVICE 00000000` after the `CM_NHI` extension split (`4ceedc109`) and the unnamed net PDO change (`c5a0bab7f`). The connection manager goes inert with `cm.inert=00000005` (`CM_INERT_CONFIG`, configuration space unreadable). The trace shows `cm.irq.value=00000000` and `cm.irq.resource=00000000`. The BusRelations query ends with `BusRelations c00000bb, 0 device(s)` (`STATUS_NOT_SUPPORTED`). No net PDO reaches `rdcun95.sys`, so no adapter comes up.

## Cause as far as read

`rdcucm` sends `IRP_MN_READ_CONFIG` to the NHI's PDO from `rdcu_cm_thr.c`. In rdc-winwdm's `src/kernel/vxd_pnp.c`, lines 1420-1428, the Windows 95 host accepts PCI configuration reads only for nodes marked `PciKnown`. It returns `STATUS_SUCCESS` only when `WkPciRead` returns the full requested length. Otherwise it returns `STATUS_INVALID_PARAMETER`.

The host's trace labels the `rdcucm.sys` node `not PCI`. This suggests that `PciKnown` is clear and that the host rejects the NHI's read. The trace does not record the read's return status. The missing interrupt resource fits the same gap, but its cause is unconfirmed.

## Follow-up options

1. Add a Windows 95 configuration-read path in `rdcucm`. The 9x code in `src/wdm/cm/rdcu_cm_cfgmg.c` already calls PCI.VXD's `_PCI_Read_Config` through a VMM dynalink. `CmCfgmgPciOpen` guards that route and `CmCfgmgPciRead` reads one DWORD at a time. NHI startup currently uses the PDO request.
2. Have rdc-winwdm's Windows 95 host answer `IRP_MN_READ_CONFIG` and assign an interrupt for the NHI node. This would be raised in rdc-winwdm for its maintainers to decide.

A follow-up is still to be chosen.

## Relation to other records

[Design record 0267](../design/0267-native-ndis-usb4-networking.md), section 4.3, records deferred Windows 95 enumeration in rdc-winwdm. `src/kernel/vxd_hio.c` forwards the BusRelations invalidation, and `src/kernel/vxd_pnp.c` queues enumeration for later. In the r79 trace the host issues the query and gets zero children.
