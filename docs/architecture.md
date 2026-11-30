# Architecture

How the code is divided, what each part owns, and the interfaces between the parts. It states the intent and what is known so far; it is to be completed by the design records in `docs/design/`, each of which brings the part it designs into line here.

## One set of WDM client drivers for every system

![The four groups of systems over the shared controller cores: which parts are written once, where rdc-winwdm and the upper side sit, and which repository holds each](architecture.svg)

The drivers for devices (storage, keyboard and mouse, audio, network and the rest) are written once, as WDM drivers at WDM 1.0, the level WDM first shipped at in Windows 98. Windows 98 and Windows 2000 and later load them as they are. A system older than those gets a shim that lets it load and run the same binaries, so each device driver is not written again for each system. The shim is also meant to run existing WDM drivers written by others for Windows 98, unmodified. The shim reaches back to Windows 95 and Windows NT 3.1: it is rdc-winwdm (`WDMHOST.SYS` on Windows NT 3.1 to 4.0, `WINWDM.386` on Windows 95), which loads this project's WDM binaries (roadmap questions 491 and 493). Windows 3.0, 3.1x and Windows for Workgroups 3.11 in 386 enhanced mode are served by rdc-usb-dos's own monolithic enhanced mode driver (its Phase 7; its design record 0010), not by the WDM drivers and not through rdc-winwdm (roadmap question 495); DOS, Windows 1 and 2, and Windows 3.x in real and standard mode are served by rdc-usb-dos's monolithic drivers only (the table below).

**Since roadmap question 491 (maintainers: "Move to rdc-winwdm now")**, put to them about this repository's WDM shim and rdc-winwdm, the maintainers' own repository, the option chosen reading "Stop shim work; plan rdc-usb-windows' 95 support on rdc-winwdm from now on": the shim below on Windows 95 and NT 3.1 to 4.0 is no longer this repository's work. Their model (maintainers: "The idea is that OS older than 98SE, users will install WINWDM to get WDM 1.0 and NDIS5. Then install this rdc-usb-windows."): on a system older than Windows 98 SE the user installs WINWDM, which rdc-winwdm carries, for WDM 1.0 and NDIS 5.0, and then this project, whose WDM drivers run on it (roadmap Phase 25); on Windows 98 first edition too (maintainers: "Yes, WINWDM on 98 FE too (Recommended)"; roadmap question 494), revised later (maintainers: "Don't require it (Recommended)"): on the first edition its own NTKERN loads the drivers and the installer does not require rdc-winwdm. The host controller drivers written for those systems, `rdcuusb.sys` on NT 3.1 to 4.0 and `RDCUHCD.VXD` on Windows 95, were retired (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done."; roadmap question 493) and taken out of the tree (roadmap task 25.9): the WDM drivers serve there through rdc-winwdm, rdc-winwdm is studied against what they need first and what it lacks is added to it from this repository's work where the provenance allows (roadmap tasks 25.1 and 25.2; question 496). rdc-winwdm's Windows 95 backend's stage 2 is built in rdc-winwdm by this project's agents (maintainers: "We build stage 2 in rdc-winwdm (Recommended)"), and its NT gaps closed there on branches (maintainers: "Yes, on branches in rdc-winwdm (Recommended)"). Windows 3.0, 3.1 in enhanced mode and Windows for Workgroups 3.11 were planned through rdc-winwdm too, after Windows 95 (maintainers: "Plan 3.x via rdc-winwdm"; (maintainers: "rdc-usb-windows to try supporting Win 3, 3.1 enhanced and wfw sthrough winwdm"), their follow-up correcting the last word to WINWDM; roadmap question 495); not taken: a later answer to question 495 (maintainers: "rdc-usb-dos Phase 7") gives them to rdc-usb-dos's own enhanced mode driver, its Phase 7, and not to rdc-winwdm. Open: the installer's order and its detection of rdc-winwdm (question 497), the USBD exports there (question 498). What follows on the shim stands as the design it was, and as the list of what rdc-winwdm is asked to provide (roadmap task 25.1); where it says this repository holds or supplies the shim below, or that the shim below is part of an older system's host controller driver, read rdc-winwdm. The upper sides stay rdc-usb-function-drivers'. The figure shows the arrangement after questions 491 and 493: the WDM drivers on rdc-winwdm on Windows NT 3.1 to 4.0 and Windows 95, and no host controller driver of this repository's own there.

Three repositories share this work. This one, rdc-usb-windows, holds the WDM host controller drivers, which rdc-winwdm (`WDMHOST.SYS` on Windows NT 3.1 to 4.0, `WINWDM.386` on Windows 95) loads on the older systems, that being the shim below the device drivers; it knows no device kind, with one exception: USB4 networking, which depends on the connection manager and stays with the TB/USB4 host side. rdc-usb-function-drivers holds the device drivers, the code they share, their upper sides and the stand-ins for class framework files (below). rdc-usb-dos holds the monolithic drivers.

This is the intent. No shim is designed yet; each one starts as a record in `docs/design/`.

### What a WDM client driver needs

A WDM client driver has two sides, and a shim has to supply both.

- **Below it:** the kernel services it imports (I/O requests, device objects, memory, locks, timers, events), the Plug and Play and power requests that start, stop and remove it, and the USB request interface of the bus driver. The host controller driver of this repository supplies the USB side on every system. On an older system rdc-winwdm (`WDMHOST.SYS` on Windows NT 3.1 to 4.0, `WINWDM.386` on Windows 95) supplies the rest: the shim below the drivers is rdc-winwdm's, and it loads this repository's WDM host controller drivers with the device drivers.
- **Above it:** the part of the system that uses the device: the disk and file system layers, the keyboard and mouse input path, the sound system, the network stack. A driver that loads but has nothing above it is of no use. On an older system this side is a translator for each kind of device, from what the WDM driver offers to what that system expects. Where Windows 98 has a class framework for the kind, the translator is a stand-in for that framework (below). Where it has none, the translator is part of the device driver itself, in the one binary.

The side above is the larger part of the work and decides, kind by kind, what is worth doing.

So the two halves have two owners. rdc-winwdm provides the shim downward, and loads this repository's WDM host controller drivers; the device drivers and the framework stand-ins provide the shim upward. This repository holds the host controller drivers; the upper sides are in rdc-usb-function-drivers.

### By system

| System | Shim | Notes |
|---|---|---|
| Windows 98 to 10 | None (Windows 98 first edition: its own NTKERN loads the drivers; rdc-winwdm not required, roadmap question 494) | WDM is the system's own driver model. On Windows 98 and ME some kinds still need an upper side (see "The upper side on Windows 98 itself"). |
| Windows NT 3.1 to 4.0 | Stands in for the Plug and Play and power managers | The kernel and its driver format are already those of WDM. Missing are the Plug and Play and power requests, the later kernel calls and the class layers that arrived with Windows 2000. Since roadmap questions 491 and 493 the shim here is rdc-winwdm, installed by the user first, with this project's WDM drivers on it; `rdcuwdm.sys`'s work stopped and `rdcuusb.sys` was retired. |
| Windows 95 | rdc-winwdm's `WINWDM.386`, a VxD that loads this project's WDM binaries and supplies the kernel services they import | This is the larger shim: Windows 98 has a system component for this role and Windows 95 does not, or only in part. Since roadmap questions 491 and 493 the shim here is rdc-winwdm, installed by the user first, with this project's WDM drivers on it; this repository plans no VxD loader of WDM binaries (task 16.1 superseded), and its VxD host `RDCUHCD.VXD` was retired. |
| Windows 95, the second driver | None: monolithic | In rdc-usb-dos, not here: one Plug and Play VxD in WINusb's style, built from the same body of code as its DOS driver, with no WDM binary loaded. It and the shim above are kept side by side and are not installed together on one system (maintainers). |
| Windows 3.0 and 3.1x in 386 enhanced mode | None: a VxD host of this project's own, with the cores built in (roadmap question 82, (maintainers: "Own VxD host later (Recommended)"); design record 0010) | No WDM binary is loaded there, and nothing of WINWDM is needed. Decided before question 82, and standing as written: "WINWDM, an external dependency the user installs" (maintainers), never bundled or copied in. No Plug and Play manager. It and rdc-usb-dos's 386 enhanced mode driver are kept side by side and are not installed together on one system (maintainers). Dropped by roadmap question 141 (maintainers: "rdc-usb-dos only (Recommended)"): Windows 3.x in 386 enhanced mode is carried by rdc-usb-dos's Phase 7 and this repository has no driver for it; the text above stands as history. Question 495's first answer, through rdc-winwdm, is not taken (maintainers: "rdc-usb-dos Phase 7"): rdc-usb-dos's own enhanced mode driver carries Windows 3.0, 3.1 and Windows for Workgroups 3.11. |
| DOS and Windows 1 to 3, Windows 3.1 in enhanced mode included | None: monolithic | In rdc-usb-dos, not here; 386 enhanced mode also has this repository's VxD host of the row above. No WDM binary is loaded: one driver carries the host controller driver and the support for each device kind together, on the controller cores. Dropped by question 141: carried by rdc-usb-dos's Phase 7. So the VxD host of design record 0010 is not built here. |

### How thick each shim is

These are estimates made before any design record, not measurements. Since roadmap question 491 they describe what rdc-winwdm is asked to provide, not work of this repository.

- **Windows NT 3.1 to 4.0, below the drivers: thin.** The kernel, its I/O requests and the driver file format are already what WDM uses. The shim adds the Plug and Play and power requests and the few kernel calls that came later.
- **Windows 95, below the drivers: thick.** Windows 95 as first released has nothing that loads a WDM binary. The shim is a loader plus its own version of every kernel call the drivers import, built on VxD services.
  - **A partial WDM layer may already be there.** The USB supplement of Windows 95 OSR 2.1 installed an early `NTKERN.VXD`, with Microsoft's own USB drivers on it. So some Windows 95 systems already carry a partial WDM layer, older and smaller than the one in Windows 98, and others carry none. The shim has to coexist with it: it must detect it, must not load a second copy of the same services over it, and must not break the USB drivers that depend on it. Whether the shim uses that layer where present, or stands beside it, is for the design record.
- **Above the drivers: by device kind.** Thin where the older system already has a matching layer to connect to, such as disk or network. Thick where it has none, such as audio, whose WDM layers arrived with Windows 98.

### What the shim below does

The shim below is not a general Plug and Play manager. It serves only the devices that this repository's own hub and bus driver finds. Since roadmap question 491 this section is what rdc-winwdm is asked to give this project's drivers (roadmap task 25.1), not a design of this repository; the readings of the shim that was built fixed the order of requests (design record 0013, section 17). Since roadmap question 493 the hub and bus drivers it serves are this project's WDM host controller drivers, loaded by rdc-winwdm too.

- **Matching.** It matches a found device to a driver by the USB identifiers (`USB\VID_xxxx&PID_xxxx` and the class identifiers), from a small table or a minimal reading of the driver's INF. How is for the design record.
- **Loading and starting.** It loads the driver binary, calls its `AddDevice`, and sends the start request.
- **Removal and power.** It sends the removal and power requests as Windows 98 sends them. Windows 98 and ME send no surprise-remove request: a device pulled without warning gets the remove request directly, where Windows 2000 and later send a surprise-remove first. The shim does as Windows 98 does. Source: Microsoft, "Understanding When Remove IRPs Are Issued", https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/understanding-when-remove-irps-are-issued
- **Kernel calls.** It supplies the calls on its list with the behaviour they have in Windows 98: requests and their stack locations, USB requests through the internal submit call, events and other kernel objects, deferred calls, timers, spin locks and the interrupt level rules, memory pools and memory descriptor lists.
- **WDM version.** Asked whether a WDM version is available, it answers yes for 1.0 and no for anything higher. Under rdc-winwdm's `WDMHOST.SYS` on NT 3.1 to 4.0 the answer is 1.10 (maintainers: "Report 1.10 (Recommended)") (roadmap task 25.1); WDM 1.0 stays the minimum a release must complete.

On Windows NT 3.1 to 4.0 most of the kernel calls are the system's own and the shim fills in the missing ones. On Windows 95 the shim supplies them all, as a VxD on the system's virtual machine manager, and works with the system's configuration manager for Plug and Play.

Some differences are not a missing call and cannot be fixed by supplying one. A driver built for WDM has code compiled into it that reads and writes fields of the request, of its stack location and of the driver object directly. Where an older kernel lays these out differently, has a shorter table of request kinds in the driver object (the Plug and Play and power kinds lie beyond what the oldest kernels have), or has no place for the `AddDevice` entry, the shim needs another answer, and Windows NT 3.1 is where this is most likely. The gap analysis in the roadmap finds these before any shim is designed.

### The upper side, by device kind

WDM 1.0 fixes the lower side of a driver, the kernel and USB, but not the upper side. What the upper side connects to on each older system: (Since roadmap question 491 the drivers there, the upper sides with them, are loaded by rdc-winwdm; the upper sides stay rdc-usb-function-drivers', and NDIS 5.0 is given there by rdc-winwdm in the maintainers' model.)

| Device kind | Windows 95 | Windows NT 3.1 to 4.0 |
|---|---|---|
| A device an application opens directly (vendor or custom) | Nothing: no upper side is needed | Nothing: no upper side is needed |
| Keyboard and mouse | The system's keyboard and mouse drivers | The keyboard and mouse class drivers |
| Mass storage | The I/O supervisor | The SCSI port driver |
| Serial | The communications driver (VCOMM) | The COM port device names |
| Network | The system's NDIS, at its own version | The system's NDIS, at its own version |
| Audio and video | None: kernel streaming arrived with Windows 98 | None: kernel streaming arrived with Windows 98 |

A device that an application opens directly is the one case where the same binary runs everywhere with the shim below alone.

NDIS is not at one level even on Windows 98: Microsoft lists Windows 98 first edition at NDIS 4.1, Windows 98 Second Edition and ME at 5.0, and Windows NT 4.0 with Service Pack 3 at 4.1. So the rule for kernel calls, import only what both editions export, has to be made again for NDIS: the network design record names the NDIS level the drivers are written to and the calls they may import. Source: Microsoft, "Overview of NDIS versions", https://learn.microsoft.com/en-us/windows-hardware/drivers/network/overview-of-ndis-versions

**Proposed, not decided: NDIS 5.0** (maintainers: "Record 5.0 as proposed; verify 98 first edition first"). This is the proposal for the level the network design record names. The network drivers are written to NDIS 5.0, and the NDIS stand-in presents NDIS 5.0 to them, as a stated subset: Ethernet (connectionless) miniports with the WDM lower edge; not connection-oriented NDIS, task offload or WMI; power requests answered minimally. Below, the stand-in connects to the system's own NDIS. The reasons:

- 5.0 is the lowest level with a WDM lower edge, which a USB network driver needs to send its USB requests (to be checked, below: Windows 98 first edition, which Microsoft lists at 4.1, already registers `NdisMGetDeviceProperty`, the lower edge's call, `gap-analysis/facts.md`, F10).
- It is the level Windows 98 Second Edition, ME and 2000 have natively (Microsoft's table, above).
- It is the level the existing drivers for 98 SE and ME are written to, and the stand-ins serve drivers written by others too.
- Not 5.1: a driver written to it would not load natively on 98 SE, ME or 2000.

To be verified, not facts yet (the roadmap, task 14.4):

- **Windows 98 first edition,** which Microsoft lists at NDIS 4.1: whether it already has what a 5.0 miniport with a WDM lower edge imports, read in a first-edition guest from the version its NDIS reports and from its export names, as data. If it does not, it needs the stand-in too, by the same mechanism as Windows 95 and NT 4.0, which also have an NDIS of their own under the same module name. Read so far from the files, not a guest: by export names its NDIS registers `NdisMGetDeviceProperty` and everything two 5.0 miniports with a WDM lower edge import, and lacks 16 names Second Edition has (`gap-analysis/facts.md`, F10 and F11); the guest reading is still to do.
- **The NDIS level of each older system.** Microsoft's table lists Windows 95 at 3.1, Windows 95 OSR2 at 4.0, Windows NT 3.5 at 3.0, Windows NT 4.0 at 4.0 and Windows NT 4.0 with Service Pack 3 at 4.1. It does not list Windows NT 3.1 or 3.51: their levels are not verified.

The newest systems break the other way: Windows 8 and later no longer load a driver written to NDIS 5.x or earlier. So a network driver written to the Windows 98 level does not load there as it is, and "Windows 98 and later load the drivers as they are" does not hold for network on Windows 8 to 10. The network design record says what serves those systems: a translation to NDIS 6 that keeps the one binary, or no network driver of this project there. Source: Microsoft, "NDIS 6.30 backward compatibility", https://learn.microsoft.com/en-us/windows-hardware/drivers/network/ndis-6-30-backward-compatibility

### The upper side on Windows 98 itself

Loading as a WDM driver does not connect a driver to every part of Windows 98. For the kinds with no class framework there, the system's own layers are VxD interfaces: storage is reached through the I/O supervisor, and serial ports through VCOMM. A WDM driver does not get these from its kernel imports. So the upper side of these kinds is needed on Windows 98 and ME too, not only on the older systems, and one binary has to reach VxD interfaces there while also running on Windows NT, where they do not exist.

This is an open design question, and a large one: how the one binary registers with those layers, how calls and callbacks cross between the two worlds, and how lifetimes are kept in step. Each kind's design record answers it before any code. Source for the general point: Walter Oney, "Programming the Microsoft Windows Driver Model", chapter 1, "What Kind of Driver Do I Need?".

### Class frameworks

On Windows 98 many device kinds are not served by one driver alone. The driver imports from a class framework file of the system: the HID class driver for keyboards, mice and other HID devices, NDIS for network, kernel streaming and the audio port layers for audio, the stream class for video. Windows 95 and Windows NT 3.1 to 4.0 lack these files or have older ones, and a driver that imports from a missing file does not load.

- **This project's drivers import the frameworks, as ordinary WDM drivers do.** They are not written around them.
- **On an older system a stand-in takes the framework's place.** It is a module with the framework's name and exports, found by the shim's loader, and it is the upper side for its kind: it connects the drivers to what that system has. Since roadmap question 491 the loader is rdc-winwdm's.
- **Planned stand-ins: the HID class and NDIS.** They serve this project's drivers and drivers written by others alike.
- **Later: kernel streaming, the audio port layers and the stream class** (maintainers: "Stand-ins later, in the class drivers repository"). Until they exist, audio and video drivers are not offered on Windows 95 or Windows NT 3.1 to 4.0.
- **Kinds with no framework on Windows 98** (mass storage, serial, printers) have no stand-in: the driver carries its own upper side.
- The stand-ins are in rdc-usb-function-drivers. No framework file of Windows is copied.

### USB support already on the system

Windows 98 and later need no shim, but they do not all start from the same place. The USB support a system already carries depends on its edition, its service pack and what its user added. The drivers here install and work at every one of these levels, and none is assumed.

| System | What varies |
|---|---|
| Windows 3.0 and 3.1x in 386 enhanced mode | No USB support of its own. rdc-usb-dos's drivers or WINUSB installed or not (the VxD host's startup gate, design record 0010, section 7). Dropped by question 141: carried by rdc-usb-dos's Phase 7. |
| Windows 95 | With or without the OSR 2.1 USB supplement and its early `NTKERN.VXD` (above). |
| Windows 98, first edition and Second Edition | The two editions carry the same USB drivers at different versions, and Second Edition adds `usbser.sys` (`gap-analysis/facts.md`, F3 and F5). Neither has a general mass storage driver of its own. Second Edition may have the unofficial NUSB pack, or may not; both NUSB readmes read (3.3 and 3.6) say "Only for Windows 98SE English". NUSB adds a general mass storage driver; NUSB 3.6 also replaces system USB drivers, while 3.3 replaces storage and other system files and no USB driver (`gap-analysis/facts.md`, F3). Whether NUSB installs on the first edition is not checked. |
| Windows ME | Its own USB drivers, with a general mass storage driver built in. It is neither Windows 98 with NUSB nor Windows 2000. |
| Windows 2000 | USB support differs from the first release through Service Pack 4; high-speed (EHCI) support came with Service Pack 4 (`gap-analysis/facts.md`, F2). Whether an update for an earlier service pack also carried it is not checked. |
| Windows XP | USB support differs from the first release through Service Pack 3; high-speed (EHCI) support came with Service Pack 1. |

What this asks of the drivers:

- **Detect, do not assume.** A driver finds out what is present on the system it is on. It does not infer it from the Windows version alone, because a service pack or NUSB changes it.
- **Coexist both ways.** The drivers work where a system or NUSB driver for the same device kind is present, and where none is. They do not break the system's own USB drivers on the controllers those still serve, and they do not replace or remove system or NUSB files.
- **Who serves a device where both could** is for the design record of each device kind.
- **Each level is a test target.** The test plan names the editions, service packs and the with-NUSB and without-NUSB cases it covers.

### Streams, and where the UAS driver lives

The UAS driver is a device driver like the others: it is in rdc-usb-function-drivers and reaches the bus only through the USB request interface. Over USB 2.0 it needs nothing beyond the ordinary requests. At SuperSpeed it needs streams on its bulk endpoints, and those are the bus driver's to give. So the interface between the two is part of the bus driver's request interface: specified here, used there.

What that interface has to carry:

- **Opening and closing the streams of an endpoint,** and a handle to send a transfer on one stream.
- **The recovery rules,** written down as part of the interface: what the bus driver does to a stream endpoint when a transfer is cancelled, a pipe is reset or the port is reset, and what the client must then do. The xHCI98 work found the defects of this area in these rules, not in either driver alone.
- **A way for the client to read what the controller cannot do,** for a controller that must not be sent a change of one stream's position. In xHCI98 this is a handshake, not a capability the client reads: the client declares that it runs the stream recovery itself, and the bus acknowledges, per endpoint, on a controller its setting selects (`gap-analysis/facts.md`, F8).

xHCI98's UAS driver uses a private request of its own bus driver, so it has streams only above that bus; xHCI98's bus driver also answers the Windows 8 stream requests, for Windows' own UAS driver (`gap-analysis/facts.md`, F8; `gap-analysis/streams.md`, section 2). Windows 8 and later define stream requests in the system's own USB driver interface (`URB_FUNCTION_OPEN_STATIC_STREAMS`). Offering that shape on every system would let this project's UAS driver run above the system's own xHCI driver on Windows 8 and later, and let a UAS driver written by others for those systems run above this bus driver. The check of task 14.2 found that a driver written at WDM 1.0 can be given that shape as data and IRPs it builds itself, as long as it does not link `usbdex.lib`, whose x64 and x86 builds both import calls Windows 98 lacks (`gap-analysis/streams.md`, sections 1.5 and 3.1).

Decided (maintainers: "Windows 8 shape + extension"): this project's UAS driver uses the Windows 8 stream requests, with a private extension for the recovery handshake and the controller flag; Windows' own clients are answered in the Windows 8 shape. This is a change from xHCI98's behaviour, chosen by the maintainers ahead of the parity release, and a stated exception to "No behaviour beyond xHCI98's" (`roadmap.md`, "The goal"). The design record of the bus driver's request interface (task 2.1) writes it. What this subsection says of USB 2.0, of Windows 8 and of xHCI98 is listed with the facts not yet checked (below), each with where it is to be checked.

### Facts not yet checked

These statements in this document are written from general knowledge and are not yet tied to a source that a fresh clone can check. The gap analysis in the roadmap checks each one, and until then no design depends on them:

- That the USB supplement of Windows 95 OSR 2.1 installed an early `NTKERN.VXD`, and what that file supplies. Checked: see [gap-analysis/facts.md, F1](gap-analysis/facts.md#f1-the-osr-21-usb-supplement-and-ntkernvxd): confirmed, and what it supplies read from the supplement itself (95 of the 112 calls); not read on an installed system.
- Which service packs and updates of Windows 2000 and Windows XP brought high-speed (EHCI) support. Checked: see [gap-analysis/facts.md, F2](gap-analysis/facts.md#f2-ehci-on-windows-2000-and-xp): XP Service Pack 1 and 2000 Service Pack 4, the 2000 first release and the SP1 and SP3 media without EHCI; not read: SP2; still unchecked: a separate update for an earlier 2000 service pack.
- What Windows 98 first edition, Second Edition and ME each carry for USB mass storage, and exactly which system files NUSB adds and replaces. Checked: see [gap-analysis/facts.md, F3](gap-analysis/facts.md#f3-usb-mass-storage-on-98-98-se-and-me-and-what-nusb-adds-and-replaces): both editions, ME and NUSB 3.3 and 3.6; still unchecked: whether NUSB installs on the first edition.
- The length of the request-kind table in the driver object, and the place of the `AddDevice` entry, on each of Windows NT 3.1, 3.5, 3.51 and 4.0. Belongs to task 14.1: see [gap-analysis/facts.md, F4](gap-analysis/facts.md#f4-the-driver-object-on-nt-31-to-40): answered from the kits' headers for NT 3.1, 3.51 and 4.0 (22, 24 and 28 entries; no place for `AddDevice` on 3.1 and 3.51); still to do: NT 3.5, and the running kernels, in guests.
- Which class framework files are present on Windows 98 first edition as against Second Edition. Checked: see [gap-analysis/facts.md, F5](gap-analysis/facts.md#f5-class-framework-files-on-98-first-edition-and-second-edition): both editions confirmed.
- That UAS over USB 2.0 uses no streams, and uses them at SuperSpeed: to be tied to the section of the USB Attached SCSI specification that says so. Checked: see [gap-analysis/facts.md, F6](gap-analysis/facts.md#f6-uas-and-streams-by-speed): UASP 1.0 sections 5.3.1 and 5.4.1, the wording corrected there.
- That Windows 8 is the first Windows whose USB driver interface defines stream requests, and their names: to be tied to the driver kit header that declares them, with the kit's version. Checked: see [gap-analysis/facts.md, F7](gap-analysis/facts.md#f7-windows-8-and-the-stream-requests): confirmed from Microsoft's reference, the Windows 11 kit's `usb.h` (behind `NTDDI_WIN8`) and the earlier kits; not read: a Windows 8 kit itself.
- What xHCI98 does: that its UAS driver opens streams by a private request of its own bus driver and has none above another, and that its bus driver and UAS driver share written recovery rules and a flag for a controller that must not be sent a change of one stream's position. To be tied to the files of the xHCI98 repository that hold them (at this writing `src/xhci98_streams.h` and `src/uas/uas_streams.h`), with the snapshot identified. Checked: see [gap-analysis/facts.md, F8](gap-analysis/facts.md#f8-what-xhci98-does): corrected there (the flag is a handshake, and xHCI98 also answers the Windows 8 stream requests).
- That the stream requests Windows 8 and later define for client drivers (`URB_FUNCTION_OPEN_STATIC_STREAMS` and what goes with it) can be offered by a bus driver to a client written at WDM 1.0 on Windows 98 to 7: which structures, request header sizes and interface versions they need, what a client asks the bus driver first, and how a UAS driver of those systems uses them. Checked: see [gap-analysis/facts.md, F9](gap-analysis/facts.md#f9-the-windows-8-shape-for-a-wdm-10-client) and [gap-analysis/streams.md](gap-analysis/streams.md); the x64 `usbdex.lib` of the Windows 11 kit imports six calls Windows 98 lacks, and so does the x86 one, read from the Windows 11 22H2 kit (10.0.22621.0) because the 10.0.28000.2526 kit ships no x86 kernel library ([gap-analysis/streams.md](gap-analysis/streams.md), section 1.5).
- That NDIS 5.0 is the lowest NDIS level with a WDM lower edge ("The upper side, by device kind", the NDIS proposal): to be tied to the NDIS documentation of the Windows 98 and Windows 2000 driver kits. Belongs to task 14.4: see [gap-analysis/facts.md, F10](gap-analysis/facts.md#f10-ndis-50-and-the-wdm-lower-edge): the 2000 kit's `ndis.h` has the WDM lower edge and the NT 4.0 kit's does not, but 98 first edition's NDIS already registers its call; not settled by files.
- What Windows 98 first edition's NDIS gives a 5.0 miniport with a WDM lower edge, and the NDIS levels of Windows NT 3.1 and 3.51, which Microsoft's table does not list (the same proposal). Belongs to task 14.4: see [gap-analysis/facts.md, F11](gap-analysis/facts.md#f11-windows-98-first-editions-ndis-and-nt-31-and-351): by export names, the first edition's NDIS gives everything two 5.0 miniports with a WDM lower edge import (a reading of files); still to do: the first-edition guest reading of the level its NDIS reports, and the NT 3.1 and 3.51 levels as each running system accepts them; by the kits' headers, NT 3.1 writes for NDIS 3.0 with MAC drivers only and NT 3.51 for NDIS 3.0 with miniports too, neither with the WDM lower edge.

### Limits

- The drivers of this project load on Windows 98, first edition and Second Edition alike, so they import only kernel calls that both export.
- The shim's target is what Windows 98 gives a WDM driver: the calls it exports and how they behave. That is wider than what this project's own drivers import, because drivers written by others for Windows 98 are to run on it unmodified. The end goal is all of it: on Windows 95, every call Windows 98 exports to WDM drivers. Need decides only the order, the calls our own drivers import first.
- Each shim keeps a list of the kernel calls it supplies so far. A driver that imports anything else is refused at load, not left to fail later. Since roadmap question 491 this is asked of rdc-winwdm (roadmap task 25.1, item 1).
- A driver written by others carries no upper side for an older system. So on an older system it is of use for a device an application opens directly, and for a kind whose framework has a stand-in. A list is kept of the drivers tested and where each works.
- The same binary on every system is the aim. Where a system cannot give a device kind its upper side, that kind is not offered there; the driver is not forked to hide it.
- No system component of a later Windows is copied to an earlier one.
