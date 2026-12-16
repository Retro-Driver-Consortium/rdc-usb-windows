# Architecture

How the code of rdc-usb-windows is divided, what each part owns, and the interfaces between the parts, as the repository stands at 0.1.7.0 and as the roadmaps plan it after that. The first part, "The overview at 0.1.7.0", is a plain account for contributors and maintainers; each claim names the document it rests on. The parts from "One set of WDM client drivers for every system" on are the earlier design intent for the shim and the upper side; they are kept as written, and where the overview and they differ, the overview and the design records it cites hold.

## The overview at 0.1.7.0

The figure shows the parts by system: the programs at the top, the four columns of systems, the drivers each column loads and what loads them, and rdc-usb-core beneath; the legend marks what is written once and shared, the upper sides that rdc-usb-function-drivers supplies, and rdc-winwdm.

![Architecture by system, showing the shared controller cores, WDM hosts, client drivers and USB4 networking on each system's own NDIS](architecture.svg)

### Purpose and scope

rdc-usb-windows holds the operating-system side of the USB host controller drivers for Windows, with their installer and tools. The controller logic is not here: it is in rdc-usb-core, which this repository builds against (`AGENTS.md`, "Purpose" and "The rules that define this repository"). A driver here supplies services to the core and presents the result to its operating system. A fix about how a controller behaves goes to rdc-usb-core.

The project began from xHCI98 and WINusb (`README.md`, "Motivation"; `docs/arrival-plan.md`). The measure of its first goal is feature parity with xHCI98 3.6.0.0 (`docs/roadmap.md`, "What parity means"). DOS and Windows 1 to 3 are not here: rdc-usb-dos carries them, and the class and device drivers are rdc-usb-function-drivers' (`AGENTS.md`, "Purpose").

Each release is one download, `rdc-usb-windows-<version>.zip`, cut with the scope `noboot` from 0.1.5.0 on, so USB boot pieces are in the tree but not in the download (`README.md`, "Downloads"; `docs/build-and-test.md`, "Release scope"; `releases/README.md`). 0.1.7.0 changes little in the controller drivers: it takes rdc-usb-core 0.1.5.0, bundles the function drivers of rdc-usb-function-drivers 0.1.6.0 (pin `254e12b4`), and adds a known limit for Windows 98 SE storage (approved wording) (`docs/using/release-notes.md`, "Changes in 0.1.7.0"); most of its other commits are guest test rig work (design records 0258 to 0260).

### Systems covered

| Family | Drivers and route | Source |
|---|---|---|
| Windows 98 first edition, 98 SE, ME | WDM drivers on the system's own NTKERN: `rdcuxhci.sys`, `rdcuehci.sys`, `rdcucm.sys`; the first edition takes the INF in `98-me\fe` and ordinary USB and EHCI only | `README.md`, "Which Windows and which controllers"; design record 0226 |
| Windows 2000, XP, Server 2003 (x86 and x64) | `rdcuxhci.sys`, `rdcucm.sys`; `rdcuehci.sys` only where Windows has no USB 2.0 driver (2000 before SP4, XP first release) | `README.md`; `docs/using/ehci.md` |
| Vista, 7 | `rdcuxhci.sys`, `rdcucm.sys`; 64-bit in test-signing mode | `README.md` |
| 8, 8.1, 10 below build 22000 | `rdcucm.sys` for Thunderbolt and USB4; `rdcuxhci.sys` offered but not supported; Windows 11 not supported | `README.md`; `docs/using/release-notes.md` |
| Windows 95 (first release and OSR2), NT 3.1, 3.5, 3.51, 4.0 | The same WDM images on rdc-winwdm, installed first; the package's `95\` and `nt3-4\` folders | `docs/using/install-winwdm.md`; `docs/using/older-systems.md` |

Windows 95 and NT 3.1 to 4.0 on rdc-winwdm (1.2 or 1.3) are supported from 0.1.5.0. They were planned for 0.1.4.0, but that download, cut with the scope `98-up`, left out the `95\` and `nt3-4\` folders by mistake (`releases/README.md`, "Release 0.1.4.0" and "Release 0.1.5.0"; `docs/roadmap.md`, the release scope). Windows 3.x in 386 enhanced mode is not served here: rdc-usb-dos carries it (roadmap question 141; `AGENTS.md`, "Purpose").

### The controller drivers and their relation to rdc-usb-core

There are two controller drivers. `rdcuxhci.sys` is the xHCI (USB 3) driver in `src/wdm`; `rdcuehci.sys` is in `src/wdm/ehci` (`src/wdm/README.md`; `src/wdm/ehci/README.md`). `rdcuehci.sys` is the function driver of each EHCI controller it is installed on and the bus driver of everything behind it, on rdc-usb-core's EHCI core. The same image also carries the core's UHCI and OHCI cores, which is how those controller types are served on Windows 95 and NT 3.1 to 4.0 under rdc-winwdm (`src/wdm/ehci/README.md`; design records 0015 and 0052). On Windows 98 SE to 10 no UHCI or OHCI driver of this project is installed: Windows' own stay (`docs/roadmap.md`, Phase 21, "The first release"). There is no separate OHCI or UHCI driver file in the tree.

Each driver is built against a pinned commit of rdc-usb-core, named in `src/wdm/core.commit` for the xHCI image and `src/wdm/ehci/core.commit` for the EHCI image; the build stops when the core checkout is not that commit unless the files it builds from are the same (the comments in those files; `scripts/build-wdm.ps1`). At 0.1.7.0 both name rdc-usb-core 0.1.5.0, commit `e2e4f52f`, host contract 0.40. The xHCI image carries the call sites of the core's optional port routing hook (0.39) in start, stop, resume and shutdown; Windows leaves the hook unbound and keeps its existing Intel port routing code, and the driver does not use the optional Bus Master Enable grant (0.40) (`docs/using/release-notes.md`, "Changes in 0.1.7.0"). The core talks to the driver through its host contract, `rdcuhost.h`, whose services the driver implements on the kernel (`src/wdm/ehci/README.md`, `rdcu_ehci_os.c`; design records 0001, 0018 and 0025). Two more images sit beside the xHCI driver: `rdcuhlpr.sys`, an x86 helper the 32-bit INF installs on Windows 2000 and later; it gives the one x86 `rdcuxhci.sys`, which may import nothing Windows 98 lacks, the kernel routines for message-signalled interrupts on Vista and later and the finer timer (`src/wdm/README.md`), and `rdcucm.sys`, the Thunderbolt and USB4 connection manager (`src/wdm/cm`; design record 0017). `rdcuxhci.sys`, `rdcucm.sys` and the NDIS 5 and NDIS 6.20 networking miniports also have x64 images, with their `-amd64` INFs, for XP x64, Server 2003 x64 and 64-bit Vista to 10; `rdcuehci.sys`, `rdcuhlpr.sys` and `RDCUPFW.SYS` are x86 only (`src/wdm`, `src/wdm/cm`, `src/wdm/net`, `src/wdm/ehci`). `rdcuusbd.sys` supplies the `usbd.sys` descriptor routines that Windows 95 and NT 3.1 to 4.0 lack (`src/wdm/usbd/README.md`; design record 0024). `RDCUPFW.VXD` (Windows 95, 98 SE, ME) and `RDCUPFW.SYS` (x86 2000 to 10) close each PCI-to-PCI bridge's prefetchable window lying wholly above 4 GB before the PCI driver reads the bridges (`src/vxd/pfw`, `src/wdm/pfw`). The mark service `rdcumark` (`RDCUMARK.EXE`, `RDCUMK64.EXE`, a Win32 service on 2000 to 10) keeps the connection manager's child filter on a tunnelled device across a rebuild of its stack (`src/wdm/mark`; design record 0017).

### USB4 networking

The USB4 networking drivers connect to `rdcucm.sys` and use each system's own NDIS. On Windows 95 and NT 3.1 to 4.0, rdc-winwdm provides WDM services for the connection manager.

| System | Driver | NDIS interface |
|---|---|---|
| Windows NT 3.1 | `rdcun31.sys` | NDIS 3.0 full MAC |
| Windows NT 3.5, 3.51 and 4.0 | `rdcunet.sys` | NDIS 3.0 miniport |
| Windows 95 | `rdcun95.sys` | Native NDIS miniport |
| Windows 98 first edition, 98 SE, ME and 2000 to 7 | `rdcunet.sys` | NDIS 5 miniport |
| Windows 8, 8.1 and 10 | `rdcunet6.sys` | NDIS 6.20 miniport |

See [design record 0267](design/0267-native-ndis-usb4-networking.md) and the [package layout](../scripts/make-packages.ps1).

### rdc-winwdm, WDMHOST and the VxDs on the 9x family

Windows 98 first edition and later load a WDM driver as it is. Windows 95 and NT 3.1 to 4.0 do not have WDM, so the user installs rdc-winwdm first: `WDMHOST.SYS` hosts the drivers on NT 3.1 to 4.0 and `WINWDM.386` on Windows 95. Setup stops before any change where it is missing and names it; it is never bundled (`README.md`, "Windows 95 and Windows NT 3.1 to 4.0"; `docs/roadmap.md`, questions 491 and 493; design records 0053 and 0054, section 1). The earlier hosts of this repository, `rdcuusb.sys` and `RDCUHCD.VXD`, were retired (roadmap questions 491 and 493, task 25.9). What remains of VxD code here is `RDCUPFW.VXD` for Windows 95, 98 SE and ME and the optional storage VxD source in `src/vxd/msbv` (`AGENTS.md`, "Repository layout"; roadmap task 8.10). On Windows 9x the class and device drivers still meet VxD interfaces, the I/O supervisor for storage and VCOMM for serial, from inside one WDM binary (the section "The upper side on Windows 98 itself" below).

### The hub, bus and PDO model

Each controller driver is a bus driver. The controller's function device object makes a root hub physical device object whose id is `USB\RDCUXHCI_ROOT_HUB`, with no compatible id, so that only this driver's own INF binds it and `usbhub.sys` never comes back on top; the driver then attaches a second role over it as the root hub's function driver. Every enumerated device gets a PDO, a child of the root hub wherever it sits in the topology, created when its port reaches Present and reported through the root hub's bus relations. An external hub is a PDO the driver's INF binds (`USB\RDCUXHCI_HUB` and `USB\RDCUXHCI_HUB30`), with a third role over it that presents the PDOs behind it; a composite device has a fourth role. Device ids follow `usbhub`'s: `USB\VID_vvvv&PID_pppp` with the revision form ahead of it, the class ids, an instance id from the serial number where there is one and otherwise from the port and route string (`src/wdm/rdcu_hcd_rh.c`, `rdcu_hcd_hubfdo.c` and `rdcu_hcd_pdo.c` file headers; design records 0001 and 0251). Device drivers above it, here and in rdc-usb-function-drivers, reach the bus through the USB request interface; the interface is Windows' for URBs, with this project's own extension for streams (design record 0011; `docs/testing/streams-extension.md`; the section "Streams, and where the UAS driver lives" below).

### Class and function drivers bundled from rdc-usb-function-drivers

The class and manufacturers' drivers (storage, UAS, HID, audio and others) are rdc-usb-function-drivers' work, and the package carries selected files from it (`README.md`; `AGENTS.md`, "Purpose"). `src/wdm/class.commit` pins the commit of that repository whose released files the package takes, read from its flat `releases/` tree and checked against `scripts/class-release-files.sha256`; at 0.1.7.0 it names `254e12b4`, rdc-usb-function-drivers 0.1.6.0, where 0.1.6.0 named `70f45ec2` (the comments in `src/wdm/class.commit`; `docs/using/release-notes.md`, "Changes in 0.1.7.0" and "Changes in 0.1.6.0"; design record 0113 for the version and file match rule). `src/wdm/class` holds this repository's INFs that install those drivers on Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, in the older systems' form (`src/wdm/class/README.md`; design record 0053). The kinds carried include storage and UAS, HID with its class stand-in `hidclass.sys` for Windows 95 and NT 3.1 to 4.0, serial, printer, audio and MIDI, video with the standalone viewer `RDCUCAM.EXE`, network and others (`docs/using/install-winwdm.md`; `docs/using/integration.md`; `scripts/make-packages.ps1`). The package puts the offered drivers under `USBDRV\` by kind and Windows family, each folder a complete Have Disk set, and puts the UAS and storage drivers beside the controller drivers (`README.md`, "The package"; `docs/using/release-notes.md`, "Changes in 0.1.5.0" and "Changes in 0.1.6.0"; design record 0072). The 0.1.7.0 known limit on Windows 98 SE storage, an unplug during a write, is a function-driver defect whose fix is planned for the next function-driver release (`docs/using/release-notes.md`, "Known limits" of 0.1.7.0).

### The installers

The installer has one engine and several front ends (`src/installer/README.md`, "Form" and the file table; design record 0002). `SETUP.EXE` at the package root starts the window `RDCUWIZ.EXE` (`RDCUWZ64.EXE` on 64-bit Windows); `RDCUINST.EXE` (`RDCUIN64.EXE` on 64-bit Windows) is the console front end and `RDCUSCR.EXE` (`RDCUSC64.EXE`) the script installer; `INSTALL.BAT` is the batch entry. On NT 3.1 and 3.5, `SETUP.EXE` starts `RDCUWZ31.EXE` for interactive runs (`docs/using/install-winwdm.md`; design record 0232). `RDCUFIN.EXE` (`RDCUFN64.EXE`) is the upgrade's finishing step and the Windows 2000 and XP uninstall resume, started before logon (design record 0056). The installer programs are in the package's `tools\rdcuinst\`. `rdcupg.dll`, in `95\`, is the property-page provider Windows 95 Setup takes. The window's unattended mode is `/unattended`. A Win16 helper, `RDCUDI.EXE`, installs devices on Windows 98 SE and ME and on Windows 95 (`src/installer/README.md`; `docs/using/install.md`; `docs/using/install-unattended.md`). The window shows what it will do for each controller before it changes anything and offers a driver only where no other stack serves the controller (`docs/using/controller-coexistence.md`; design record 0061). The INFs are `rdcuxhci.inf`, `rdcuxhcw.inf` and their 64-bit forms in `src/wdm`, `rdcuehci.inf` and `rdcuehcw.inf` in `src/wdm/ehci`, and the connection manager's, networking and class INFs beside their images; the build stamps each INF's `DriverVer` and checks it (`AGENTS.md`, "How work is done"; `scripts/check-driverver.ps1`; `docs/design/0113-release-version.md`). Window and console text are the maintainers' wording; new strings are drafts until approved (`AGENTS.md`).

### The USB Tree and diagnostics

The USB Tree is `RDCUTR32.EXE`, with `RDCUTR64.EXE` for 64-bit Windows and `RDCUTR31.EXE` for NT 3.1 and 3.5 (`src/tree`; `docs/using/usb-tree.md`). It lists every controller with its hubs, ports and devices, ejects a device safely, runs from the notification area, changes the driver settings in its Settings window and writes the report and the snapshot used in a problem report. It has a one-shot command line (`docs/using/tree-command-line.md`), for example `/devices` and `/eject`. The drivers' logs go to the debugger at a settable level, and the installer writes an install log (`docs/testing/driver-log-levels-debugview.md`; `docs/using/install-log.md`; `docs/testing/log-export-door.md`). `RDCUQUAL` and its field-report batch file `QUALREP.BAT`, rdc-usb-core's work carried in the package's `tools\rdcuqual\`, gather what a bug report needs (`docs/using/release-notes.md`, "Changes in 0.1.5.0"; `scripts/make-packages.ps1`). Known problems by system are in `docs/using/troubleshooting.md` and `docs/issues/`.

### Build and test

Each operating-system folder builds with that system's own toolchain and may import only what that system provides, with an explicit list for each binary checked in the build (`AGENTS.md`; `docs/build-and-test.md`, "The rule"). Windows 32-bit WDM builds use MSVC 6.0 and the Windows 2000 DDK, the helper, NDIS 6 and 64-bit images use WDK 7.1, `rdcuusbd.sys` the NT 4.0 DDK, and the VxDs Open Watcom 2 and the Windows 98 SE DDK (`README.md`, "Building"). The checks are PowerShell and Python scripts in `scripts/`: the text rule, the import lists, the settings, IRQL, names and the roadmap lists among them, with self-tests in `tests/` (`docs/build-and-test.md`, "The checks"; `tests/README.md`).

Tests run on two levels. Host suites in `tests/host` run on the build host. Driver tests run in QEMU guests, and on real machines where the maintainers choose to take them; the test plan names the systems, images and cases (`docs/build-and-test.md`, "How tests are run"; `docs/testing/test-plan.md`). The guest rig is under `tests/guests`; its latest records stop a reading on a Windows 9x exception screen or a stalled black screen and capture the CPU state there (design records 0258 to 0260); what was read is in `docs/testing/`. A reading on an emulator is called an emulator reading, and a single reading is called single; an emulator reading may close a task, including one that asks for a real machine, and a reading on a real machine is extra evidence (`AGENTS.md`, "How work is done"). Before a release is uploaded, the stress, upgrade and install suites must pass on the signed download (`docs/build-and-test.md`, "The release gates"). What was run and what was observed is in `docs/testing/`, and what is still owed is in `docs/testing/untested-release-1.md` and `docs/testing/untested-later-releases.md`.

### After 0.1.7.0

What the documents say is planned later, not built or not yet in a download:

- **A fix for the 98 SE storage unplug.** Planned for the next function-driver release (`docs/using/release-notes.md`, "Changes in 0.1.7.0").
- **UAS throughput on 98 SE and ME.** A known limit with its work moved to the next release (`docs/roadmap.md`, task 5.9; `docs/issues/0079-w98me-uas-throughput.md`).
- **USB boot.** Windows Setup driver media and the F6 floppy, the installed-system converter, recovery, and booting 98 first edition, SE and ME from a USB disk are planned for release 2 and sit in the tree as `src/bootconv`, `src/ntboot` and the optional storage VxD source `src/vxd/msbv` (`docs/using/boot-usb.md`; `docs/using/integration.md`; `docs/using/settings-ntboot.md`; `docs/testing/untested-later-releases.md`, "USB boot in release 2"). The boot media for older NT under rdc-winwdm are for a later release (`docs/using/boot-usb.md`).
- **Older systems.** PCI hot plug of a port no tunnel serves on NT 3.1 to 4.0 and Windows 95 (`docs/using/older-systems.md`); and the readings owed there, listed in `docs/testing/untested-later-releases.md`.
- **Improvements over xHCI98.** Phase 22 of `docs/roadmap-release-2.md` holds each as a numbered design record agreed before its code; none is listed yet.
- **Release 2 and later tasks and the readings owed** are in `docs/roadmap-release-2.md`; the open questions are in `docs/roadmap.md`.

Facts of this part not confirmed from this repository alone: the later direction of rdc-winwdm and of rdc-usb-function-drivers, which those repositories' roadmaps own.

## Earlier design intent: the shim and the upper side

The sections below describe the earlier design. The rdc-winwdm plan quoted under "One set of WDM client drivers for every system" included an NDIS layer. Design record 0267 supersedes that part of the plan. USB4 networking uses each system's own NDIS.

## One set of WDM client drivers for every system

(The figure is in the overview above.)

The drivers for devices (storage, keyboard and mouse, audio, network and the rest) are written once, as WDM drivers at WDM 1.0, the level WDM first shipped at in Windows 98. Windows 98 and Windows 2000 and later load them as they are. A system older than those gets a shim that lets it load and run the same binaries, so each device driver is not written again for each system. The shim is also meant to run existing WDM drivers written by others for Windows 98, unmodified. The shim reaches back to Windows 95 and Windows NT 3.1: it is rdc-winwdm (`WDMHOST.SYS` on Windows NT 3.1 to 4.0, `WINWDM.386` on Windows 95), which loads this project's WDM binaries (roadmap questions 491 and 493). Windows 3.0, 3.1x and Windows for Workgroups 3.11 in 386 enhanced mode are served by rdc-usb-dos's own monolithic enhanced mode driver (its Phase 7; its design record 0010), not by the WDM drivers and not through rdc-winwdm (roadmap question 495); DOS, Windows 1 and 2, and Windows 3.x in real and standard mode are served by rdc-usb-dos's monolithic drivers only (the table below).

**Since roadmap question 491 (maintainers: "Move to rdc-winwdm now")**, put to them about this repository's WDM shim and rdc-winwdm, the maintainers' own repository, the option chosen reading "Stop shim work; plan rdc-usb-windows' 95 support on rdc-winwdm from now on": the shim below on Windows 95 and NT 3.1 to 4.0 is no longer this repository's work. Their model (maintainers: "The idea is that OS older than 98SE, users will install WINWDM to get WDM 1.0 and NDIS5. Then install this rdc-usb-windows."): on a system older than Windows 98 SE the user installs WINWDM, which rdc-winwdm carries, for WDM 1.0 and NDIS 5.0, and then this project, whose WDM drivers run on it (roadmap Phase 25); on Windows 98 first edition too (maintainers: "Yes, WINWDM on 98 FE too (Recommended)"; roadmap question 494), revised later (maintainers: "Don't require it (Recommended)"): on the first edition its own NTKERN loads the drivers and the installer does not require rdc-winwdm. The host controller drivers written for those systems, `rdcuusb.sys` on NT 3.1 to 4.0 and `RDCUHCD.VXD` on Windows 95, were retired (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done."; roadmap question 493) and taken out of the tree (roadmap task 25.9): the WDM drivers serve there through rdc-winwdm, rdc-winwdm is studied against what they need first and what it lacks is added to it from this repository's work where the provenance allows (roadmap tasks 25.1 and 25.2; question 496). rdc-winwdm's Windows 95 backend's stage 2 is built in rdc-winwdm by this project's agents (maintainers: "We build stage 2 in rdc-winwdm (Recommended)"), and its NT gaps closed there on branches (maintainers: "Yes, on branches in rdc-winwdm (Recommended)"). Windows 3.0, 3.1 in enhanced mode and Windows for Workgroups 3.11 were planned through rdc-winwdm too, after Windows 95 (maintainers: "Plan 3.x via rdc-winwdm"; (maintainers: "rdc-usb-windows to try supporting Win 3, 3.1 enhanced and wfw sthrough winwdm"), their follow-up correcting the last word to WINWDM; roadmap question 495); not taken: a later answer to question 495 (maintainers: "rdc-usb-dos Phase 7") gives them to rdc-usb-dos's own enhanced mode driver, its Phase 7, and not to rdc-winwdm. Open: the installer's order and its detection of rdc-winwdm (question 497), the USBD exports there (question 498). What follows on the shim stands as the design it was, and as the list of what rdc-winwdm is asked to provide (roadmap task 25.1); where it says this repository holds or supplies the shim below, or that the shim below is part of an older system's host controller driver, read rdc-winwdm. The upper sides stay rdc-usb-function-drivers'. The figure shows the arrangement after questions 491 and 493: the WDM drivers on rdc-winwdm on Windows NT 3.1 to 4.0 and Windows 95, and no host controller driver of this repository's own there.

Three repositories share this work. This one, rdc-usb-windows, holds the WDM host controller drivers, which rdc-winwdm (`WDMHOST.SYS` on Windows NT 3.1 to 4.0, `WINWDM.386` on Windows 95) loads on the older systems, that being the shim below the device drivers; it knows no device kind, with one exception: USB4 networking, which depends on the connection manager and stays with the TB/USB4 host side. rdc-usb-function-drivers holds the device drivers, the code they share, their upper sides and the stand-ins for class framework files (below). rdc-usb-dos holds the monolithic drivers.

This is the intent as first written. The shim below the drivers is now rdc-winwdm's (above); a change in what this repository asks of it starts as a record in `docs/design/`.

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

WDM 1.0 defines the kernel and USB interfaces on the lower side of a driver. The upper side connects to the layers listed below. rdc-winwdm loads the WDM drivers on these systems, and rdc-usb-function-drivers supplies their class-specific upper sides.

| Device kind | Windows 95 | Windows NT 3.1 to 4.0 |
|---|---|---|
| A device an application opens directly (vendor or custom) | Nothing: no upper side is needed | Nothing: no upper side is needed |
| Keyboard and mouse | The system's keyboard and mouse drivers | The keyboard and mouse class drivers |
| Mass storage | The I/O supervisor | The SCSI port driver |
| Serial | The communications driver (VCOMM) | The COM port device names |
| Network | The system's NDIS, at its own version | The system's NDIS, at its own version |
| Audio and video | None: kernel streaming arrived with Windows 98 | None: kernel streaming arrived with Windows 98 |

A device that an application opens directly is the one case where the same binary runs everywhere with the shim below alone.

The NDIS interface a driver uses can differ from the version the system provides. For example, the NDIS 5 USB4 miniport uses the system's NDIS directly on Windows 98 first edition. Windows 8, 8.1 and 10 use the NDIS 6.20 miniport. See [USB4 networking](#usb4-networking) and [the Windows 98 NDIS interfaces](gap-analysis/facts.md#f11-windows-98-first-editions-ndis-and-nt-31-and-351).

### The upper side on Windows 98 itself

Loading as a WDM driver does not connect a driver to every part of Windows 98. For the kinds with no class framework there, the system's own layers are VxD interfaces: storage is reached through the I/O supervisor, and serial ports through VCOMM. A WDM driver does not get these from its kernel imports. So the upper side of these kinds is needed on Windows 98 and ME too, not only on the older systems, and one binary has to reach VxD interfaces there while also running on Windows NT, where they do not exist.

This is an open design question, and a large one: how the one binary registers with those layers, how calls and callbacks cross between the two worlds, and how lifetimes are kept in step. Each kind's design record answers it before any code. Source for the general point: Walter Oney, "Programming the Microsoft Windows Driver Model", chapter 1, "What Kind of Driver Do I Need?".

### Class frameworks

On Windows 98 many device kinds are not served by one driver alone. The driver imports from a class framework file of the system: the HID class driver for keyboards, mice and other HID devices, NDIS for network, kernel streaming and the audio port layers for audio, the stream class for video. Windows 95 and Windows NT 3.1 to 4.0 lack these files or have older ones, and a driver that imports from a missing file does not load.

- **This project's drivers import the frameworks, as ordinary WDM drivers do.** They are not written around them.
- **On an older system a stand-in takes the framework's place.** It is a module with the framework's name and exports, found by the shim's loader, and it is the upper side for its kind: it connects the drivers to what that system has. Since roadmap question 491 the loader is rdc-winwdm's.
- **HID class stand-in.** It serves this project's drivers and drivers written by others alike. USB4 networking uses the system's own NDIS.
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

### Limits

- The drivers of this project load on Windows 98, first edition and Second Edition alike, so they import only kernel calls that both export.
- The shim's target is what Windows 98 gives a WDM driver: the calls it exports and how they behave. That is wider than what this project's own drivers import, because drivers written by others for Windows 98 are to run on it unmodified. The end goal is all of it: on Windows 95, every call Windows 98 exports to WDM drivers. Need decides only the order, the calls our own drivers import first.
- Each shim keeps a list of the kernel calls it supplies so far. A driver that imports anything else is refused at load, not left to fail later. Since roadmap question 491 this is asked of rdc-winwdm (roadmap task 25.1, item 1).
- A driver written by others carries no upper side for an older system. So on an older system it is of use for a device an application opens directly, and for a kind whose framework has a stand-in. A list is kept of the drivers tested and where each works.
- The same binary on every system is the aim. Where a system cannot give a device kind its upper side, that kind is not offered there; the driver is not forked to hide it.
- No system component of a later Windows is copied to an earlier one.
