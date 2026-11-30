# rdc-usb-windows

Release 1 (0.1.1.0), 2026-11-30

rdc-usb-windows provides the Retro Driver Consortium's USB host controller drivers for Windows, with an installer and tools. It includes xHCI (USB 3.x), EHCI (USB 2.0), and a connection manager for Thunderbolt 3 and USB4.

Currently only Windows 98 SE to 10 is supported in this initial release. A subsequent release will support Windows NT 3.x/4.0, 95 and 98 first edition, together with the yet-to-be-released rdc-winwdm. On Windows 8, 8.1 and 10, the RDC USB drivers start unticked on a new install when Windows' own driver runs the xHCI controllers. On an update, the box starts ticked if Setup can read the xHCI controllers, this package's driver runs one, and no other driver runs or has failed on any of them. On a new install with those drivers left out, it selects Thunderbolt and USB4 support when it finds a host and Intel's Thunderbolt driver is out of use.

**Contents**

- [Motivation](#motivation) and [Status](#status)
- [Which Windows and which controllers](#which-windows-and-which-controllers) and [Thunderbolt 3 and USB4](#thunderbolt-3-and-usb4)
- [Installation](#installation), [Settings](#settings) and [The package](#the-package)
- [Reporting a bug](#reporting-a-bug) and [Known limitations](#known-limitations)
- [Building](#building), [Repository layout](#repository-layout) and [Documentation](#documentation)
- [AI usage](#ai-usage), [Credits](#credits) and [Licence](#licence)

## Motivation

The project started with [xHCI98](https://github.com/yeokm1/xhci98/) and [WINusb](https://github.com/ages2001/WINusb). The goal is to reach feature parity with xHCI98 on the systems it runs on, then support older systems. The arrival snapshots and file hashes are in [Legal and provenance](docs/legal-provenance.md).

Each driver supplies Windows services such as memory, locks, timers, PCI access and interrupts to the controller cores. It presents the result through that system's own driver model. The controller logic lives in rdc-usb-core, which this repository embeds.

The class drivers (storage, UAS, HID, audio and the rest) live in rdc-usb-function-drivers. The Windows package includes selected files from function-driver release 0.1.1.0. DOS and Windows 1 to 3 are covered by rdc-usb-dos.

## Which Windows and which controllers

- **USB 3.x.** `rdcuxhci.sys` runs on x86 and amd64, with the helper driver `rdcuhlpr.sys` on x86.
- **USB 2.0.** `rdcuehci.sys` runs on x86, on systems that have no EHCI driver of their own.
- **Function drivers.** Setup offers individual drivers in the Basic, Class, Manufacturer and applicable Test groups and shows what it will do with each before installation. Where RDC UAS is offered, its initial selection follows the USB 3.0 (xHCI) choice.

| Windows | Controller drivers and connection manager |
|---|---|
| 98 SE, ME | `rdcuxhci.sys`, `rdcuehci.sys`, `rdcucm.sys` |
| 2000 SP4, XP SP3, XP x64 SP2, Server 2003 (x86/x64) | `rdcuxhci.sys`, `rdcucm.sys`. `rdcuehci.sys` is for 2000 before SP4 and 32-bit XP before SP1 |
| Vista SP2, 7 SP1 (x86/x64) | `rdcuxhci.sys`, `rdcucm.sys`. 64-bit editions need test-signing mode |
| 8, 8.1, 10 below build 22000 (x86/x64) | `rdcucm.sys` and optional `rdcuxhci.sys`. The Thunderbolt and USB4 checkbox follows the defaults in the [installation guide](docs/using/install.md#components). Windows keeps its own USB 3 driver unless you tick the USB drivers. Turn Secure Boot off and use test-signing mode on x64 |

- See which UHCI, OHCI, EHCI and xHCI controllers each driver takes on each system, and which other stacks stop Setup. [Controller coexistence](docs/using/controller-coexistence.md)
- Look up the USB 3 controller names that Device Manager shows by PCI ID. [Controller names](docs/using/controller-names.md)

### EHCI installation

On eligible controllers, Setup offers and installs EHCI by default on Windows 98 SE, ME, 2000 and XP. On 98 SE and ME, NUSB's USB 2.0 part rules out the offer. On 2000 and XP, Windows' own EHCI driver rules it out. Another EHCI stack or unreadable detection rules out the offer on either family.

- See how the USB 2.0 driver works. [EHCI](docs/using/ehci.md)

## Thunderbolt 3 and USB4

`rdcucm.sys` brings devices behind a Thunderbolt or USB4 dock, enclosure or drive to Windows 98 SE, ME and Windows 2000 to 10 (x86 and x64). It serves Thunderbolt 2 and 3 and USB4 controllers while the computer's firmware runs its own connection manager. On a USB4 host whose firmware has none, it acts as the connection manager itself.

The connection manager includes the PCI bridge window step `RDCUPFW.SYS` (`RDCUPFW.VXD` on Windows 98 SE and ME), the safe-removal mark service, and USB4 networking miniports for NDIS 5 and NDIS 6.

- Safe removal, standby and hibernation, USB4 networking and NVMe drives behind a tunnel. [Thunderbolt and USB4](docs/using/thunderbolt-usb4.md)
- The channel an NVMe driver uses to read the link state. [Link-state channel](docs/using/link-state-channel.md)

### Device approval

By default, the connection manager approves every device (`RdcUsbCmApprove` `1`). A device with a PCI Express tunnel can read and write all of the computer's memory. Set `RdcUsbCmApprove` to `0` where untrusted people can reach the port.

## Installation

### Downloads

See the [release notes](docs/using/release-notes.md) for the release downloads. Use the folder for your version of Windows from [The package](#the-package).

### Requirements

Use the Windows versions and service packs in [Which Windows and which controllers](#which-windows-and-which-controllers). Setup treats Server 2016 to 2022 as Windows 10. On Windows 98 first edition and Windows 11, Setup stops before making any change.

### Install with SETUP.EXE

1. Unzip the whole package and double-click `SETUP.EXE` at the top to start the graphical installer. On Windows 2000 and XP, run it as an administrator. On Vista and later, answer Yes when Windows asks.
2. Choose what to install. Press F1 for help on any page. Setup makes changes when you click Install on the Summary page.

- For the pages, choices, settings and checks, see the [installation guide](docs/using/install.md). For unattended mode and the script installer `RDCUSCR.EXE`, see [unattended installation](docs/using/install-unattended.md). For log details, see the [installation log](docs/using/install-log.md).
- To upgrade an installed xHCI98 in place, use `/upgrade`. The graphical installer offers the upgrade on its own page. Unattended mode and `RDCUSCR.EXE` require `/upgrade` and stop without changes if you omit it. Uninstall xHCI98 first if you skip the upgrade. [Upgrade guide](docs/using/upgrade.md)
- To install by hand from Device Manager, see [Installing in the release notes](docs/using/release-notes.md#installing).
- To uninstall, use Remove in Add/Remove Programs. The uninstall guide also explains how to give a controller back to Windows' own driver. [Uninstalling](docs/using/uninstall.md)

### 64-bit Vista to 10 test-signing mode

The 64-bit drivers for Vista to 10 are test-signed. On Windows 8, 8.1 and 10, turn Secure Boot off first. If the system drive uses BitLocker, suspend it before changing the boot setting.

Open an elevated Command Prompt, run `bcdedit /set testsigning on` and restart. F8 at every boot also lets you load the drivers for that boot. Setup requires confirmed test-signing mode to install 64-bit Thunderbolt and USB4 support. [Installation guide](docs/using/install.md)

### Installing from Windows 2000, XP or Server 2003 Setup

The F6 floppy for text-mode Windows Setup and the Recovery Console is planned for release 2 and will carry the USB 3 driver. Release 1 omits the BOOT tree and floppy image. Windows 98 SE and ME have no text-mode Setup or F6. For integration into installation media with nLite, NTLite or DISM, see the [integration guide](docs/using/integration.md).

## Settings

Every registry or configuration value a driver reads is written by its installation file and documented in [Using the drivers](docs/using/README.md). The setting names use the `RdcUsb` prefix, with area prefixes such as `RdcUsbCm...`, `RdcUsbNet...` and `RdcUsbUas...`.

The easiest way to change settings is with the [RDC USB Tree](docs/using/usb-tree.md). The Tree also has a [command line](docs/using/tree-command-line.md).

- [USB 3 controller settings](docs/using/settings.md)
- [USB 2.0 controller settings](docs/using/settings-ehci.md)

## The package

Choose the family for the Windows version you are installing. `scripts/make-packages.ps1` stages one folder per Windows family from the builds, with the drivers, installer programs, upgrade finishing programs and the connection manager's parts. It also makes the development folder `winwdm` for later releases.

| Folder | Contents |
|---|---|
| `98-me\` | Controller and basic drivers for Windows 98 SE and ME |
| `nt-x86\` | Controller and basic drivers for 32-bit Windows 2000, XP, Server 2003, Vista, 7, 8, 8.1 and 10 |
| `nt-x64\` | Controller and basic drivers for XP x64, Server 2003 x64 and 64-bit Vista to 10 |
| `USBDRV\<kind>\<family>\` | Offered class and manufacturers' drivers, grouped by kind and then Windows family. Each folder is a complete Have Disk set |
| `USBDRV\audio\<family>\` | USB Audio for 98-me, nt-x86 and nt-x64 when supplied by the function-drivers pin. See the [release notes](docs/using/release-notes.md#whats-new) |
| `USBDRV\test\uac1\98-me\` | USB audio driver for manual testing |
| `SETUP.EXE`, `INSTALL.BAT` | Installer entry points |
| `tools\` | Installer programs, RDC USB Tree (32-bit and 64-bit), the safe-removal mark service and RDCUQUAL, with their documentation |
| `EXTDRV\` | Optional drivers from other makers, included in the cumulative external download |

The basic drivers sit beside `rdcuxhci.inf`. Connection manager and Thunderbolt networking files are under the family folder's `cm\` and `cm\tbnet\`. For manual installation of an offered driver, use the folder for that kind and Windows family under `USBDRV\`. The [integration guide](docs/using/integration.md) lists the driver paths, and [Media and kits](docs/media-and-kits.md) describes what development needs.

## Reporting a bug

See [Issues](docs/issues/README.md) for field reports and known issues. The release notes' [Reporting a problem](docs/using/release-notes.md#reporting-a-problem) section is a placeholder for guidance on the USB Tree report and snapshot and the driver log.

## Known limitations

The [troubleshooting guide](docs/using/troubleshooting.md) lists known problems by system, gives workarounds where available, and links each problem to its entry in [Issues](docs/issues/README.md). The [release notes](docs/using/release-notes.md#known-limitations) list the known limitations for release 1.

## Status

Code is present in the repository and arrives core by core (maintainers: "Any order, core by core"). Improvements follow the code they improve. The maintainers approved the project's wording and driver names listed in roadmap question 30 and its approval record.

This README says what the software does and carries no testing status.

- **Release 1.** [The release 1 roadmap](docs/roadmap.md) lists the phases and tasks with their state.
- **Release 2 and later.** [The later roadmap](docs/roadmap-release-2.md) lists these tasks. Release 2 plans ordinary USB for Windows 98 first edition through its own NTKERN, and USB boot, including USB system-disk support for that edition. See the [release notes](docs/using/release-notes.md).
- **Windows 95 and Windows NT 3.1 to 4.0.** A later release plans WDM drivers on rdc-winwdm, which you install first. The two former host drivers, `RDCUHCD.VXD` and `rdcuusb.sys`, were retired and removed from the tree (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done."). See [Installing on Windows 95 and NT 3.1 to 4.0](docs/using/install-winwdm.md).

The [arrival plan](docs/arrival-plan.md) explains where each part of xHCI98 and WINUSB goes and records the decisions about Windows 3.x and the second Windows 95 driver.

## Building

The drivers use C without C++ or the C runtime. Build on Windows with each system's toolchain. The scripts need Windows PowerShell 5.1 and git.

| Target | Toolchain |
|---|---|
| 32-bit WDM | MSVC 6.0 and the Windows 2000 DDK |
| `rdcuhlpr.sys` and the 32-bit NDIS 6 miniport | WDK 7.1 |
| `rdcuusbd.sys` | NT 4.0 DDK |
| 64-bit | WDK 7.1 |
| NT-line shim | MSVC 6.0 and the NT 4.0 DDK |
| VxDs | Open Watcom 2 and the Windows 98 SE DDK |

Put the kits in the git-ignored `tools/` directory. [The toolchain inventory](tools/README.md) records each file's name, version, SHA-256 and source. The build reads the core from a sibling `..\rdc-usb-core` checkout by default. Use `-CoreDir` or `RDCU_CORE_ROOT` to point it elsewhere.

```cmd
scripts\build-all.cmd
```

The wrapper runs `scripts\build.ps1`, which stops at the first failure. It runs the checks' self-tests and the text, list, arrival, platform, settings and name checks, builds each folder into `out\`, and runs the import, path and key checks.

- Build the graphical starter with `scripts/build-installer.ps1`.
- Run the host test programs in `tests/host` with `tests\run-host-tests.ps1`.
- For the full procedure and the individual scripts, see [Build and test](docs/build-and-test.md) and the [script index](scripts/README.md).

## Repository layout

| Path | Contents |
|---|---|
| `src/include` | Interfaces shared between the drivers and user-mode programs |
| `src/wdm` | WDM for Windows 98 to 10, including the xHCI bus driver |
| `src/wdm/ehci`, `src/wdm/hlpr` | EHCI and the helper driver |
| `src/wdm/cm`, `src/wdm/net` | The connection manager and USB4 networking miniports |
| `src/wdm/pfw`, `src/wdm/mark` | `RDCUPFW.SYS` and the safe-removal mark service |
| `src/wdm/usbd` | `rdcuusbd.sys`, the `usbd.sys` descriptor routines for systems that have none |
| `src/wdm/class` | INFs for installing rdc-usb-function-drivers' drivers on Windows 95 and NT 3.1 to 4.0 under rdc-winwdm |
| `src/vxd` | `RDCUPFW.VXD` for 98 SE and ME in `src/vxd/pfw` |
| `src/installer`, `src/tree` | The graphical and script installers and the RDC USB Tree tool |
| `tests/` | Host programs in `tests/host`, emulator scripts and rigs in `tests/guests`, the WDM 1.0 shim's test driver in `tests/ntwdm`, and the `usbd.sys` mutation run in `tests/usbd` |
| `scripts/` | Build, check and packaging scripts |
| [releases/](releases/README.md) | Published releases by version. [releases/0.1.1.0/](releases/0.1.1.0/) holds the exact files from the release 1 base download. The download was built from commit `bcf186819e0f0d60af30f43652afe29c819ab432`. |
| `docs/` | User documents, architecture, roadmaps, design records, issues, build and test, test records and provenance |
| `external/`, `tools/` | Local reference mirrors and toolchains, git-ignored except a README |
| `AGENTS.md` | Maintainer and AI agent guide |

The xHCI driver, connection manager and networking miniports each have an amd64 INF. The EHCI driver, helper, `RDCUPFW.SYS` and `rdcuusbd.sys` are x86 only.

On Windows 98 SE and ME, NVMENT ships its speed layer as `NVMENTVS.VXD` and installs it through its own `nvment9x.inf`.

## Documentation

Start with the [documentation index](docs/README.md).

- **Using the drivers.** [User guides](docs/using/README.md), [Controller coexistence](docs/using/controller-coexistence.md), [Troubleshooting](docs/using/troubleshooting.md)
- **Contributing.** [Working rules](AGENTS.md), [Architecture](docs/architecture.md), [Roadmap](docs/roadmap.md), [Design records](docs/design/README.md), [Issues](docs/issues/README.md), [Build and test](docs/build-and-test.md)
- **Test records.** What was run, on what system and what was observed. [Test records](docs/testing/README.md)
- **Source history.** [Legal and provenance](docs/legal-provenance.md), [Where the code comes from and where it goes](docs/arrival-plan.md)

## AI usage

This project is developed with substantial help from AI coding agents. The maintainers direct the work and approve what goes in. [AGENTS.md](AGENTS.md)

## Credits

- **Yeo Kheng Meng**, co-developer. [@yeokm1](https://github.com/yeokm1)
- **Atakan Gesmeli**, co-developer. [@ages2001](https://github.com/ages2001)

## Licence

Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

The copyright line covers this repository's own code and documents (maintainers: "Retro Driver Consortium"). Documents carried from xHCI98 keep xHCI98's copyright line. [LICENSE-docs.md](LICENSE-docs.md)

- The code is licensed under the GNU General Public License version 2 or (at your option) any later version (maintainers: "GPL-2.0-or-later", SPDX-License-Identifier: GPL-2.0-or-later). [LICENSE](LICENSE)
- The documentation is licensed under the Creative Commons Attribution 4.0 International License (CC BY 4.0) (maintainers: "Keep CC BY 4.0 for docs"). [LICENSE-docs.md](LICENSE-docs.md)

### Third-party work used

The repository tracks no third-party documents or binaries and holds no Microsoft file. The provenance record explains what came from xHCI98, WINUSB and other open-source projects and the rules for using it. [Legal and provenance](docs/legal-provenance.md)
