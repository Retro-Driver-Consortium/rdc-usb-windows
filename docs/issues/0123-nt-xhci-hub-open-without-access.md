# 0123 - Windows NT 3.1 to 4.0: the xHCI root hub refuses an open that asks for no access

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Closed in the source: the driver completes the open. The USB Tree keeps its second try for drivers of earlier releases.

## What was observed

The USB Tree listed no device behind a USB 3 controller and said "No device to stop." Its report had "(the hub could not be opened)" under the root hub. Behind a USB 2 controller the same devices were listed.

## Read in guests

Windows NT 4.0 and 3.51 under rdc-winwdm in QEMU, a qemu-xhci and a usb-ehci controller in the same guest, `CreateFile` on each name, one run each; read access alone on 4.0 only:

| Name | No access asked | Read | Read and write |
|---|---|---|---|
| `RDCURH1` (rdcuxhci's root hub) | error 50, not supported | opened, 8 ports | opened, 8 ports |
| `RDCUEHRH1` (rdcuehci's root hub) | opened, 6 ports | opened, 6 ports | opened, 6 ports |

The controllers' own names opened either way.

## Cause

By the code, not traced: the open that asks for no access reaches the root hub's PDO and not the top of its stack. `rdcuxhci.sys` answers `IRP_MJ_CREATE` on a PDO with `STATUS_NOT_SUPPORTED` (`hcdDispatchOther` in `src/wdm/rdcu_hcd_entry.c`). `rdcuehci.sys` completes it with the status it came with, a success (`RdcuEhciDoorCreateClose`).

## What was done

The Tree asks again with read access, then with read and write, on NT before 5.0 where the first open ended with error 50 (`tr_door_next`).

Read with the changed Tree, a stick on qemu-xhci and a second one behind a USB 1.1 hub on it, one run each on NT 3.1, 3.5, 3.51 and 4.0: both listed. With a file open on the first, `/eject` was refused with exit code 4 and this text:

> Windows refused: the USB disk is still in use, or data could not be saved to it. Close its files and check the files you copied last. Then try again.

With nothing open, `/eject` ended with exit code 0 for each, and each was gone from the list, also after it was unplugged. On NT 4.0 a user who is only in the group Users got the same list as the administrator, for a stick on each controller.

## The driver

On Windows NT 3.1 to 4.0 `rdcuxhci.sys` completes CREATE, CLOSE and CLEANUP on its root hub's PDO and on an external hub's with success, as the FDO above does (`RdcuCoexHubOpens` in `src/wdm/rdcu_coex.c`). Every other request, every PDO that is no hub's and every other system are as before.

Read on Windows NT 4.0 under rdc-winwdm 1.9 in QEMU, `CreateFile` on each name and the hub's node information twice on each handle; the root hub in two runs with each driver, the hub in one:

| Name | Access asked | 0.2.3.0 | Changed driver |
|---|---|---|---|
| `RDCURH1` (root hub) | none | error 50 | opened, 4 ports |
| `RDCURH1` | read; read and write | opened, 4 ports | opened, 4 ports |
| `RDCUHUB3` (an external hub) | none | error 50 | opened, 8 ports |
| `RDCUHUB3` | read; read and write | opened, 8 ports | opened, 8 ports |

Not read: NT 3.1, 3.5 and 3.51 with the changed driver, and an earlier USB Tree on it.
