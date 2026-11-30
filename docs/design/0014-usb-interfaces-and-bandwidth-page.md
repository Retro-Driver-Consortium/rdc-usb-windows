# 0014 - The USB interfaces each devnode of the bus registers, and the data behind the controller's Advanced tab

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it; its questions 1 to 4 decided (section 6), each taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), [the recommended or adopted option taken, not the maintainers' own pick]. Written from the two findings of the Phase 2 and 3 exit matrix (`docs/testing/phase2-3-exit-matrix.md`, "Findings", items 1 and 2).

**Roadmap:** tasks 3.4 ("The USB device interface on every device") and 3.5 ("The controller's Advanced tab and each hub's Power tab: Windows' own pages, answered by the driver"). The hub's own Power tab, which 3.5 also waits on, is not changed here.

**What it was written from.**

- This repository at `81c6fc9` (`dev`): `src/wdm/rdcu_hcd_door.c` (`HcdDoorControllerStart`, `HcdDoorRootHubStart`, `HcdDoorHubStart`, `HcdDoorDeviceStart`, `hcdDoorConnInfo`, `hcdDoorDeviceLocked`), `src/wdm/rdcu_hcd_entry.c` (`hcdDispatchOther`), `src/wdm/rdcu_hcd_pdo.c`; rdc-usb-core `candidate/xhci98/xhci_rec.h` and `xhci_pipe.h` at `847dadefc34168ed2f8fff823678eeef21145bb9` (`src/wdm/core.commit`), read only.
- xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, read only: `src/hcd_door.c` (`HcdDoorDeviceStart`); `docs/contributing/design/13-superspeed-hcd.md`, sections 8.1 to 8.3 and 8.10 ("The USB device interface"); `docs/contributing/runs/run-38.md`, "38.7" (the stock stack's reading).
- Microsoft binaries, read statically (disassembled with WDK 7.1's `cdb.exe` and Microsoft's public symbols, or with the Capstone disassembler where no symbols were held); nothing tracked, nothing copied. By SHA-256:
  - `usbui.dll` of Windows 2000 SP4, 59,664 bytes, 5.00.2134.1 (from `I386\DRIVER.CAB`): `fc106598c6b2fe8a128e1753099b916662225ccf1aed5addd0e23399b4011313`.
  - `usbui.dll` of Windows XP (the RTM CD's `I386\DRIVER.CAB`), 67,072 bytes: `a610eee33696890d3f361a2cac5cd4df5c9fb3c4a51196791a59b0262cc93680`. XP SP3's own build was not read.
  - `usbui.dll` of Windows Vista SP2 x86, 83,456 bytes: `a4a068d049e4fbe446085e9f673577028e66a0fb15fa117e8ec188f0e4e29bd0`.
  - `usbui.dll` of Windows 7 SP1 x86, 80,896 bytes, 6.1.7600.16385: `86bcba0928ddcd0d886a5933ff26e594943b9d4253d2860eff0792a407654402`.
  - `usbport.sys` of Windows 7 SP1 x86, 284,672 bytes, 6.1.7601.17514: `abec8cc91704d13f11bfaa10c33de046653a40981e3687d601c74df0b19bcb88`.
  - `usbhub.sys` of Windows 7 SP1 x86, 6.1.7601.17514: `ac34d36dbb5649650fcd873a792ca1387ae841d4c46781c63c0d29834f9b58e9`.
  - `wmilib.sys`: Windows 98 SE (4.10.2222), `dab20a0305d604138fbd30123b96931b63ae60dd28f942a60116ba6e1b08a5a8`; Windows 2000 SP4 (`I386\WMILIB.SY_`), `94f5b7a588b8a1139d3524cbdd4d7c0356ec41b1e375055f5555b855ac7782c3`; Windows XP RTM (`I386\WMILIB.SY_`), `1f8d6cbb01ad403bc89d1e987012e2f63cdfd9c49f402f358b64b31c13e4dd14`; Windows 7 SP1 x86 (`boot.wim`, `Windows\System32\drivers`), 14,912 bytes, `6150cb202bc92b846e627f42c9c46b02cf5a5a68b9aa17c5372396873a5995c9`.
  - `usbhub.sys` of Windows 98 SE (4.10.2222), `e898b75f2449eb9e5bbcb3fadf7387c9819f1c7d2c6d49bad83d8236f46afc31`, and of Windows ME, `8b85b5c0aca452c0f5a92dabe2220a57ac392977434c070ce878b8713fc9d116`: their import tables.
  - `USBEHCI.SYS` as NUSB 3.3 carries it, `e25024b003328562f89d45d96a40e3750418331358b17882eb793d5857507750`: the registration packet it fills in `DriverEntry`.
  - `usbport.inf` of Windows 7 SP1 x86 (text): its `[ROOTHUB.Dev.NT.WMI]` section.
- The kits' headers, read, not copied: WDK 7.1 `inc\api\usbiodef.h` (the interface GUIDs, `GUID_USB_WMI_DEVICE_PERF_INFO`), `inc\api\usbioctl.h` (`USB_DEVICE_PERFORMANCE_INFO`), `inc\ddk\hubbusif.h` (`USB_DEVICE_PERFORMANCE_INFO_0`), `inc\api\wmistr.h`; the Windows 2000 DDK's `wdm.h` (`IoWMIRegistrationControl`, `IRP_MN_REGINFO`) and `wmistr.h`.

## 1. The interfaces (task 3.4)

### 1.1 What this driver registers

| Devnode | Interface, as the code stands | Where |
|---|---|---|
| The controller | `GUID_DEVINTERFACE_USB_HOST_CONTROLLER` | `HcdDoorControllerStart` |
| The root hub | `GUID_DEVINTERFACE_USB_HUB` | `HcdDoorRootHubStart` |
| An external hub | `GUID_DEVINTERFACE_USB_HUB`, registered by its FDO on its PDO | `HcdDoorHubStart` |
| A device, and a split composite device's parent | `GUID_DEVINTERFACE_USB_DEVICE` | `HcdDoorDeviceStart` |
| A function of a split composite device | none | `HcdDoorDeviceStart` refuses it |

The matrix exported only the `GUID_DEVINTERFACE_USB_DEVICE` key (`tests/guests/matrix/guest/MLEG.CMD`, `:iface`), so what it saw ("not the root hub or the hub") is the last two rows' rule, not a missing interface: the hub interface on the root hub and the hub was not looked at there.

### 1.2 What Windows' own stack registers

xHCI98's reading of the stock stack (`runs/run-38.md`, "38.7"): Windows 2000 SP4, XP SP3 and 7 SP1 x86 on QEMU's UHCI, QEMU's hub on a root port with a keyboard behind it and a mouse on another root port, the `DeviceClasses` keys exported. On all three, `GUID_DEVINTERFACE_USB_DEVICE` on the keyboard and the mouse only, `GUID_DEVINTERFACE_USB_HUB` on the root hub and the external hub only, no devnode with both; `GUID_DEVINTERFACE_USB_HOST_CONTROLLER` on the controller on XP and 7, and on no devnode on 2000 (the key absent). Windows 11's stack, read on a machine the same way, agrees (its root hub and four external hubs carry the hub interface alone). That reading is xHCI98's; it is not repeated here. Windows 98 SE and ME were not read; their pages find a devnode by its `SymbolicName` value, not by an interface (xHCI98 record 13, section 8.2).

So a hub, root or external, carries the hub interface and not the device interface on every Windows read. The expectation that a hub carries both on Windows 2000 and later is not what the stock stack was seen to do.

### 1.3 What xHCI98 3.6.0.0 does

The same as this driver, whose code is xHCI98's: its task 36.17 registered the device interface on every device PDO and every external hub's PDO, and its task 38.7, after the reading above, took it off hubs (`HcdDoorDeviceStart` returns for a PDO with `Hub` set). Its host controller interface is kept on Windows 2000 too, where the stock stack registers none (xHCI98's owner's decision): nothing on 2000 looks for it.

### 1.4 Options

- **(a) No change: the interfaces as Windows' own stack gives them** (adopted for the work). The device interface on devices and composite parents, the hub interface on the root hub and each hub, the host controller interface on the controller. Task 3.4's "every device" is then read as every device the stock stack gives the interface to; its wording is the maintainers' (question 1).
- (b) The device interface on hubs too, on every NT system. Every enumeration of `GUID_DEVINTERFACE_USB_DEVICE` (WinUSB and libusb clients, Windows 8's Devices and Printers status provider, which queries both interfaces of a container) would then see the hubs, which under the stock stack it never does.
- (c) As (b), on Windows 8 and later only. Not read on Windows 8 or 10 here; Windows 11 agrees with (a).

(a) follows the rule that the bus presents what the system's own stack presents; (b) and (c) add an interface no stock stack was seen to register.

### 1.5 What the reading adds

The matrix exports the hub and host controller interface keys too (`MLEG.CMD`, `:iface`), so that a reading shows all three rows, not one (section 4).

## 2. The controller's Advanced tab (task 3.5)

### 2.1 How each Windows' page gets its device list

The page is `usbui.dll`'s `BandwidthPage`, which `USBControllerPropPageProvider` adds on every NT system (xHCI98 record 13, section 8.3). Every build walks the same tree: `GET_ROOT_HUB_NAME` on the controller, then on each hub `GET_NODE_INFORMATION` and, per port, the connection information (`0x22040C` up to XP, `0x220448` on Vista and 7), recursing into a connection with `DeviceIsHub`. What it does with each device differs by generation.

**Windows 2000 SP4 and XP** (both builds read the same way; addresses are 2000 SP4's, and in brackets the XP RTM build's site of the same transfer-type test):

- A device's figure is computed from the connection answer's `PipeList` alone: for each pipe whose `bmAttributes & 3` is 1 (isochronous), `(wMaxPacketSize + 9) * 56 / 6` bits, times 8 for a low-speed device (`EndpointBandwidth` at `0x666B20DD`, its overhead table 0, 9, 0, 13 by transfer type; `CalculateTotalBandwidth` at `0x666B2139` [`0x5AF624D4`]); the sum as a percentage of 12,000 bits (`* 100 / 0x2EE0`). A connection with `DeviceIsHub` set or no open pipe gives none (`ComputeBandwidth`, `0x666B2180`). A device with a non-zero figure is listed.
- Interrupt pipes are not listed: each (`bmAttributes & 3` = 3) is placed in a 32-frame table at its `ScheduleOffset`, every `bInterval` rounded down to a power of two not above 32, with the same bit formula and overhead 13 (`0x666B1764` [`0x5AF6186F`]); the busiest frame's percentage plus 10 is the "System reserved" line (`0x666B759B` to `0x666B75A6`).

**Windows Vista SP2 and 7 SP1** (addresses are 7 SP1 x86's, from its symbols):

- For each connection that is not a hub, `UsbItem::EnumerateHubPorts` calls `UsbItem::GetPerformanceInfo` with the device's devnode (`0x10005E81`): `WmiOpenBlock(GUID_USB_WMI_DEVICE_PERF_INFO)`, `WmiDevInstToInstanceNameW(devinst, 0)`, `WmiQuerySingleInstanceW`; when that succeeds with at least 0x40 bytes, 0xE4 bytes of the instance (one `USB_DEVICE_PERFORMANCE_INFO`) are copied into the item (`0x10003952`). On any failure the item's copy stays zero.
- `UsbItem::ComputeBandwidth` (`0x10003533`): the sum of `AllocedInterrupt[0]` to `[5]` and `AllocedIso`, times 100, divided by `Total32secBandwidth` (or the TT's figure for the TT view); 0 when the divisor is 0; a non-zero sum that rounds to 0 is shown as 1. `UsbItemActionFindPeriodicDevicesOnController` lists every device whose figure is not 0.
- "System reserved" is 20 when the controller's `USB_CONTROLLER_INFO_0.ControllerFlavor` is 1000 or above and 10 otherwise (`BandwidthPage::Refresh`, `0x10006BA2` to `0x10006BB9`); this driver reports 1000.

Vista SP2's `usbui.dll` has the same `GetPerformanceInfo` and the same WMI calls. Windows 98 SE's and ME's pages were not read.

### 2.2 Why the matrix's lists held "System reserved" alone

- **Windows 2000 (and XP): no change is called for.** The list holds isochronous devices only. QEMU's `usb-audio` has its isochronous endpoint in an alternate setting that its class driver selects only while sound plays; nothing played during the matrix, so no device had an open isochronous pipe, and the page lists none whatever the stack. The "System reserved, 14 %" that 2000 showed is consistent with 10 plus the interrupt pipes this driver's connection answers carry (the keyboard's and the mouse's, and the hub's own if its answer lists it; a figure worked out from the formula, not read from the running page). One difference from the stock stack remains: this driver answers every pipe's `ScheduleOffset` 0, so the page puts every interrupt pipe in frame 0 and its reserved figure is the sum of them all rather than the busiest frame's; the stock `usbport.sys` spreads them. It overstates, it does not hide a device.
- **Vista and 7: the WMI data block is missing.** No device PDO of this driver is a WMI provider (`hcdDispatchOther` completes `IRP_MJ_SYSTEM_CONTROL` on a PDO untouched), so `WmiQuerySingleInstanceW` fails for every device, every figure is 0, and only "System reserved" is shown. Under the stock stack the block is answered on each device's PDO by `usbhub.sys`, from `usbport.sys`'s `USBPORTBUSIF_GetDevicePerformanceInfo`.

### 2.3 What `usbport.sys` puts in the block

Windows 7 SP1 x86's `USBPORTBUSIF_GetDevicePerformanceInfo` (`0x00028160`) fills a `USB_DEVICE_PERFORMANCE_INFO_0` (`hubbusif.h`), which carries the same fields as the WMI block:

- `Total32secBandwidth` is the controller's bus bandwidth per frame times 32 (`shl 5` of the FDO's figure). That figure comes from the miniport's registration; the EHCI miniport NUSB 3.3 carries writes 400,000 (`0x61A80`) into the field of its registration packet that follows the controller type 3 (`USBEHCI.SYS`, `0x00012F4F`). That this field is the bus bandwidth is an inference from its value and place, not a symbol read.
- `TotalTtBandwidth` is the device's TT's figure times 32 when it has one, else 0. `usbui.dll` uses 384,000 (`0x5DC00`, 12,000 times 32) when it reads 0.
- For each open endpoint of the device, by its speed and transfer type (`[endpoint+0x11C]` the speed, 2 high; `[+0x128]` the type, 0 isochronous, 3 interrupt; `[+0x11A]` the period, a power of two):
  - full and low speed: the endpoint's bandwidth in bits per frame, which `USBPORT_CalculateUsbBandwidth` (`0x0001B7EB`) gives as `(wMaxPacketSize + 13) * 56 / 6` for an interrupt endpoint and `+ 9` for an isochronous one, times 8 at low speed - the formula 2000's page uses; an interrupt endpoint's bits times 32, 16, 8, 4, 2 or 1 for a period of 1, 2, 4, 8, 16 or 32 frames, added to `AllocedInterrupt[n]`, n the period's exponent; an isochronous endpoint's bits times 32 added to `AllocedIso`;
  - high speed: the miniport's figure for the endpoint (`MPx_QueryEpBandwidthData`) times 8, times 256, 128, 64, 32, 16 or 8 for a period of 1 to 32 microframes, added to `AllocedInterrupt[n]` or `AllocedIso`; a period whose exponent is 6 or more adds nothing. `USBPORT_CalculateUsbBandwidth`'s own high-speed figure is `wMaxPacketSize + wMaxPacketSize / 16` plus 125 or 145 bytes for an interrupt endpoint and 118 or 138 for an isochronous one, the pair chosen by the endpoint's direction field (which value means IN was not read). What EHCI's `MPx_QueryEpBandwidthData` answers was not read.
- The byte and URB counters come from the device's own counters; the rest of the block (description, speed, idle states) was not followed.

### 2.4 Options

- (a) No change; the Vista and 7 page lists no device under this driver, and the record says why.
- **(b) Each device PDO a WMI provider of `GUID_USB_WMI_DEVICE_PERF_INFO` on Windows Vista and later, the block computed from the device's open pipes as `usbport.sys` computes it** (adopted for the work; section 2.5). The PDOs that carry `GUID_DEVINTERFACE_USB_DEVICE` (a device, a split composite device's parent), which are the devnodes the page asks for: a connection's driver key is its devnode's, and a split device's is its parent's.
- (c) As (b) on every NT system. 2000's and XP's pages never query the block, and their stock hubs do not register it (the GUID first appears in the Vista-era kits), so it would be an interface with no reader there.
- Not proposed: answering a spread `ScheduleOffset` on 2000 and XP to make their "System reserved" figure the busiest frame's. The xHC schedules its periodic endpoints itself and reports no offset; any offset answered would be invented.

### 2.5 The design of (b)

**Registration.** `IoWMIRegistrationControl(pdo, WMIREG_ACTION_REGISTER)` at the PDO's successful start, beside the device interface (`HcdDoorDeviceStart`), when `IoIsWdmVersionAvailable(6, 0)` is TRUE (Vista and later); `WMIREG_ACTION_DEREGISTER` at the stop, the surprise removal, the removal and the PDO's deletion (`HcdDoorDeviceStop`), once. `IoWMIRegistrationControl` is a Windows 98 SE and ME export (both systems' `usbhub.sys` import it), so the one x86 image keeps loading there, where it is never called. `wmilib.sys` is not used: it would add a module import, and 98 SE has it only beside its USB stack.

**The IRPs** (`IRP_MJ_SYSTEM_CONTROL` on a device PDO whose `ProviderId` is the PDO and whose registration is on; any other is completed untouched, as today), under the PDO's `Busy` count as its power dispatch is (the stop and removal wait it out):

- `IRP_MN_REGINFO` and `IRP_MN_REGINFO_EX`: one `WMIREGINFOW` with one `WMIREGGUIDW`: the GUID, `WMIREG_FLAG_INSTANCE_PDO`, one instance, the PDO; the driver's registry path (`\Registry\Machine\System\CurrentControlSet\Services\` and the driver object's service key name) as the counted string the header points at; no MOF resource. A buffer too small receives the size needed in its first ULONG, with `STATUS_BUFFER_TOO_SMALL`, as `wmilib.sys` answers. The PDO is referenced (`ObReferenceObject`) once per answer that names it: XP's and 7's `wmilib.sys` reference the PDO of every `WMIREG_FLAG_INSTANCE_PDO` entry they build (an `ObfReferenceObject` in the entry loop, XP RTM `0x000107D8`, 7 SP1 `0x0001427A`), so the system releases that reference; 98 SE's and 2000 SP4's do not import `ObfReferenceObject` at all, which is one reason the registration is kept to Vista and later.
- `IRP_MN_QUERY_SINGLE_INSTANCE` (instance 0) and `IRP_MN_QUERY_ALL_DATA` (one fixed-size instance): the block below; a buffer too small answered with a `WNODE_TOO_SMALL` and success, as `wmilib.sys` answers; another GUID `STATUS_WMI_GUID_NOT_FOUND`, another instance `STATUS_WMI_INSTANCE_NOT_FOUND`.
- `IRP_MN_CHANGE_SINGLE_INSTANCE` and `IRP_MN_CHANGE_SINGLE_ITEM`: `STATUS_WMI_READ_ONLY`, the block being read-only. Any other minor function: `STATUS_INVALID_DEVICE_REQUEST`. The routes and sizes are pure (`rdcu_perf.h`, `RdcuPerfWmiRoute` and the size helpers) and tested on the host.

**The block**, 0xE4 bytes at `usbioctl.h`'s offsets, from the device record's open pipes (`Closed` clear) read under the controller lock as the door reads them (`hcdDoorDeviceLocked`); the arithmetic is pure and lives in `src/wdm/rdcu_perf.h`, tested on the host:

| Field | Answered |
|---|---|
| `AllocedInterrupt[n]`, `AllocedIso` | per periodic pipe, as section 2.3 has `usbport.sys`, with three differences: a high-speed or SuperSpeed pipe's bytes per service interval are `usbport.sys`'s own high-speed formula per transaction (`wMaxPacketSize + wMaxPacketSize / 16 + 145` for interrupt, `+ 138` for isochronous: the larger of each pair), times the transactions (1 + the high-speed additional transactions, or for SuperSpeed the Max ESIT Payload divided by `wMaxPacketSize`, rounded up), because EHCI's own figure was not read; a period is the endpoint's own (`bInterval` rounded down to a power of two at full and low speed, `2^(bInterval-1)` microframes at high speed and SuperSpeed), the bits scaled to 32 ms exactly (at least 1 when not 0) and filed under the exponent with 5 as the last, where `usbport.sys` caps or drops longer periods; and the sum is held to `Total32secBandwidth` (the fields cut in order), so the page's percentage stays at or below 100 and its own multiplication by 100 does not overflow |
| `Total32secBandwidth` | 12,800,000: 400,000 times 32, the EHCI figure, because the bus reports itself a USB 2.0 controller (`ControllerFlavor` 1000) |
| `TotalTtBandwidth` | 384,000 (12,000 times 32) for a full- or low-speed device, which an xHC serves through a TT of its own or a hub's; 0 otherwise |
| `DeviceSpeed` | 0 low, 1 full, 2 high; a SuperSpeed device 2, as the `_EX` connection answer reports it on every NT target |
| The byte and URB counters, `DeviceDescription`, the latency, error and idle fields | 0: the bus keeps no such per-device counts |

So a full-speed keyboard (8-byte interrupt endpoint, 10 ms) answers `AllocedInterrupt[3]` = 196 * 4 = 784 bits per 32 ms, which the page shows as 1 %, as it would under the stock stack.

**The GUID's security.** Windows 7's `usbport.inf` gives `GUID_USB_WMI_DEVICE_PERF_INFO` read access for users and full access for administrators, so that a page in a non-elevated Device Manager can read it: its `[ROOTHUB.Dev.NT.WMI]` section has `WMIInterface = {66C1AA3C-499F-49a0-A9A5-61E2359F6407},,WMIGuidSecurity_AllReadAdminFul`, and that section `security="O:BAG:BAD:(A;;GA;;;BA)(A;;GA;;;LS)(A;;GA;;;NS)(A;;GA;;;SY)(A;;GR;;;BU)"` (read from Windows 7 SP1 x86's `usbport.inf` as xHCI98's tools folder holds it extracted, `tools\win7-x86-extracted\ui\usbport.utf8.inf`; not tracked). That setting is made when Windows installs any root hub of its own. Under question 3 this package's INFs write the same string, so that it does not depend on Windows' own root hub having been installed: a `[RootHub.Dev6.NTx86.WMI]` section (`[RootHub.Dev6.NTamd64.WMI]` in the 64-bit INF) with that `WMIInterface` line and a class section holding the `Security` string. The syntax is WDK 7.1's `tools\coinstallers\wmiinst.htm`: "The [DDInstall.WMI] section is supported on Windows Server 2003 and later. The co-installer is only required to support this syntax on Windows 2000 and Windows XP." So Vista and later process it themselves and no co-installer is shipped (`WMIInst.dll` is a Microsoft binary, and this package carries none). Only the NT 6.x root hub section carries it: Windows 98 SE and ME install the root hub from `[RootHub.Dev]`, 2000 and XP from `[RootHub.Dev.NTx86]`, XP x64 from `[RootHub.Dev.NTamd64]`, and an install section's `.WMI` suffix is looked up only for the install section chosen, so those systems never read it.

## 3. What changes, what stays

- Changes: on Vista and later, each device PDO and composite parent PDO is a WMI provider of one data block; `IRP_MJ_SYSTEM_CONTROL` on a device PDO is answered for that block; one import (`ntoskrnl.exe!IoWMIRegistrationControl`) on both architectures; `src/wdm/rdcu_perf.h` and its host suite; the matrix's `:iface` exports three interface keys; the NT 6.x root hub sections of both INFs carry the GUID's security (question 3).
- Stays: every interface registration (section 1, option (a)); the connection answers and `ScheduleOffset` 0 on 2000 and XP; everything on Windows 98 SE, ME, 2000 and XP but the one import, which those systems export; the root hub's and hubs' WMI handling (they register none).

## 4. How it will be tested

- The host suite `tests/host/test_perf.c`: the block's size and offsets against `usbioctl.h`'s, the full- and low-speed formula against the figures of 2000's page and `usbport.sys`, the periods and their exponents, the high-speed and SuperSpeed arithmetic, the cut to the total, and the example of section 2.5.
- Both architectures built, release and qemu flavours, and the import gate (`scripts/check-imports.ps1`) with the new row.
- Emulator readings with the matrix rig (`tests/guests/matrix/run_matrix.py`) on Windows 2000 and 7: the three interface keys (devices only with the device interface; the root hub and the hub with the hub interface; the controller with the host controller interface), and the controller's Advanced tab: on 7, the keyboard and the mouse behind the hub listed beside "System reserved"; on 2000, the list as before (no isochronous pipe open). Recorded in `docs/testing/`, called emulator readings, single.
- Read: `docs/testing/usb-interfaces-and-bandwidth-page.md` (branch `wt/hubif`, emulator readings, single): on 2000 and 7 the interfaces as section 1 has them, and 7's Advanced tab listing the keyboard and the mouse at 1 % each; 2000's as before.

## 5. Order of work

1. This record (no code).
2. `rdcu_perf.h` and its host suite; then the PDO's registration and IRPs in `rdcu_hcd_door.c`, the dispatch in `rdcu_hcd_entry.c`, the PDO's two fields in `rdcu_hcd.h`, the import rows; both builds and the gate.
3. The matrix's `:iface` change; the readings on 2000 and 7; the test record.
4. The root hub INF line (question 3, decided yes).

## 6. Questions for the maintainers, and what was decided

1. **Task 3.4's reading.** (a) "Every device" as the stock stack gives the device interface: devices and composite parents, the hubs with the hub interface (adopted for the work); (b) the device interface on hubs as well, on every NT system; (c) on hubs on Windows 8 and later only. The task's wording is the maintainers'. **Decided: (a)**, taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), an independent review agreeing; [the recommended or adopted option taken, not the maintainers' own pick].
2. **The Vista and 7 Advanced tab.** (a) No change; (b) a WMI provider of `GUID_USB_WMI_DEVICE_PERF_INFO` on each device PDO on Vista and later (adopted for the work); (c) the same on every NT system. **Decided: (b)**, taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), an independent review agreeing; [the recommended or adopted option taken, not the maintainers' own pick].
3. **The GUID's security line in this package's INF** for Vista and later: (a) yes, Windows' own string (proposed); (b) no, rely on Windows' own root hub having set it. **Decided: (a), yes**, taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), an independent review agreeing; [the recommended or adopted option taken, not the maintainers' own pick]; implemented as section 2.5 says, with no co-installer.
4. **High-speed figures.** (a) `usbport.sys`'s own high-speed formula, the larger overhead of each pair (adopted for the work); (b) read EHCI's `MPx_QueryEpBandwidthData` first and take its figure. The page shows a percentage of 12,800,000 bits per 32 ms, so either gives 1 % for most devices. **Decided: (a)**, taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), an independent review agreeing; [the recommended or adopted option taken, not the maintainers' own pick].
