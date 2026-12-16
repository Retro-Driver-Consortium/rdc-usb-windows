# 0066 - The connection manager and PCI hot plug on Windows NT 3.1 to 4.0 and Windows 95

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Its questions (section 10) are roadmap questions 1665 to 1673, each decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice, an independent review agreeing with each as revised.

**Roadmap:** task 18.5 (the connection manager on both systems, under the firmware's connection manager and as its own, tunnels and the devices behind them; a service a system lacks supplied by rdc-winwdm or the driver where it can; PCI hot plug done by the driver taken in this phase; a part listed as not carried only with a feasibility record). This record is that feasibility record for the parts it does not carry. Beside it: rdc-usb-core's design record 0059 (PCI Express hot plug done by the driver, its step 4: "Each host, by its own record: ... rdc-usb-windows task 18.5 and rdc-winwdm for Windows 95 and NT 3.1 to 4.0") and 0051 (the connection manager in `src/usb4` and its adapter); this repository's design records 0017 (`rdcucm.sys`'s arrival), 0025 (the platform asked by fact), 0053 (the USB side on rdc-winwdm, its section 11 the older systems' INFs) and 0061 (coexistence with WINUSB's NT driver).

**What it was written from.**

- This repository at `e683401a` (`dev`): `src/wdm/cm/rdcu_cm_reenum.c` (SHA-256 `5da6dcac3e0f9caf02206488d0ebe5283985801b6cbf3cae8af0b573217f7acb`: its head comment, "THE ROUTES", lines 22 to 34; `cmInvalidate`, 4393 to 4416; `cmDiscoverAndList`, the route by platform, 5120 to 5130), `src/wdm/cm/rdcu_cm_cfgmg.c` (`6da8ca50fdd7ef7607707199de0b00996558b7320f8bae46a30396b15f01f509`: "THE GUARDS", lines 19 to 31), `src/wdm/cm/rdcu_cm_cfgwk.c` (its head comment, the 98 SE and ME worker), `src/wdm/rdcuplat.h`, `src/wdm/rdcu_coex.h`, `src/wdm/cm/rdcucmw.inf`, `src/installer/rdcu_inst_ntw.c` (the NT table of the older systems' INFs, line 689), `docs/roadmap.md` (Phase 18, Phase 25, question 493); design records 0053 (sections 2, 3 and 11) and 0061.
- rdc-usb-core at `4fc6603c` (`src/wdm/core.commit`), read only: `src/include/rdcutbt.h` (SHA-256 `2f06d91fe6094407f5fec892fe6a31b7d13dd334c225a7d5ab80dbd11069b150`; the `RDCU_PCIHP` part, from `RdcuPciHp` at line 470 to the end), `src/usb4/rdcupcihp.c` (`f6ed4654f1aae94e86030f7af73e0ba74a256ec26e60409dcabc8aa7414ab35b`; the services it calls, by a search of its text: `RdcuSvcMemAlloc`, `RdcuSvcMemFree`, `RdcuSvcLogLine`, `RdcuSvcClockMs`, `RdcuSvcPciReadAt`, `RdcuSvcPciWriteAt`, `RdcuSvcWaitCancelled`, `RdcuSvcWakeWork`, `RdcuSvcAtomicXchg`), `src/usb4/tbt_pcihp.c` (the slot capability bits, lines 25 and 26; the stop window entered only on an attention button event at a slot with a Power Controller, line 1987); its design records 0059 (sections 1, 5.6, 6.1 and 8) and 0051 (section 5.1).
- rdc-winwdm at `8d310c83` (`dev`), read only: `src/host/hpnp.c` (SHA-256 `83237a5e26c508e9e223631640654761973f9c8232948711229542e7b426ce04`; a host PDO's `IRP_MN_QUERY_DEVICE_RELATIONS` answers `TargetDeviceRelation` alone, lines 506 to 516), `src/host/hbus.c` (`db1c26ec8c39ee80047fa6dc272d643dbd8499e5e29bb79bdf8e06a79682ed92`; `setupChild`, a hosted bus driver's child started with no resources, lines 747 to 755; `enumerate`, a stack's bus relations, from line 933), `src/qa/hostctl.c` (`346d234539cd58817730e5dc485eb9e7bde030d454bf281ae80ecd9a18cbbdb4`; `infIds` from line 168, the decorations at 360, the comment before `infFunction` from 416 and the function at 423, `importId` from 443); its design records 0003 (sections 3.2, 3.3 and 3.9: "Buses the walk did not reach still return nothing") and 0004 (sections 3.9 and 3.10, CONFIGMG's devnodes on Windows 95).

Every SHA-256 above is of the file as checked out, with CRLF line endings for this repository's files and as each other repository's checkout holds it. Nothing here was read in a guest: every statement about what a system does is from the source and the records named, and what is inferred is said to be.

## 1. What changes, and what stays

- **Changes** (the steps of section 9). On NT 3.1 to 4.0 under `WDMHOST.SYS`, `rdcucm.sys` does the PCI hot plug of its own tunnel ports, which no part of those systems does: it holds rdc-usb-core's `RDCU_PCIHP` handle for them, as Windows 98 SE and ME's route holds `tbt_brnum.c`'s numbering, and its tunnel bridges' filter is installed there by `rdcucmf.inf` as it stands. Each function it places and a driver here starts is handed to `WDMHOST.SYS` by a request of the host's, which is one of two changes asked of rdc-winwdm (section 5.6). `rdcucm.sys` asks at its start whether WINUSB's NT driver is loaded, as `rdcuxhci.sys` and `rdcuehci.sys` do (design record 0061).
- **Stays.** `rdcucm.sys`'s code on Windows 98 SE to 10 (every new path is taken only on NT with a version read below 5, section 5.1); tier A and tier P of rdc-usb-core, called as they are; `RDCU_PCIHP` and `tbt_brnum.c`, called unchanged; on Windows 95, `rdcucm.sys`'s Windows 98 SE and ME route as it stands (section 6); the retired hosts, `src/nt` and `src/vxd`, which have no connection manager.

## 2. What the connection manager and PCI hot plug need from a host

| # | Need | Who gives it on Windows 2000 and later | On Windows 98 SE and ME |
|---|---|---|---|
| N1 | The host interface (the NHI) as a device: its configuration space, BAR0's window, an interrupt or a poll | The PnP manager and `pci.sys` | CONFIGMG and `PCI.VXD`, through NTKERN |
| N2 | A thread per domain, timers, events, pool | The kernel | NTKERN |
| N3 | Its settings and its query device (`IoRegisterDeviceInterface`) | The PnP manager | NTKERN |
| N4 | A tunnel's PCI Express bridges numbered and their windows set | `pci.sys` | `rdcucm.sys` itself, `tbt_brnum.c` through `PCI.VXD`'s `_PCI_Write_Config` (`rdcu_cm_cfgwk.c`, its head comment) |
| N5 | The functions behind a tunnel given their BARs, made devices and started | `pci.sys`, asked by `IoInvalidateDeviceRelations` on a member's PDO through the filter (`rdcu_cm_reenum.c` 22 to 24) | `PCI.VXD` under CONFIGMG, asked by `Reenumerate_DevNode` (`rdcu_cm_reenum.c` 25 to 29) |
| N6 | A function behind a tunnel that went away removed | `pci.sys` and the PnP manager, at the same request | CONFIGMG's `Query_Remove_SubTree` and `Remove_SubTree` (the same lines) |
| N7 | PCI hot plug of a port no tunnel serves (an ExpressCard slot, a hot plug slot) | The system's own | Nothing of this project's: rdc-usb-core's record 0059, section 1, gives 98 SE and ME none |

N1 to N3 are the connection manager's own; N4 to N6 are the PCI hot plug of its tunnel ports; N7 is PCI hot plug beside it.

## 3. What NT 3.1 to 4.0 and Windows 95 give

**NT 3.1 to 4.0.** The systems have no Plug and Play manager and no PCI bus driver; rdc-winwdm's `WDMHOST.SYS` supplies the first for the drivers it hosts (its design record 0003): a PCI function its walk found at its start is a host PDO, started with the BARs the HAL gave it; a hosted bus driver's children are asked their ids and started; `IoInvalidateDeviceRelations` makes the host ask a stack for its bus relations. So N1 to N3 are given: `rdcucm.sys` is the function driver of the NHI's host PDO, installed by `rdcucmw.inf` (design record 0053, section 11). What is not given:

- **N4.** Nothing numbers a bridge after the walk, and the HAL's configuration calls answer nothing on a bus the walk did not reach (rdc-winwdm record 0003, section 3.9), so neither the host nor a hosted driver can reach the buses a tunnel brings up.
- **N5 and N6.** A host PDO answers no bus relations (`hpnp.c` 506 to 516: `TargetDeviceRelation` alone), so `rdcucm.sys`'s NT route, which asks `pci.sys` through the filter, gets nothing back from the host; and the filter itself is not installed there, `rdcucmw.inf` leaving out `rdcucmf.inf`'s tunnel ports (design record 0053, section 11, question 1262). A hosted bus driver's child is started with no resources (`hbus.c` 754), so a PDO of a hosted driver's own could not carry a placed BAR to the driver above it either.
- **N7.** Nothing; WINUSB 1.4's NT driver does PCI hot plug of its own where it is loaded ("Windows NT does not know PCI hot plug", WINUSB 1.4 `usbcore.c` 1551, as rdc-usb-core's record 0059 cites it).
- Since `RdcuPlatIsNt` answers TRUE there (`rdcuplat.h`: "NT 3.1 to 4.0 by rdc-winwdm's WDMHOST.SYS"), `rdcucm.sys` takes its NT route today (`rdcu_cm_reenum.c` 5120 to 5122) and the tunnels it builds come up with nothing behind them made a device but what the walk found at the host's start (a dock tunnelled by the firmware before the boot, its bridges numbered by the firmware: inferred, not read). USB 3 tunnels end at the host router's own xHCI, whose root ports are `rdcuxhci.sys`'s, so the USB devices behind a USB4 tunnel need none of N4 to N6 (inferred from the USB4 tunnel kinds; not read).

**Windows 95.** The system has CONFIGMG and `PCI.VXD`; rdc-winwdm's `WINWDM.386` hosts the WDM images under CONFIGMG's devnodes (its design record 0004, sections 3.9 and 3.10). `RdcuPlatIsVmm` answers TRUE there (`rdcuplat.h`), so `rdcucm.sys` takes its Windows 98 SE and ME route: N4 by `tbt_brnum.c` through `PCI.VXD`'s configuration services, N5 and N6 through CONFIGMG. That route opens only past its guards: CONFIGMG's `Get_Version` must read a high byte of 4, and a read through `PCI.VXD`'s `_PCI_Read_Config` must equal what `HalGetBusData` read, before `_PCI_Write_Config` is called (`rdcu_cm_cfgmg.c` 19 to 31). Whether Windows 95's CONFIGMG and `PCI.VXD` answer those services by the numbers the Windows 98 DDK gives, and whether `PCI.VXD` places the BARs behind a bridge `tbt_brnum.c` numbered when its devnode is enumerated again, is not read; the two guards are separate (section 6): CONFIGMG's failing closes the re-enumeration, `PCI.VXD`'s only the bus numbering, the rest of the connection manager unchanged either way. N7: CONFIGMG gives none, and a configuration manager of the system that the host cannot hold back keeps a port out of an `RDCU_PCIHP` grant (rdc-usb-core's `rdcutbt.h`, "The ownership"; its record 0059, section 6.1).

## 4. The options

**PCI hot plug of the tunnel ports on NT 3.1 to 4.0** (question 1665):

- (a) `rdcucm.sys` holds an `RDCU_PCIHP` handle per domain over the tunnel ports it lists that are eligible (section 5.2), on NT below version 5; the handle numbers the bridges, opens their windows and places the functions' BARs from what the firmware reserved on the port; each function it tells as placed, and that a driver here starts, is published to `WDMHOST.SYS` by the member's filter through a request of the host's (W1, section 5.6), which sizes its BARs, the function being the host's from that event, and makes it a host PDO with them as its resources; each told gone is withdrawn the same way. The HAL's configuration calls on the tunnel's buses are the host's second change (W2).
- (b) `WDMHOST.SYS` holds the handle itself, for every hot plug capable port its walk finds. That would also serve N7, but rdc-winwdm would build rdc-usb-core's `src/usb4` files and the contract's services; which code rdc-winwdm may take is the maintainers' (question 496: only code whose provenance allows it under rdc-winwdm's licence), and no recorded answer names these files.
- (c) `rdcucm.sys`'s filter as the bus driver of what lies behind a tunnel port: its own child PDOs, answering their configuration space and their BARs. That needs the host to start a hosted bus driver's child with resources, which it does not (`hbus.c` 754), and makes this repository a PCI bus driver for one system.
- (d) As (a), the host finding the functions by a walk made again below the member at its invalidation, as Windows 2000's `pci.sys` answers a bridge's bus relations. A walk cannot tell a function the handle placed and told from one it refused or left untold, the host's PDO start turns on I/O, memory and bus mastering (`hpnp.c` 432 to 437), and the handle's kick has no completion to wait for before the invalidation (`rdcutbt.h`, `RdcuPciHpKick`: "A look"), so it would start functions the handle never handed over.
- (e) Not carried on NT 3.1 to 4.0: the devices behind a tunnel only where the walk found them at the host's start.

Recommended: (a). It keeps rdc-usb-core's files in the image that already embeds them, under that image's provenance; it keeps the one numbering and placing rdc-usb-core has host tests for (record 0059); the host learns of exactly the functions the handle has handed over, each at its `PLACED` event, which is the contract's moment of transfer (`rdcutbt.h`, "The ownership"); and the host does no configuration of its own below a granted port but the start of what it is handed. (b) waits for a maintainers' answer; (c) is more code here and still a change of the host; (d) breaks the ownership rule; (e) leaves task 18.5's tunnels with nothing behind them on four systems.

**Windows 95** (question 1666): (a) `rdcucm.sys`'s Windows 98 SE and ME route as it stands, under its guards, nothing new built; (b) an `RDCU_PCIHP` handle there too, beside CONFIGMG; (c) not carried. Recommended: (a): CONFIGMG is the system's configuration manager and cannot be held back from a port, which keeps the port out of a grant (rdc-usb-core's record 0059, section 6.1), and each of the route's guards closes only its own part where the services differ; (b) breaks the grant's ownership rule.

**PCI hot plug of a port no tunnel serves** (N7; question 1667): (a) not carried in release 1 on either system, this record its feasibility record: on NT 3.1 to 4.0 a release 2 proposal, option (b) above, once the maintainers have answered on rdc-winwdm building rdc-usb-core's files; on Windows 95 not carried, CONFIGMG keeping such a port out of a grant; (b) `rdcucm.sys` loaded on every hot plug capable port, a role it does not have. Recommended: (a).

## 5. The design on NT 3.1 to 4.0

### 5.1 Which system (question 1668)

The new paths are taken only where `RdcuPlatIsNt` answers TRUE and the system's version, read as `rdcuxhci.sys` reads it for its coexistence check (`rdcu_coex.h`, `RdcuCoexMajor` over the value `CurrentVersion` under `Software\Microsoft\Windows NT\CurrentVersion`), was read and is 3 or 4. NT 3.1 to 4.0 load a WDM image only under `WDMHOST.SYS` (design record 0053, section 2), so that is the host. A version of 5 or more, or one not read, leaves every path as it is today. The same fact, read first in `DriverEntry`, keeps every read of the shared data page that NT below 5 would reach from being made there, since what that page holds on NT 3.x is not known (design record 0025, section 5, as `rdcu_cm_entry.c`'s `DriverEntry` already says for the kept child): `CmReadIrqGate` (`rdcu_cm_reg.c` 289 to 297) leaves its gate 0 without the read; `CmReadBreqGate` (277 to 285) likewise; and the link-state channel's turn-on (`rdcu_cm_nvlinkos.c`, `cmNvTurnOn`, 496 to 522, which on x86 NT would take WDM 1.10 as Windows 2000 and read the page for the system) takes the system as unknown and as not qualified there, so the channel's statement is not made on those systems. The kept child's read is already behind `IoIsWdmVersionAvailable(6, 0)`. With the breq gate 0, so the filter on a bridge with no function driver above the host's PDO keeps the role it takes when the gate is 0 (`CmRolePlace`; no failure of that role with the gate at 0 is known from the source, not read in a guest). Options: (a) that fact, read once at `DriverEntry`; (b) the member's PDO asked for its bus relations by the filter and a refusal taken as the host; (c) `IoIsWdmVersionAvailable`, which answers 1.10 on Windows 2000 and under `WDMHOST.SYS` alike (design record 0053, section 3, row 1). Recommended: (a): a fact the image's siblings already read, no request sent down a stack the filter does not own.

### 5.2 The handle, its grant and its life (question 1669)

- **Eligible members.** Per domain, once its re-enumeration set is listed (`cmDiscoverAndList`), the members exclusive to the domain (`CM_PORT_EXCLUSIVE`) whose filter has published and is the domain's (not the route's `ACTIVE`, which waits for a baseline of the bridge's bus relations that `WDMHOST.SYS`'s host PDO never answers), each read before the grant: a Root or Downstream Port with Slot Implemented and Hot-Plug Capable (what `RdcuPciHpCreate` checks, `rdcutbt.h`), no Power Controller in its Slot Capabilities (the handle's stop window, the only source of a stop it asks of the host, is entered only at such a slot, `tbt_pcihp.c` 1987, and the host cannot stop a stack on request), and a memory window open on it (the room the firmware reserved, from which alone the handle places, rdc-usb-core's record 0059, section 1; `tbt_pcihp.c` refuses a port with none). A member that fails any of these is left out and logged with the reason; at most `RDCU_PCIHP_PORTS_MAX` (16), a further one logged. A creation that refuses a port by index (`RDCU_E_PARAM` or `RDCU_E_IO` with `*refused`) is made again without it, at most once per member; `RDCU_E_NOT_SUPPLIED` leaves the domain without the handle.
- **The setting.** No setting of its own: the handle is made only where `RdcUsbCmReenum` is 1 as read, the connection manager's existing switch for the re-enumeration route, and `RDCU_PCIHP_SET_ENABLE` is given as 1 (rdc-usb-core's question 1102's default). So no value is added to an INF and the settings check is unchanged.
- **Exclusive for its life.** The grant is made once per domain start and kept until the domain's stop. `WDMHOST.SYS` makes no configuration access below a bridge after its walk at its own start, which comes before any hosted stack starts (rdc-winwdm record 0037, section 3.7, which splits the walk so that every stack is started after it returns; before that change the walk started each stack as it found it), but the start of a host PDO it is handed (W1) and the HAL configuration calls a hosted driver makes; W1 asks that it keep so for the granted ports, and the only hosted driver that configures below them is this handle. Where the registration list's recomputation takes a granted member's exclusivity away (another domain claiming it, `rdcu_cm_reenum.c`'s `cmRegRecompute`), or its filter withdraws, the handle is ended by the teardown below and made again over the members then eligible, at the next pass of the domain's thread.
- **Teardown**, in `rdcutbt.h`'s order: no further kick is made (the domain's route is the only caller, on its own thread or at `DISPATCH_LEVEL` from `cmInvalidate`'s callers, and the teardown runs on the domain's thread after the route has been told to stop kicking); every function published from the handle's events is withdrawn (W1) and each location queried; once every one answers its node gone, the final call answers `RDCU_CANCEL_GONE` to `RdcuPciHpWork`, queued events are read and logged, then `RdcuPciHpDestroy` runs and the grants are released. The host makes and departs nodes in its own PnP work, which runs only once the PnP request it is sending has returned, so no wait for a node's removal is made inside a PnP request's handling: at the NHI's stop, which runs on the domain's thread while the stop or removal request waits for it, the withdrawals and one query are made and the stop goes on; a location still not gone then (a removal not yet run, or held by a program holding a handle open below it, `hbus.c`'s `depart`) keeps the handle: it is not destroyed, its state stays allocated, logged, and no further work is made on it; the slot is left as it is, and its ports are kept out of every later grant and never invalidated for the boot, since what it published may still be held by the host. A query or withdrawal not answered by the host (for example, a request could not be built) proves nothing gone: the location stays held, and a withdrawal the host did not accept is asked again in place of the query; withdrawals and queries go to the original host PDO referenced at grant acquisition, even after a claim changes or the filter detaches. Where the handle is ended for a claim change, outside any PnP request, the queries are made every 100 ms on the domain's thread until every location answers gone, and the handle is made again after. The NHI's own stop runs the teardown before tier A's stop.
- Options: (a) as above; (b) every member granted and a stop answered at once; (c) one handle per member. Recommended: (a): a stop answered at once would power a slot off under a running driver (rdc-usb-core's D3); one handle serves 16 ports in the one work context the domain has.

### 5.3 The services

The nine services `rdcupcihp.c` calls are given by `rdcucm.sys` for this handle alone, in a file of its own, x86 alone (no amd64 system is NT below 5; the amd64 build links stand-ins answering `RDCU_E_NOT_SUPPLIED`, so that its image imports nothing new): memory from nonpaged pool through the image's pool file; the log line as the domain's log note; the clock from the image's log clock (`CmLogClockMs`, over `KeQueryTickCount`), since the service takes no host; `RdcuSvcWaitCancelled` answering `RDCU_CANCEL_GONE` for a missing host or NHI or during final work, `RDCU_CANCEL_STOPPING` when the NHI access gate is closed, and `RDCU_CANCEL_NONE` while it is open; `RdcuSvcWakeWork` setting the domain thread's work event; `RdcuSvcAtomicXchg` under a spin lock of its own, innermost, since the image imports no interlocked exchange; the log line, which also takes no host, goes to the domain whose call holds the handles' one gate (each `RdcuPciHp` call but the kick made under it). Core PCI reads and writes use the private bridge PDO route (section 5.6) under the handles' gate at `PASSIVE_LEVEL`. A read requires the exact count and clears the destination on transfer failure. Only the eligibility read, with no handle, uses `HalGetBusData`, reading from offset 0 through the requested slice. Writes require an aligned width of 1, 2 or 4 bytes and fail on a short transfer. A zero-length write probes for a handle with routes and returns `RDCU_E_NOT_SUPPLIED` when none exists, as does a valid nonempty write without a handle. Only `RdcuPciHpKick` is made at up to `DISPATCH_LEVEL`.

### 5.4 The work and the kick (question 1670)

`RdcuPciHpWork` runs on the domain's own thread (`rdcu_cm_thr.c`), once per pass after the route's service and again at the deadline it returned, the thread's wait shortened to it; after each call every event is read until `RdcuPciHpEvent` answers `RDCU_FALSE`. Where the route makes its NT call on a member, `cmInvalidate`, a granted member is kicked instead (`RdcuPciHpKick`, which never waits and may be made where `cmInvalidate`'s callers run, `DISPATCH_LEVEL` among them); no invalidation is made of a granted member, since the host learns of its functions by W1 alone. The kick is a look and nothing waits for its end: what the host must act on comes as events, whenever they come. A member not in the grant keeps today's call. Options: (a) as above; (b) the invalidation made beside the kick, the host walking below the member; (c) a thread of the handle's own. Recommended: (a): (b) is section 4's option (d); the domain's thread is the context every call of the domain is made in.

### 5.5 What is done with each event (question 1671)

- **`PLACED` with `Start` set** (an OHCI, EHCI or xHCI): published to the host (W1) by the member's filter, with the function's location and identity; the host makes it a host PDO under the member's node, its resources the BARs the handle placed, and starts it where the INF of its class's driver (`rdcuxhcw.inf`, `rdcuehcw.inf`) matches it, the driver polling where the HAL gives no vector (design record 0053, section 3, row 9).
- **`PLACED` without `Start`** (a UHCI, whose I/O BAR the handle does not place, and every other function): not published; logged with its class. It stays placed with its decoding off, as the handle leaves it.
- **`GONE`**: the function, if published, withdrawn (W1); a pending publication at that location (below) with the same generation is dropped.
- **A location whose node is still held.** A `PLACED` at a location whose earlier node the host still holds (a withdrawal asked, a program holding a handle open below it, `hbus.c`'s `depart`) is kept as a pending publication, by location and generation: at each pass the domain's thread queries the location (W1) and publishes the pending function once the host answers that the earlier node is gone; a `GONE` with its generation, or the teardown, drops it. At most one pending publication per location, the latest generation kept.
- **`STOP`**: not met, no granted slot having a Power Controller (section 5.2); if met, logged and not answered, so the handle leaves the slot powered (`rdcutbt.h`, `RdcuPciHpStopped`: "a host that never answers leaves it powered").
- **`REFUSED`**: logged with its reason and outcomes; nothing is published or withdrawn for it.

Options: (a) as above; (b) every placed function published, whatever its class. Recommended: (a): the host's PDO start turns on decoding (`hpnp.c` 432 to 437), which suits the controllers a driver here starts and polls, and no driver here takes the rest.

### 5.6 What is asked of rdc-winwdm (question 1672)

Built by rdc-winwdm's own record; recorded here as asks, each for the host's PCI host PDOs alone:

- **W1, publish and withdraw.** Private internal device control requests a filter sends down to a PCI-to-PCI bridge's host PDO, their codes and layout fixed by rdc-winwdm's record (its header `src/include/wkpcipub.h`, its design record 0037), whose facts this repository copies into `src/wdm/cm/rdcu_cm_whpub.h`; none waits for the host's PnP work, the node's making and departure following later, as a query reads them: **publish** (bus, device, function, the identity dword): the host reads the function's identity again and refuses on a mismatch or a location it already has a node for; refuses a function whose Command reads Memory Space, I/O Space or Bus Master set; sizes its memory BARs as its walk does, which the contract allows since the function is the host's from its `PLACED` event and decodes nothing (`rdcutbt.h`, "The ownership"; the handle gives no BAR sizes in its event, `RDCU_PCIHP_EVENT`), each BAR's value written back and read back as it was, a BAR that does not read back refusing the publication; makes a host PDO with those as raw and translated `CmResourceTypeMemory` resources and no interrupt resource where the HAL gives no vector for the location; a node under the bridge's node, the one parent; its key a new form, by location (`Devices\Pci.<bus>.<device>.<function>`, decimal, beside the walk's numeric `Devices\<n>` of rdc-winwdm record 0003, section 3.12, a name space apart), so that a function published again at the same location after its withdrawal gets the same key; started by the host's start path, which for a published function sets Memory Space and Bus Master and leaves I/O Space and Interrupt Disable as they are; its resources kept for a restart. **Withdraw** (the same location): the node departs as a child no longer reported does (`hbus.c`'s `depart`), and a **query** (the same location) answers whether its node is gone, held, or never was. Today's host answers an internal request on a PCI host PDO with `STATUS_INVALID_DEVICE_REQUEST` (`hpnp.c` 571 to 573), which `rdcucm.sys` takes as no W1. Below a granted port the host makes no other configuration access of its own after its walk.
- **W2, the buses a tunnel brings up.** The host's four HAL configuration calls serve hosted drivers as described by record 0037, section 3.6. For the CM's core services, the amendment below supersedes the HAL route described in question 1672 with the private, exclusive bridge grant.
- **What W1 and W2 do not give.** No resource is allocated by the host: the handle places only inside the memory window the firmware left open on the port, and a port with none is not granted (section 5.2). The CM grant requires validated uniprocessor mechanism 1. Both are limits listed with this record (section 7).

#### W1/W2 amendment for an exclusive tunnel grant

Status of this amendment: agreed by independent review and approved by the
maintainers (maintainers: "Approved"). The lane selected the explicit host-owned
configuration route in rdc-winwdm record 0037, section 3.6. In the NT 4.0 4.7-R emulator
reading, no numbering or restore write reached 04:00.0 offset 18h.
The result was ACCESS (7) with UndoFailed=1.

For each eligible member, obtain a private grant through the upstream
hot-plug port's own walked bridge PDO before creating the core handle. In
the reading that PDO was 02:01.0, with valid forwarding to 04h. The late
bridge at 04:00.0 had no forwarding numbers yet. Keep a reference to that PDO with the grant
identifier so that the filter can withdraw without taking the route away
from a running core call. The x86 W1/W2 client sends
`IRP_MJ_INTERNAL_DEVICE_CONTROL` at PASSIVE_LEVEL with
`WK_IOCTL_PCI_TUNNEL` (002A228Fh). The version-1, 296-byte in/out request
uses ten 32-bit fields (Size, Version, Operation, Grant, Bus, Device,
Function, Offset, Length, Moved), then Data[256]. Acquire (1) returns a
nonzero Grant. Release (2), Read (3) and Write (4) pass it on the same PDO.
Read and Write specify BDF, offset and length. The host checks identity and
live forwarding and requires validated uniprocessor mechanism 1.

For core calls with a handle, `RdcuSvcPciReadAt` and
`RdcuSvcPciWriteAt` use this route for access, readback, placement and
rollback, including on HAL-known buses. Read succeeds only at the exact
requested count and clears the destination on failure. The existing
zero-length write probe reports service availability. The host publishes
and configures a child PDO using the grant through withdrawal. Widths are
preserved, including writes beside write-one-to-clear status. The HAL
still serves the CM's eligibility read, before acquiring a grant. The CM
tries the next port on a range denial (STATUS_NOT_FOUND) or an invalid
grant (STATUS_INVALID_DEVICE_STATE), both with zero bytes moved. A short
transfer or other error fails the service without retry or a HAL fallback.

On loss of exclusivity stop taking kicks and stop starting regular work.
A running core call can finish its restore through the independent bridge
route. Wait cancellation reports stopping whenever the NHI gate is closed,
including when no grant remains. The host's live PCI checks and the core's
identity, link and ownership checks govern any further configuration access.
After withdrawal and confirmation that every published node is gone, the
final work call sees gone and returns before advancing the core state
machine. This also prevents fresh placement when a claim changes while the
NHI is still accessible. The caller drains the queued events, destroys the
handle and releases the grants. Withdrawal and query use the original
referenced PDO even after the filter detaches. A quarantined handle retains
its grants. The RDCU service signatures, behavior of short
transfers and core ABI stay the same.

rdc-winwdm's `src/qa/hpcitun_test.c` covers exact-width access and the
host's full and short transfers. This repository's `tests/host/test_cm_hpp.c`
covers the CM services and their choice of route. The 4.7-R NT 4.0 rerun
checks numbering and its readback, xHCI startup, storage and withdrawal in
the emulator, with rollback covered by a separate injected failure.

Until W1 and W2 are built, `rdcucm.sys` finds no publish request answered (the host PDO refuses an unknown request), logs it, and publishes nothing; the reads below a tunnel port answer nothing (section 3), so no chain is placed. Options: (a) W1 and W2 as above; (b) W2 and a walk made again at the invalidation (section 4's option (d)); (c) nothing asked (option (e)). Recommended: (a): the host learns exactly what the handle hands over, as the contract's ownership asks, and a BAR is sized only while its function is the host's and decodes nothing.

### 5.7 The filter's INF (question 1673)

`HOSTCTL` reads `rdcucmf.inf` as it stands: every id of its models sections (`infIds`), the `.NTX86` install sections first (`hostctl.c` 360), the `.HW` section's `AddReg` into the hardware key, where `UpperFilters` `rdcucm` is, and `rdcucm` recorded as a filter, its `AddService` line carrying no 0x2 (`infFunction`, from 423, and its comment: `Include=` and `Needs=` "are not followed"). So no INF is written for these systems: the package folder `winwdm\` carries `rdcucmf.inf` as `rdcucmf.inx`, the same bytes, as the two NT folders already carry it (`scripts/make-packages.ps1`, its head comment: "so that a search of the folder never offers it for a bridge"), so that Windows 95's setup, which reads that folder, never meets it; and the installer's NT step for the older systems, which writes the host's driver records itself as `HOSTCTL install /inf` would (`rdcu_inst_ntw.c`, `ntwDefs`, its reading of each INF), is to record it for the service `rdcucm` beside `rdcucmw.inf`, as one driver's records, settings, upgrade and uninstall, the installer's records of what it installed naming both files; that is an installer step of its own (step 3b), built: the plan reads `rdcucmw.inf` and then `rdcucmf.inx` into the one driver of the service `rdcucm` (each id's values from its own INF; an INF with another class, or a section name the first already holds, is refused before any change), both INFs are copied into the install folder and entered in the install record, so that the uninstall and the give-back take both; a package that holds `rdcucmw.inf` without `rdcucmf.inx` is refused as incomplete. An id named by both INFs keeps the first INF's section, and the driver has the one class of its INFs (HOSTCTL's two imports would write both); neither differs for these two INFs, which share their class and name no id twice. It is host-tested and not read in a guest. By hand the filter is installed by `HOSTCTL install /inf rdcucmw.inf /inf rdcucmf.inx` (one `/inf` option each, as `HOSTCTL` takes several). Windows 95 needs no filter: its route acts through CONFIGMG (section 6). Options: (a) as above; (b) a new INF of the older systems for the filter; (c) the filter's lines in `rdcucmw.inf`, which Windows 95's setup reads. Recommended: (a): one file, already in the form `HOSTCTL` reads, kept out of the 9x search as the NT folders keep it; (c) would offer a bridge a filter on Windows 95, which breaks a bridge on Windows 98 (`rdcucmf.inf`'s head comment).

### 5.8 WINUSB's NT driver beside it

`rdcucm.sys`'s NHI start, on the NT kernel below version 5, asks `rdcu_coex`'s question as `rdcuxhci.sys` and `rdcuehci.sys` do (design record 0061): where WINUSB's NT driver is loaded, the start fails with `STATUS_DEVICE_CONFIGURATION_ERROR` and the log note `RdcuCoexWhy` gives, after the request has gone down and before anything of the NHI is touched, since WINUSB 1.4's NT driver drives Thunderbolt host interfaces itself (rdc-winwdm question 159, the functions it takes) and does its own hot plug.

## 6. Windows 95

Nothing new is built: `rdcucm.sys` runs its Windows 98 SE and ME route under `WINWDM.386` (question 1666). Its two guards are separate (`rdcu_cm_cfgmg.c` 19 to 31): CONFIGMG's (`Get_Version`'s high byte 4, which a CONFIGMG of version 4.00 would pass, inferred; the root devnode's id read back), whose failure closes the CONFIGMG route for the domain's life, so that no re-enumeration is made; and `PCI.VXD`'s (a read through `_PCI_Read_Config` equal to `HalGetBusData`'s), whose failure leaves the CONFIGMG route open and only the bus numbering closed, so that a chain the firmware numbered is still enumerated by CONFIGMG and a chain it did not is not. What the route rests on, each not read: CONFIGMG's services by the Windows 98 DDK's numbers on Windows 95; `PCI.VXD` placing the BARs behind a numbered bridge when CONFIGMG enumerates its devnode again; and the CONFIGMG worker, the thread of its own that makes every CONFIGMG call of the domain (`rdcu_cm_cfgwk.c`'s head comment), being one CONFIGMG accepts calls from under `WINWDM.386`'s threads, as on 98. Each is a reading planned in section 8, and each that fails is listed as not carried on Windows 95 with this record.

## 7. What release 1 carries, and what it does not

Every row is from the source and the records; none is read in a guest.

| Part | NT 3.1 to 4.0 | Windows 95 |
|---|---|---|
| The connection manager, the firmware's and its own, the tunnels | Built: `rdcucm.sys` under `WDMHOST.SYS` by `rdcucmw.inf` (design record 0053, section 11) | Built: the same image under `WINWDM.386` |
| USB devices behind a USB4 tunnel (at the host router's xHCI) | With `rdcuxhci.sys` (inferred) | The same |
| PCI devices behind a tunnel present at the host's start | As the host's walk finds them (inferred) | As CONFIGMG finds them at boot (inferred) |
| OHCI, EHCI and xHCI hot plugged behind a tunnel | Built here (steps 1 to 4); needs rdc-winwdm's W1 and W2 with the exclusive bridge grant (step 5), until then not carried; only inside a memory window the firmware reserved on an eligible port, with validated uniprocessor mechanism 1 | The 98 SE and ME route, where its guards pass and `PCI.VXD` places the BARs; else not carried |
| UHCI and other functions hot plugged behind a tunnel | Not carried: placed and left off, not published | As CONFIGMG and `PCI.VXD` do |
| PCI hot plug of a port no tunnel serves | Not carried in release 1; a release 2 proposal (section 4, option (b)) | Not carried |
| Safe removal of a tunnel's devices (the filter's child marks) | The filter's NT code as on Windows 2000 | The route's best-effort marks |

## 8. How it is tested

- **Host suite** `tests/host/test_cm_hpp.c`, over the new file's pure half, `src/wdm/cm/rdcu_cm_hpp.c`: the system fact (NT with a major read of 3 or 4 takes the paths; 5 or more, none read, or VMM does not) and the three gates it keeps from the shared page (each 0 or unknown on NT below 5, each as today otherwise); the eligibility of a member (each of type, Slot Implemented, Hot-Plug Capable, Power Controller and an open memory window, and the exclusive and published flags; at most 16); the grant made again without a port refused by index, once; the events' actions (`PLACED` with `Start` published, without it not; `GONE` withdrawing only what was published; a `GONE`, a held withdrawal and a `PLACED` at one location, the publication made only once the query answers gone, and the same with a second `GONE` before the hold clears, nothing published; `STOP` logged and not answered; `REFUSED` logged alone); the teardown's order and a withdrawal the host still holds keeping the handle; the read service's slicing (an offset and length taken from a read from 0, a short read a failure zeroing the buffer), the write service's lengths, alignment, short write and length 0. Altered copies, each must fail it: a grant that keeps a slot with a Power Controller; a `PLACED` without `Start` published; the fact taking the paths on 5 or with no version read; a pending publication made while the earlier node is held; a teardown that destroys the handle while a withdrawal is held.
- **CM tunnel services** in the same host suite, with scripted PDO and HAL replies: exact-count reads, buffer clearing on failure, the write probe and short-write failure, the eligibility read, retry on the two untouched statuses, stopping after a short or uncertain transfer, and the cancellation split among none, stopping and gone.
- **Checks:** `scripts/make-packages.ps1`'s cases in `tests/test-checks.ps1` with `rdcucmf.inx` in `winwdm\`; the installer's host suite for its NT step with both INFs; `check-imports.ps1` (`HalGetBusData` for the eligibility read and no HAL write import in `rdcucm.sys`, held to the Windows 9x tables by `systems-9x.list` and to `winwdm-names.csv` by `systems-winwdm.list`); `check-irql.ps1`; `check-settings.ps1` unchanged (no setting added).
- **Builds:** `rdcucm.sys` x86 with rdc-usb-core's `tbt_pcihp.c` and `rdcupcihp.c` compiled from the stage, and amd64 with the stand-ins, its import list unchanged.
- **Readings, planned, none run with this record** (for the roadmap to carry, each a task of its own, and in this lane's guest job list):
  - 18.5-R1: NT 4.0 under `WDMHOST.SYS` on QEMU with a USB4 host interface model: `rdcucm.sys` started on the NHI, a tunnel built, the log; once W1 and W2 are built, an xHCI behind the tunnel placed, published, started, a keyboard read on it, then unplugged and withdrawn.
  - 18.5-R2: NT 3.51 and NT 3.1 under `WDMHOST.SYS`, as R1, the start and the log alone; and the coexistence check with WINUSB's NT driver loaded.
  - 18.5-R3: Windows 95 OSR2 under `WINWDM.386`, `rdcucm.sys` started on the NHI, which of the route's two guards opens read in its log, and its CONFIGMG worker's first calls.
  - 18.5-R4: Windows 95 OSR2, once R3's guards pass: a device hot plugged behind a tunnel, `PCI.VXD`'s placing read in the devnode's allocated configuration.

## 9. The steps

1. The system fact, read first, the shared page's reads kept from NT below 5 (the interrupt gate, the bridge requirements' gate, the link-state channel's system), and the coexistence check in `rdcucm.sys` (sections 5.1 and 5.8), with their host cases.
2. The hot plug host in `rdcucm.sys` (sections 5.2 to 5.5): the new file and its pure half, its services, the W1 publish, withdraw and query requests and the exclusive bridge grant of section 5.6, the host suite and its altered copies.
3. `rdcucmf.inx` in the package folder `winwdm\` and the installer's package table (section 5.7). 3b. The installer's NT step recording the filter beside `rdcucmw.inf` (section 5.7), built and host-tested.
4. The release notes' untested lines for each "not carried" and "needs" row of section 7.
5. In rdc-winwdm, by its own record: W1 and W2 (section 5.6). Not this repository's step; asked through the maintainers' rdc-winwdm work.

Release 1 can carry steps 1 to 4 and 3b built and host-tested, with the readings of section 8 in its final round; the hot plug behind a tunnel on NT 3.1 to 4.0 needs step 5, and is an untested line in the release notes until it is built and read. How task 18.5 is ticked is the roadmap's rule; its owed readings are listed above for the roadmap to carry as tasks of their own.

## 10. Questions

1665. **PCI hot plug of the tunnel ports on NT 3.1 to 4.0** (section 4). (a) `rdcucm.sys` holds an `RDCU_PCIHP` handle per domain over its eligible tunnel ports, each function placed and started here published to `WDMHOST.SYS` by a request of the host's, which sizes its BARs as the function's new owner, and withdrawn when gone; (b) `WDMHOST.SYS` holds the handle for every hot plug port; (c) `rdcucm.sys`'s filter as the bus driver behind a tunnel port; (d) the host walking again below a member at its invalidation; (e) not carried. Recommended: (a).
1666. **Windows 95** (sections 4 and 6). (a) `rdcucm.sys`'s Windows 98 SE and ME route as it stands, under its two guards; (b) an `RDCU_PCIHP` handle beside CONFIGMG; (c) not carried. Recommended: (a).
1667. **PCI hot plug of a port no tunnel serves** (section 4). (a) Not carried in release 1, a release 2 proposal on NT 3.1 to 4.0 after the maintainers' answer on rdc-winwdm building rdc-usb-core's files, not carried on Windows 95; (b) `rdcucm.sys` on every hot plug port. Recommended: (a).
1668. **Which system takes the new paths** (section 5.1). (a) The NT kernel with a `CurrentVersion` major read as 3 or 4, read first, which also keeps every shared page read of the image's start from being made there; (b) a bridge PDO's refusal of bus relations; (c) the WDM version. Recommended: (a).
1669. **The handle, its grant and its life** (section 5.2). (a) One handle per domain over its exclusive, published, eligible members (Root or Downstream Port, Slot Implemented, Hot-Plug Capable, no Power Controller, an open memory window), at most 16, no setting of its own, kept for the domain's start and made again when a member's claim changes, torn down in the contract's order with every published function withdrawn first; (b) every member granted, a stop answered at once; (c) a handle per member. Recommended: (a).
1670. **The work and the kick** (section 5.4). (a) The work on the domain's thread, every event read after each call, a granted member kicked where the route would invalidate it and never invalidated; (b) the invalidation beside the kick; (c) a thread of its own. Recommended: (a).
1671. **What is done with each event** (section 5.5). (a) `PLACED` with `Start` published, without it logged and left off; `GONE` withdrawing what was published; a `PLACED` at a location still held kept pending, by generation, until the host answers the earlier node gone; `STOP` logged and not answered; `REFUSED` logged; (b) every placed function published. Recommended: (a).
The section 5.6 amendment supersedes question 1672's W2 route for the CM's
own services.

1672. **What is asked of rdc-winwdm** (section 5.6). (a) W1, a bridge host PDO's publish, withdraw and query requests, a published function sized by the host as its owner and made a host PDO, its key by location in a name space of its own, its start setting memory and bus master alone, no configuration of the host's own below a granted port after its walk; W2, the HAL configuration calls on the buses a walked bridge forwards, by mechanism 1 on one processor; (b) W2 and a walk made again at the invalidation; (c) nothing. Recommended: (a).
1673. **The filter's INF on NT 3.1 to 4.0** (section 5.7). (a) `rdcucmf.inf` as it stands, carried in `winwdm\` as `rdcucmf.inx` and installed by `HOSTCTL` with `rdcucmw.inf` in one install of the service `rdcucm`; (b) a new INF of the older systems for it; (c) its lines in `rdcucmw.inf`. Recommended: (a).

## 11. The Windows 95 installer carries the connection manager

Section 6 keeps the driver's existing route; it does not exclude its
installation. Setup installs `rdcucmw.inf` and `rdcucm.sys` from `winwdm`
through the same helper as the USB controllers, matching the undecorated
`Cm.Dev` models. Its separate Thunderbolt / USB4 choice uses the existing
question and `/thunderbolt` switch; declining keeps an installed driver.
The INF goes in `INF\OTHER`, the image in `SYSTEM32\DRIVERS`, with the
same hashes, replacement cleanup and uninstall record as the controllers.
The NT bridge filter `rdcucmf.inx` is never staged on Windows 95.

Where the package puts them now: `winwdm\` gave way to `95\` and `nt3-4\` (design record 0053, section 13), and the connection manager's files are in `95\cm\` and `nt3-4\cm\` (roadmap task 18.10; design record 0053, section 14).

The common connection-manager `/set` rows (`INST_APPLY_CM`) are accepted
as on NT 3.1 to 4.0; the other applicability classes keep their existing
limits. Recorded settings survive updates and `/defaults` and uninstall
clear them through the existing machine-wide value path. This completes
the omission recorded in design record 0057, sections 11 and 14.

The driver's CONFIGMG and PCI guards and PCI hot plug outside tunnel ports
stay as sections 6 and 7 specify. Question 2020 supersedes the former
separate NVMENT speed layer route.
Host cases cover INF matching, the choice, classification, independent
copy state, records, update cleanup, uninstall ownership and settings;
the installer build and the text, list, import and fragment checks follow.
No guest reading is added by this section.

`RdcUsbCmNet` itself has no `/set` row: the shared argument parser refuses
it on every route and names the separate networking control instead. That
rule is kept, as on NT. This section does not add `/tbnet` or `/notbnet`
to either older-system route.

## Amendment for rdc-winwdm 1.4

The maintainers dropped the Windows 95 and Windows NT 3.1 to 4.0 USB4
networking route before release. rdc-winwdm 1.4 has no NDIS host. The
hosted miniport INF and package parts described here are retired.
USB4 networking requires Windows 98 SE or later. The connection manager
still serves Windows 95 and Windows NT 3.1 to 4.0.

Setup removes the old miniport files on upgrade using the installed
file records and the existing ownership checks. The hosted connection
manager settings that enabled the miniport are retired. Verify that
the older Setup routes no longer offer networking, that an upgrade
removes the recorded files, and that the native routes still carry
and offer the miniport.
