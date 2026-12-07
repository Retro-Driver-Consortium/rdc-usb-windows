# 0016 - rdcuehci.sys's device layer

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Written for task 24.5 of the roadmap, where record 0015 asks for "a record of its own where it changes what record 0015 says". Its questions (section 13) are roadmap questions 240 to 244, and section 14's, added for issue 0018, questions 560 to 567, each decided under the maintainers' standing instruction by its recommended option, an independent review agreeing; not by the maintainers' own choice. Section 15's, added for a client's configuration (rdc-usb-core record 0071, section 10), are roadmap questions 1828 to 1830. Section 9's user-mode interfaces are designed in record 0020 (agreed; roadmap questions 520 to 529).

**Roadmap:** Phase 24, task 24.5 (the device layer: device PDOs with Windows' hub ids, the URBs, the port requests and the USBDI interface the class drivers of these systems send, composite devices split, hubs as the driver's own devnodes, the names Device Manager shows). It leaves to task 24.6 the companions and the controller's sleep, to task 24.8 the package and the user documents, and to rdc-usb-core the proposals of record 0015, section 10, that this record does not withdraw.

**What it was written from.**

- This repository at `333d985` (`dev`): `AGENTS.md`; `docs/roadmap.md` (Phase 24, questions 167, 168, 187 to 190); design record 0015; `src/wdm/ehci` (the first image, task 24.4) and `docs/testing/rdcuehci-first-image.md`; `src/wdm/rdcu_hcd_pdo.c`, `rdcu_hcd_urb.c` and `rdcuxhci.inf` (the composite parent and the requests `rdcuxhci.sys` serves); `scripts/arrival-nt` (the arrival of WINUSB 1.4's NT side); `docs/gap-analysis/facts-ehci2.md`, F13 (the class drivers' USBDI versions; 98 SE's composite split); `docs/gap-analysis/wdm9x.csv` (what Windows 98 first edition registers).
- rdc-usb-core at `ff006f8`, the commit `src/wdm/ehci/core.commit` pins, read only: `src/include/usbnt.h`, `usbos.h`; `src/common/usbenum.c` (`Enumerate`, `ChooseConfig`, `UsbDevDetach`), `usbclass.c` (the class table); `candidate/xhci98/xhci_func.c` and `xhci_func.h` (the composite split of `rdcuxhci.sys`, its pure half).
- WINUSB 1.4 (its NT line, as it stood at 1.3), https://github.com/ages2001/USBNT, commit `bf571d257a2d3527edfa154f171f9290072ec799`, as rdc-usb-core's mirror holds it, read only: `src/usbdi.c` (2,694 lines), `src/wdmmain.c`, `src/wdmbus.c`, `src/wdmtree.c`, `src/wdm.h`, `src/usbsleep.h`.

## Decided

- **Where the device layer comes from** (roadmap question 167): WINUSB 1.4's Windows 2000 and XP side, adapted to WDM 1.0 and Windows 98 first edition's imports and to the per-controller tree, each request checked against what `rdcuxhci.sys`'s layer does on the same systems. Decided under the maintainers' standing instruction.
- **The tree** (roadmap question 168): per controller, the FDO, a root hub PDO bound to the driver again, hubs and composite parents as its own devnodes, devices with Windows' hub ids. Decided under the maintainers' standing instruction.

## 1. What this record changes in record 0015

- Section 3.1's table stands. Its sentence on why composites are split ("98 SE has no `usbccgp.sys`") is replaced by the reason F13 gives: 98 SE does split composites, through `usbhub.sys` (`USB\COMPOSITE` bound to `[Composite.Dev]`), but Windows' hub driver is never in `rdcuehci.sys`'s tree (record 0015, section 4), so the split is the driver's on every system, one behaviour everywhere. Record 0015 is reworded to say so.
- Section 3.4's "Not reused" stands for `rdcuxhci.sys`'s device layer as a whole; this record reuses one part of it, the composite split's pure half (`xhci_func.c`, section 5).
- Section 10's P4 and P5 are answered here (section 8): neither needs rdc-usb-core.
- Section 3.2's list of port requests is narrowed for this step to what WINUSB 1.4 serves (section 4.3); the others wait for a reading that a class driver of these systems sends them.

## 2. The tree

| Devnode | Made by | Bound to | Its parent | Ids |
|---|---|---|---|---|
| Root hub | the controller FDO (first image) | `rdcuehci.sys` | the controller | `USB\RDCUEHCI_ROOT_HUB` |
| A hub | `rdcu_ehci_tree.c` | `rdcuehci.sys` | the root hub or a hub | device id `USB\RDCUEHCI_HUB&VID_v&PID_p`; hardware ids that with `&REV_r`, then without, then `USB\RDCUEHCI_HUB` |
| A composite device | `rdcu_ehci_tree.c` | `rdcuehci.sys` | the root hub or a hub | `USB\RDCUEHCI_COMPOSITE&VID_v&PID_p` and its forms, as the hub's; no compatible id |
| A device | `rdcu_ehci_tree.c`, from `usbdi.c`'s function | Windows' class driver | the root hub or a hub | Windows' hub ids (section 6) |
| A function of a composite | the same | Windows' class driver | its composite | Windows' hub ids with `&MI_nn` |

The ids of the hub and the composite follow `rdcuxhci.sys`'s (`XhciFuncParentId`, `XHCI_ID_COMPOSITE`) with this driver's prefix: no system INF names them, so only `rdcuehci.inf` binds them, and no compatible id brings Windows' hub or composite driver back over a devnode this driver serves.

**Which devices.** The core enumerates every device on the EHCI's root ports and behind its hubs (rdc-usb-core's `Enumerate`) and serves each hub itself (`usbhub.c`). `rdcuehci.sys` registers no class driver of its own with the core, so every interface of every device is offered to Windows (`USB_DEV.NativeIf` stays 0). For each device the core has made ready (`Ready`, not `Gone`): a hub becomes a hub devnode; any other device becomes one device devnode, or, when the composite split of section 5 splits it, a composite devnode with one function devnode per function.

**Its parent.** A device with no parent hub (`USB_DEV.Parent` NULL) is the root hub's child, the root hub of the controller FDO whose register window is the device's controller's (`USB_HC.MmioPhys`); a device behind a hub is that hub's devnode's child; a function is its composite's child. A devnode whose parent's devnode does not exist yet waits, unlisted, until it does.

**Lifetime.** Each devnode is listed in its parent's `BusRelations` while the core holds the same attach of its device (`USB_DEV.Index` and `Gen`; for a device devnode, `usbdi.c`'s function not dead). When it leaves, its parent's relations are invalidated; the PnP manager then removes it and the remove deletes it. A remove of a devnode still listed (a disable) keeps it, as the WDM bus rule asks and the root hub's PDO already does. Every devnode is made and changed by the worker, and every list is read and changed under the core's mutex (section 7).

## 3. What arrives from WINUSB 1.4, and how

Of the four files question 167 names, **`usbdi.c` arrives** (38 permitted regions at the first build, each with its reason) and the other three do not (question 240):

- `usbdi.c` is the device layer proper: the URBs, the port requests, the USBDI bus interface, a device's ids and names, which of a device's interfaces go to Windows, and the PDO's Plug and Play and power answers. It speaks the core's `USB_DEV`, `USB_PIPE` and `USB_XFER` as rdc-usb-core carries them, and calls nothing of WINUSB 1.4's own class drivers but four reset hooks (section 4.2).
- `wdmmain.c` is WINUSB 1.4's driver entry, its controller FDO and its worker: the first image already has these (`rdcu_ehci_pnp.c`), on the core and seam this driver uses.
- `wdmbus.c` is WINUSB 1.4's one device bus (`USBNT\Bus`) with every device under it: question 168 chose the per-controller tree instead.
- `wdmtree.c` holds WINUSB 1.4's nodes for the devices it drives itself (hubs, keyboards, disks) under the controllers; here every non-hub device goes to Windows and the nodes are this driver's hubs and composites. Its pattern (a hub node's FDO answering the relations of the devices on its ports) is followed in the new `rdcu_ehci_tree.c`; no line of it is taken.

`usbdi.c` arrives as `src/wdm/ehci/usbdi.c` by `scripts/arrival-nt`'s tool, with a plan of its own (`ehci-usbnt.json`) and permitted differences of its own (`ehci-permitted-differences.json`), its manifest `src/wdm/ehci/ARRIVAL.tsv`, and a row in `legal-provenance.md`'s "Code that has arrived", as `src/nt`'s files arrived. The file first arrives as written (only its line endings changed); each change after is a permitted region with its reason, recorded by the tool's `regions` command and held by its `check`.

## 4. The URB layer, and what changes in it

### 4.1 What stands as WINUSB 1.4 has it

Transfers on the core's pipes, asynchronous; data through contiguous buffers below 4 GB refilled by the worker, in 64 KB pieces for bulk and interrupt pipes; the default pipe one queue per device for all its functions; configuration and pipe changes in the worker; cancel never completing inside `IoCancelIrp`; `SELECT_CONFIGURATION` setting the configuration again on the device (section 8, P5); every URB function of `Urb()` with its answer; `GET_PORT_STATUS`, `RESET_PORT`, `CYCLE_PORT`, `ENABLE_PORT`, `GET_HUB_COUNT` and `GET_BUS_INFO`; the USBDI bus interface, versions 0 and 1 with `IsDeviceHighSpeed`, which is what F13 reads XP's `usbstor.sys` asking for and no class driver of 98 SE, ME or 2000 asking at all (corrected: `usbaudio.sys` of ME and XP asks for version 0 and `usbvideo.sys` of XP SP3 for version 1; no class driver of 98 SE or 2000 asks; `gap-analysis/facts.md`, F12, "read since", Part B); the device text and the location text.

### 4.2 The changes, each a region with its reason

| Where | Change | Why |
|---|---|---|
| The includes | WINUSB 1.4's `wdm.h`, `sdcard.h`, `usbvideo.h`, `usbaudio.h`, the XP kit's `usb.h` and `usbbusif.h` become `rdcu_ehci_usbdi.h`, with the 2000 DDK's `usbdi.h` and `usbioctl.h` | The image builds with the 2000 DDK (record 0015, section 3.4), which has neither `usb.h` nor `usbbusif.h`; the header declares what `usbdi.c` needs that the kit lacks (the bus interface's structures as `rdcu_hcd_urb.c` declares them, the XP URB functions and statuses), and the host's services named as WINUSB 1.4's host named them |
| Buffers | `MmAllocateContiguousMemory` in place of `MmAllocateContiguousMemorySpecifyCache`; a buffer given back is not freed while the core's memory is kept | 98 first edition registers no `MmAllocateContiguousMemorySpecifyCache` (`wdm9x.csv`); EHCI has no 64 KB boundary rule for a transfer's pages (EHCI 1.0, section 3.5: a qTD's five page pointers); and a buffer a kept controller may still reach is never freed (rdc-usb-core record 0015; `UsbShutdown`) |
| A client's buffer | `MmGetSystemAddressForMdl` in place of `MmGetSystemAddressForMdlSafe` | The kit's `Safe` macro calls `MmMapLockedPagesSpecifyCache`, which 98 first edition does not register; `MmMapLockedPages`, which it does, is what `rdcuxhci.sys`'s x86 image uses |
| A configuration or pipe job at `DISPATCH_LEVEL` | `ExQueueWorkItem`, with a count of jobs queued that the unload waits on, in place of `IoAllocateWorkItem` | 98 first edition registers no `IoAllocateWorkItem`; the count keeps the image loaded while a queued job holds none of its device objects |
| `UsbdiInit` | `PsGetVersion`, the settings `UsbPdo`, `WindowsCamera` and text-mode Setup gone; the detach hook kept | 98 does not register `PsGetVersion`; the build it read chose only between WINUSB 1.4's composite answers, which section 5 replaces; this driver has no camera driver of its own and no text-mode Setup role (question 172); a setting not written by the INF and documented is not read (`AGENTS.md`) |
| Which interfaces go to Windows (`Plan`) | A hub stays the core's; any other device goes whole, or split by `XhciFuncSplit` into its functions, each with its interface mask | Section 5 |
| A function's configuration descriptor (`BuildCfg`), its class and the check of an interface request | `XhciFuncConfig`; the class `XhciFuncSplit` read; `XhciFuncSetupAllowed` | Section 5 |
| The compatible ids (`ClassIds`) | No bare `USB\Class_01` for a USB Audio 2.0 or 3.0 triple (`XhciFuncCompatCount`) | Section 6 |
| The status of a cancelled URB (`NtStatusOf`, and `rdcu_ehci_usbdi.h`) | The system's own: 0x00010000 on 98 SE and ME, 0xC0010000 on 2000 and XP, told by the WDM version at `DriverEntry`; the cancelled test made first, since 98's value carries no error bit | `rdcuxhci.sys`'s default (`RdcUsbCancelStatus` 1, `rdcu_hcd_ctl.c`), without the setting |
| Two arguments of `Control` | Cast to the parameters' types | MSVC 6.0 builds the file with no warning (C4761); no value changes |
| The instance id | The serial number when it is usable, with `&` and the function's first interface number as two hex digits for a function; else the port on the parent, in decimal, with those two hex digits appended directly for a function (`XhciFuncInstanceId`: `1201` for port 12, interface 1) | Question 242 |
| `IRP_MN_QUERY_CAPABILITIES` | A caller that sets neither `Version` nor `Size` is answered | Windows 98 SE's `hidclass.sys` sends both 0 with a whole structure; `rdcuxhci.sys` answers it, and so does this driver's root hub (`rdcu_hcd_rh.c`, `rdcu_ehci_pnp.c`) |
| The controller's sleep (`usbsleep.h`) | Not included | It serves WINUSB 1.4's controller sleep, which here is task 24.6 (record 0015, section 5.4) |
| The tree's view of a function | One function appended that gives the tree a function's device, attach, port and whether it is whole | The tree places each devnode under its parent (section 2) |

WINUSB 1.4's own class drivers' reset hooks (`HidResetInterfaces` and the rest) are declared in `rdcu_ehci_usbdi.h` as answering "no interface, nothing to do", which is true here: no class driver of the core's is registered, so `NativeIf` is 0 for every device. `WdmNameDriverless` and `WdmNameUsbFunction`, which write a driverless node's name and usbccgp's functions' names into the registry, do nothing here: a driverless devnode shows the description `IRP_MN_QUERY_DEVICE_TEXT` gives, and usbccgp is never loaded on this driver's devnodes.

### 4.3 Checked against `rdcuxhci.sys`

| Request | `rdcuxhci.sys` | Here |
|---|---|---|
| The URB functions of the USB 1.1 and 2.0 kits | Served | Served, as WINUSB 1.4 serves them |
| `URB_FUNCTION_CONTROL_TRANSFER_EX` (0x32) | Served (record 0005) | Refused as an unknown function: it is Vista's, not sent by these systems' class drivers |
| `GET_MS_FEATURE_DESCRIPTOR` | Refused | Served, as WINUSB 1.4 serves it: a vendor request with the feature as `wIndex`. Windows' own stack serves it on XP; the request is the device's to refuse |
| A request to a sibling's interface from a function | Refused (`XhciFuncSetupAllowed`) | Refused alike: usbccgp refuses it (`rdcuxhci.sys`'s reading), and the sibling's driver owns that interface |
| `GET_PORT_STATUS`, `RESET_PORT`, `CYCLE_PORT`, `ENABLE_PORT`, `GET_HUB_COUNT`, `GET_BUS_INFO` | Served | Served |
| `GET_ROOTHUB_PDO`, `GET_CONTROLLER_NAME`, `GET_HUB_NAME`, `GET_DEVICE_HANDLE`, `SUBMIT_IDLE_NOTIFICATION` | Served or held (corrected by record 0020, section 1: `rdcu_hcd_urb.c` refuses the first three with `STATUS_NOT_SUPPORTED` and serves the last two) | `STATUS_NOT_SUPPORTED`, as WINUSB 1.4 answers. Windows' hub driver sends the first, and it is not in this tree; the others are user-mode names (section 9) or XP and later; each comes in when a reading shows a class driver of these systems sending it |
| `USB_BUS_INTERFACE_USBDI` | Versions 0 to 3 | Versions 0 and 1 (F13: version 1 covers every request read; corrected by `gap-analysis/facts.md`, F12, "read since": version 0 is asked by `usbaudio.sys` of ME and XP, so both versions are needed) |

### 4.4 Notes from WINUSB 1.4-pre (not decisions)

WINUSB 1.4-pre's `src/nt/src/usbdi.c` was compared with WINUSB 1.4's, from which `src/wdm/ehci/usbdi.c` arrived (roadmap, "Learned from WINUSB and WINUSB 1.4", "Read again: WINUSB 1.4-pre", the `usbdi.c` table: 29 hunks, each with its line there and here). Nothing in this record changes (roadmap question 501). Most of the differences come with WINUSB's queued transfers and URBs on the caller's pages. Three are notes for this record:

- **A request aborted for another** (that table's row 7): here, a request that starts while the worker's cancel of the request before it is still to run can be aborted and completed cancelled although nobody cancelled it; WINUSB starts it again. A path for issue 0016's next reading.
- **The controller name** (row 13): `IfBusInfo` here still answers `L"USBNT"` at level 1, the name `usbvideo.sys` asks for (line 1627); section 6's names do not cover it.
- **The composite split** (rows 19 to 21): WINUSB now gives Windows 2000 a device whose device descriptor names a class as one function, which `XhciFuncSplit` already does here on every system (section 5); and it joins a CDC communications interface with the data interface after it where no association descriptor joins them, which `XhciFuncSplit` does not.

## 5. The composite split: `rdcuxhci.sys`'s pure half

The split, a function's configuration descriptor, the interface-request check, the compatible-id count and the instance id are `rdcuxhci.sys`'s, from rdc-usb-core's `candidate/xhci98/xhci_func.c` at the pinned commit, built into this image by path as `src/wdm` builds it (question 241). `XhciFuncSplit` splits as Microsoft's composite parent does (two interfaces or more, and device class 0 or `EF/02/01`), grouping by interface association, else by the positional audio rule, else one interface per function; a device it leaves whole (`XHCI_FUNC_NO_SPLIT`, more than 16 functions, or a malformed configuration) goes whole. WINUSB 1.4's own grouping (`Plan`, its contiguous `First` and `Count`) gives way to the function's interface mask. One behaviour on every system: the same split `rdcuxhci.sys` makes on the same devices.

A function's view presents one configuration at index 0, with the interfaces the split gives it. A standard device request for a configuration descriptor at index 0 is answered from that filtered copy when it is available. The filter applies to that one configuration, so requests for other configuration indices go to the device and its answers are returned unfiltered.

The composite's devnode is this driver's (`USB\RDCUEHCI_COMPOSITE`), its relations its functions; it carries no compatible id, so neither usbccgp (ME, XP) nor 98 SE's `usbhub.sys` composite role binds over it (F13).

## 6. Ids and names

- **Device ids, hardware ids, compatible ids** of a whole device: WINUSB 1.4's (`USB\VID_v&PID_p&REV_r`, `USB\VID_v&PID_p`; `USB\Class_c&SubClass_s&Prot_p`, `&SubClass_s`, `USB\Class_c` from the device's class, or from its first interface where the device's class is 0 or `EF`; on the NT family a device of class 02 from its first interface, and `USB\COMPOSITE` for a composite of one configuration alone, by `src/wdm/rdcu_usbid.c`, record 0251), with `rdcuxhci.sys`'s rule that a USB Audio 2.0 or 3.0 triple carries no bare `USB\Class_01` (`XhciFuncCompatCount`), as record 0015, section 3.2 carries every decision of `rdcuxhci.sys` over. A function's: the same with `&MI_nn`, its class the split's (an association's, else its first interface's).
- **Instance ids** (question 242): the serial number string when it is usable (WINUSB 1.4's `SerialOk`), with `UniqueID` set, so a device moved to another port keeps its devnode; else the port number on the parent devnode, in decimal, which the PnP manager makes unique by the parent. A function adds its first interface number as two hex digits: after `&` behind a serial number (`AB12&01`), directly behind a port (`1201` for port 12, interface 1), as `XhciFuncInstanceId` writes them and `test_ehci` holds. WINUSB 1.4's form (controller index, root port, port, depth) is not used: the core numbers its controllers in the order its discovery finds them, which changes when a controller stops and starts (question 189), and a changed instance id is a new device to Windows, a new install on 98.
- **Device text**: WINUSB 1.4's (`FuncName`): the product string, else the maker's and the class, else the class and the ids; a function names its interfaces. The hub's and the composite's: the INF's names, "USB 2.0 Hub (RDC)" and "USB Composite Device (RDC)" (question 174), and the product string as the device text.

## 7. The worker, the locks and the IRQL

- **The core's mutex** (`rdcu_ehci_pnp.c`) serialises the core, as in the first image, and now also the tree. WINUSB 1.4's `WdmRunInWorker` is served by it: the function runs at `PASSIVE_LEVEL` holding the mutex, at once when the calling thread already holds it (the worker, or a PnP start inside a transfer's completion), so a class driver that sends a configuration request from a completion routine does not deadlock.
- **The worker** runs, each pass with the mutex: the core's tick and its worker iteration as before, then `UsbdiService` (cancelled requests completed, buffers refilled, requests waiting for a buffer or the default pipe started, the functions to give Windows planned), then the tree's pass (devnodes made, placed and dropped, parents' relations invalidated). It is woken by the core's change notice (`OsNotifyChange`) and by `usbdi.c`'s wake.
- **`usbdi.c`'s own lock** (`UdLock`) stands as WINUSB 1.4 has it, taken before the core's `OsLock`, never after.
- **`BusRelations`** of the root hub, a hub or a composite is answered by its FDO from the tree's list under the mutex, at `PASSIVE_LEVEL`.
- The IRQL rule of `AGENTS.md`: every new function states its IRQL and whether its caller holds a lock; `usbdi.c` gets its statements after the arrival, file by file (task 2.10's rule for arriving code), each region that changes a function adding its own.

## 8. Record 0015's P4 and P5

- **P4, the binding hooks** (question 243): not needed. The host registers one generic client in the core's class table (`USB_CLASS_NONE`, `usbclass.c`), whose `Detach` the core calls for every device as it leaves (`UsbDevDetach`, before the device is released) and whose `Arrival` follows each device's binding; the detach calls `usbdi.c`'s detach hook, which ends the device's requests and closes its pipes. No interface is claimed, so every device is offered to Windows.
- **P5, a device left unconfigured** (question 243): not needed. The core configures each device as it enumerates it (`ChooseConfig`, `SET_CONFIGURATION`); `usbdi.c` answers `SELECT_CONFIGURATION` by setting that configuration again and opening the interfaces asked for, and `SELECT_CONFIGURATION` with no descriptor by setting configuration 0, as WINUSB 1.4 does on 2000 and XP. A composite function presents the core's choice at index 0 as in section 5. For a whole device, a standard device request for a configuration descriptor at index 0 is answered from the enumeration copy when it exists, the enumeration index was nonzero and the active configuration value equals the enumeration value (section 15). Other configuration descriptor requests go to the device.

## 9. Not in this step

Each named in the roadmap's task 24.5 as still to do (question 244):

- the user-mode interfaces: the hub interface (`GUID_DEVINTERFACE_USB_HUB`) on the root hub and each hub with the requests the USB Tree, USBView and the hub's Power tab send, the device interface on devices and composites (record 0014), the controller's `HCD<n>` name (record 0015, section 8); until then the hub and root hub devnodes carry no property page; designed in record 0020;
- a device's own power beyond WINUSB 1.4's D0 and D3 answers, selective suspend, remote wake;
- the controller's sleep (task 24.6).

## 10. Tests

- **Host tests** (`tests/host/test_ehci.c`): whose child a devnode is (`RdcuEhciParentKind`), the hub's and the composite's ids (`RdcuEhciNodeId`), the instance id's two forms, and `XhciFuncSplit` as `usbdi.c` uses it: a composite of interfaces, one with an association, a device of one interface left whole, a function's own configuration and the interface check; built with `xhci_func.c` from the pinned core. Which device is a hub stays `usbdi.c`'s, read on a guest.
- **The build**: both flavours; the import check against `rdcuehci.sys-x86.allow`, each new row registered by 98 first edition; the text check; the arrival check of `usbdi.c`.
- **Readings** (emulator readings, each called that, on Windows ME in QEMU as the first image's): on `ich9-usb-ehci1` with its companions and on `usb-ehci` alone, a USB 2.0 stick (`usb-storage`) through the device layer: its devnode under the root hub with Windows' hub ids, bound by ME's `usbstor.sys`, a file written and read back; the controller disabled and enabled; the stick unplugged and plugged again. A hub and a composite device as QEMU offers them (QEMU's hub is full speed, so on an EHCI it goes to a companion where there is one).

## 11. The order of work

1. This record, and record 0015's sentence of section 3.1 (section 1).
2. `usbdi.c` arrives as written, with its plan and manifest.
3. Its regions, `rdcu_ehci_usbdi.h`, `rdcu_ehci_tree.c`, the worker's and the FDOs' changes, the INF's hub and composite sections, the build's `xhci_func.c`; the host tests; the builds and checks.
4. The readings of section 10, recorded in `docs/testing/`.
5. Section 9's parts, each by the roadmap's task 24.5 as it stands.

## 12. Provenance

| What | From | How |
|---|---|---|
| `src/wdm/ehci/usbdi.c` | WINUSB 1.4 (its NT line, as it stood at 1.3), commit `bf571d257a2d3527edfa154f171f9290072ec799`, `src/usbdi.c`, GPL-3.0 as its `LICENSE` reads, under the author's grant recorded in `legal-provenance.md` | `scripts/arrival-nt`, plan `ehci-usbnt.json`, manifest `src/wdm/ehci/ARRIVAL.tsv`, its regions with their reasons |
| `xhci_func.c`, `xhci_func.h`, `xhci_hub.h`, `xhci_compat.h` | rdc-usb-core, `candidate/xhci98` at the pinned commit (xHCI98's code there, as that repository records) | Built by path from the checkout, as `src/wdm` builds them; nothing copied |
| `rdcu_ehci_tree.c`, `rdcu_ehci_usbdi.h`, the changes to the first image's files, the INF's sections | Written new for this repository | This repository's licence |

## 13. Questions

Each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), the recommended option taken, an independent review agreeing; not the maintainers' own pick. The words in brackets stand in for a name in the instruction as given.

- **Q1 (240). What arrives of WINUSB 1.4's Windows 2000 and XP side.** (a) `usbdi.c` alone, by the arrival tool with its regions; the controller FDO and worker stay the first image's, and the tree is written new following `wdmtree.c`'s pattern; (b) all four files, each reduced by regions to what this tree uses; (c) none: the device layer written new against `usbdi.c` as interface documentation. Recommended: (a): `usbdi.c` is the part written against `USB_DEV` and the URBs; the other three are WINUSB 1.4's bus and nodes, which question 168 replaced, and its FDO, which the first image already has on this seam.
- **Q2 (241). The composite split.** (a) `rdcuxhci.sys`'s pure half (`xhci_func.c`), built by path from the pinned core: the split, a function's configuration descriptor, its ids and the interface-request check; (b) WINUSB 1.4's own grouping in `usbdi.c` (associations, else one interface per function). Recommended: (a): one split for both drivers, already held by its host suite, with the audio rule WINUSB 1.4 lacks.
- **Q3 (242). The instance id of a device without a usable serial number.** (a) The port on the parent devnode, in decimal, with a function's first interface number appended as two hex digits (`XhciFuncInstanceId`'s location form: `1201` for port 12, interface 1); (b) WINUSB 1.4's controller index, root port, port and depth. Recommended: (a): the core's controller index changes when a controller stops and starts, and a changed instance id is a new device to Windows.
- **Q4 (243). Record 0015's P4 and P5.** (a) Neither is proposed to rdc-usb-core: the class table's generic client gives the host every device's arrival and departure, and the host sets the configuration again when asked; (b) put both to rdc-usb-core as records there. Recommended: (a): both are met by what the core has at the pinned commit, and nothing of the core changes.
- **Q5 (244). The user-mode interfaces in this step.** (a) Not in this step: the hub interface, the device interface, the hub's Power tab and the `HCD<n>` name follow as task 24.5 continues, the hub devnodes meanwhile carrying no property page; (b) in this step, before any reading. Recommended: (a): the class drivers' path (the stick, the keyboard's handoff) is read first; the user-mode requests are a separate surface that `rdcuxhci.sys`'s readings show is its own work.

## 14. A devnode kept across its controller's stop (issue 0018)

Added for issue 0018 (`docs/issues/0018-ehci-me-reenable-new-devnode-beside-stopped.md`), a change of section 2's "Lifetime". Its questions are roadmap questions 560 to 564 (below), each decided under the maintainers' standing instruction by its recommended option; not by the maintainers' own choice.

**What was read.** Windows 98 SE and ME disable a controller by stopping every devnode beneath it, with no remove, and enable it by starting the same devnodes again (issue 0018, "What the code does"). With a trace of every Plug and Play request this driver's objects received, read on ME in QEMU with a high-speed keyboard on `usb-ehci` (issue 0018, "Diagnosed"): at the enable the old keyboard devnode's START came before the restarted controller had found the keyboard again; it was answered success with no device behind it; `hidusb.sys`'s first request, `GET_DESCRIPTOR_FROM_DEVICE`, was failed as a departed device's; the PnP manager sent the devnode a STOP, then asked the root hub's relations, which no longer listed it, and sent nothing more: no REMOVE reached it, and the shell stopped. The keyboard enumerated again was held back by `usbdi.c`'s instance-id barrier (`Covered`) for that REMOVE. That is the state `rdcuxhci.sys`'s ghost start names (`src/wdm/rdcu_hcd_pdo.c`, `hcdPdoGhostStart`): ME stops a stack whose start failed, and its `hidusb.sys` then waits at the REMOVE for good.

**What changes.**

- **The keep.** A device devnode whose device leaves (the core's detach, `usbdi.c`'s `Detach`) while the PnP manager has it stopped (reported, a STOP since its last START, no REMOVE) is kept dormant (`RdcuEhciDormantKeep`): still listed in its parent's relations, its pipes closed and its requests failed as a departed device's, its function neither dead nor holding a device. A hub's devnode alike, by its own STOP and presence in the tree's pass. Any other devnode whose device leaves goes as before: an unplug of a started device, and every disable of 2000 and XP, which remove.
- **The giving back.** When the core makes the device ready again, `usbdi.c`'s plan finds the dormant function at the device's instance id (`SameInstance`: the serial number, else the place) and compares the device with the copies the function took when it was made (`RdcuEhciSameDevice`): the device descriptor, the configuration descriptor of the configuration the core chose, whole and byte for byte, its value, the speed, and the product, serial number and manufacturer strings. Equal: the function takes the new attach (index, generation, place), and the tree's pass gives the devnode and its composite that attach; no new devnode is made, so the class driver above starts again on the devnode it had. Not equal: another device stands at the instance id; the dormant function goes as a departed device's and the device found waits for its REMOVE, as the barrier has every device wait (`RdcuEhciDormantFound`). A dormant hub's devnode is given back to a hub the core serves under the same parent devnode, at the same port, with the same device descriptor and serial number.
- **The START.** The START of a dormant devnode waits for the giving back, the core's mutex let go while it sleeps in steps of 50 ms, up to 10 s, `rdcuxhci.sys`'s bound for the same wait (issue 0011, step 4) (`RdcuEhciDormantStart`); then it is answered, the device behind it. At the bound the devnode ends as a departed device's and the START is answered as today, success with no device: the case of a device unplugged while its controller was disabled, which this change leaves as it was (question 564).
- **The trace** (`LOG_INFO`): `left while stopped: its devnode kept dormant`, `given back to its stopped devnode`, `its stopped devnode given back (was device n)`, `its START waited n ms for its device`, `not found again: its dormant devnode goes`, `another device where a dormant devnode stood; it goes`, and the same for a hub.

**What stays.** The barrier of `Covered` for a dead function; the START of a devnode that is not dormant; every request of a devnode that holds its device; the disable of 2000 and XP; the instance ids; the core, which is not changed: the identity is compared on the host's copies, the device being a new attach to the core.

**Limits.** A device that comes back after its START's bound is a new devnode beside the departed one, which goes as a ghost's (below). Until an independent review this paragraph read: the place compared by the core's controller index with the root port, port and depth, so that a controller whose index changed at its restart gave none of its devices back; the review's change below removed that limit.

**After an independent review** (questions 564 as revised, 565 to 567). The review found three defects; each is changed so:

- **A START with no device behind it** (the START's bound reached, or any departed device or function devnode started) is answered as `rdcuxhci.sys` answers it, the rule `XhciFuncGhostStart` (rdc-usb-core's `candidate/xhci98/xhci_func.c`) and its answers (`src/wdm/rdcu_hcd_pdo.c`, `hcdPdoGhostStart`; `rdcu_hcd_urb.c`, `hcdGhostUrb`), read on ME there (issue 0011, R3a: ME removed the ghost and went on): on 98 SE and ME, with no REMOVE since it last started with its device, success, the devnode a ghost; otherwise (2000 and XP, or after a REMOVE) refused, as Windows 2000's hub driver refuses a departed device's START. A ghost's requests (`RdcuEhciGhostUrb`; `usbdi.c`, `GhostUrb`): `SELECT_CONFIGURATION` checked against the function's copy of its configuration and answered from it with handles nothing resolves, nothing configured; a bulk, interrupt or isochronous transfer held, cancellable, until the devnode's STOP, surprise removal or REMOVE or a pipe's abort or reset, which end the held as cancelled; the device and configuration descriptors at index 0 answered from the copies (`XhciFuncGhostDescriptor`, `XhciFuncGhostCopyLength`); its power requests answered; every other request refused as a departed device's. The ghost's devnode is no longer listed, so the PnP manager removes it.
- **The place** (`RdcuEhciSamePlace`): the controller's PCI location (bus, device, function), which a restart leaves as it was, and every port from the root port to the device, in place of the core's controller index with the root port, the port and the depth, which leave out the ports of the hubs between. `SameInstance` compares it for a device named by its place, for the barrier as for the giving back; a device is given back only at the same place, whatever its instance id, and only when its devnode (a function's composite's) is under the parent devnode the device goes under now (`RdcuEhciTreeParentCheck`); while that parent devnode is a dormant hub not yet given back the device waits for a later pass (`RDCU_EHCI_FOUND_WAIT`). A hub's devnode is given back by its place and that parent too.
- **A hub found where another hub devnode with its instance id still stands** (`RdcuEhciHubSameInstance`: the same serial number, or neither with one under the same parent at the same port) gets no devnode until that one's remove deletes it, as `Covered` has every device wait; a dormant hub devnode at that instance id whose hub is not this one (another place, descriptor or serial number) is retired then, and goes as a departed hub's.

**The retired hub and the closed ghost.** Two more changes, neither a question: a hub's devnode retired (another hub found at its instance id, or its START's bound reached) is marked so for good, and the keep's rule no longer marks it dormant again in the same pass, though it is still stopped and not removed (`RdcuEhciHubKeep`); a ghost's STOP, surprise removal or REMOVE closes it under `usbdi.c`'s lock as its held transfers are drained, so a transfer dispatched while the drain runs is refused as a departed device's, never held past it. Issue 0022, in the cancel path of the queues this record arrived with, was found beside them and fixed in its own commit.

New trace lines: `START answered, its device gone (ghost)`, `START refused, its device gone`, `ghost answered SELECT_CONFIGURATION`, `ghost answered a descriptor`, `ghost held a transfer`, `ghost refused URB function`, `another hub where a dormant hub devnode stood; it goes`.

**Tests.** Host: `tests/host/test_ehci.c` holds the keep's table, what a device found makes of a dormant devnode, the identity part by part (every byte of the device descriptor and of a configuration, its length, its value, the speed, each string, a string's cut at `RDCU_EHCI_TEXT_MAX`, a copy that could not be kept), and the START's wait walked as the tree walks it; with the ghost start and the place also the found table with the place and the parent, the place port by port and with another controller, a hub's instance id, the configuration walk a ghost answers from, and which requests a ghost answers, holds or refuses; each decision in an altered copy of `rdcu_ehci_pure.c` fails a test. Readings of the ghost start: the START's bound on ME, a keyboard unplugged while its controller is disabled. `usbdi.c`'s changes are regions of its arrival (`scripts/arrival-nt/ehci-permitted-differences.json`). Readings, on emulators: reading R4 again, on ME by both paths with the keyboard, then the mouse, the keyboard with the stick, the ICH9 set; the same on 98 SE; task 24.6's power readings again on ME.

**Provenance.** Written new for this repository. The giving back by the device's identity across a controller's stop and start follows the rule WINUSB 1.4-pre applies to its own retained devices (the configuration descriptor compared byte for byte, then the strings); no line of it is taken. The keep and the START's wait follow `rdcuxhci.sys`'s (`hcdDormantKeep`, `hcdDormantRevive`); no line of it is taken either.

**Questions** (roadmap questions 560 to 567). Each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option taken; not the maintainers' own pick. The words in brackets stand in for a name in the instruction as given.

- **Q6 (560). The change for issue 0018.** (a) The dormant model: a devnode stopped by PnP kept across its device's detach and given the same device back, its START waiting for that; (b) the ghost alone: the old devnode's START and its class driver's first requests answered from copies, as `rdcuxhci.sys`'s ghost, ME then removing it and the new devnode started; (c) both now. Recommended: (a): it keeps the devnode Windows knows, so nothing is installed or named again, and it is what read clean on `rdcuxhci.sys` every time (issue 0011, R1 and R2); (b) still makes a new devnode beside the old and leans on ME removing a ghost; (c) adds a second path for a case not read with this driver.
- **Q7 (561). What makes the device found the same.** (a) The device descriptor, the whole configuration descriptor of the configuration the core chose, byte for byte, its value, the speed and the three strings, at the same instance id; (b) the vendor and product ids at the same instance id. Recommended: (a): a class driver given the devnode back runs on what it read from the first device; it is the rule WINUSB 1.4-pre keeps for its own controller stop and start.
- **Q8 (562). The START of a dormant devnode.** (a) It waits for the giving back, up to 10 s, polling, the mutex let go; (b) it is answered at once, the device given back later; (c) a longer bound. Recommended: (a): the trace shows the START before the device is found, and a START answered with no device behind it is the hang; 10 s is `rdcuxhci.sys`'s bound, read sufficient under QEMU's TCG.
- **Q9 (563). Hubs.** (a) A hub's devnode kept and given back alike, by its parent devnode, port, device descriptor and serial number; (b) device devnodes on a root port alone. Recommended: (a): a device behind a hub keeps its devnode only if the hub's does, and the hub's devnode is this driver's own, with no class driver's copies to match.
- **Q10 (564). A device not found again by its START's bound.** (a) As today in this change: the START answered success with no device, the devnode reported gone; a ghost's answers, if a reading of a device unplugged while its controller is disabled shows them needed, a later change; (b) `rdcuxhci.sys`'s ghost answers now. Recommended: (a): that case was not read with this driver, and the ghost is a second set of answers to every class driver's first requests.
  - **Revised after an independent review**, which found that (a) leaves the hang read in issue 0018 on every START that reaches its bound, and on the controller-index mismatch of the first limits: (b) taken, the ghost's answers ported from `rdcuxhci.sys`, which proved them on ME (issue 0011, R3a); option (a) and its reason above stand as first written. Decided in answer to the review, under the maintainers' standing instruction.
- **Q11 (565). Where a dormant devnode's device must be found.** (a) At the same place, the controller's PCI location and the whole port path, under the parent devnode the device goes under, for every device; a device named by its place compared so for the barrier too; (b) as first written, the core's controller index with the root port, the port and the depth. Recommended: (a): the review found (b) swaps identical devices without serial numbers on different hub branches, and the core's index can change at a restart; a serial number does not tell where the devnode's parent is.
- **Q12 (566). A hub found where another hub devnode with its instance id stands.** (a) No devnode for it until that one's remove, a dormant one not its own retired; (b) as first written, a new devnode at once. Recommended: (a): two devnodes answering one instance id under one parent is what the barrier exists to prevent.
- **Q13 (567). A departed devnode's START on 2000 and XP.** (a) Refused, as `rdcuxhci.sys` and Windows 2000's hub driver refuse it (`XhciFuncGhostStart`); (b) answered success, as `usbdi.c` answered every START. Recommended: (a): one rule for both drivers; on those systems the PnP manager tears down a stack whose start failed, and a ghost's answers were made for 98 SE and ME.

## 15. A client's configuration (rdc-usb-core record 0071, section 10)

Added for the finding that a QEMU usb-net device cannot start `rdcutnet.sys` on NT 4.0 UHCI: the device carries two configurations (configuration 1 RNDIS, configuration 2 ECM), the core chooses the first at enumeration, and the client selects the second, but `usbdi.c`'s `SelectConfig` sent SET_CONFIGURATION of the core's value and opened the interfaces against the core's configuration, so the client's configuration never took. Its questions are roadmap questions 1828 to 1830, each decided under the maintainers' standing instruction by its recommended option; not by the maintainers' own choice.

**What was read.** The shared layer's cores give `RdcuDevSelectConfig` since rdc-usb-core record 0071, section 10 (question 1482); the entry's semantics are rdc-usb-core's, at its commit `1126f4cd`, which `src/wdm/ehci/core.commit` pins, read only: on RDCU_OK the core copies the descriptor, frees the enumeration's buffer and the copy becomes `RdcuDevInfo`'s Config; refusals (RDCU_E_BUSY, RDCU_E_PARAM, RDCU_E_NOMEM for the copy, RDCU_E_GONE before the change) change nothing; any other status is failed and unsettled, every pipe but the default closed and `RdcuPipeOpen`/`RdcuDevSelectAlt` answering RDCU_E_IO until a select or a reset succeeds; the core reserves each pair's endpoints and sends SET_INTERFACE itself, so no `RdcuDevSelectAlt` follows. `rdcuxhci.sys`'s select on the same entry (`src/wdm/rdcu_hcd_cfg.c`, `hcdCfgSelectOnceUrb`) is the model.

**What changes.**

- **The whole device** (`f->Whole`): `SelectConfig` validates the client's descriptor and its interface entries with a new pure walk (`RdcuEhciSelectWalk`; `rdcu_ehci_pure.c`), closes the function's pipes, clears its interface row, calls `RdcuDevSelectConfig` with the client's descriptor, its wTotalLength and the (interface, alternate) pairs in the client's order, then refreshes the device's row from a new `RdcuDevInfo` whatever the answer (`RdcuEhciDevCfgRefresh`; `rdcu_ehci_tree.c`), because the core may have freed the buffer the row's `Config` pointed at. On RDCU_OK it sets the row's `AltNow` and `AltKnown`, marks the row `CfgChosen`, and opens each interface's pipes against the refreshed configuration, no `RdcuDevSelectAlt` between. The unconfigure (`ConfigurationDescriptor` NULL) is `RdcuDevSelectConfig` with no descriptor. `SetConfig`, the raw SET_CONFIGURATION through `RdcuDevControl`, is removed.
- **A function of a composite device** (`!f->Whole`) cannot change the device's configuration: it keeps the select of its alternates, and refuses a client descriptor whose `bConfigurationValue` is not the device's.
- **`RDCU_EHCI_DEV.CfgChosen`** marks that a client's selection stands: set on a successful select, and on a failed select that is not a refusal (the core may already have made the client's configuration active), cleared by `RowFill` at the next enumeration.

**The readers.** Each read of `RDCU_EHCI_DEV.Config` and `ConfigValue` in `src/wdm/ehci`, with the lock and IRQL it is made under:

- `Control()` (`usbdi.c`) handles standard device requests for a configuration descriptor at dispatch level without the core's mutex. At index 0 a composite function answers from its filtered copy (`Cfg`/`CfgLen`) when it has one. A whole device reads `Dev->ConfigValue` and `Dev->ConfigIndex`. At index 0 it answers from `DevCfg`/`DevCfgLen` when the copy exists, the enumeration index was nonzero and `Dev->ConfigValue` equals `F->ConfigValue`, the enumeration value. Selecting that value again keeps this answer. The copy lives with the function because a client's selection can free the core's `Dev->Config` buffer. Other indices go to the device for either kind of function. The device's answer to a composite function at another index is returned unfiltered as in section 5.
- `Plan()` (`usbdi.c`, `UsbdiService`), on the worker with the core's mutex: skipped for a row whose `CfgChosen` is set, so a client's selection never makes new functions appear beside the whole-device one.
- `SameDevice()` and `Revive` (`usbdi.c`), on the worker with the core's mutex: compare the dormant function's `DevCfg` (the enumeration copy) with a newly enumerated device's `Dev->Config`; `DevCfg` is never updated on a selection.
- The door's descriptor route (`rdcu_ehci_door.c`), under the core's mutex: a row whose `CfgChosen` is set answers no configuration descriptor from the copy (the copy is no longer the configuration at `ConfigIndex`), so the request is forwarded to the device through a live function.
- `FindIface`, `OpenIface`, `DoorEpDesc`, `DoorConfigAttributes` and the door's connection answer read `Dev->Config` under the core's mutex, on the worker or in the door's dispatch; each sees the row as `RdcuEhciDevCfgRefresh` left it.
- `UD_PIPE.Ep` points into `Dev->Config`: every pipe is closed before a selection and reopened only from the refreshed configuration, so no pipe holds a descriptor from a freed buffer; `PipeReopen` and the reset's restore reopen only used pipes, and `SelectConfig` clears `f->Iface[]` first, so the restore reselects no stale alternate.
- `GhostSelect` answers from `F->Cfg` (the function's copy of the enumeration choice), left as it is: a ghost is a device whose start failed or which left, and its answers are the enumeration's, not a client's later selection.

**Selection completion and failed handles.** IRPs collected while closing pipes are completed only at the end of `SelectConfig`, after the core selection, row refresh and new pipe opens, on every exit. `ClosePipes` keeps immediate completion for other callers. The selection's `OpenIface`, `RdcuEhciDevCfgRefresh` and `UsbLog` do not complete IRPs. A request already on the wire can still complete inside the selection, when a pipe's drain finishes it; for the whole selection `UdSelecting` is set, and `Job` then queues whatever a completion sends instead of running it at once, so no selection, interface change or pipe request runs inside an unfinished selection. The reset gate runs on the same worker sequence, so RDCU_E_BUSY cannot arise during this selection. The walk reads only the bytes the core's own descriptor walk reaches (it stops at a descriptor shorter than 2 bytes or running past the end), and checks the core's endpoint-address overlap refusal before closing anything, and accepts up to 255 pairs, with interface numbers below 32. Endpoint-free alternates may repeat.

Once the driver has closed the old pipes, the client's old handles are gone after a failed SELECT_CONFIGURATION, as after any failed selection; this includes RDCU_E_NOMEM for the core's descriptor copy. The driver keeps that closed state. RDCU_E_NOMEM may also come from endpoint reservation after the change began, and the driver cannot distinguish the two: both set CfgChosen, clear AltKnown and log the unsettled answer. Only RDCU_E_BUSY, RDCU_E_PARAM and RDCU_E_GONE leave those marks as they were.

**The unsettled state.** A failed selection that is not a refusal (RDCU_E_NOMEM, RDCU_E_IO, RDCU_E_NOBW, RDCU_E_CANCELLED, RDCU_E_KEPT, RDCU_E_GONE for a device that left during the call) leaves the device unsettled: the URB fails `USBD_STATUS_SET_CONFIG_FAILED` (or `USBD_STATUS_DEVICE_GONE` for RDCU_E_GONE), the function's configuration value is cleared, except for RDCU_E_GONE the row's `CfgChosen` is set (the core may already have made the client's configuration active, so `Plan` never splits it) and `AltKnown` cleared (the alternates unknown), and the failure is logged once. RDCU_E_GONE leaves the marks unchanged. Recovery is a later `SELECT_CONFIGURATION` (the same path) or a port reset (`RdcuDevReset`): each already works from the unsettled state, a reset's restore, with `f->Iface[]` cleared and no pipe used, reopening nothing, and a `SELECT_INTERFACE` on an unsettled device fails in `OpenIface` (RDCU_E_IO from `RdcuPipeOpen`), cleanly.

**Tests.** Host: `tests/host/test_ehci.c`'s `test_select_walk` holds the pure walk on a QEMU usb-net-shaped device: the client's configuration 2 accepted with pairs (0,0),(1,1) and the value 2, an interface or alternate the descriptor lacks, an entry too short for its alternate's endpoints, a short or wrongly-typed descriptor, a wTotalLength not the length given or over it, an interface of 32 or more, overlapping endpoint addresses (number and direction, excluding endpoint zero), 33 and 255 endpoint-free entries accepted, a 256th refused, and the terminator; `test_desc_route` holds the door's route with the copy dropped (`DHAS_CONFIG` absent) forwarding a configuration descriptor request of the chosen index through a live function, and answering gone where neither a function nor a hub lives. The host suite also holds `Control()`'s index-0 answers for composite functions and whole devices, short reads, forwarding of a composite function's other indices, and the whole device's answer after a selection of the enumeration value, another value, a return to the enumeration value or an unconfigure. The guest reading owed, emulator, single: NT 4.0 UHCI (PIIX3), QEMU usb-net 0525:A4A2, `rdcuehci.sys` and `rdcutnet.sys`, SET_CONFIGURATION 2 in QEMU's trace and `rdcutnet` started, its `InitializeHandler` no longer failing `NDIS_STATUS_ADAPTER_NOT_FOUND`.

**Provenance.** Written new for this repository; the selection through `RdcuDevSelectConfig` follows `rdcuxhci.sys`'s `hcdCfgSelectOnceUrb` (no line taken). The pure walk, the row's refresh and the `CfgChosen` flag are this repository's.

**Questions** (roadmap questions 1828 to 1830). Each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option taken; not the maintainers' own pick. The words in brackets stand in for a name in the instruction as given.

- **Q14 (1828). The whole device's SELECT_CONFIGURATION.** (a) Through the core's `RdcuDevSelectConfig`, which copies the descriptor, reserves the endpoints and sends SET_CONFIGURATION and SET_INTERFACE, the host refreshing its row from a new `RdcuDevInfo` and opening the pipes against the refreshed configuration; (b) the raw SET_CONFIGURATION of the core's value kept, and a client descriptor of another value refused; (c) the device re-enumerated with the client's configuration. Recommended: (a): the core's entry is made for this, the xHCI path uses it, and (b) is the failure the finding reports.
- **Q15 (1829). The readers of the core's configuration after a selection.** The core frees the enumeration's buffer when a selection succeeds, so the row's `Config` changes and the old pointer dangles. (a) The dispatch-level answer reads the function's own copy (`DevCfg`), the door forwards configuration descriptors to the device once a client's selection stands (`CfgChosen`), `Plan` never splits a selected row, and every other reader reads under the core's mutex; (b) the host keeps its own copy of every selected configuration beside the core's. Recommended: (a): the core already owns the copy, and `DevCfg` is already the enumeration copy the dormant identity compares.
- **Q16 (1830). The unsettled state.** After a failed selection that is not a refusal the core has closed every pipe but the default and answers RDCU_E_IO to opens and selects. (a) The URB fails `USBD_STATUS_SET_CONFIG_FAILED`, the function's configuration value cleared, recovery a later `SELECT_CONFIGURATION` or a port reset, each already working from the unsettled state; (b) the host sends SET_CONFIGURATION(0) itself to recover before answering. Recommended: (a): the core's reset and select both settle the device, and (b) would race the core's own state.

## 16. Large isochronous URBs

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`,
"How work is done"), an independent review agreeing it. Amendment to
sections 4.1 and 4.2 for task 24.5.

The Logitech Brio 100 reading in [issue 0057](../issues/0057-brio-ehci-iso-size.md)
sent 128 packets of 3,060 bytes, or 391,680 bytes in one URB. The host
tried to take one buffer for the whole URB and refused it above 256 KiB.
Microsoft's [isochronous transfer documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/transfer-data-to-isochronous-endpoints)
describes high-speed URBs of up to 1,024 packets and a high-bandwidth
packet of up to 3,072 bytes (USB 2.0, section 5.9). The core pinned at
`d8c327fc8ff03b784dd09b33924b0e78a22187e4` caps one EHCI submission
at 64 KiB and 128 packets (`src/ehci/hcehci.c`, `src/common/rdcudev.c`).
Its isochronous submissions take a contiguous DMA address.

Keep one request and completion for the Windows URB. Validate the
complete offset table and packet lengths before admission. Submit
successive whole-packet pieces using the smaller of the existing
64 KiB bounce limit and the core's transfer limit, and the packet
count from `RdcuPipeIsoInfo`. Rebase each piece's offsets for DMA
and copy IN results back at their original URB offsets. Each piece
uses the existing buffer cache below 4 GB. Up to eight pieces may be
outstanding per pipe. Submit the pieces in pipe order using the core's
ASAP placement, refilling behind the scheduled pieces as they complete.
The core owns the periodic schedule and may restart a stream if the
queue runs dry. A busy submission leaves the URB at the head of the
queue. An outstanding piece's completion retries the submit. If the pipe
has no outstanding pieces, the submit is retried on the next worker pass.
The existing worker refill handles a cache miss.

The URB returns the sum of the bytes reported by the core. It writes
back each returned packet's status and the actual length for IN, with
unsent packets left at NOT_ACCESSED. On completion, the URB's
StartFrame is the first piece's StartFrame returned by the core.
This supersedes question 1357's completion clock for isochronous
URBs. A URB with no accepted piece retains its input StartFrame.

A transfer failure or cancellation stops submitting the rest of that
URB. The IRP and any DMA buffers still in use are held through the
accepted pieces' callbacks. Cancelling an active isochronous IRP still
uses the pipe-wide cancel, which is the cancel the cores can perform
for multiple scheduled pieces. Sibling URBs with pieces cancelled by
that pipe operation also complete with USBD_STATUS_CANCELED, even when
their IRPs were never cancelled. Abort, close and removal drain an
unsent tail even if earlier pieces are still outstanding.

If a halt cannot be proven, RdcuSvcXferKept reports a kept piece in
place of its completion callback (question 1359(a)). The piece and its
DMA buffer, the parent request and pending IRP, and the pipe state
they hold remain for the run. The parent still has an outstanding
piece and cannot complete.

Control, bulk and interrupt transfer paths keep their existing buffering.

Exercise the Windows submission, refill, completion and cancel paths
with host fixtures at 128, 256 and 1,024 high-bandwidth IN packets,
including short and failed packets. Cover OUT payloads, the first
piece's frame, a piece failure, two URBs sharing a pipe window, device
loss, busy retries with and without outstanding pieces, and cancellation
with both submitted and unsent packets. Build both EHCI flavours and
check imports. Replay the Brio alternate 11 case in a guest with the
camera attached to check periodic scheduling and capture.
