# 0088 - Windows 95 under rdc-winwdm's WDM 6.00 option, rdcuxhci.sys stops the system at its start

**State:** Fixed on 0.1.6.0 (design record [0025](../design/0025-platform-by-fact.md), section 5, amendment). Emulator readings in [w95-wdm600-shared-page.md](../testing/w95-wdm600-shared-page.md).

## What was seen

On Windows 95 OSR2 in QEMU with rdc-winwdm's 6.00 option (`SYSTEM.INI`, `[WINWDM] WdmApproximate=2`), `rdcuxhci.sys` stopped the system in its `DriverEntry`: `KeBugCheckEx 0000001E C0000005 C5449028 00000000 FFDF026C`. 0xFFDF026C is `SharedUserData->NtMajorVersion`, the NT kernel's shared data page (0xFFDF0000) at 0x26C. With the default level or the 1.20 option (`WdmApproximate=1`) the driver started.

## Cause

`HcdPoolInit` (`src/wdm/rdcu_hcd_pool.c`) read the page once `IoIsWdmVersionAvailable(6, 0)` was TRUE, taking WDM 6.0 for Vista and later. rdc-winwdm's 6.00 option answers 6.0 to every driver it serves on Windows 95, on 98 and ME, and on NT 3.1 to 4.0. Windows 95, 98 and ME have no such page, so the read faulted. The connection manager, `rdcucm.sys`, had the same read under the same test (`CmPoolInit`, the kept child at `DriverEntry`) and further reads under other tests.

## What changed

The page is read through one rule, `RdcuCoexPageVersion` (`src/wdm/rdcu_coex.c`, host suite `test_coex`): on the NT kernel by fact (`RdcuPlatIsNt`, design record 0025) and not on NT 3.1 to 4.0, told by `CurrentVersion` or by the registry path rdc-winwdm's host gives a driver it hosts, whatever level is answered. `rdcuxhci.sys` reads it in `HcdPoolInit` alone; `rdcucm.sys` through `CmPageVersion` alone. The message-signalled interrupt paths, the mode-4 class and the WMI block for Vista's usbui.dll also ask for the NT kernel, and not NT 3.1 to 4.0 by the same two facts, before the level (`RdcuCoexNt6`), so Windows 95, 98 and ME and NT 3.1 to 4.0 take their own paths at every level; rdc-winwdm's NT host connects a line interrupt alone. On 2000 and later nothing changes.

## xHCI98

xHCI98 3.6.0.0 reads the page in `hcd_pool.c` and `cm_pool.c` after `IoIsWdmVersionAvailable(1, 0x10)`, and in its connection manager's NT paths with no test. It tells 9x from NT by the level, as this project did, and would read the page on Windows 98 under a host that answers 1.10 or more; it has no Windows 95 support. Nothing was changed there.

## Workaround

Before the fix: the default level or the 1.20 option (`WdmApproximate=1`).
