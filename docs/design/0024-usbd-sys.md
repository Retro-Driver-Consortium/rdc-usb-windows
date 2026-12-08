# 0024 - This project's usbd.sys for Windows 95 and NT 3.1 to 4.0

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Its questions (section 15) are roadmap questions 680 to 688, each decided under the maintainers' standing instruction by its recommended option; not by the maintainers' own choice; an independent review agreed all nine, and found two defects of the record, corrected in section 4 (item 5, the trailing reserve) and section 11 (the random and malformed corpora).

**Roadmap:** tasks 25.3 and 15.4 (superseded as written; its USB part), item 10 of task 25.1's list; question 498. The record changed no code; its sections 6, 10 and 11 are built since (`src/wdm/usbd`; `testing/rdcuusbd-build.md`); its file is carried in the package's `winwdm\` folder (design record 0053, section 11) and placed by the installer by its sections 8 and 9 (design record 0057, steps 4 and 5), host-tested; rdc-winwdm's loaders find it by that repository's record 0024 (section 7, "Asked since"); nothing read on a guest.

**The decision it carries out.** Question 498, answered (maintainers: "rdc-usb-windows"), the option reading "Our own usbd.sys, in our packages for those systems, installed only where the system has none.", not the recommended option (a) there. The systems are NT 3.1, 3.5, 3.51 and 4.0 and Windows 95 without the OSR 2.1 USB supplement. The answer stands at question 498; this record does not change it.

**What it was written from.**

- This repository at `c06d146` (`dev`): `AGENTS.md`; `docs/architecture.md` ("Class frameworks", "Limits"); `docs/roadmap.md` (Phases 15 and 25, questions 491 to 499, 430 and 50); `gap-analysis/usbd.csv`, `framework-imports.csv`, `framework-exports.csv`, `frameworks.csv`, `ndis-samples.csv`, `calls.csv`, `wdm98se.csv`, `facts.md` (F1 and F12); `src/wdm/rdcu_hcd_cfg.c`, `src/wdm/rdcu_hcd_urb.c`, `src/wdm/ehci/usbdi.c`; `src/wdm/rdcuxhci.inf`. rdc-usb-core's candidate `xhci_pipe.c` (`XhciPipeSelectListBytes`), read only.
- rdc-winwdm at `eb58d91` (`dev`), read only, and its branch `wt/wdm110b` for the loader's lines named in section 7.
- The kits, read as data, not tracked: the Windows 98 SE DDK's `USBDLIB.H` (SHA-256 `68eb90dfd9ba5b7a53f647553d049c89e7700a1ee9ad37f3d986b246f85cec15`), `USBDI.H` (`fb1236c07a15676123b0969378f55f85c1bc4b254b950de6c77a33ded1cb9f33`) and free x86 `USBD.LIB` (`08dd10f148da59556c42c31199b39cb7fa95c684fef9f5aad525e7701c92df62`); the Windows 2000 DDK's `inc/ddk/wdm/usbdlib.h` (`38195d3fb5bb056e8d6850f158ab073656691c3c1407633bc229c2c6a0d1513f`) and `libfre/i386/usbd.lib` (`80ebb4b92b5962cb6d7512743c6ff003250f205d6b8aa6712a96bf53c86f44d0`); WDK 7.1's `inc/ddk/usbdlib.h` (`a65b549ab672c433c782beebfb34119b91d30dcc1c50a4d1b9f66d37a9923e27`) and `lib/wxp/i386/usbd.lib` (`b738387cbcc3b58613a23091c224accfcb29425b5efe383c6df97f0d70c742dc`).
- Microsoft's reference pages of the routines, `https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/usbdlib/nf-usbdlib-<name>` with the routine's name in lower case ("Learn" below).
- WINUSB 1.4-pre, its author's pre-release archive, read only, nothing copied or adapted: `src/wdm/usbd.c` (SHA-256 `1f2f9ca65a3ec3ab21fe82e80e4c35abd0fc94012a24628ef7d62bb164fd3c0e`, the same bytes as WINUSB 1.2's), `src/build.sh`, `src/inf/WINUSB.INF`, `MANUAL.md`, `bin/WIN9X/USBD.SYS` (5,120 bytes, `67157ddeb0ea046ad56f07bad1057e65effc91de49ba4b81a3ae6097c84e95e8`). The maintainers' GPL-2.0-or-later statement covers that copy ("My statement covers it", question 643).
- The supplement's `USBD.SYS` 4.3.0.1214 (`6f44369a84e20b0db14b5433e29b50e068ee31fe0279a100e89b6d50f0601cdb`, from `win95-osr2.1-usbsupp.exe`, `7z x`, then `WDMUSB.EXE`, `7z x`), its import and export tables, and the body of `USBD_GetUSBDIVersion` (RVA 0x1eb0, the method of `facts.md`, F12). Nothing was run.

## 1. What changes and what stays

- New: `src/wdm/usbd`, one export driver, whose image is named `rdcuusbd.sys` in the packages and is copied to `usbd.sys` on the system (sections 6 and 8).
- The packages of Windows 95 and NT 3.1 to 4.0 carry it; no other package does. Windows 98 and later keep their own `usbd.sys`, fetched by the INFs as now (question 430).
- `rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` do not change: none imports `usbd.sys`.
- rdc-winwdm: its loaders have to find the file (section 7). That is a change there, by its own record; section 7 is the proposal.

## 2. Who imports usbd.sys

| Importer | Names |
|---|---|
| This project's WDM images (`scripts/imports/*.allow`) | None |
| rdc-usb-class-drivers (`dev`): `rdcuuac1.sys` (`scripts/imports/rdcuuac1.imports`), the UAS driver's sources | None; they build their own select-configuration URBs. No WDM image of its serial or storage cores is built yet |
| 98 SE `hidusb.sys`, `usbcamd.sys` | `_USBD_CreateConfigurationRequestEx@8`, `_USBD_ParseConfigurationDescriptorEx@28` |
| 98 SE `usbaudio.sys` | Those two and `_USBD_ParseDescriptors@16` |
| 98 SE `usbser.sys`, `usbscan.sys` | `USBD_CreateConfigurationRequest`, `USBD_ParseConfigurationDescriptor` |
| 98 SE `usbloop.sys` | Those two and `USBD_GetUSBDIVersion` |
| 98 SE `usbhub.sys` | 12: the three decorated names, `USBD_GetInterfaceLength`, and `USBD_CalculateUsbBandwidth`, `USBD_CreateDevice`, `USBD_GetDeviceInformation`, `USBD_GetPdoRegistryParameter`, `USBD_InitializeDevice`, `USBD_MakePdoName`, `USBD_RemoveDevice`, `USBD_RestoreDevice` |
| 98 SE `uhcd.sys`, `openhci.sys` | 8 each, all for a host controller driver but `USBD_CalculateUsbBandwidth` (`framework-imports.csv`) |
| Other makers' drivers for 98 SE and ME: `AX88772.SYS`, `ax88172.sys`, `ax88178.sys`, `RTL8150.SYS`, `DM9USB.sys`, `mosmac98.sys`, `US122.sys`, `x360c.sys`; `LIBUSB0.SYS` of usb-wdm-free | Subsets of `_USBD_CreateConfigurationRequestEx@8`, `_USBD_ParseConfigurationDescriptorEx@28` and `USBD_GetUSBDIVersion` |
| The same makers' builds for XP and later, and some for 2000 | The same routines, undecorated; `USBD_ParseDescriptors` undecorated in one (`DM9USB.SYS`) |

The last two rows were read from the import directories of `.sys` files of usb-wdm-free and usb-wdm-nonfree, kept outside this repository; a reading of part of those files, not of every driver written for Windows 98.

**Two spellings.** The Windows 98 DDK's library and the Windows 2000 DDK's decorated symbols import `ParseDescriptors`, `ParseConfigurationDescriptorEx` and `CreateConfigurationRequestEx` by their decorated names; WDK 7.1's XP library imports them undecorated. Windows 98 exports the decorated alone, ME and later both (`usbd.csv`). Both are exported here. Every other routine is imported undecorated.

## 3. The exports

### 3.1 In the set: pure routines (question 680)

Each is a routine over the caller's memory (section 3.4 adds four more, two of them over the registry). "Pool" means it allocates; none keeps state, takes a lock, sends an IRP or needs the bus driver. The documented IRQL is what a caller may rely on; ours is what the code stands, stated at each function (`AGENTS.md`). Code and data are resident, so ours is never lower. No routine holds or requires a lock; a caller may hold its own spin lock where ours reads `<= DISPATCH_LEVEL`.

| Routine (export names) | Documented IRQL | Ours | Pool |
|---|---|---|---|
| `USBD_ParseDescriptors`, `_USBD_ParseDescriptors@16` | `< DISPATCH_LEVEL` (Learn); max `APC_LEVEL` (WDK 7.1) | `<= DISPATCH_LEVEL`, the buffer resident | No |
| `USBD_ParseConfigurationDescriptorEx`, `_USBD_ParseConfigurationDescriptorEx@28` | The same | The same | No |
| `USBD_ParseConfigurationDescriptor` | None stated | The same | No |
| `USBD_GetInterfaceLength` | `PASSIVE_LEVEL` (both) | The same | No |
| `USBD_CreateConfigurationRequestEx`, `_USBD_CreateConfigurationRequestEx@8` | max `DISPATCH_LEVEL` (WDK 7.1) | `<= DISPATCH_LEVEL`, the descriptor and list resident | Nonpaged |
| `USBD_CreateConfigurationRequest` | None stated | The same | Nonpaged |
| `USBD_GetUSBDIVersion` | `<= DISPATCH_LEVEL` where the caller's memory is nonpaged | The same | No |
| `USBD_CalculateUsbBandwidth` | `<= DISPATCH_LEVEL` | Any | No |
| `USBD_Debug_LogEntry` | None stated (declared in the 98 and 2000 DDKs' `usbdlib.h`) | Any | No; does nothing |

12 names of 9 routines, against the 40 rows of `usbd.csv`. Each is `__stdcall` on x86.

### 3.2 Held back until a client is found (question 681)

| Routine | Needs | Why held back |
|---|---|---|
| `USBD_QueryBusTime` | The bus driver | Its argument is the root hub's PDO, which a client gets by `IOCTL_INTERNAL_USB_GET_ROOTHUB_PDO`; both host controller drivers here refuse that request (`rdcu_hcd_urb.c`, the internal dispatch's default; design record 0020, question 529), so no client can make the call rightly. It is "callable at any IRQL" (the 2000 and 7.1 headers), while the bus answers by an IRP, or by an interface asked for at `PASSIVE_LEVEL`. Learn calls it deprecated and points to `URB_FUNCTION_GET_CURRENT_FRAME_NUMBER`, which both drivers serve. Not in the 98 DDK's header or library, though 98 SE's file exports it |
| `USBD_GetPdoRegistryParameter` | The system's Plug and Play (`IoOpenDeviceRegistryKey`, `ZwQueryValueKey`, `ZwClose`), `PASSIVE_LEVEL` (Learn; max `APC_LEVEL` in WDK 7.1) | The only importers read are 98 SE's hub and controller drivers; `IoOpenDeviceRegistryKey` is exported by no NT 3.1 to 4.0 (`calls.csv`), so the image could be loaded only by a host that supplies it |
| `USBD_RegisterHcFilter`, `_USBD_RegisterHcFilter@8` | The bus driver, `PASSIVE_LEVEL` | For a filter above a host controller driver built on Windows' own `usbd.sys`; our drivers keep no such data, so success in silence would claim a registration that was not made |

A driver that imports one is refused at load with the name logged (`architecture.md`, "Limits"), not handed a stub. WINUSB's `USBD_GetPdoRegistryParameter` that always fails and `USBD_RegisterHcFilter` that does nothing are the choice not taken.

Superseded for `USBD_QueryBusTime` and `USBD_GetPdoRegistryParameter` by the maintainers' later decision of section 3.4, which supplies both as Windows 7's file answers them; `USBD_RegisterHcFilter` stays held back.

### 3.3 Not exported: the host side

The names by which Windows' hub and controller drivers and `usbd.sys` serve each other: `AllocateDeviceName`, `FreeDeviceName`, `CompleteRequest`, `CreateDevice`, `InitializeDevice`, `RemoveDevice`, `RestoreDevice`, `GetDeviceInformation`, `MakePdoName`, `Dispatch`, `RegisterHostController`, `RegisterHcDeviceCapabilities`, `WaitDeviceMutex`, `FreeDeviceMutex`, `GetSuspendPowerState`, `SetSuspendPowerState`, `Debug_GetHeap`, `Debug_RetHeap`. They are in none of the three headers read, and their arguments differ between versions (`_USBD_InitializeDevice@16` and `_USBD_RegisterHostController@28` in the 98 library, `@24` and `@36` in 2000's, `_USBD_RegisterHostController@40` in WDK 7.1's XP library); this project's drivers are the hub and controller drivers here. `DllInitialize` and `DllUnload` (XP) are not exported: there is nothing to start. Names of Vista and later (`USBD_ValidateConfigurationDescriptor`, `USBD_GetRegistryKeyValue`) were above the Windows 98 target; section 3.4 now supplies them.

### 3.4 Windows 7's four (rdc-usb-windows release 0.1.6.0)

**The decision.** The maintainers' answer, through main: "Implement all four in v1.3 (Recommended)": `USBD_ValidateConfigurationDescriptor`, `USBD_GetRegistryKeyValue`, `USBD_QueryBusTime` and `USBD_GetPdoRegistryParameter`, wherever the running `usbd.sys` lacks them, each answering as Windows 7's `usbd.sys` does, its quirks included, read from that file under host stubs and compared on the host. The maintainers then put this file's part into release 0.1.6.0 (maintainers, through main). rdc-winwdm supplies the same four by its own record (its record 0089, section 3b): in its NT host's own table (`host/hksusb.c`), its VMM backend's `USBD.SYS` (`kernel/usbd_legacy.c`) and, on 98 SE, Me, 2000, XP and Server 2003, its WKN6 stand-ins for the two names those systems' `usbd.sys` lacks. Only one answers a driver: on NT 3.1 to 4.0 and Windows 95 rdc-winwdm's hosts take this file where it is and their own table only where no `usbd.sys` file is (rdc-winwdm record 0024). **The three implementations must stay identical**: each repository's host suite holds its own to one vector file, `tests/host/usbd_w7_vectors.h` here, carried byte for byte in both (section 11.1); rdc-winwdm's copy comes with its branch for the four (`wt/wkn6usbd2`), and the two are compared byte for byte when that branch is merged.

**The names.** Four undecorated exports, `__stdcall`, 8, 20, 20 and 20 argument bytes: every kit library that has them (the Windows 2000 DDK's `usbd.lib` for `USBD_QueryBusTime` and `USBD_GetPdoRegistryParameter`, WDK 7.1's `win7` `usbd.lib` for all four) imports them by the undecorated name; the 98 DDK's has none. 16 names of 13 routines in all. The prototypes are WDK 7.1's `usbdlib.h` (SHA-256 `a65b549ab672c433c782beebfb34119b91d30dcc1c50a4d1b9f66d37a9923e27`); `USBD_GetRegistryKeyValue`, in no kit header, takes the five arguments Windows 7's file takes (`Handle`, `KeyNameString`, `KeyNameStringLength`, `Data`, `DataLength`). The status values are WDK 7.1's `usb.h` (`6080d4df69b38f4b105aef0a04a4829fae386c7e46807aa8e7ca3bf4b18fd3fd`).

**What Windows 7's file does**, Windows 7's x86 `usbd.sys`, file version 6.1.7600.16385 (SHA-256 `b4ebfed3fbb1e6d82a77f93ea3bc761152c7b0c2b1b02b898b81a92f4d1f1e8b`, not tracked), read as its answers to the cases of section 11.1, and kept here, each quirk with why:

| Routine | Windows 7's answer, kept | Why kept |
|---|---|---|
| `USBD_QueryBusTime` | `STATUS_NOT_SUPPORTED` (0xC00000BB) always; `CurrentFrame` not written | The decision: Windows 7's behaviour; a frame number needs the bus (section 3.2), and `URB_FUNCTION_GET_CURRENT_FRAME_NUMBER` is the documented way |
| `USBD_GetRegistryKeyValue` | `KeyValueFullInformation` of the name, into a paged buffer of 0x18 + `KeyNameStringLength` + `DataLength` bytes; a sum that wraps answers `STATUS_INTEGER_OVERFLOW` | As Windows 7 |
| | A buffer the pool refuses answers `STATUS_SUCCESS`, `Data` untouched | Windows 7's answer; a caller that tests only the status sees success, as on Windows 7 |
| | On a status of the query that is success or informational (the status tested as a signed number: a warning, as an error, copies nothing) `DataLength` bytes are copied from the information's `DataOffset`, whatever the value's own length: a value shorter than `DataLength` gives the buffer's bytes after it, and a value name longer than `KeyNameStringLength` allows for can make the copy read past the buffer, as Windows 7's does | Exact behaviour, as decided; `KeyNameStringLength` is taken as given, not measured from the string |
| `USBD_GetPdoRegistryParameter` | `IoOpenDeviceRegistryKey(PLUGPLAY_REGKEY_DRIVER, STANDARD_RIGHTS_ALL)`: the device's driver key, not its device key; the open's status where it fails; else `USBD_GetRegistryKeyValue`'s, the key closed | As Windows 7 |
| `USBD_ValidateConfigurationDescriptor` | A NULL `ConfigDesc` or `Offset`: `STATUS_INVALID_PARAMETER` (0xC000000D), `*Offset` not written; `BufferLength` under 9: `USBD_STATUS_BUFFER_TOO_SMALL` (0xC0003000), `*Offset` not written | As Windows 7 |
| | `bLength` under 9: `BAD_DESCRIPTOR_BLEN` at byte 0; type not 2: `BAD_DESCRIPTOR_TYPE` at byte 1; `wTotalLength` past `BufferLength` or under (`bNumInterfaces` + 1) x 9: `BAD_CONFIG_DESC_LENGTH` at byte 2 | As Windows 7 |
| | `Level` 0 and 1 check the header only, and a configuration with no interface is not walked at any level; levels above 3 are level 3 | Windows 7's |
| | Levels 2 and 3 walk to `wTotalLength`: fewer than 2 bytes left, `BAD_DESCRIPTOR` there; a `bLength` past the end, `BAD_DESCRIPTOR_BLEN` there; a `bLength` of 0 ends the walk; an interface under 9 bytes or an endpoint under 7 (level 3: not exactly 9 or 7), `BAD_DESCRIPTOR_BLEN`; an endpoint before any interface, `BAD_ENDPOINT_DESCRIPTOR`; an endpoint address twice in one setting, `BAD_ENDPOINT_ADDRESS` at its address byte; the first interface at an alternate other than 0, a new number at one, or a setting seen before, `BAD_INTERFACE_DESCRIPTOR` at the alternate byte; a number seen before (level 3: or lower than the one before), the same at the number byte; level 3: settings of one number out of order, the same at the alternate byte; level 3: a setting whose endpoints counted differ from its `bNumEndpoints`, `BAD_NUMBER_OF_ENDPOINTS` at the next interface descriptor; an interface association not of 8 bytes (at level 2 too), with `bFirstInterface` + `bInterfaceCount` over 0x100, a count over `bNumInterfaces` or of 0, `BAD_INTERFACE_ASSOC_DESCRIPTOR`; at the end, interface numbers counted other than `bNumInterfaces`, `BAD_NUMBER_OF_INTERFACES` at byte 0 | Windows 7's checks, each as its file makes it. Kept quirks: the last setting's endpoint count is never checked; the association's length is checked at level 2; a `bLength` of 0 stops the walk early with no error of its own |
| | Two nonpaged blocks, 0x204 and 0x100 bytes, for the walk; either refused: `USBD_STATUS_INSUFFICIENT_RESOURCES` (0xC0001000) at byte 0 | Windows 7's; the pool here takes no tag (NT 3.1 has no tagged allocation), so `Tag` changes nothing a caller can see |

**Imports, and NT's own loader.** `USBD_GetRegistryKeyValue` adds `ZwQueryValueKey` and `RtlInitUnicodeString`, and `USBD_GetPdoRegistryParameter` `ZwClose` and `IoOpenDeviceRegistryKey`. The first three are NT 3.1's own. `IoOpenDeviceRegistryKey` is exported by no NT 3.1 to 4.0 and answered there by `WDMHOST.SYS`, on Windows 95 by `WINWDM.386` (`gap-analysis/winwdm-names.csv`); the NT 4.0 DDK's `ntoskrnl.lib` lacks it and the build takes it from the Windows 2000 DDK's. So NT's own loader no longer loads this file on NT 3.1 to 4.0 (section 6), and reading 2 of section 12.2 is withdrawn: a PDO, the only argument the routine can be given, exists there only under rdc-winwdm's hosts, which load the file themselves; the run-time lookup that would keep the static import out (`MmGetSystemRoutineAddress`) is Windows 2000's, so it is not open on these systems. Taken under the standing instruction (the recommended course), for the maintainers to revisit.

**What stays.** The nine routines of section 3.1 and their tests; `USBD_RegisterHcFilter` held back (section 3.2); the image's other properties (section 6). Host tests: section 11.1. Reading: section 12.2, row 1 with the test driver's `four` leg (`tests/guests/winwdm-usbd`), read on NT 4.0 SP1 (`testing/usbd-win7-four.md`). xHCI98: not applicable, it ships no `usbd.sys`. WINUSB 1.4-pre: its two stubs (section 5) are not taken.

## 4. What each routine does

The source of each line is the kit's header text and Learn, unless another is named. Where neither says, the choice is marked **provisional**: the reference reading of section 12.1 gives Windows' own file the same input, and the code follows what is read. The rule is `AGENTS.md`'s: not stricter than the system's own without evidence.

1. **`USBD_ParseDescriptors(Buffer, Length, Start, Type)`**: the first descriptor at or after `Start`, inside `Buffer` to `Buffer + Length`, whose `bDescriptorType` is `Type`; else NULL. The walk goes by `bLength`. It ends at fewer than two bytes left and at a `bLength` below 2, which cannot pass its own header (provisional for 1). A match whose `bLength` passes the end is not returned, since its caller would read past the buffer (provisional). `Type` is compared as a number with the byte (provisional for -1, which Learn does not list and WINUSB takes as any). Arithmetic is by offset from `Buffer`, so a `Start` before `Buffer`, a `Start` past its end or a length that would wrap gives NULL.
2. **`USBD_ParseConfigurationDescriptorEx`**: the first interface descriptor at or after `StartPosition` that meets the five criteria, -1 matching any; the buffer is the configuration descriptor and its `wTotalLength`. A descriptor of type 4 shorter than nine bytes is passed over (provisional; rdc-winwdm's ends the search there).
3. **`USBD_ParseConfigurationDescriptor(Config, Number, Alternate)`**: the above from the descriptor's start. Learn says -1 matches any; the arguments are `UCHAR`, so -1 arrives as 0xFF, read here as any (provisional). WINUSB 1.4-pre and rdc-winwdm pass 0xFF on as a number and find nothing.
4. **`USBD_GetInterfaceLength(Interface, BufferEnd)`**: the bytes from `Interface` to the next interface descriptor or `BufferEnd`, whichever is first, class descriptors and endpoints counted ("including all endpoint and class descriptors", the header). A malformed descriptor ends the count where it begins (provisional; rdc-winwdm's returns 0).
5. **`USBD_CreateConfigurationRequestEx(Config, List)`**: a `URB_FUNCTION_SELECT_CONFIGURATION` URB in nonpaged pool, freed by the caller with `ExFreePool` (Learn); one `USBD_INTERFACE_INFORMATION` for each list entry, in the list's order, with its `Length`, `InterfaceNumber`, `AlternateSetting` and `NumberOfPipes` from the descriptor and each pipe's `MaximumTransferSize` `USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE` (`PAGE_SIZE`, `USBDI.H`), all else zero (provisional: Windows' file may fill more); each entry's `Interface` set to its place in the URB.
   - **The length.** `UrbHeader.Length` is exact: the offset of `Interface`, plus, for each entry, the offset of `Pipes` and a pipe's size for each endpoint (`GET_USBD_INTERFACE_SIZE`). The 98 and 2000 headers' `GET_SELECT_CONFIGURATION_REQUEST_SIZE` does not give that sum for more than one interface (it takes off one pipe where each `USBD_INTERFACE_INFORMATION` holds one; WDK 7.1's takes off one for each interface), so it is not used. The allocation is `Length` plus one `USBD_PIPE_INFORMATION` (20 bytes, zero), so that the declared `Pipes[0]` of every interface, the last one with no endpoint included, lies in the block: an interface of 16 bytes and the next one, or the reserve, always hold the 20 bytes after its header. (`sizeof(struct _URB_SELECT_CONFIGURATION)` alone would not do: three interfaces with no endpoints take 24 + 3 * 16 = 72 bytes, and the last one's `Pipes[0]` begins at 72.) It is memory a client may read, not a pipe: for an interface with no endpoints followed by another it is the next one's bytes. The reserve is not counted in `Length`: `rdcu_hcd_cfg.c` walks interfaces while 16 bytes are left and refuses one whose `Length` is below 16, so a counted reserve of 20 zero bytes would make it refuse the request. WINUSB's `usbd.c` counts them, where the one interface has no endpoints. The EHCI driver's walk of a departed device's request stops at a `Length` of 0.
   - A total past 0xFFFF, which `UrbHeader.Length` cannot hold, or no memory, gives NULL. A NULL configuration or list gives NULL.
   - Nothing else is refused: not a repeated interface, two alternates of one, an order other than the descriptor's, more entries than `bNumInterfaces`, or an interface descriptor outside the configuration's buffer. The bus driver judges the request. rdc-winwdm's refuses a repeated interface, two alternates of one, more than `bNumInterfaces` and a descriptor outside the buffer.
6. **`USBD_CreateConfigurationRequest(Config, Size)`**: the URB for every interface of the configuration at alternate setting 0, in the order found, each interface number once (provisional), its length in `*Size` (0 with NULL). The count is taken by a pass of its own, with no fixed array; fewer interfaces than `bNumInterfaces` are not refused (provisional).
7. **`USBD_GetUSBDIVersion(Info)`**: `USBDI_Version` 0x200 and `Supported_USB_Version` 0x100, as Windows 98 SE's (`facts.md`, F12, Part B), by constants and without the bus (question 682). What others give: the supplement 0x100 and 0x100; ME, 2000 and XP's first release 0x300 and 0x100; WINUSB 0x200 and 0x200; rdc-winwdm's module 0x101 and 0x100, its host's table 0x300 and 0x110, described there as Windows 2000's, where F12 reads 0x100 for the second number. A NULL argument is left alone, as the supplement's does.
8. **`USBD_CalculateUsbBandwidth(MaxPacket, Type, LowSpeed)`**: 0 for control and bulk; for isochronous and interrupt, the packet plus the overhead of that type, times 8, times 7, divided by 6 (Learn), in bits per millisecond. The low speed's factor of 8 is the ratio of the bit times, not in Learn (provisional). The overheads, declared by no kit header read, are the USB 2.0 text's: table 5-4 (full-speed isochronous, 9 bytes) and table 5-7 (full-speed interrupt, 13 bytes), the figures WINUSB uses; table 5-6's low-speed interrupt overhead, 19 bytes, is not used (provisional). WINUSB's gives a nonzero answer for control and bulk, against Learn.
9. **`USBD_Debug_LogEntry`**: returns.

**The bytes the routines meet** come from devices and from the bus driver's composite split, so every loop ends on any bytes: a zero `bLength`, a `bLength` of 255 at the end, a `wTotalLength` below 9. `Ex` trusts `wTotalLength` for the caller's buffer, as its signature makes it.

## 5. Defects of the code read, and whether WINUSB 1.4-pre solves them

The file is the same bytes in WINUSB 1.2 and WINUSB 1.4-pre (SHA-256 in the header), so nothing found in the first is solved in the second.

| Function of `src/wdm/usbd.c` | Read | 1.4-pre |
|---|---|---|
| `USBD_CreateConfigurationRequestEx` | Padding counted in `UrbHeader.Length` (section 4, item 5); the length cut to a `USHORT` on a total past 0xFFFF | Not solved |
| `USBD_CreateConfigurationRequest` | 33-entry array on the stack: interfaces past 32 left out in silence | Not solved |
| `USBD_ParseDescriptors`, `...Ex` | Only the first two bytes (`Ex`: nine) are held to the end, not `bLength`; the sum `p + 2` may wrap; a `bLength` of 1 steps into its own header | Not solved |
| `USBD_GetInterfaceLength` | The first `bLength` and the last descriptor's are added without a check against `BufferEnd` | Not solved |
| `USBD_CalculateUsbBandwidth` | Nonzero for control and bulk | Not solved |
| `USBD_GetPdoRegistryParameter`, `USBD_RegisterHcFilter`, `USBD_QueryBusTime` | Stubs: always fails; does nothing; the frame number of the bridge's first controller whatever the hub | Not solved |

rdc-winwdm's `src/kernel/usbd_legacy.c` (`0e8f50cbe1df86d1eb5cd7b9a850eaf7058d8738968964a5533ca38de031ba24`) holds its walks to the buffer and is stricter than needed (section 4, items 2, 4 and 5).

## 6. The image, per system

One image for every system (question 683): x86 PE, native subsystem, base 0x10000 with base relocations, no writable data, no C run time, its export directory naming `USBD.SYS`.

| Property | Why |
|---|---|
| Section and file alignment 0x200, subsystem version 3.10 | NT 3.1's own loader refuses the kits' default alignment (`src/ntwdm/SOURCES`; `testing/rdcu-nt-first-image.md`). `WDMHOST.SYS` maps images itself and does not need it, but a driver of NT's own loader that imports `usbd.sys` would have the file loaded by NT, and one in `System32\Drivers` that the system cannot load is a trap |
| Imports: `ntoskrnl.exe!ExAllocatePool` and `ntoskrnl.exe!ExFreePool`; since section 3.4 also `ZwQueryValueKey`, `RtlInitUnicodeString`, `ZwClose` and `IoOpenDeviceRegistryKey` | The first two exported by NT 3.1, 3.5, 3.51 and 4.0 and by 98 SE's NTKERN (`wdm98se.csv`), supplied by `WINWDM.386` and, through the kernel, by `WDMHOST.SYS`. `ExAllocatePoolWithTag` is not on NT 3.1, nor is `memset`, so the zeroing is a loop in the source. `ExFreePool` is for the work list of `USBD_CreateConfigurationRequest` and the blocks of section 3.4; the URB is the caller's. `IoOpenDeviceRegistryKey` is answered by `WDMHOST.SYS` and `WINWDM.386` only, so NT's own loader no longer loads the file on NT 3.1 to 4.0 (section 3.4) |
| `DriverEntry` returns `STATUS_SUCCESS` and sets an unload routine | For NT's own loader, where it was started as a service before section 3.4; neither WDM loader calls it for a dependency |
| A version resource | Section 8 |

**Per system.** NT 3.1 to 4.0: the file, mapped by `WDMHOST.SYS` as a dependency. Windows 95 (first release, OSR2, OSR 2.5, no supplement): the same file, mapped by `WINWDM.386`, whose loader places sections at their virtual addresses, applies `HIGHLOW` relocations and links by name (`vxd_loader.c`, `WkLoaderMap`), so 0x200 alignment maps as 0x1000 does. It is not a VxD; nothing of it runs on VMM but what a hosted driver calls. Windows 98 first edition and later: not carried.

Windows 3.x (tasks 25.10 and 25.11): the same file by the same loader when that work comes; outside question 498's systems, so not packaged until then. Those tasks are superseded by question 495's later answer (Windows 3.x in 386 enhanced mode is rdc-usb-dos's), so no file is placed there by this repository.

## 7. How rdc-winwdm loads it (a proposal to rdc-winwdm; question 684)

As read, **neither loader would use the file**:

- **`WDMHOST.SYS`.** `usbd.sys` is a "virtual module" in `link` (`src/host/hload.c`), and `WhResolveImport` (`hexport.c`) answers it from the host's own table, `WhUsbdExports` (`hksusb.c`: seven routines in ten names), so no file is ever looked for. Other dependencies are looked for next to the importing image, then in `\SystemRoot\System32\Drivers`, `DllInitialize` called where exported. The same on `wt/wdm110b`.
- **`WINWDM.386`.** `WkLoaderLookup` answers `ntoskrnl.exe` and `hal.dll` alone; there is no dependency loading, so a driver importing `usbd.sys` has missing names and is not started.

Asked of rdc-winwdm, by its own record:

- **W1 (NT).** For `usbd.sys`, the file in `System32\Drivers` first, then next to the importing image; the table `WhUsbdExports` only where there is no file. Never a mix: once a file is mapped, a name it lacks is missing and the driver is refused with it logged. `System32\Drivers` comes first here so that a copy of Windows' file beside a driver does not come before the one the system holds.
- **W2 (Windows 95).** Dependency loading in stage 2's Plug and Play loader: an import module that is no kernel name is mapped from `SYSTEM32\DRIVERS`, then `SYSTEM`, once, its exports kept; its own imports resolved the same way, a cycle refused; freed when the last importer goes. Needed by the HID and NDIS stand-ins of rdc-usb-class-drivers in any case (task 25.1, item 13).
- **W3.** The bridge to WINUSB's NT driver (`husb.c`) is unaffected: its PDOs' drivers get the same module, and where there is no file the table serves.
- **W4.** `USBD_GetUSBDIVersion` under `WK_HOST` (0x110 for the second number) compared there with F12's reading of Windows 2000 (0x100).
- **W5.** `ntpnp.sys` as a kernel module name of `WINWDM.386` (section 8).

**Order.** The file can be built and host tested before W1 and W2; the guest readings of section 12.2 wait for them. Until W1 the file in place on NT changes nothing for a hosted driver.

**Asked since** (task 25.2; `gap-analysis/winwdm-study.md`, section 5). rdc-winwdm's design record 0020 (agreed) has given `WINWDM.386` libraries, loaded from its own folder only, never from `SYSTEM32\DRIVERS` or `SYSTEM`. rdc-winwdm's design record 0024 (written on its branch `wt/wwgap25` and since in its `dev`, host-tested, not read in a guest; its questions 141 to 146) carries W1 as asked, W2 for `usbd.sys` as `SYSTEM32\DRIVERS`, then `SYSTEM`, then `WINWDM.386`'s own folder (its question 144), and W5 (its question 145); W3 and W4 it leaves as they are. The install folder of section 9 stands.

**rdc-winwdm's experimental `USBD.SYS`** (`bin/USB/USBD.SYS`, 23,688 bytes, `9914656b58160a0ab1843b1d853a99acc4435cdad2ad7891ae2ead55bd731a73`; `src/kernel/usbd_legacy.c`, `usbd.def`). Its Setup leaves it in the kit's optional folder and installs it nowhere. By rdc-winwdm's own question 45 (on a branch there, its option (a), taken as recommended) it stays as found, optional, not completed for this repository, and its installer does not install it where this project's is. Nothing here renames, removes or carries it. A user who copied it into `System32\Drivers` by hand has "a `usbd.sys`", and section 8's rule leaves it: it has ten of the twelve names of section 3.1 (not `USBD_CalculateUsbBandwidth` nor `USBD_Debug_LogEntry`).

## 8. The name, the version and "only where the system has none"

**Where a `usbd.sys` can come from on these systems.**

| System | Its own `usbd.sys` |
|---|---|
| NT 3.1, 3.5, 3.51, 4.0 SP1 | None on the images (`usbd.csv`; the images listed again for this record) |
| NT 3.1 SP3, 3.5 SP3, 3.51 SP5, 4.0 SP3, 4.0 SP6a | None: a name search of the held folders, and of `winnt40sp3.exe` (`6ea16414a4e0b1e5d769ffec108d193b1890e8ab1639fd6c36211ebd6501090d`) and `sp6ai386.exe` (`d0e104b49cc451975a38c11b70bd6c9495c4ebe6a321f4b30ac0a579b5bad9cf`), each listed with 7-Zip. Other service packs not read |
| NT 4.0 with another maker's USB package | Possible. The held "USB Support Patch" (`ff70d0ce87ae963a40de99b438f5bddde2579d6ac974f150f056b1acf114752a`) is an installer 7-Zip does not list; what it installs is not read (`media-and-kits.md`) |
| 95 first release, OSR2, OSR 2.5 | None in the CAB sets (`frameworks.csv`) |
| 95 with the OSR 2.1 supplement | 4.3.0.1214, 18,240 bytes |
| 95 with a vendor's copy, WINUSB's (5,120 bytes), or rdc-winwdm's | Possible |

**The rule.** Before copying, the installer looks for `usbd.sys` in `System32\Drivers` (Windows 95: `SYSTEM32\DRIVERS`, then `SYSTEM`, the folders W2 searches). Any file of that name that is not this project's, whatever its maker or age, is left and nothing is copied. "This project's" means its version resource's company, internal name and original name, all three; a file that cannot be read is not ours. Ours is replaced by a newer build of it and left otherwise. The decision is made once, before any change, and logged with the file's size and version.

- **A real one installed later** replaces ours by its own installer, which is as it should be: nothing here prevents it or restores ours. Windows 95's setup engine compares versions, so ours must be **older** than any real one: the file version's major number is 0 (question 685), below 4.3.0.1214, 4.10 and 5.x. A replaced file is no longer ours, and the uninstall leaves it.
- **Windows 95 with the supplement.** The system has one, so ours is not installed. `WINWDM.386` still loads the drivers there (maintainers: "Bypass: own loader (Recommended)"), and a hosted class driver's `usbd.sys` would be the supplement's file, mapped by W2 as a second copy that NTKERN's does not know of. Read: it exports every name 98 SE's class drivers of section 2 import (`usbhub.sys` and the controller drivers apart), not the three undecorated ones nor `USBD_CalculateUsbBandwidth`; and it **imports** `IoInvalidateDeviceRelations` and `IoOpenDeviceRegistryKey` from `ntpnp.sys`, a module name `WkLoaderLookup` does not answer, so as read `WINWDM.386` would refuse it even with W2. Question 686: the supplement's file is the one used, as the maintainers' words have it, with W5 asked of rdc-winwdm; read on a guest before anything is said to work there. Its client routines would run with its `DriverEntry` never called, which the reading must show to be harmless.
- **The packages hold it under another name**, `rdcuusbd.sys` (8.3, the prefix rule of `AGENTS.md` kept; no file of the media has that name, `names-to-avoid.md`), copied as `usbd.sys`. Windows 98 asks the user's disk for a file named `usbd.sys` (question 430; `rdcuxhci.inf`, `[Xhci.CopyOS]`); a package folder that held one could hand it ours. Once on the system it has the framework's name, as every stand-in does (`architecture.md`, "Class frameworks").

## 9. Install and uninstall

- **Install.** By this project's installer on every one of the systems, to `System32\Drivers`. On Windows 95 no INF lists it: `CopyFiles` has no rule "leave what is not ours"; `COPYFLG_NO_OVERWRITE` (0x10) would also keep an older build of ours. On these systems the installer is the way in (rdc-winwdm first; task 25.7). No service key is written: it is loaded as a dependency, never started.
- **Order.** Before rdc-winwdm starts any driver, so that a class driver's first load finds it. No restart for it alone. The copy is to a temporary name in the same folder, then a rename, so a stop midway leaves none or a whole one.
- **The record.** The install log and the uninstall's list hold that it was written, its size and its SHA-256.
- **Uninstall** (question 687): removed when it is still the bytes the install recorded or, the record lost, a file whose version resource is ours; left otherwise. `WDMHOST.SYS` and `WINWDM.386` read an image into memory and hold no file open, so it is deleted at once; a delete refused is left for the restart as the installer's other files are. This differs from question 50 ("Leave it"), which is about Windows' own file.
- **Strings** (roadmap question 30 approves the inventoried wording): the installer's `usbd.sys: installed`, `usbd.sys: the system has one (<version>); left as it is`, `usbd.sys: not removed, it is not this project's`; the version resource's company `Retro Driver Consortium`, file description `USB Driver Interface Routines (RDC)`, internal name `rdcuusbd`, original file name `usbd.sys`.

No setting is read or written; `docs/using/` gains the file's description, and `check-settings.ps1` nothing.

## 10. Sources and build

- `src/wdm/usbd/rdcu_usbd.c`: the routines, pure C against a declaration header of its own; `rdcu_usbd_drv.c`: `DriverEntry`; `rdcu_usbd.h`: the structures, offsets and constants, written from the kits as facts; `rdcu_usbd.def`; `rdcu_usbd.rc`; `README.md`. The pool is reached through two names the host test supplies.
- **The shipped image:** `scripts/build-usbd.ps1`, called by `build.ps1`: MSVC 6.0 and the NT 4.0 DDK (as `src/nt` and `src/ntwdm`; that kit has no USB header, hence the header of our own), `out\usbd\x86\rdcuusbd.sys`, aligned and marked 3.10 as `build-ntwdm.ps1` does it. The `.def` gives each undecorated name from its symbol, and the three decorated again; `lib` is given the `.def` alone, since with the object it takes the two names of one routine for one export. Two assertions are by kit: `USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE` is `PAGE_SIZE` in the 98 and 2000 kits and 0xFFFFFFFF in WDK 7.1 for Vista and later, so it is held to the first two.
- **Each kit that declares these routines compiles a check against its headers:** the Windows 98 SE DDK, the 2000 DDK and WDK 7.1, with `_USBD_` defined, a file of assertions (`sizeof` and offsets of `USBD_INTERFACE_INFORMATION`, `USBD_PIPE_INFORMATION`, `struct _URB_SELECT_CONFIGURATION`, `USBD_VERSION_INFORMATION`, `USBD_INTERFACE_LIST_ENTRY`), and the argument bytes of each export against that kit's x86 `usbd.lib`. The OSR 2.1 form of the 2000 header (`OSR21_COMPAT`, `Pipes[0]`) puts `Pipes` at the offset `Pipes[1]` has, so one image serves both; the assertion states it.
- **Compilers for the host suite:** MSVC 6.0 x86, WDK 7.1 amd64 (pointer sizes; no amd64 image), Open Watcom, and gcc under WSL while iterating. The image is built by MSVC 6.0 alone.
- **Lists:** `scripts/imports/rdcuusbd.sys-x86.allow`, two names; and an export list of 12 names the build checks, since a missing export shows only when a client fails to load.
- **PE checks in the build:** alignment, subsystem version, relocations present, the two imports, the export directory's name.

## 11. Host tests and mutants

A suite `test_usbd` in `tests/host`, with the pool supplied by the test (failing on request, its blocks guarded and counted) and the descriptor buffers against a guard.

| Case | Fixture |
|---|---|
| Parse: first, middle, last, absent, each type, a type past 255, `Start` in the middle, at the end, before the buffer, past it | A HID keyboard's, a composite's, an audio device's with class descriptors and an interface association |
| Malformed: `bLength` 0, 1, past the end; one and two bytes left; `wTotalLength` below 9; a length of 0xFFFFFFFF | Made |
| `Ex`: each of the five criteria alone, all together, -1 in each, a value above 255 | Composite |
| Old parse: 0xFF in either argument | Composite |
| Length: to the next interface, to `BufferEnd`, class descriptors counted, a malformed tail | Audio |
| `CreateEx`: 0, 1, 2 and 32 interfaces; 0, 1 and 30 endpoints; two alternates; repeated; out of order; a descriptor outside the buffer; 0xFFFF as nearly as the sizes give it and one past; pool failure; every field; every byte not set zero; `List[i].Interface` inside the URB and contiguous; walked by the rule of `rdcu_hcd_cfg.c` with `XhciPipeSelectListBytes` and by the EHCI walk's, each finding the interfaces asked for and nothing after | Made |
| `Create`: alternates other than 0 left out, gaps in the numbers, fewer than `bNumInterfaces`, each of the two allocations failing, no leak | Made |
| Version; bandwidth (0 for control and bulk; isochronous and interrupt at 0, 8, 64, 1023; low speed) | Table |
| Export names and argument bytes against the `.def` | Build script |

**Random bytes,** ten thousand runs from a recorded seed, no read outside the storage and every call ending, the storage by routine, since only two take a length of their own:

- `USBD_ParseDescriptors`: 0 to 512 random bytes ending at the guard, the length passed exact, `Start` anywhere in and around them.
- `USBD_GetInterfaceLength`: 9 or more bytes ending at the guard, `BufferEnd` the guard, or any place from the interface to it; the first 9 bytes are the caller's to have.
- `Ex` and the old parse, `CreateConfigurationRequest`: the routine reads to `wTotalLength`, which its signature makes the caller's promise, so the storage is `wTotalLength` bytes ending at the guard, at least the 9 of the configuration descriptor, the contents random but for `wTotalLength`, which is set to the storage (and, in cases of their own, to less, and below 9, with the same storage). A `wTotalLength` larger than the storage is a broken promise and is not a case.
- `CreateConfigurationRequestEx`: the interface descriptors in full (9 bytes each), any contents; it reads of the configuration descriptor nothing.

The same limits hold for the malformed row of the table and the reference reading of section 12.1.

**Mutants,** each to make the suite (or the export check) fail, run by the mutation script and recorded: the step not held to the end; a `bLength` of 1 not stopping (a `bLength` of 0 ends the walk by either of two tests, so a change of one alone is the same program); the `Ex` search beginning after `StartPosition`'s descriptor; each of the five criteria dropped (five); -1 treated as a value; 0xFF treated as a value in the old parse; `Length` counted with the padding; the padding left out of the allocation; one pipe too few, and one too many; `MaximumTransferSize` 0; `Interface` left unset; alternates other than 0 included; the size cap removed; the work list leaked; the URB not zeroed; the two version numbers swapped; bandwidth nonzero for bulk; one export left out; one decorated name misspelled; `@28` written `@24`.

### 11.1 Windows 7's four, against Windows 7's own file

Windows 7's x86 `usbd.sys`, file version 6.1.7600.16385 (section 3.4) is mapped in a 32-bit host process (GCC `-m32` on Linux), its relocations applied and its nine imports bound to host stubs: a pool whose blocks are filled with 0xA5 and whose nth allocation can be made to fail; a key whose `KeyValueFullInformation` answer is the shared file's `usbdv_query`; `IoOpenDeviceRegistryKey` that records its arguments and succeeds or answers 0xC0000034; `memset`, `memcpy`, `RtlInitUnicodeString`, `ZwClose`, `KeTickCount`. Its four exports and this file's routines are called on the same inputs and every answer is compared: the status, `*Offset` (written, NULL or not written), the allocations (count, pool type, size), the blocks freed, the bytes of `Data`, the query's length and count, the key's open and close. The harness is scratch, never tracked (it maps a Microsoft binary), and the facts it gave are recorded here and in the vector file.

The run: `USBD_QueryBusTime` with and without arguments; 2,000,000 generated configurations (seed 1208; one to four interfaces with alternates, endpoints, class descriptors and associations, then up to three byte changes, a cut, a wrong `wTotalLength` or `BufferLength`, levels 0 to 4 and 0x100 to 0x102, NULL arguments, a failing first or second allocation), the twelve buffers of 0 to 11 bytes, each at one level (its length modulo 4), 22 made cases at levels 2 and 3 (one per check and quirk of section 3.4); and the registry grid: three routes (the key, the PDO, the PDO whose open fails) by seven `KeyNameStringLength`s (0, 2, 18, 300 and three near 2^32), seven `DataLength`s (0, 1, 4, 8, 16 and two near 2^32), seven query outcomes (as the key answers, an error, a warning, an informational status), four value-name and three value lengths, and the allocation failing or not, less the cases that would allocate more than 4096 bytes or copy past the buffer. Result: no difference. 344 configuration cases (12 of each status at level 2 and at level 3 where there are, and the made cases) and 228 registry cases, with Windows 7's answers, are `tests/host/usbd_w7_vectors.h`; the cases that would read past the buffer are left out, since the suites' pools differ from the harness's there. `test_usbd` holds this file's routines to every case, the configuration's last byte at the guard, and the pool, key and open the same as the harness's; rdc-winwdm's suite holds its own to the same file (its record 0089, section 3b; the two copies compared at rdc-winwdm commit `1a562601`: one Git blob, `0f562c68038bb07e8d7906af14c8ec15fe48df85`). The suite fails on the code before section 3.4, which has none of the four, and the mutation script's 49 new suite mutants of the four and two new build mutants (`tests/usbd/mutants.py`) are each killed, 132 in all.

## 12. Readings

### 12.1 The reference reading, before the provisional choices stand

A WDM test driver, `rdcuutst.sys` (`tests/usbd`), imports the client names of `usbd.sys`, calls each over the fixtures of section 11 (a malformed one in a buffer followed by mapped memory of known bytes, so that an over-read shows and does not stop the system) and logs the answers, loaded on Windows 98 first edition, 98 SE, ME and 2000 SP4 against Windows' own file. The undecorated three are looked for where the system exports them (ME and 2000). The log is the table the code and suite are brought to, each provisional item of section 4 answered or left provisional with the reason. A run that stops a guest is itself an answer, and is recorded.

### 12.2 With this project's file (emulator readings; W1 and W2 first)

| # | System | Reading |
|---|---|---|
| 1 | NT 3.1, 3.5, 3.51, 4.0 SP1 and SP6a | The file installed, `rdcuutst.sys` hosted by `WDMHOST.SYS`: the same log as 12.1's agreed table, and the host's log naming the file as the module mapped, not the table |
| 2 | The same | Withdrawn by section 3.4: NT's own loader refuses the file, which imports `IoOpenDeviceRegistryKey` (was: the file started as a service, loads, `STATUS_SUCCESS`, stops) |
| 3 | 95 first release, OSR2, OSR 2.5 | `rdcuutst.sys` hosted by `WINWDM.386`, the same log |
| 4 | 95 OSR2 with the supplement | The installer leaves the supplement's file; what `WINWDM.386` does with a driver that imports it, before and after W5 |
| 5 | NT 4.0 and 95 OSR2 | A class driver written by others importing the three names, on `rdcuxhci.sys` and on `rdcuehci.sys`: 98 SE's `usbser.sys`, or `AX88772.SYS` where its NDIS is there, configures its device (task 15.4's "drivers written by others"); supplied by the tester, not bundled |
| 6 | NT 3.51, 95 first release | Two drivers importing it at once; one unloaded, the other goes on |
| 7 | Each system | The install matrix: none; ours older, the same, newer; 98 SE's; WINUSB's; rdc-winwdm's; an unreadable file; a folder of that name. Install, uninstall, install again; the files' bytes compared |
| 8 | NT 4.0 | The held USB Support Patch installed before and after ours: which file stands, what the uninstall does |
| 9 | 95 OSR2 | The supplement installed after ours: its setup replaces ours, and the uninstall leaves the supplement's |

### 12.3 Order of the work

1. The reference reading's driver and fixtures (12.1). 2. The routines and the suite with its mutants. 3. The image, its lists and PE checks. 4. W1, W2, W4 and W5 in rdc-winwdm by its own record. 5. Readings 1 to 6. 6. The installer's part with readings 7 to 9, with task 25.7.

## 13. Licence and provenance

Written new from the kits' headers and Learn as interface documentation (structure layouts, constants, names, documented behaviour) and from readings recorded here. Nothing is copied or adapted from WINUSB's `usbd.c`, rdc-winwdm's `usbd_legacy.c` or any Microsoft binary; the two sources were read for what they choose, as sections 4 and 5 say. rdc-winwdm's is GPL-2.0-or-later at the maintainers' decision (question 496) and could be taken with its provenance; it is not (question 688). `docs/legal-provenance.md` gains a paragraph with the code: the sources above with their SHA-256, "read, nothing taken". No kit file, library or Windows file is tracked. The supplement's version routine is recorded as F12's were, by address and constants.

## 14. Task text for the roadmap

Entered under the tasks with this record:

- **Task 25.3:** the USBD exports by this record: (a) the reference reading of Windows' own file; (b) the nine routines, their host suite and its mutants; (c) the image `rdcuusbd.sys`, its import and export lists; (d) rdc-winwdm's loaders finding the file, by its own record (W1, W2, W4 and W5); (e) the readings of section 12.2, the install matrix with task 25.7. Ticked with the task's own USB side.
- **Task 15.4:** its USBD exports are this record's (question 498); nothing of them is built for the shim or for `rdcuusb.sys`. Its test with drivers written by others for Windows 98 is reading 5.

## 15. Questions

- **Q1 (680). The exports of this project's `usbd.sys`.** (a) The nine routines, twelve names, of section 3.1; (b) WINUSB's eleven routines, with its stubs; (c) all 40 rows of `usbd.csv`. Recommended: (a): every class driver's import read is in it; a stub tells its caller something untrue, and the host-side names would serve Windows' own hub and controller drivers, which do not run here and whose arguments change by version.
- **Q2 (681). `USBD_QueryBusTime`, `USBD_GetPdoRegistryParameter` and `USBD_RegisterHcFilter`.** (a) Held back until a client that imports one is found, the driver refused at load with the name logged; (b) written properly now (the bus's answer by IRP, `IoOpenDeviceRegistryKey`); (c) stubs. Recommended: (a): no importer but Windows' hub and controller drivers was read; (b) ties the image to names NT does not export, and no client can be given a root hub PDO.
- **Q3 (682). What `USBD_GetUSBDIVersion` answers.** (a) 0x200 and 0x100 everywhere, as Windows 98 SE; (b) 0x300 and 0x100 under `WDMHOST.SYS`, which reports WDM 1.10, and 0x200 on Windows 95; (c) 0x300 everywhere. Recommended: (a): Windows 98 is what the file stands in for (`architecture.md`, "Limits"), it needs no import that asks the host, and the one Windows class driver read that asks (`usbprint.sys` of ME and later) does not use the answer; (b) follows (maintainers: "Report 1.10 (Recommended)") but makes one file answer two ways. Raised again if a driver that takes its 2000 path is found to branch on it.
- **Q4 (683). The image.** (a) One x86 file for all five systems, with NT 3.1's alignment and subsystem version and two imports; (b) one for each system; (c) no file on NT, the host's table kept. Recommended: (a): nothing in the routines differs by system; (c) is not what question 498 was answered.
- **Q5 (684). How rdc-winwdm finds the file.** (a) W1 and W2 of section 7 asked of it: the file first, its table where there is no file, never mixed, and dependency loading on Windows 95; (b) the routines linked into rdc-winwdm's hosts; (c) this project's host controller drivers publishing them. Recommended: (a): the only one in which the file does anything, and rdc-winwdm needs the dependency loader for the other stand-ins.
- **Q6 (685). The file version of this project's `usbd.sys`.** (a) Major number 0, so any real file is newer; (b) the packages' own version. Recommended: (a): Windows 95's setup puts a newer file over an older one and asks about the reverse; the packages' version may pass 4.x one day.
- **Q7 (686). `usbd.sys` on Windows 95 with the supplement.** (a) The supplement's own file is the one used, ours not installed (the maintainers' words), and rdc-winwdm asked for `ntpnp.sys` (W5); (b) ours in a private folder only `WINWDM.386` searches; (c) ours over it. Recommended: (a); (c) is against the answer to question 498; (b) is for the maintainers if reading 4 of section 12.2 shows the supplement's file cannot serve.
- **Q8 (687). The uninstall of this project's `usbd.sys`.** (a) Removed if it is ours by the recorded bytes or the version resource, else left; (b) left always, as WINUSB does. Recommended: (a): a file of ours left behind is what the next stack's installer finds in its way; a replaced one is not ours.
- **Q9 (688). Where the code of this project's `usbd.sys` comes from.** (a) Written new, from headers and documents; (b) rdc-winwdm's `usbd_legacy.c` adapted, its provenance recorded; (c) WINUSB's. Recommended: (a): a few hundred lines, with the bounds and the tolerance both to be chosen by the reference reading, which neither source was held to.

Open, not questions: the reference reading (12.1) and the provisional items of section 4; what the held NT 4.0 USB patch installs; the service packs not held.
