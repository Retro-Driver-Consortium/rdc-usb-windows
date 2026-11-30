# The study of rdc-winwdm, set per system (task 25.1)

Task 25.1 of the roadmap: what this driver set needs of rdc-winwdm, set per system (Windows 95's first release, OSR2 and OSR2 with the USB supplement; NT 3.1, 3.5, 3.51 and 4.0; Windows 98 first edition) against what rdc-winwdm provides, each gap listed with the system it is missing on. The thirteen items are the task's own list (`roadmap.md`, task 25.1); this file takes them in that order, then lists the gaps by system (section 3).

Everything here is a reading of files: rdc-winwdm's source, records and test records, this repository's import lists and gap tables, and rdc-usb-function-drivers' import lists. Nothing was built or run for it, and no guest was started. Where a statement rests on a reading rdc-winwdm made in a guest, it says so and names its test record; those readings are emulator readings, and single where that record says single.

## 1. What was read

- **rdc-winwdm,** `dev` at `87d27ab8c8238d027177ee28164d79f09dbfa00f`: its source (`src/host` for `WDMHOST.SYS` on NT 3.1 to 4.0, `src/kernel` for `WINWDM.386` on Windows 95), its design records 0003 (the driver host as the host of bus drivers), 0004 (the VMM backend's second stage), 0006 (the reported levels) and 0007 (structured exceptions on the VMM backend), all four proposed, and its test records `docs/testing/wdmhost-bus-drivers.md` and `docs/testing/vmm-stage-2.md`. Its `dev` differs from the `74bee72` of the roadmap's earlier note by three commits, all in `docs/legal-provenance.md` and `docs/roadmap.md` (`git log 74bee72..87d27ab`).
- **This repository** at the commit that adds this file: `scripts/imports/*.allow` (the x86 images), `src/ntwdm/calls.tsv` (the 51 calls the shim supplied), `src/wdm/usbd/rdcu_usbd.def`, and the gap tables `usbnt-exports.csv` (the kernels of NT 3.1, 3.5, 3.51 and 4.0 SP1), `wdm9x.csv` (what each Windows 9x system registers for a PE driver), `framework-exports-systems.csv` (98 first edition's class framework files) and `wdm98se.csv` (every name 98 SE gives).
- **rdc-usb-class-drivers,** `dev` at `9049c53ecd19d5d0188a719c019eb844531b0898`: `scripts/imports/rdcupad.imports` (the game pad driver, x86) and `rdcuuac1.imports` (the test set's audio driver), its x86 WDM images (`scripts/imports/README.md` there). The earlier note said it built no WDM image; it now builds these two.

**How the names were set against each other.** `scripts/gap/winwdm.py` reads the name tables of rdc-winwdm's two loaders from its source as text and follows the order in which each loader consults them: `WDMHOST.SYS`'s `WhResolveImport` (`src/host/hexport.c`: its overrides, then the running kernel's and HAL's own exports, then its fallback tables; for `portcls.sys`, `ks.sys` and `usbd.sys` its own tables; any other module an image already loaded, else a file of that name beside the importing image or in the system's `Drivers` folder, which the host loads (`src/host/hload.c`, `loadDependency`, lines 300 to 326, called at line 346)) and `WINWDM.386`'s `WkLoaderLookup` (`src/kernel/vxd_loader.c`, line 215: `ntoskrnl.exe` and `hal.dll` alone, the second stage's tables first). It writes [winwdm-names.csv](winwdm-names.csv): one row per `module!name` that any of the lists above needs (449 rows), the images that need it, and for each system what answers the import there: `WDMHOST.SYS` or `WINWDM.386`, the kernel's own `ntoskrnl.exe` or `hal.dll`, the 98 first edition file that registers it, or `missing`. It found 339 distinct names in `WDMHOST.SYS`'s 16 tables and 405 in `WINWDM.386`'s 13, with no preprocessor line inside any table (the script stops on one). The rows assume that no such dependency file is supplied: where one is copied beside a driver on NT, its own exports answer, and the CSV does not count them. The kernels' exports are the gap tables' (NT 4.0 is its Service Pack 1 kernel, 4.0.1381.1); no kernel file was read for this study.

**Checked against rdc-winwdm's own reading.** Its `docs/testing/wdmhost-bus-drivers.md`, section 3, counted with its `src/qa/host_resolve.py` the imports `WDMHOST.SYS` gives from its own tables, against the same `rdcuxhci.sys-x86.allow` and `rdcuehci.sys-x86.allow` (the same SHA-256 values as here) and the systems' own kernel files. Its counts and this script's agree on NT 3.1, 3.5 and 3.51 (`rdcuxhci.sys` 33, 24, 23; `rdcuehci.sys` 29, 20, 19) and differ by one on NT 4.0 (19 there, 20 here; 14 there, 15 here). That one is not established: that its NT 4.0 kernel is of a later service pack than the 4.0.1381.1 here is inferred, not checked. `rdcucm.sys-x86.allow` has changed since that reading (68 rows here, 66 there), so its counts are not compared.

## 2. The items, per system

The systems' short names: **95** is Windows 95's first release, OSR2 and OSR2 with the USB supplement together, where the three answer alike; **NT** is NT 3.1, 3.5, 3.51 and 4.0 together; **98 FE** is Windows 98 first edition. On Windows 95 the loader is `WINWDM.386` on every release, the USB supplement's `NTKERN.VXD` bypassed (maintainers: "Bypass: own loader (Recommended)"), so its names are the same on the three; on NT the loader is `WDMHOST.SYS`; on 98 FE this project's drivers are loaded by the system's own `NTKERN.VXD`, rdc-winwdm not required by the installer (question 494, its later answer).

### Item 1. A loader of unmodified WDM 1.0 binaries

| | 95 | NT | 98 FE |
|---|---|---|---|
| Placement, relocation, imports against `ntoskrnl.exe` and `hal.dll` | Given: the image read from `SYSTEM32\DRIVERS` or `SYSTEM`, mapped into locked, writable system pages with its own base relocations applied (record 0004, sections 3.9 and 3.15) | Given: the host maps each image itself (rdc-winwdm `README.md`, "WDM driver host on native NT") | The system's own NTKERN |
| A name not supplied refused at load, every such name logged | Given: each missing name logged (`missing import <module>!<name>`), the image not run, `STATUS_PROCEDURE_NOT_FOUND` (`src/kernel/vxd_pnp.c`, lines 330 to 333 and 405 to 407) | In part: the load is refused with `STATUS_PROCEDURE_NOT_FOUND` and each unresolved name is logged (`unresolved <dll>!<name>`) when its module is one the host answers or has loaded; a module that is neither, and no file of it is found, is logged by its name alone (`dependency <dll> not found`) and its names are not listed (`src/host/hload.c`, lines 335 to 364) | The system's own |
| A structured exception in a hosted image caught (`_except_handler3`) | **Missing:** `_except_handler3` is not supplied, so an image that imports it is refused by name; an image whose code stores at FS:[0] is mapped and not run unless its devnode's software key carries `AllowExceptions` `1` (record 0007, section 3; `vxd_pnp.c`, lines 391 to 404); the segment that would make exceptions work is not built (record 0007, section 6) | **Missing:** none of the four kernels exports `_except_handler3` (`usbnt-exports.csv`; they export `_except_handler2`) and no table of `WDMHOST.SYS` supplies it, so an image that imports it is refused; the shim linked the NT 4.0 DDK's `exsup3` for it (`calls.tsv`) | Given: NTKERN registers it (`wdm9x.csv`) |
| Loaded at system start, before its first device is used | Given by design: a devnode naming `*WDMKIT` given by CONFIGMG at boot (record 0004, section 3.9); read on OSR2 (`vmm-stage-2.md`, sections 4.1, 4.4, 4.6) | Given: `HOSTCTL boot` makes the host a system-start service (rdc-winwdm `README.md`) | The system's own |

Of this project's images, the test driver `rdcuwtst.sys` imports `_except_handler3` (`rdcuwtst.sys-x86.allow`), so it cannot load under either loader as it is built; `rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` do not import it.

### Item 2. The 28 calls of the shim's first set

All 28 are given on every system, by `WINWDM.386` on 95, by the kernel or `WDMHOST.SYS` on NT and by NTKERN on 98 FE, but `_except_handler3` (item 1): missing on 95 and NT, given on 98 FE (`winwdm-names.csv`, the rows marked `shim`). On NT 3.1 to 3.51 `InterlockedIncrement` and `InterlockedDecrement` are the host's own before the kernel's, since those kernels return a value of the right sign only, not the result (`hexport.c`, the comment at `WhExactInterlocked`); on 95 the interlocked calls mask interrupts around the update, so that they also run on a 386 (`vxd_loader.c`, lines 100 to 128). Whether the host's NT forms are correct on an 80386, as question 140 asks, is not read here.

### Item 3. The calls the shim wrapped

`IoCallDriver`, `IoCreateDevice`, `IoDeleteDevice` and `ObDereferenceObject`, with `IofCallDriver`, `IofCompleteRequest` and the `Obf` pair: given by `WINWDM.386` on 95; on NT `IoCreateDevice` and `IoDeleteDevice` are the host's own before the kernel's (`WhKernelOverride`), `IofCallDriver`, `IofCompleteRequest` and `ObfDereferenceObject` the host's on NT 3.1 and the kernel's from 3.5, `ObfReferenceObject` the host's on NT 3.1 to 3.51 and the kernel's on 4.0, `IoCallDriver` and `ObDereferenceObject` the kernel's (`winwdm-names.csv`); on 98 FE all but `IoCallDriver`, which no Windows 9x system read registers (`wdm9x.csv` has no row for it). No image of this project or of rdc-usb-function-drivers imports `IoCallDriver` (they import `IofCallDriver`), so that gap of 98 FE touches the shim's list alone.

### Item 4. The 19 calls the test driver imports that NT 3.1 to 4.0 all export

On NT all 19 are given: 17 by the kernel and the HAL, `IoDetachDevice` and `KeCancelTimer` by the host's own table before the kernel's (`WhKernelOverride`). On 95, where they are rdc-winwdm's own, 18 are given by `WINWDM.386`; `ExRaiseStatus` is **missing** (record 0007, section 1: one of the five names left unsupplied on the VMM backend until its segment is built). On 98 FE all 19 are given (`ExRaiseStatus` by `VMM32.VXD`, `wdm9x.csv`).

### Item 5. Every name the WDM images import, then every name 98 SE gives

Counts of the names missing, from `winwdm-names.csv` (the script's summary):

| Image (names) | 95 | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 SP1 | 98 FE |
|---|---|---|---|---|---|---|
| `rdcuxhci.sys` (77) | 0 | 0 | 0 | 0 | 0 | 0 |
| `rdcuehci.sys` (55) | 0 | 0 | 0 | 0 | 0 | 0 |
| `rdcucm.sys` (68) | 0 | 0 | 0 | 0 | 0 | 0 |
| `rdcuusbd.sys` (2) | 0 | 0 | 0 | 0 | 0 | 0 |
| `rdcuwtst.sys` (49) | 2 | 1 | 1 | 1 | 1 | 0 |
| rdc-usb-function-drivers' `rdcupad.sys` (27) | 1 | 1 | 1 | 1 | 1 | 0 |
| rdc-usb-function-drivers' `rdcuuac1.sys` (51) | 8 | 0 | 0 | 0 | 0 | 0 |
| The shim's 51 calls | 2 | 1 | 1 | 1 | 1 | 1 |
| Every name 98 SE gives (439) | 86 | 37 | 31 | 23 | 21 | 15 |

- `rdcuwtst.sys`: `_except_handler3` (95, NT) and `ExRaiseStatus` (95).
- `rdcupad.sys`: `hidclass.sys!HidRegisterMinidriver` on 95 and NT (item 13).
- `rdcuuac1.sys`: on 95 its eight `portcls.sys` names (`PcAddAdapterDevice`, `PcInitializeAdapterDriver`, `PcNewPort`, `PcNewServiceGroup`, `PcRegisterAdapterPowerManagement`, `PcRegisterPhysicalConnection`, `PcRegisterSubdevice`, `PcRequestNewPowerState`): `WINWDM.386` resolves no module but `ntoskrnl.exe` and `hal.dll`. On NT `WDMHOST.SYS`'s own PortCls gives all eight.
- The 98 SE set: on 95 `WINWDM.386` gives 353 of the 439; on NT the kernel, the HAL and `WDMHOST.SYS` together give all but 37, 31, 23 and 21; the names are the rows of `winwdm-names.csv` whose "needed by" holds `98 SE`.
- `IoGetDmaAdapter` and `IoInvalidateDeviceRelations`, which the shim's first set left out, are given on 95 (`WkDmaExports`, `WkIoExports`) and on NT (`WDMHOST.SYS`).

This is a reading of names: an import answered is not a call that behaves as the driver expects. The behaviour is items 6 to 9.

Against the earlier note: there `WINWDM.386` gave 23 of `rdcuxhci.sys`'s 77 imports, 20 of `rdcuehci.sys`'s 53 and 22 of `rdcucm.sys`'s 66, and `WDMHOST.SYS` left `HalSetBusDataByOffset`, `KeTickCount`, `ZwWaitForSingleObject` and `ExCreateCallback` missing on NT 3.1 and 3.5; each of those is now given.

### Item 6. What a WDM host controller driver needs of its system

| | 95 OSR2 | 95 first release | 95 + USB supplement | NT | 98 FE |
|---|---|---|---|---|---|
| Design | Record 0004: the PCI function's devnode given by CONFIGMG, resources from its allocated configuration, raw and translated lists, the interrupt through VPICD, registers mapped, PCI configuration by mechanism 1, `IoGetDmaAdapter` with map registers, common buffers and scatter/gather lists (bus masters; slave DMA refused), children as devnodes of their own, power at start and shutdown (sections 3.6, 3.7, 3.9, 3.10) | The same | The same | Record 0003 and the host as it was: the PCI walk past bus 3, 64-bit BARs, resources through the HAL or the firmware BARs, `IoGetDmaAdapter` with `DMA_OPERATIONS` and scatter/gather lists, bus relations, children's stacks and drivers, removal, restart, shutdown (sections 3.2, 3.6, 3.8, 3.10) | The system's own |
| Read in a guest (emulator readings) | `rdcuxhci.sys`: the controller started with CONFIGMG's resources, its root hub hosted, a tablet's devnode made, its interrupt claimed through VPICD (`vmm-stage-2.md`, sections 4.1, 4.4, 4.6, single) | Stage 2 started; no devnode given, the reading's set-up not reaching it (sections 4.2, 4.5) | Not read (no section of `vmm-stage-2.md` names it) | `rdcuxhci.sys`: NT 4.0 every step of record 0003, a controller behind two bridges included; NT 3.1 and 3.51 two controllers started; NT 3.5 the second controller's start failed, `c000009a` (`wdmhost-bus-drivers.md`, sections 4.3 and 4.4, single) | Not rdc-winwdm's |
| Not read | Stop, removal, restart and shutdown (host test `vmm_pnplife_test` only); `rdcuehci.sys`, `rdcucm.sys` | Everything past the start | Everything | `rdcuehci.sys`, `rdcucm.sys` (no build was at hand there, section 5) | |

### Item 7. Plug and Play and power as Windows 98 SE sends them

- **95:** the start in Windows 98 SE's order, `AddDevice`, `IRP_MN_FILTER_RESOURCE_REQUIREMENTS`, `IRP_MN_START_DEVICE` with raw and translated lists, `IRP_MN_QUERY_CAPABILITIES`, `IRP_MN_QUERY_PNP_DEVICE_STATE`, bus relations (record 0004, section 3.9); a removal and a refused query as queries, cancels and removes from CONFIGMG's configuration calls (the same section); at shutdown one `IRP_MN_SET_POWER` for `PowerSystemShutdown` with `PowerActionShutdownOff` (`vxd_pnp.c`, line 1108), as question 185 has 98 SE. Not set against the 98 SE reference request for request: that is task 25.4's reading, and the stop, removal and shutdown are read by host test only (item 6).
- **NT:** by the maintainers' answer the host reports 1.10 and gives the drivers Windows 2000's paths (maintainers: "Report 1.10 (Recommended)"), so it follows Windows 2000, not 98 SE: shutdown is `PowerActionShutdown` (`src/host/hbus.c`, line 1112), and a child is asked its IDs, text, capabilities and bus information before its stack is built and started (record 0003, section 3.2; the shutdown, section 3.6). The differences from 98 SE are by that decision; the drivers' 98 paths are not taken there.
- **98 FE:** the system's own, with the differences `testing/ntwdm-win98-reference.md` read (the shutdown's action 5 where SE gives 6; device requests for D0 completed at once).

### Item 8. The answers the readings fixed

| Answer (98 SE's, as the shim gave it) | 95 (`WINWDM.386`) | NT (`WDMHOST.SYS`) |
|---|---|---|
| `IoIsWdmVersionAvailable` TRUE for 1.0, FALSE above | The same: TRUE for 1.0 and below (`src/kernel/vxd_hio.c`, lines 846 to 851), as rdc-winwdm's record 0006, section 8, has the maintainers decide for Windows 95 | 1.10 by the maintainers' answer (`src/host/hkernel.c`, lines 383 to 391; `htree.c`, line 192) |
| `PoSetPowerState` returns the state given | **Differs:** returns the previous state (`vxd_hio.c`, lines 740 to 754), as record 0004, section 3.10, says | Returns the previous device state (`hkernel.c`, lines 501 to 511), as Windows 2000 does |
| `\Callback\PowerState` not found unless the driver creates it | **Differs:** stage 2 makes `\Callback\PowerState` and `\Callback\SetSystemTime` itself, as NT has them from boot (`src/kernel/vxd_obj.c`, line 600) | Not looked at for this study |
| `IoGetDeviceProperty` with no compatible identifiers: `STATUS_NOT_FOUND`, length 0 | **Differs:** from the node's own IDs, else the PCI IDs of its own PDO, else the devnode's `CompatibleIDs` value (`vxd_pnp.c`, lines 1467 to 1475); with none, `STATUS_INVALID_DEVICE_REQUEST`, length 0 (`putRegistry`, lines 1433 to 1434; the length set to 0 at line 1452) | **Differs:** a child with none answers `STATUS_OBJECT_NAME_NOT_FOUND`, length 0 (`src/host/hpnp.c`, lines 605 to 606; the length set to 0 at line 646) |
| `IoGetDeviceProperty`: the class name and the driver key from the driver's service key | **Differs:** both from the devnode's hardware key, its `Class` and `Driver` values (`vxd_pnp.c`, lines 1476 and 1477) | **Differs:** a child's class name is not found (line 635) and its driver key is its node's key (line 607); the host's PCI PDO answers the class `MEDIA` and its instance ID as the driver key, whatever the device (lines 665 and 667) |
| The interface name in 98 SE's form (`\DosDevices\`, sixteen hexadecimal digits, `#`, the class GUID in braces, lower case) | **Differs:** `\??\WDMIF#<class guid>#<n>` (record 0004, section 3.12; `vxd_pnp.c`, line 1602) | **Differs:** `\DosDevices\WDMIF<n>` (`src/host/hpnp.c`, line 752; record 0003, section 3.4) |
| The registry path the service key; the INF's `HKR` values there and in the device's `Driver` key (question 186) | **Differs:** the devnode's software key in NTKERN's 9x form, `System\CurrentControlSet\Services\Class\<class>\<nnnn>` (record 0004, sections 3.8 and 3.15, R1), as 98's NTKERN gives it | `HOSTCTL install` imports the INF's `HKR` settings and the host copies them to the device's driver and hardware keys (rdc-winwdm `README.md`) |

On 98 FE these are the system's own answers. The differences on 95 are rdc-winwdm's choices recorded in its records; whether a driver of this project depends on any of them is not read here.

### Item 9. A USB device matched to its driver by its USB identifiers

- **95:** a child devnode made under its parent with its `HardwareID` and `CompatibleIDs`, installed by CONFIGMG from an INF that names `*WDMKIT` (record 0004, section 3.9; question 40: the Windows 95 packages write `*WDMKIT`); read on OSR2 as far as the tablet's devnode and the Update Device Driver Wizard (`vmm-stage-2.md`, section 4.4); no class driver read on it.
- **NT:** the function driver chosen by its IDs in rank order, hardware before compatible, from the drivers `HOSTCTL install` recorded with their INFs' `USB\VID_` and `USB\CLASS_` IDs (record 0003, section 3.3); a class driver on a USB device not read (`wdmhost-bus-drivers.md`, section 5: none hosted yet).
- **98 FE:** the system's own.

### Item 10. The USBD exports where the system has no `usbd.sys`

Question 498 has them from this project's `usbd.sys`, `rdcuusbd.sys`, which exports nine routines (`src/wdm/usbd/rdcu_usbd.def`).

- **95:** **missing**: `WINWDM.386` resolves no import from `usbd.sys` (`vxd_loader.c`, line 215), so neither finds this project's file.
- **NT:** `WDMHOST.SYS` answers `usbd.sys` imports from a stand-in of its own (`hexport.c`, line 84; `src/host/hksusb.c`): seven of the nine routines; `USBD_CalculateUsbBandwidth` and `USBD_Debug_LogEntry` **missing**. It does not look for a `usbd.sys` file, so this project's is not used there (record 0024's W1, W2, W4 and W5 of its section 7, rdc-winwdm's loaders finding the file: not begun, `roadmap.md`, task 25.3).
- **98 FE:** the system's own `usbd.sys` (`usbd.csv`); `rdcuusbd.sys` is not installed there.

No image of this project or of rdc-usb-function-drivers imports `usbd.sys` today (`winwdm-names.csv` has no `usbd.sys` row).

### Item 11. Windows 95: `WINWDM.386` on every release, NTKERN bypassed

Given by design: stage 2 takes only the devnodes CONFIGMG gives it (`*WDMKIT`), refuses one that already has a driver, logs NTKERN's presence with each devnode it takes, registers nothing with `VXDLDR` and adds nothing to NTKERN's exports (record 0004, section 3.11; `vxd_pnp.c`, line 1350). Not read with the USB supplement (item 6). Beside rdc-usb-dos's Windows 95 driver: not looked at for this study. On 98 FE, beside its own NTKERN: not rdc-winwdm's (question 494).

### Item 12. For rdc-usb-function-drivers' serial driver

- **95:** record 0004, section 3.15, holds stage 2 to three requirements for it: R1, the registry path in NTKERN's 9x form read with the code selector 28h, which is the knowledge "it runs on VMM" the class record asks for; R2, `int 20h` VxD-call sites left for the VMM to rewrite (images mapped writable, never write-protected); R3, an image kept loaded with its driver object for the session. Each is to be read in a Windows 95 guest with rdc-usb-function-drivers' `tests/vcomm-probe`; no such reading is in `vmm-stage-2.md`. Not read.
- **NT:** the named device objects, `\DosDevices` links, the `SERIALCOMM` device map and the timers and cancel routines are the kernel's own on each NT release, but `IoCreateDevice`, `IoDeleteDevice` and `KeCancelTimer`, which the host gives from its own table before the kernel's (`WhKernelOverride`); a serial driver hosted on NT is not read (`wdmhost-bus-drivers.md`, section 5).
- **98 FE:** the system's own.

### Item 13. The class framework stand-ins

- **95:** **missing**: `WINWDM.386` gives no module but `ntoskrnl.exe` and `hal.dll`, so no stand-in under a framework's module name is found: `hidclass.sys` (`rdcupad.sys`), `portcls.sys` (`rdcuuac1.sys`) and NDIS among them. rdc-winwdm's NDIS host is its roadmap's Phase 6, not built (its tasks 6.2 to 6.8 open).
- **NT:** `portcls.sys`, `ks.sys` and `usbd.sys` answered by the host's own (`hexport.c`, lines 82 to 84); `hidclass.sys` **missing** unless a file of that name is supplied (no table of the host's gives it; the host would load a `hidclass.sys` found beside the driver or in the `Drivers` folder, section 1; that NT 3.1 to 4.0 carry none of their own is inferred, not read here); NDIS not built. The upper sides the retired hosts carried built in (WINUSB 1.4's SCSI port, keyboard and pointer ports and keyboard lending, records 0006 and 0008; the drive letter helper, record 0007) have no counterpart in rdc-winwdm: rdc-winwdm's `WkScsiPortInitialize` is a helper for source-built miniports that call the system's SCSI port (its `README.md`), not a SCSI port of its own.
- **98 FE:** the system's own framework files (`framework-exports-systems.csv`: `hidclass.sys`, `portcls.sys`, `ks.sys`, `usbd.sys` and others).

## 3. The gaps, by system

Each gap below is one the items above find; "not read" marks what rdc-winwdm's records design but no recorded reading shows.

**Windows 95, first release:** `_except_handler3`, and structured exceptions as a whole (item 1); `ExRaiseStatus` (item 4); 86 of the 439 names 98 SE gives (item 5); every module but `ntoskrnl.exe` and `hal.dll`: `usbd.sys` (item 10), `hidclass.sys`, `portcls.sys`, NDIS (item 13), so `rdcupad.sys` and `rdcuuac1.sys` do not load; the answers of item 8 that differ from 98 SE (`PoSetPowerState`, `\Callback\PowerState`, `IoGetDeviceProperty` with no compatible identifiers, the class name and driver key, the interface name, the registry path); not read: stage 2 past its start on this release (item 6), a child devnode's driver (item 9), the serial requirements R1 to R3 (item 12).

**Windows 95 OSR2:** as the first release for names, modules and the answers of item 8; read on QEMU for `rdcuxhci.sys` to its root hub, a child's devnode and its interrupt (item 6); not read: stop, removal, restart and shutdown in a guest, `rdcuehci.sys` and `rdcucm.sys`, a class driver on a child, R1 to R3.

**Windows 95 with the USB supplement:** as OSR2 for names, modules and the answers of item 8; not read at all, the bypass of NTKERN included (items 6 and 11).

**NT 3.1, 3.5, 3.51 and 4.0:** `_except_handler3` (items 1 and 2), so `rdcuwtst.sys` does not load; 37, 31, 23 and 21 of the 439 names 98 SE gives (item 5); `USBD_CalculateUsbBandwidth` and `USBD_Debug_LogEntry`, and this project's `usbd.sys` not used (item 10); `hidclass.sys` and NDIS, so `rdcupad.sys` does not load unless a `hidclass.sys` file is put beside it or in the `Drivers` folder (item 13); the interface name, `IoGetDeviceProperty` with no compatible identifiers and the class name and driver key differ (item 8); a missing dependency module is logged by its name alone, not its imports (item 1); NT 3.5's second controller's start failed in its reading (item 6); not read: `rdcuehci.sys`, `rdcucm.sys`, a class driver on a USB device, a serial driver, a host with WINUSB's NT driver installed.

**Windows 98 first edition:** no import of this project's images is missing (item 5); `IoCallDriver`, which only the shim's list names (item 3); 15 of the 439 names 98 SE gives (item 5); the rest is the system's own and not rdc-winwdm's (question 494).

## 4. How to read it again

From the root of a clone, with clones of rdc-winwdm and rdc-usb-function-drivers at the commits of section 1:

```
python -I scripts/gap/winwdm.py --winwdm <rdc-winwdm> --class <rdc-usb-function-drivers> --out docs/gap-analysis/winwdm-names.csv
```

It prints the table counts and the summary of item 5; `git diff docs/gap-analysis/winwdm-names.csv` shows whether a newer rdc-winwdm or import list changes a row. The behaviour items (6 to 13) are written by hand from the files section 1 names.

## 5. The list kept current (task 25.2)

Task 25.2 closes these gaps in rdc-winwdm and keeps this list current. This section is the list as it stands against rdc-winwdm's `dev` at `37eee3c3d35e0580d46e133cd60fcd8e7a2647b2` (the line numbers and the names are those of `e46c351`; `git diff e46c351 37eee3c -- src/host src/kernel src/ndis scripts/imports` changes one line of `src/kernel/vxd.lnk` and one of `scripts/imports/README.md`, so no table, name or cited line moves, and `dev` has since dropped `bin/`) and rdc-usb-class-drivers' `dev` at `50ddbfe`; where sections 2 and 3 differ from it, this section stands, and their line numbers are those of the commit section 1 names. It is a reading of files: nothing was built or run, and no guest was started. Every file:line below is a line of rdc-winwdm at that commit unless it names this repository. "On a branch" means not in rdc-winwdm's `dev`: `wt/batch-ww` at `48664d4` (design record 0031 and the installer's component page, not in `dev`) and `wt/wkndis` at `38a1480` (the NDIS host's kernel side), both read as they stand and neither merged. Design records 0020, 0024, 0025, 0028, 0029 and 0030 are the ones that changed the answers since the last reading; of them 0020 and 0029 are agreed and the others proposed. Refreshed against rdc-winwdm's `dev` at `c5deff3`: the code gaps this section lists as open have closed there, each by its own record and task, and what stays open is readings, at the end of this section.

**The names, read again.** `scripts/gap/winwdm.py` run as section 4 says: `WDMHOST.SYS`'s 16 tables still give 339 names; `WINWDM.386` now gives 439 names in 15 tables, not 405 in 13. Two of the 15 are tables the script did not read before and now does: `WkFileExports` (`src/kernel/vxd_file.c:1055`) and `WkSyncExports` (`src/kernel/vxd_sync.c:423`), both consulted by `WkLoaderLookup` (`src/kernel/vxd_loader.c:209` to `214`, `234` to `249`). Reading only the 13 tables of before still gives 416 names, so the other 11 are names added to tables that already existed (design record 0025 adds names to them; which commit added each was not diffed). The script also reads three more class images now (`hidclass.sys`, `rdcuclwk.sys` and `rdcumsc.sys`, from `scripts/imports/*.imports` in rdc-usb-class-drivers). Names missing, per image and system, as the script prints them:

| Image (names) | 95 (all three) | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 SP1 | 98 FE |
|---|---|---|---|---|---|---|
| `rdcuxhci.sys` (77), `rdcuehci.sys` (58), `rdcucm.sys` (68), `rdcuusbd.sys` (2) | 0 | 0 | 0 | 0 | 0 | 0 |
| `rdcuwtst.sys` (49) | 2 | 1 | 1 | 1 | 1 | 0 |
| class `rdcupad.sys` (27) | 1 | 1 | 1 | 1 | 1 | 0 |
| class `rdcuuac1.sys` (51) | 8 | 0 | 0 | 0 | 0 | 0 |
| class `hidclass.sys` (40), `rdcuclwk.sys` (30), `rdcumsc.sys` (38) | 0 | 0 | 0 | 0 | 0 | 0 |
| The shim's 51 calls | 2 | 1 | 1 | 1 | 1 | 1 |
| Every name 98 SE gives (439) | 55 | 37 | 31 | 23 | 21 | 15 |

So the only names missing that an image here imports are `_except_handler3` (on 95 and on NT 3.1 to 4.0) and `ExRaiseStatus` (on 95), both of the test driver `rdcuwtst.sys`, and two module gaps: `hidclass.sys!HidRegisterMinidriver` (`rdcupad.sys`) and eight `portcls.sys` names (`rdcuuac1.sys`, on 95 only). The 98 SE set on 95 fell from 86 missing names to 55. The CSV still assumes that no dependency file is supplied (section 1), so it does not count what a library file would give. A name answered is not a service complete (below).

**What the drivers need, service by service.** "Given" is by name and code, with a reading where one is named; "in part" says what is short; "lacks" is a gap. The readings named are single emulator readings in rdc-winwdm's test records.

| Service the drivers need | Windows 95 (`WINWDM.386`) | NT 3.1 to 4.0 (`WDMHOST.SYS`) |
|---|---|---|
| Loading an unmodified WDM 1.0 image, refusing it by name when an import is missing | Given: each missing import logged, the image not run, `STATUS_PROCEDURE_NOT_FOUND` (`src/kernel/vxd_pnp.c:336`, `409`) | Given: each unresolved name logged and the load refused with `STATUS_PROCEDURE_NOT_FOUND` (`src/host/hload.c:607`, `611`, `620`); a dependency module neither answered nor found is logged by its name and its names listed as unresolved (`src/host/hload.c:545`, `546`, `593`) |
| The kernel and HAL names of `rdcuxhci.sys`, `rdcuehci.sys`, `rdcucm.sys`, `rdcuusbd.sys` | Given (0 missing): the second stage's tables, `WkLoaderLookup` (`src/kernel/vxd_loader.c:234` to `249`) | Given (0 missing): `WhResolveImport`'s order (`src/host/hexport.c:53` to `75`) |
| The other names the 98 SE set has | In part: 55 missing (above); the HAL's adapter names `HalAllocateAdapterChannel` and `HalFlushCommonBuffer` among them; of these `rdcuwtst.sys` imports `ExRaiseStatus` and `_except_handler3` | In part: 37, 31, 23 and 21 missing on NT 3.1, 3.5, 3.51 and 4.0; of these `rdcuwtst.sys` imports `_except_handler3` |
| Structured exceptions (`_except_handler3`, `ExRaiseStatus` and three more) | **Lacks:** an image that imports `_except_handler3` is refused by name; one whose code stores at FS:[0] is mapped and not run unless its devnode's software key has `AllowExceptions` `1` (`src/kernel/vxd_pnp.c:385` to `409`); the segment that would make them work is not built (design record 0007, sections 4 and 6, stopped by roadmap question 58) | **Lacks:** no table of the host supplies `_except_handler3` (`src/host/hexport.c:53` to `92`, and the tables the script reads) and the four kernels export `_except_handler2` only (`docs/gap-analysis/usbnt-exports.csv`); `rdcuwtst.sys` does not load; the three driver images do not import it |
| A module other than the kernel and the HAL (`hidclass.sys`, `portcls.sys`, `usbd.sys`) | In part, by design record 0020 (agreed): a library of that name is loaded from `WINWDM.386`'s own folder (`src/kernel/vxd_modlib.h:187` to `201`; `src/kernel/vxd_loader.c:252` to `257`, `468` to `480`); read on Windows 95 OSR2 once, with an older image's library code (`docs/testing/vmm-libraries.md`, section 2), not with a current one; Windows 95's first release not read (rdc-winwdm's issue 0001) | Given: other modules such as `hidclass.sys` are loaded from a file of that name in `System32\Drivers` or beside the image (`src/host/hload.c:563` to `590`); `portcls.sys` and `ks.sys` are the host's own tables (`src/host/hload.c:564` to `566`, `src/host/hexport.c:83`, `84`); `usbd.sys` follows the file-first rule below; the table of modules the host answers for itself is empty on `dev` (`src/host/hmodules.h:18`) |
| `usbd.sys` (question 498: this project's `rdcuusbd.sys` installed as it) | In part, by design record 0024 (proposed): looked for in `SYSTEM32\DRIVERS`, `SYSTEM`, then `WINWDM.386`'s folder (`src/kernel/vxd_modlib.h:187` to `201`); `ntpnp.sys` answered by the kernel's names (`src/kernel/vxd_loader.c:218` to `231`); host-tested, not read in a guest | In part, by design record 0024 (proposed): a `usbd.sys` file first (`src/host/hload.c:229` to `231`, `563` to `590`; `src/host/hpure.h:82`), the host's own table only where there is no file (`src/host/hexport.c:85`); that table has seven of `rdcuusbd.sys`'s nine routines, `USBD_CalculateUsbBandwidth` and `USBD_Debug_LogEntry` absent (`src/host/hksusb.c:25` to `33`); host-tested, not read in a guest. No image here imports `usbd.sys` yet |
| PortCls (`portcls.sys`, for `rdcuuac1.sys`, a driver its own list holds to Windows 98 Second Edition) | **Lacks:** `PORTCLS.SYS` as rdc-winwdm builds it exports four names (`src/kernel/portcls.def:3` to `6`), none of the eight `rdcuuac1.sys` imports; its own 13 imports are all given by record 0025 (`docs/testing/vmm-stage-2-names.md`, section 1), so it would load as a library; not read | Given: `WhPortClsExports` (`src/host/pcadapter.c:384`) answers all eight |
| The HID class stand-in (`hidclass.sys`, for `rdcupad.sys`) | In part: the library loader above can link the stand-in (class record 0023, W1 to W4, answered by rdc-winwdm's record 0020); the stand-in's own 40 imports are all given (table above); no installer places a file in `WINWDM.386`'s folder yet (on `wt/batch-ww`, record 0031, section 3.1: the 95 path installs `INFO.EXE` and `WINWDM.386` only); not read | **Lacks** a module of the host's own: no table of `hexport.c` names it; the host would load a stand-in file (above); not read |
| Bus drivers hosted as on 98: Plug and Play start, relations, removal, shutdown | Given by design record 0004 (agreed), `WkPnpExports` (`src/kernel/vxd_pnp.c:1986`); read on OSR2 as far as the start, the root hub, a child's devnode and the interrupt (`docs/testing/vmm-stage-2.md`, sections 4.1, 4.4, 4.6, single); stop, removal, restart and shutdown by host test only; the first release read to its start, the USB supplement not read | Given by design record 0003 (agreed): `src/host/hbus.c`, `src/host/hpnp.c`; read on NT 3.1, 3.5, 3.51 and 4.0 with `rdcuxhci.sys`, NT 3.5's second controller's start failing (`docs/testing/wdmhost-bus-drivers.md`, sections 4.3 and 4.4, single); `rdcuehci.sys` and `rdcucm.sys` not read there |
| DMA for a bus master | Given: `IoGetDmaAdapter` with common buffers and scatter/gather lists; a slave device's description is refused with NULL (`src/kernel/vxd_dma.c:487`, `585`; design record 0022, section 4.3) | Given: `WhIoGetDmaAdapter` (`src/host/hdma.c:231`) |
| Interrupts, timers, events, `ZwWaitForSingleObject`, `KeTickCount`, callbacks | Given: `src/kernel/vxd_irq.c:256`, `259`; `vxd_sched.c:1096`, `1109`; `vxd_sync.c:423`; `vxd_obj.c:889`; the interrupt read through VPICD for `rdcuxhci.sys` on OSR2 (`vmm-stage-2.md`, section 4.6, single) | Given: the host's own `KeTickCount`, `ExCreateCallback` and `ZwWaitForSingleObject` where the system has none (`src/host/hkernel3.c:219` to `225`) |
| The answers 98 SE gives that differ (item 8) | **Differ,** by design: `PoSetPowerState` returns the previous state (`src/kernel/vxd_hio.c:742`), `IoIsWdmVersionAvailable` TRUE for 1.0 (`vxd_hio.c:850`), the interface name `\??\WDMIF#...` (`src/kernel/vxd_pnp.c:1605`), `IoGetDeviceProperty` (`vxd_pnp.c:1451`); whether a driver here depends on any is not read | **Differ:** `PoSetPowerState` (`src/host/hkernel.c:515`), the level 1.10 (`hkernel.c:386`), `\DosDevices\WDMIF<n>` (`src/host/hpnp.c:812`), `IoGetDeviceProperty` (`hpnp.c:677`) |
| Names answered only in part that these images import | `IoGetDmaAdapter` (bus masters only), `IoWMIRegistrationControl` (answers success, registers nothing), `ZwQueryKey` (class and title not given; `rdcuuac1.sys`), `ZwSetValueKey` (`rdcuxhci.sys`, `rdcucm.sys`, `rdcuwtst.sys`, `rdcuuac1.sys`): design record 0022, section 4.3 | `IoWMIRegistrationControl` and `IoGetDmaAdapter` the same; the rest are the system's own |
| A Win32 program reaching a hosted driver (USB Tree, installer checks, control program) | Given by design record 0029 (agreed): `\\.\WDMKIT`, `WkGateControl` (`src/kernel/vxd_gate.c:756`); host-tested (153 checks), **not read in a guest** (`docs/testing/vmm-gateway.md`, section 5) | Given by the interface links the host makes (`src/host/hpnp.c:812` to `834`); the form is not Windows 98's (item 8) |
| The upper sides the retired hosts carried (SCSI port, keyboard and pointer ports, drive letter helper) | **Lacks** in rdc-winwdm; rdc-usb-function-drivers' own now; `WkScsiPortInitialize` is a helper for source-built miniports (`src/kernel/scsi.c:19`) | **Lacks** in rdc-winwdm, the same |
| NDIS (the network drivers, task 25.6) | **Lacks** an image: design record 0030 (proposed) designs `WKNDIS.SYS` as the module `ndis.sys`; `dev` holds its pure rules and layout checks only (`src/ndis/ndispure.c`, `ndislayout.c`, `wkndisabi.h`) | **Lacks** an image, the same |

**NDIS, in more detail.** This project's `rdcunet.sys` is held to Windows 98 Second Edition, ME, 2000, XP, Vista and 7 (`scripts/imports/rdcunet.sys-x86.allow`, lines 1 and 2) and `rdcunet6.sys` is NDIS 6; neither is named in `scripts/imports/systems-winwdm.list`, so no image of this project is held to rdc-winwdm's NDIS yet. `rdcunet.sys`'s 19 kernel and HAL imports are all answered on 95 and on NT 3.1 to 4.0 (the CSV, read for this section). On `wt/wkndis` the host's kernel side is written and host-tested but built into no image: its export file (`src/ndis/wkndis.def` there) holds 63 names, and by name all 27 `NDIS.SYS` imports of `rdcunet.sys` are among them; 19 of `rdcunet6.sys`'s 24 NDIS 6 names are not. The translators (`WKNDIS3.SYS`, `WKNDIS31.SYS`) are not written. rdc-winwdm's Phase 6 is now in release 1 for Windows 95 and NT 3.1 to 4.0 (maintainers: "All in release 1", its question 247 on `wt/scope2`, not yet in `dev`), so this gap is a release gap and the serial and network drivers of tasks 17.1, 17.2 and 25.6 wait on it. A name found is not a behaviour read: no miniport has run on it. The installer's NDIS component of `wt/batch-ww` is built only with `/DWITH_NDIS`, and no rule makes the three files (its design record 0031, section 3.2).

**Closed in rdc-winwdm since the study's first reading,** by design and host test unless a reading is named:

- **Other modules on Windows 95** (record 0020, agreed): the library loader; see its row.
- **`usbd.sys` on NT and 95, and a dependency not found on NT** (record 0024, proposed): see its row.
- **The 98 SE names of the second stage's groups** (record 0025, proposed): the HAL's common buffer and address names among the names added to the tables; `PORTCLS.SYS`'s 13 imports all given. Not read in a guest.
- **The WDM 1.0 floor measured** (record 0022, proposed): 320 names, all given by `WDMHOST.SYS`, 315 by `WINWDM.386`, the five left being structured exceptions (question 58). It closes none of the in-part names (record 0022, section 4.3).
- **The gateway for Win32 programs on 95** (record 0029, agreed): see its row.
- **The kernel images built with MSVC 6.0 as well** (record 0028, proposed): `PORTCLS.SYS`, `WDMHOST.SYS`, `WINWDM.386` and the test drivers, with the same import lists as the GCC build, except `WKUSBT.SYS`, whose two USBD imports are decorated, and `WKLVLIB.SYS`, whose unused `DbgPrint` import is omitted (`docs/testing/kernel-images-msvc.md`); not read in a guest.

**Closed in rdc-winwdm since this list, and what stays open** (read against rdc-winwdm's `dev` at `c5deff3`):

The code gaps the rows above mark "Lacks" that belong to rdc-winwdm have closed in its `dev`, each merged and host-tested by its own record and task:

- Structured exceptions on both backends (record 0007, steps 1 to 8 and section 4a; task 1.4), so `rdcuwtst.sys`'s `_except_handler3` and `ExRaiseStatus` are supplied.
- The eight PortCls names of `rdcuuac1.sys` on Windows 95 (task 5.1).
- NDIS (Phase 6, tasks 6.2 to 6.5).
- `usbd.sys`'s placement on NT and 95, and a dependency not found logged with its names (record 0024).
- The bus-driver host, the PCI scan past bus 3, 64-bit BARs and the NT 3.1 and 3.5 names (task 4.6); the version answer 1.10 (task 4.2); and `WINWDM.386`'s stage 2 (task 3.2).

Two gaps are not rdc-winwdm's and were not added there: `hidclass.sys`, the HID class stand-in `rdcupad.sys` and `rdcuhdu.sys` import, which rdc-winwdm builds no image of; it comes from rdc-usb-function-drivers and this repository's installer copies it beside the HID minidriver on NT 3.1 to 4.0 and Windows 95 (design record 0071, sections 5 and 8; question 1209; `inst_w95_own_name` in `src/installer/rdcu_inst_w95.c`). And the upper sides the retired hosts carried built in (the SCSI port, the keyboard and pointer ports, the drive letter helper) have no counterpart in rdc-winwdm; on these systems the storage, HID and serial front ends of rdc-usb-function-drivers take their place (design record 0071; tasks 17.1 and 25.5).

What stays open is readings, not code: rdc-winwdm's -R tasks (1.4-R, 3.2-R, 3.4-R, 4.6-R, 5.1-R, 5.3-R, 6.2-R, 6.3-R, 6.4-R and 6.7) and this repository's 25.x-R tasks. The earlier "Open, by system" list, read at `37eee3c`, is superseded by this.
