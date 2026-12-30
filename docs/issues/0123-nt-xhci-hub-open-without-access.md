# 0123 - Windows NT 3.1 to 4.0: the xHCI root hub refuses an open that asks for no access

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** The USB Tree works around it. The driver is unchanged and open.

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

## Open

`rdcuxhci.sys` could complete CREATE, CLOSE and CLEANUP on its root hub and hub PDOs (an external hub's by the code only) as `rdcuehci.sys` does. Earlier Trees and other programs would then open the hub too. It changes what other systems see, so it needs readings there.
