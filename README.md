# rdc-usb-windows

Release 0.1.5.0

rdc-usb-windows provides the Retro Driver Consortium's USB host controller drivers for Windows, with an installer and tools: xHCI (USB 3.x), EHCI (USB 2.0), and a connection manager for Thunderbolt 3 and USB4.

Supported:

- Windows 98 first edition, 98 SE, ME, 2000, XP, Server 2003, Vista, 7, 8, 8.1 and 10 (x86 and x64 where the system has both). On the first edition the drivers cover ordinary USB and EHCI; its limits are in [the installation guide](docs/using/install.md#windows-98-first-edition).
- Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0, from 0.1.5.0, on rdc-winwdm, which you install first. The drivers work there as far as rdc-winwdm supports each system; the [limits](#windows-95-and-windows-nt-31-to-40) are below.
- SuperSpeed and SuperSpeedPlus devices and hubs, and USB 2.0 and 1.1 devices and hubs, through xHCI.
- USB 2.0 through EHCI on systems that have no EHCI driver of their own.
- Thunderbolt 2 and 3 and USB4 docks, enclosures and NVMe drives, through the connection manager.
- Class and manufacturers' drivers from rdc-usb-function-drivers: storage, UAS, HID, audio and more.

Windows 11 is not supported: Setup stops before it changes anything.

![A ThinkPad P14s running Windows 98 SE with the RDC USB drivers: RDC USB Tree shows an NVMe drive in an ASMedia USB4 enclosure tunnelled over the laptop's Thunderbolt 3 port, and CrystalDiskMark reads it at about 920 MB/s](images/thinkpad-p14s-usb4-nvme.jpg)

*A ThinkPad P14s on Windows 98 SE with RDC USB 0.1.2.0: an NVMe drive in an ASMedia USB4 enclosure, tunnelled over the Thunderbolt 3 port (CrystalDiskMark about 920 MB/s), beside USB 3 storage, hubs and a mouse.*

**Contents:** [Motivation](#motivation) - [Which Windows and which controllers](#which-windows-and-which-controllers) - [Thunderbolt 3 and USB4](#thunderbolt-3-and-usb4) - [Installation](#installation) - [Settings](#settings) - [Windows 95 and Windows NT 3.1 to 4.0](#windows-95-and-windows-nt-31-to-40) - [The package](#the-package) - [Reporting a bug](#reporting-a-bug) - [Known limitations](#known-limitations) - [Status](#status) - [Building](#building) - [Repository layout](#repository-layout) - [Documentation](#documentation) - [AI usage](#ai-usage) - [Credits](#credits) - [Licence](#licence)

## Motivation

The project started with [xHCI98](https://github.com/yeokm1/xhci98/) and [WINusb](https://github.com/ages2001/WINusb).

Each driver supplies Windows services such as memory, locks, timers, PCI access and interrupts to the controller cores and presents the result through that system's own driver model. The controller logic lives in rdc-usb-core, which this repository embeds.

The class drivers live in rdc-usb-function-drivers; the package includes selected files from the commit pinned in `src/wdm/class.commit`. DOS and Windows 1 to 3 are covered by rdc-usb-dos.

## Which Windows and which controllers

| Windows | Controller drivers and connection manager |
|---|---|
| 98 first edition, 98 SE, ME | `rdcuxhci.sys`, `rdcuehci.sys`, `rdcucm.sys`; the first edition takes the INF in `98-me\fe` because it lacks `usbui.dll`, and gets the RDC mass storage drivers because it has none of its own |
| 2000 SP4, XP SP3, XP x64 SP2, Server 2003 | `rdcuxhci.sys`, `rdcucm.sys` |
| 2000 before SP4, XP first release | `rdcuxhci.sys`, `rdcuehci.sys` (Windows has no USB 2.0 driver there), `rdcucm.sys` |
| XP SP1 and SP2, XP x64 and Server 2003 before the listed service pack, Vista before SP2, 7 before SP1 | `rdcuxhci.sys`, `rdcucm.sys`; 64-bit Vista and 7 need [test-signing mode](#64-bit-vista-to-10-test-signing-mode) |
| Vista SP2, 7 SP1 | `rdcuxhci.sys`, `rdcucm.sys`; 64-bit needs [test-signing mode](#64-bit-vista-to-10-test-signing-mode) |
| 8, 8.1, 10 below build 22000 | `rdcucm.sys` and optional `rdcuxhci.sys`; Windows keeps its own USB 3 driver unless you tick the USB drivers; x64 needs Secure Boot off and test-signing mode |
| 95, NT 3.1 to 4.0 | On rdc-winwdm; see [below](#windows-95-and-windows-nt-31-to-40) |

- Setup treats Server 2016 to 2022 as Windows 10.
- Setup offers the USB 2.0 driver on eligible controllers and shows what it will do with each driver before it installs.
- Which UHCI, OHCI, EHCI and xHCI controllers each driver takes, and which other stacks stop Setup: [Controller coexistence](docs/using/controller-coexistence.md)
- USB 3 controller names in Device Manager, by PCI ID: [Controller names](docs/using/controller-names.md)

## Thunderbolt 3 and USB4

`rdcucm.sys` brings devices behind a Thunderbolt or USB4 dock, enclosure or drive to Windows 98 SE, ME and 2000 to 10. Devices behind it appear in Device Manager without a Refresh.

- Thunderbolt 2 and 3 and USB4 controllers whose firmware runs its own connection manager: the driver approves each device the firmware announces.
- USB4 hosts whose firmware has none: the driver is the connection manager.
- It also provides safe removal, standby and hibernation, USB4 networking (NDIS 5 and 6) and NVMe drives behind a tunnel. [Thunderbolt and USB4](docs/using/thunderbolt-usb4.md)

**Device approval.** By default every device is approved (`RdcUsbCmApprove` `1`). A device with a PCI Express tunnel can read and write all of the computer's memory. Set `RdcUsbCmApprove` to `0` where untrusted people can reach the port.

## Installation

### Downloads

Each release is one download, `rdc-usb-windows-<version>.zip`. Use the folder for your Windows from [The package](#the-package). What changed: the [release notes](docs/using/release-notes.md).

### Requirements

| Windows | What to install first |
|---|---|
| 95, NT 3.1 to 4.0 | rdc-winwdm. Setup stops before any change where it is missing and says where to find it |
| 98 first edition to 10 below build 22000 | Nothing |
| x64 Vista to 10 | [Test-signing mode](#64-bit-vista-to-10-test-signing-mode); on 8, 8.1 and 10 also Secure Boot off |
| 11 | Not supported |

### Install with SETUP.EXE

1. On Windows 95 and Windows NT 3.1 to 4.0 only: install rdc-winwdm first, from the releases of [github.com/Retro-Driver-Consortium/rdc-winwdm](https://github.com/Retro-Driver-Consortium/rdc-winwdm), and restart.
2. Unzip the whole package.
3. Double-click `SETUP.EXE` at the top (on 2000 and XP as an administrator, on Vista and later answer Yes when Windows asks).
4. Choose what to install. Press F1 for help on any page. Nothing changes until you click Install on the Summary page.

Do not run Setup in compatibility mode: it can change the Windows version Setup chooses drivers for. If Setup refuses to start or offers the wrong drivers, clear the compatibility setting on `SETUP.EXE`'s Properties and run it again.

- Pages, choices and checks: [installation guide](docs/using/install.md). Unattended mode and `RDCUSCR.EXE`: [unattended installation](docs/using/install-unattended.md). Log: [installation log](docs/using/install-log.md).
- Upgrading an installed xHCI98 in place needs `/upgrade`: [upgrade guide](docs/using/upgrade.md).
- Installing by hand from Device Manager: [installation guide](docs/using/install.md#installing-by-hand).
- Uninstall with Remove in Add/Remove Programs: [Uninstalling](docs/using/uninstall.md).
- Windows 95 and NT 3.1 to 4.0: [Installing on Windows 95 and NT 3.1 to 4.0](docs/using/install-winwdm.md).

### 64-bit Vista to 10: test-signing mode

The 64-bit drivers are test-signed. On 8, 8.1 and 10, turn Secure Boot off first, and suspend BitLocker if the system drive uses it. Then, once:

1. Open an elevated Command Prompt.
2. Run `bcdedit /set testsigning on`.
3. Restart. Keep Test Mode on for later boots.

On Vista and 7, F8 "Disable Driver Signature Enforcement" loads the drivers for one boot. [Installation guide](docs/using/install.md)

### Installing from Windows 2000, XP or Server 2003 Setup

The F6 floppy for text-mode Setup and the Recovery Console is planned for a later release. For installation media with nLite, NTLite or DISM, see the [integration guide](docs/using/integration.md).

## Settings

The easiest way to change settings is the [RDC USB Tree](docs/using/usb-tree.md); it also has a [command line](docs/using/tree-command-line.md). Setting names start with `RdcUsb`.

- [USB 3 controller settings](docs/using/settings.md)
- [USB 2.0 controller settings](docs/using/settings-ehci.md)
- Every value a driver reads is documented in [Using the drivers](docs/using/README.md).

## Windows 95 and Windows NT 3.1 to 4.0

Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 are supported from 0.1.5.0. These systems have no WDM of their own, so this package's drivers run on rdc-winwdm, which provides WDM to them. Install rdc-winwdm first and restart, then run this package's Setup; where rdc-winwdm is missing, Setup stops before any change and says where to find it. [Installing on Windows 95 and NT 3.1 to 4.0](docs/using/install-winwdm.md)

The same x86 driver images as the Windows 98 SE and ME package's run there, from the `95` and `nt3-4` folders, with the RDC USB Tree, Safely Remove of USB disks and Thunderbolt and USB4 networking. What works on each system is what rdc-winwdm supports there; the full list of limits is on [the install page](docs/using/install-winwdm.md#limits-inherited-from-rdc-winwdm-12):

- Which drivers load depends on the WDM services rdc-winwdm implements on that system. Some drivers need rdc-winwdm's approximate WDM 1.20 option.
- The Windows 95 gateway refuses `METHOD_NEITHER` and overlapped controls, does not pass `ReadFile` and `WriteFile` to a hosted driver, and limits a buffer to 256 KB, 8 controls and 30 seconds.
- Audio, camera capture and wireless go as far as rdc-winwdm's PortCls ports and AVStream support; wireless supports WPA-PSK and WPA2-PSK only. USB Ethernet adapters need their own driver.
- After a restart on Windows 95, Windows can ask for a driver again for a USB device or the USB 3 root hub: [issue 0082](docs/issues/0082-w95-osr2-restart-driver-disk-prompts.md).
- Do not install this package beside WINUSB on these systems; uninstall it first. Setup does not check for it. On Windows 95 with the OSR 2.1 USB supplement, Setup stops before any change.
- USB boot is not part of this release.

## The package

Choose the folder for the Windows you are installing.

| Folder | Contents |
|---|---|
| `98-me\` | Controller and basic drivers for Windows 98 SE and ME; `98-me\fe\` holds the INF for 98 first edition |
| `nt-x86\` | 32-bit Windows 2000, XP, Server 2003, Vista, 7, 8, 8.1 and 10 |
| `nt-x64\` | XP x64, Server 2003 x64 and 64-bit Vista to 10 |
| `95\`, `nt3-4\` | Windows 95 and Windows NT 3.1 to 4.0, which rdc-winwdm loads |
| `USBDRV\` | Offered class and manufacturers' drivers, by kind and Windows family; each folder is a complete Have Disk set |
| `SETUP.EXE`, `INSTALL.BAT` | Installer entry points |
| `tools\` | Installer programs, RDC USB Tree, the safe-removal mark service and RDCUQUAL |

Folder contents, driver paths and manual installation: [integration guide](docs/using/integration.md). What development needs: [Media and kits](docs/media-and-kits.md).

## Reporting a bug

[Issues](docs/issues/README.md) lists field reports and known issues. To report a problem, attach the USB Tree report and snapshot and the driver log: [how to report](docs/using/release-notes-0.1.2.0.md#reporting-a-problem).

## Known limitations

The [troubleshooting guide](docs/using/troubleshooting.md) lists known problems by system, with workarounds, and links each to [Issues](docs/issues/README.md). The release notes list what is known for each release: [0.1.2.0](docs/using/release-notes-0.1.2.0.md#known-limitations), [0.1.3.0](docs/using/release-notes-0.1.3.0.md#known-issues) and [0.1.4.0](docs/using/release-notes-0.1.4.0.md#known-issues).

- 98 first edition: ordinary USB and EHCI only; USB boot is for a later release.
- 8, 8.1 and 10: the RDC USB 3 driver is offered but not supported; Thunderbolt and USB4 only.
- 64-bit Vista to 10: keep test-signing mode on while the drivers are installed.
- Windows 95 and NT 3.1 to 4.0: the limits of rdc-winwdm on each system; [list](#windows-95-and-windows-nt-31-to-40).

## Status

Code arrives core by core (maintainers: "Any order, core by core"). Improvements follow the code they improve. The maintainers approved the project's wording and driver names listed in roadmap question 30 and its approval record.

This README says what the software does and carries no testing status.

- [Roadmap](docs/roadmap.md): the phases and tasks with their state.
- [Later roadmap](docs/roadmap-release-2.md): a later release plans USB boot, including USB system-disk support for Windows 98 first edition.
- Windows 95 and NT 3.1 to 4.0: from 0.1.5.0 on rdc-winwdm. [Install page](docs/using/install-winwdm.md)

## Building

The drivers use C without C++ or the C runtime, built on Windows with each system's toolchain. The scripts need Windows PowerShell 5.1, git and Python 3.

| Target | Toolchain |
|---|---|
| 32-bit WDM, `tests/ntwdm` | MSVC 6.0 and the Windows 2000 DDK |
| `rdcuhlpr.sys`, the 32-bit NDIS 6 miniport, 64-bit | WDK 7.1 |
| `rdcuusbd.sys` | NT 4.0 DDK |
| VxDs | Open Watcom 2 and the Windows 98 SE DDK |

Put the kits in the git-ignored `tools/` directory; [the toolchain inventory](tools/README.md) lists each file. The core and class drivers are read from sibling checkouts; [Build and test](docs/build-and-test.md) says how to point elsewhere.

```cmd
scripts\build-all.cmd -ReleaseScope 98-up
```

0.1.5.0 is cut with `-ReleaseScope noboot`. The wrapper stops at the first failure. Full procedure: [Build and test](docs/build-and-test.md) and the [script index](scripts/README.md).

## Repository layout

| Path | Contents |
|---|---|
| `src/include` | Interfaces shared between the drivers and user-mode programs |
| `src/wdm` | WDM for Windows 98 to 10, and for 95 and NT 3.1 to 4.0 under rdc-winwdm: xHCI, `ehci`, `hlpr`, `cm`, `net`, `pfw`, `mark`, `usbd` and `class` (INFs for rdc-usb-function-drivers' drivers on 95 and NT 3.1 to 4.0) |
| `src/vxd` | `RDCUPFW.VXD` for 98 SE and ME |
| `src/bootconv`, `src/ntboot` | USB boot pieces for later releases |
| `src/installer`, `src/tree` | The installers and the RDC USB Tree |
| `tests/` | Host programs, emulator rigs, the QEMU fixture, the WDM 1.0 test driver and the `usbd.sys` mutation run |
| `scripts/` | Build, check and packaging scripts |
| [releases/](releases/README.md) | Published releases by version |
| `docs/` | User documents, architecture, roadmaps, design records, issues, build and test, test records and provenance |
| `external/`, `tools/` | Reference mirrors and toolchains, git-ignored except a README |
| `AGENTS.md` | Maintainer and AI agent guide |

## Documentation

Start with the [documentation index](docs/README.md).

- **Using the drivers.** [User guides](docs/using/README.md), [Controller coexistence](docs/using/controller-coexistence.md), [Troubleshooting](docs/using/troubleshooting.md)
- **Contributing.** [Working rules](AGENTS.md), [Architecture](docs/architecture.md), [Roadmap](docs/roadmap.md), [Design records](docs/design/README.md), [Issues](docs/issues/README.md), [Build and test](docs/build-and-test.md)
- **Test records.** [Test records](docs/testing/README.md)
- **Source history.** [Legal and provenance](docs/legal-provenance.md), [Where the code comes from and where it goes](docs/arrival-plan.md)

## AI usage

This project is developed with substantial help from AI coding agents. The maintainers direct the work and approve what goes in. [AGENTS.md](AGENTS.md)

## Credits

- **Yeo Kheng Meng**, co-developer. [@yeokm1](https://github.com/yeokm1)
- **Atakan Gesmeli**, co-developer. [@ages2001](https://github.com/ages2001)

## Licence

Copyright (c) 2026 Retro Driver Consortium.

The copyright line covers this repository's own code and documents (maintainers: "Retro Driver Consortium"). Documents carried from xHCI98 keep xHCI98's copyright line. [LICENSE-docs.md](LICENSE-docs.md)

- The code is licensed under the GNU General Public License version 2 or (at your option) any later version (maintainers: "GPL-2.0-or-later", SPDX-License-Identifier: GPL-2.0-or-later). [LICENSE](LICENSE)
- The documentation is licensed under the Creative Commons Attribution 4.0 International License (CC BY 4.0) (maintainers: "Keep CC BY 4.0 for docs"). [LICENSE-docs.md](LICENSE-docs.md)

### Third-party work used

The repository tracks no third-party documents or binaries and holds no Microsoft file. The provenance record explains what came from xHCI98, WINUSB and other open-source projects and the rules for using it. [Legal and provenance](docs/legal-provenance.md)
