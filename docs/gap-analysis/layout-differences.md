# Differences a supplied call cannot fix

A driver built for WDM has field accesses compiled into it: it reads and writes the driver object, its extension, the device object, the request and its stack location at the offsets of the header it was built with (`docs/architecture.md`, "What the shim below does", last paragraph). This file sets those structures of the older kits against the WDM header, field by field, and lists each difference a WDM 1.0 binary's compiled-in access would meet. It also answers, from the headers, the item of `docs/architecture.md`, "Facts not yet checked": the length of the request-kind table in the driver object and the place of the `AddDevice` entry on Windows NT 3.1, 3.51 and 4.0 (3.5: no kit read).

## Method

`scripts/gap/layout.py` reads the declarations of `DRIVER_OBJECT`, `DRIVER_EXTENSION`, `DEVICE_OBJECT`, `IRP` and `IO_STACK_LOCATION` in each kit's headers and lays them out by the 32-bit x86 rules of the Microsoft compiler: each field at its own alignment, capped by the packing in force where the structure is declared (`#pragma pack(4)` in the NT 3.1 kit, `pshpack4.h` in the later kits, both around `IO_STACK_LOCATION`), a structure aligned to its largest field and its size rounded up to that. Nested types are laid out from their own declarations in the same headers; conditionals are taken with `_X86_` defined and everything else, `MIDL_PASS` among them, undefined. Every row of [layout.csv](layout.csv) is one field: kit, structure, field path, offset, size, header file and the line of its declaration (for a nested structure or union, the line that opens it). The `IRP_MJ_` request codes of each kit are in the same file.

The kits, with their images and hashes, are in [README.md](README.md), "Sources":

| Kit | Name in layout.csv | Header read |
|---|---|---|
| NT 3.1 DDK | `nt31ddk` | `DDK\INC\NTDDK.H`, `NTDEF.H` |
| NT 3.51 DDK | `nt351ddk` | `DDK\INC\NTDDK.H`, `NTDEF.H` |
| NT 4.0 DDK | `nt40ddk` | `ddk\inc\NTDDK.H`, `NTDEF.H` |
| NT 4.0 DDK, the Windows 95 USB `wdm.h` | `nt40ddk-w95usb` | `win9x\usb\ntddk\inc\wdm.h`, `ntpoapi.h` beside it, the kit's `ddk\inc\NTDEF.H` |
| Windows 98 SE DDK | `w98seddk` | `inc\win98\wdm.h`, `inc\win98\ntdef.h` |
| Windows 2000 DDK | `w2kddk` | `inc\wdm.h`, `inc\ntdef.h` |

The reference is the Windows 2000 DDK's `wdm.h`. The WDM 1.0 header is the Windows 98 SE DDK's `inc\win98\wdm.h` (`#define WDM_MAJORVERSION 0x01`, line 8987, with `WDM_MINORVERSION` 0x00 on line 8988), read from the kit's installer `win98se_ddk.exe`, the copy xHCI98's tools folder holds (README.md, "Sources"); the first edition's DDK is not on the maintainers' media. Laid out by the same rules, the 98 SE `wdm.h` gives every field of the five structures at the same offset and size as the 2000 `wdm.h`, and the same `IRP_MJ_` codes. The one difference is a name: the 2000 header's `Tail.Overlay.PacketType` (2000 `wdm.h` 8893) is not declared in the 98 SE header, in a union whose other members are at the same offsets (layout.csv). So what is said below of the 2000 `wdm.h` holds of the WDM 1.0 header too. The earlier `wdm.h` in the NT 4.0 DDK image is the oldest WDM header read. Every size below the method computes agrees across all six kits where the structure is the same (`DEVICE_OBJECT` 184 bytes, `IRP` 112, `IO_STACK_LOCATION` 36), which is the check that the rules are applied as the compiler does.

These are facts of the headers. Whether each kernel lays out its objects as its kit declares, and what it does with the fields, is not read here (task 14.1 asks for each difference to be checked on the real kernels too).

## The driver object: the request-kind table and the AddDevice entry

| | NT 3.1 | NT 3.51 | NT 4.0 | 95 USB `wdm.h` | 98 SE `wdm.h` | 2000 `wdm.h` |
|---|---|---|---|---|---|---|
| `IRP_MJ_MAXIMUM_FUNCTION` | 0x15 (`NTDDK.H` 6646) | 0x17 (`NTDDK.H` 10130) | 0x1b (`NTDDK.H` 11727) | 0x1b (`wdm.h` 9349) | 0x1b (`wdm.h` 7135) | 0x1b (`wdm.h` 7754) |
| `MajorFunction` entries, at offset 56 | 22 (`NTDDK.H` 7229) | 24 (`NTDDK.H` 10784) | 28 (`NTDDK.H` 12613) | 28 (`wdm.h` 10270) | 28 (`wdm.h` 7947) | 28 (`wdm.h` 8565) |
| Size of `DRIVER_OBJECT` | 144 | 152 | 168 | 168 | 168 | 168 |
| Offset 24 | `ULONG Count;` (`NTDDK.H` 7193) | `ULONG Count;` (`NTDDK.H` 10748) | `PDRIVER_EXTENSION DriverExtension;` (`NTDDK.H` 12577) | `DriverExtension` (`wdm.h` 10234) | `DriverExtension` (`wdm.h` 7911) | `PDRIVER_EXTENSION DriverExtension;` (`wdm.h` 8529) |
| `DRIVER_EXTENSION` | not declared | not declared | declared, 20 bytes (`NTDDK.H` 12523) | declared, 20 bytes (`wdm.h` 10180) | declared, 20 bytes (`wdm.h` 7852) | declared, 20 bytes (`wdm.h` 8470) |
| `AddDevice` | no place | no place | `DriverExtension` + 4 (`NTDDK.H` 12537) | `DriverExtension` + 4 (`wdm.h` 10194) | `DriverExtension` + 4 (`wdm.h` 7866) | `DriverExtension` + 4: `PDRIVER_ADD_DEVICE AddDevice;` (`wdm.h` 8484) |

What a WDM 1.0 binary's compiled-in accesses meet:

1. **`DriverObject->DriverExtension->AddDevice = ...`** loads the dword at offset 24 of the driver object and stores at that value plus 4. On NT 3.1 and 3.51 offset 24 is `Count`, a count, not a pointer: the store goes to an address made from a count. On NT 4.0 the header places the extension and `AddDevice` as WDM does.
2. **`DriverObject->MajorFunction[i] = ...` for the WDM kinds** stores at offset 56 + 4i. `IRP_MJ_POWER` (0x16) is at 144, `IRP_MJ_SYSTEM_CONTROL` (0x17) at 148 and `IRP_MJ_PNP` (0x1b) at 164. On NT 3.1 the object ends at 144, so all three stores fall outside it; on NT 3.51 it ends at 152, so the `IRP_MJ_PNP` store falls outside it. A driver that fills every slot up to `IRP_MJ_MAXIMUM_FUNCTION` (0x1b in its header) writes up to offset 167, past the end of the object on both.
3. **The meaning of the slots past 0x15 differs.** In the 2000 `wdm.h`: 0x16 `IRP_MJ_POWER` (7747), 0x17 `IRP_MJ_SYSTEM_CONTROL` (7748), 0x18 `IRP_MJ_DEVICE_CHANGE`, 0x19 and 0x1a the quota kinds, 0x1b `IRP_MJ_PNP` (7752). NT 3.51: 0x16 `IRP_MJ_SET_POWER` (10128), 0x17 `IRP_MJ_QUERY_POWER` (10129). NT 4.0: 0x16 `IRP_MJ_QUERY_POWER` (11721), 0x17 `IRP_MJ_SET_POWER` (11722), 0x18 to 0x1a as WDM (11723 to 11725), 0x1b `IRP_MJ_PNP_POWER` (11726). The 95 USB `wdm.h`: 0x16 `IRP_MJ_QUERY_POWER` (9343), 0x17 `IRP_MJ_NOT_DEFINED` (9344), 0x1b `IRP_MJ_PNP_POWER` (9348). So on NT 3.51 and 4.0 a WDM driver's power and system-control routines sit in slots the kit gives to other power kinds. Whether those kernels send requests of those kinds is not read.
4. **The Plug and Play minor codes.** The NT 4.0 kit declares `IRP_MN_START_DEVICE` to `IRP_MN_CANCEL_STOP_DEVICE`, 0x00 to 0x06, with the values of the 2000 `wdm.h` (NT 4.0 `NTDDK.H` from 11800; 2000 `wdm.h` from 7779), and none of 0x07 to 0x17. NT 3.1 and 3.51 declare none. The 95 USB `wdm.h` puts the power minor codes under `IRP_MJ_PNP_POWER`, `IRP_MN_SET_POWER` 0x17 and `IRP_MN_QUERY_POWER` 0x18 (9448, 9449), where the 2000 `wdm.h` has them under `IRP_MJ_POWER` as 0x02 and 0x03 (7810, 7811). These are codes the shim itself sends, so the shim chooses them; they are listed because a WDM 1.0 binary compares against the 2000 values.

## The device object

184 bytes in every kit, and every field a WDM driver commonly touches is at the same offset in all six: `NextDevice` 12, `AttachedDevice` 16, `Flags` 28, `Characteristics` 32, `DeviceExtension` 40, `DeviceType` 44, `StackSize` 48, `AlignmentRequirement` 92 (layout.csv).

1. **The end of the object on NT 3.1.** NT 3.1 has `ULONG Spare1;` at 172 and `LARGE_INTEGER Spare2;` at 176 (`NTDDK.H` 7160, 7161). The 2000 `wdm.h` has `SectorSize` (2 bytes) at 172, `Spare1` (2 bytes) at 174, `struct _DEVOBJ_EXTENSION *DeviceObjectExtension;` at 176 (8440) and `Reserved` at 180. NT 3.51, NT 4.0 and the 95 USB `wdm.h` already have `SectorSize`, `Spare1` and `DeviceObjectExtension` at the 2000 offsets (NT 3.51 `NTDDK.H` 10694 to 10697). A WDM binary that reads `DeviceObjectExtension` on NT 3.1 reads the low half of `Spare2`.
2. **The name at offset 36:** `Vpb` in every older kit (NT 3.1 `NTDDK.H` 7139), `DoNotUse1` in the 2000 `wdm.h` (8416). Same offset and size.
3. **Flag bits with no meaning in the older kits.** The 2000 `wdm.h` declares `DO_BUS_ENUMERATED_DEVICE` 0x1000, `DO_POWER_PAGABLE` 0x2000 and `DO_POWER_INRUSH` 0x4000 (8398 to 8400). The NT 3.1 kit declares `DO_` bits up to 0x100 (`NTDDK.H` 7114 to 7122); NT 3.51, NT 4.0 and the 95 USB `wdm.h` up to 0x800. A WDM driver sets `DO_POWER_PAGABLE` in `Flags`; the older kits give that bit no name. `DO_DEVICE_INITIALIZING`, which a WDM driver clears at the end of its `AddDevice`, is 0x80 in every kit (NT 3.1 `NTDDK.H` 7121; 2000 `wdm.h` 8396).

## The request

112 bytes in every kit, and every field the kits share is at the same offset: among them `StackCount` 34, `CurrentLocation` 35 and `Tail.Overlay.CurrentStackLocation` 96, which the stack-location macros a WDM binary has compiled in read and write (NT 3.1 `NTDDK.H` 7501; 2000 `wdm.h` 8887).

1. **Offset 39:** `Zoned` on NT 3.1 and 3.51 (`NTDDK.H` 7419, 10988), `AllocationFlags` in NT 4.0 and later (NT 4.0 `NTDDK.H` 12828; 2000 `wdm.h` 8779). Same byte; it belongs to the I/O manager, not the driver.
2. **`Tail.Overlay.DriverContext[4]`** at 64, 16 bytes (2000 `wdm.h` 8843; NT 4.0 `NTDDK.H` 12892), is not declared on NT 3.1 and 3.51. There offset 64 is `Tail.Overlay.DeviceQueueEntry`, 16 bytes (`NTDDK.H` 7471, 11040), the member the WDM header puts in the same union. A WDM driver that keeps its context there uses the bytes the older kernel uses to queue the request for the driver's `StartIo`; whether that collides depends on the driver.
3. **`Tail.Overlay.PacketType`** (2000 `wdm.h` 8893) and **`Tail.CompletionKey`** (8922) are names the older kits lack, in unions whose other members are at the same offsets.

## The stack location

36 bytes in every kit, with `MajorFunction` 0, `MinorFunction` 1, `Flags` 2, `Control` 3, `Parameters` 4 (16 bytes), `DeviceObject` 20, `FileObject` 24, `CompletionRoutine` 28, `Context` 32 in all (NT 3.1 `NTDDK.H` 7620 to 7810; 2000 `wdm.h` 9126 to 9437). `Parameters.DeviceIoControl` and `Parameters.Others`, through which a USB client passes its request block, are 16 bytes at offset 4 in every kit.

The members of `Parameters` for Plug and Play and power differ; the union stays 16 bytes, so they are what the shim fills in when it builds a request, read by the binary at the 2000 offsets:

- NT 3.1 and 3.51 declare none of `QueryDeviceRelations`, `QueryInterface`, `DeviceCapabilities`, `FilterResourceRequirements`, `ReadWriteConfig`, `SetLock`, `QueryId`, `QueryDeviceText`, `UsageNotification`, `WaitWake`, `PowerSequence`, `Power`, `StartDevice` and `WMI` (2000 `wdm.h` from 9265 to 9392).
- NT 4.0 declares only `StartDevice` among them, with one pointer, `AllocatedResources` (4 bytes, `NTDDK.H` from 13208), where the 2000 `wdm.h` has two, adding `AllocatedResourcesTranslated` (8 bytes, from 9376).
- The 95 USB `wdm.h` has `StartDevice` with one pointer as NT 4.0 (from 10991), a `Power` member of 12 bytes (from 10946) where the 2000 `wdm.h` has 16 (from 9365), and a `RemoveDevice` member (from 10956) the 2000 `wdm.h` does not have; it lacks `QueryInterface`, `FilterResourceRequirements`, `SetLock`, `QueryDeviceText`, `UsageNotification` and `WMI`.

## Summary

| Difference | NT 3.1 | NT 3.51 | NT 4.0 |
|---|---|---|---|
| `DriverExtension` at driver object offset 24 | no: `Count` | no: `Count` | yes |
| `AddDevice` | no place | no place | `DriverExtension` + 4 |
| Request-kind table long enough for `IRP_MJ_PNP` | no: 22 entries, object 144 bytes | no: 24 entries, object 152 bytes | yes: 28 |
| Slots 0x16 and 0x17 mean `IRP_MJ_POWER` and `IRP_MJ_SYSTEM_CONTROL` | outside the table | no: set and query power | no: query and set power |
| Slot 0x1b | outside the table | outside the table | `IRP_MJ_PNP_POWER` |
| `DeviceObjectExtension` at device object offset 176 | no: `Spare2` | yes | yes |
| `Irp->Tail.Overlay.DriverContext` | not declared: `DeviceQueueEntry` there | not declared: `DeviceQueueEntry` there | yes |
| Plug and Play and power members of `Parameters` | none | none | `StartDevice` only, shorter |

Windows NT 3.1 differs most, as `docs/architecture.md` expected: no place for the extension or `AddDevice`, and a table too short for every WDM kind. NT 3.51 differs in the same two places with a table two entries longer. NT 4.0's driver object has the WDM layout; what differs there is the meaning of the slots past 0x15 and the members of `Parameters`.
