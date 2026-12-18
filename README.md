# rdc-usb-windows

rdc-usb-windows is a USB host controller driver (HCD) for UHCI/OHCI (USB 1.x), EHCI (USB 2.0), xHCI (USB 3.x) controllers for 

* Win 95/98/ME
* NT 3.1/3.5/3.51/4
* 2000/XP/Vista/7
* TB/USB4 available for Win 8/10.

Windows 95 RTM and OSR2 and Windows NT 3.1, 3.5, 3.51 and 4.0 are supported via [rdc-winwdm](https://github.com/Retro-Driver-Consortium/rdc-winwdm).

Supported:

- SuperSpeed devices and hubs:
  - USB 3.2 Gen 1, 5 Gbit/s
  - SuperSpeedPlus: USB 3.2 Gen 2 and Gen 1x2 (10 Gbit/s), and Gen 2x2 (20 Gbit/s)
- USB 2.0 and 1.1 (High, Full and Low Speed) devices and hubs
- USB 2.0 through EHCI where the system has no EHCI driver of its own
- UAS (USB Attached SCSI) storage
- Thunderbolt 2 and 3 and USB4 docks, enclosures and NVMe drives, through the connection manager

Class and manufacturers' drivers (storage, UAS, HID, audio and more) are provided which have are stored in [rdc-usb-function-drivers](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers)

DOS and Windows 1 to 3 will be covered by a future rdc-usb-dos.

**Contents:** [Motivation](#motivation) - [Which Windows and which controllers](#which-windows-and-which-controllers) - [Thunderbolt 3 and USB4](#thunderbolt-3-and-usb4) - [Installation](#installation) - [Important registry settings](#important-registry-settings) - [Windows 95 and Windows NT 3.1 to 4.0](#windows-95-and-windows-nt-31-to-40) - [The package](#the-package) - [Reporting a bug](#reporting-a-bug) - [Known limitations](#known-limitations) - [Architecture](#architecture) - [Building](#building) - [Repository layout](#repository-layout) - [Documentation](#documentation) - [AI usage](#ai-usage) - [Credits](#credits) - [Licence](#licence)

![A ThinkPad P14s running Windows 98 SE with the RDC USB drivers: RDC USB Tree shows an NVMe drive in an ASMedia USB4 enclosure tunnelled over the laptop's Thunderbolt 3 port, and CrystalDiskMark reads it at about 920 MB/s](images/thinkpad-p14s-usb4-nvme.jpg)

*A ThinkPad P14s on Windows 98 SE with RDC USB stack. An NVMe drive in an ASMedia USB4 enclosure, tunnelled over the Thunderbolt 3 port with USB 3.0 hub, storage, webcam, USB Audio and a mouse.*

## Motivation

The project started from and succeeds [xHCI98](https://github.com/yeokm1/xhci98/) and [WINUSB](https://github.com/ages2001/WINUSB).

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
- Machines and controllers users have tried, with their results: [Hardware Compatibility List reports](https://github.com/Retro-Driver-Consortium/rdc-usb-windows/wiki/Hardware-Compatibility-List-Reports) on the project wiki

## Thunderbolt 3 and USB4

`rdcucm.sys` brings devices behind a Thunderbolt or USB4 dock, enclosure or drive to Windows 98 first edition, 98 SE, ME and 2000 to 10. Devices behind it appear in Device Manager without a Refresh.

- Thunderbolt 2 and 3 and USB4 controllers whose firmware runs its own connection manager: the driver approves each device the firmware announces.
- USB4 hosts whose firmware has none: the driver is the connection manager.
- It also provides safe removal, standby and hibernation, USB4 networking (NDIS 5 and 6, plus native NDIS on Windows NT 3.1 to 4.0) and NVMe drives behind a tunnel. [Thunderbolt and USB4](docs/using/thunderbolt-usb4.md)
  USB4 and Thunderbolt networking does not work on Windows 95 yet. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again.
- An external NVMe drive also needs an NVMe driver, such as [rdc-nvmewin](https://github.com/Retro-Driver-Consortium/rdc-nvmewin).

**Device approval.** By default every device is approved (`RdcUsbCmApprove` `1`). A device with a PCI Express tunnel can read and write all of the computer's memory. Set `RdcUsbCmApprove` to `0` where untrusted people can reach the port.

## Installation

### Downloads

The release ZIP is `rdc-usb-windows-<version>.zip`, with a `.sha256` file.

The release page also offers two F6 floppy images for text-mode Setup of Windows 2000, XP and Server 2003, each with its own `.sha256` file:

- `rdc-usb-f6-2kxp-x86-<version>.img` (32-bit)
- `rdc-usb-f6-2kxp-x64-<version>.img` (64-bit)

See [the F6 floppy](docs/using/integration.md#the-f6-floppy).

### Requirements

| Windows | What to install first |
|---|---|
| 95, NT 3.1 to 4.0 | rdc-winwdm. Setup stops before any change where it is missing and says where to find it |
| 98 first edition to 10 below build 22000 | Nothing |
| x64 Vista to 10 | [Test-signing mode](#64-bit-vista-to-10-test-signing-mode); on 8, 8.1 and 10 also Secure Boot off |
| 11 | Not supported |

### Install with SETUP.EXE

1. On Windows 95 and Windows NT 3.1 to 4.0 only, install rdc-winwdm 1.5 or later first, from the releases of [github.com/Retro-Driver-Consortium/rdc-winwdm](https://github.com/Retro-Driver-Consortium/rdc-winwdm), and restart.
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

For text-mode Setup and the Recovery Console, use the F6 floppy:

1. Write the image to a floppy disk. For 32-bit Windows, then copy to the root of the floppy the four files from your Windows CD that [the F6 floppy](docs/using/integration.md#the-f6-floppy) lists.
2. Press F6 at the start of Setup.

The `nt-x86` and `nt-x64` folders of the ZIP also hold `txtsetup.oem` and the files it names, for making your own floppy.

For installation media made with nLite, NTLite or DISM, see the [integration guide](docs/using/integration.md).

## Important registry settings

The easiest way to change a setting is the [RDC USB Tree](docs/using/usb-tree.md): View > Settings... shows the drivers' settings and changes them, and its [command line](docs/using/tree-command-line.md) does the same (`RDCUTR32 /set Name=Value`, `/set /show` to list). Setup's Settings dialog (the Settings... buttons on its Components page and its Thunderbolt and USB4 page, with Advanced... for the rest) sets them at install. Setting names start with `RdcUsb`.

- Each value is a `DWORD` in the driver (software) key of the controller, shown below. On Windows 95 the installation files write it as four bytes of binary, which the drivers read the same way.
- For the USB 3 driver (`rdcuxhci.sys`) and the connection manager (`rdcucm.sys`), the same value in the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb` wins for every controller. For the USB 2.0 driver (`rdcuehci.sys`) it is the other way round: the controller's own key wins and the machine-wide key is used only where the controller's key holds no number, except `RdcUsbLogVerbosity`, where the machine-wide value wins. The installation files write each driver's values into the controller's own key and never into the machine-wide key; Setup and the Tree's `/set` write the values you change into the machine-wide key.
- Restart Windows after a change. Disabling and enabling the controller in Device Manager also works for most values; a few are read when a drive is found, so unplug the drive and plug it in again.
- An update keeps the values you changed: the installation files write a value only where it is missing, and the values Setup saved in the machine-wide key stay, and on Windows 95 and NT 3.1 to 4.0 are applied again. Uninstalling removes the values Setup saved.

On Intel 7-, 8- and 9-series boards the USB 3 driver moves the blue USB 3 ports from the USB 2.0 controller to itself (`RdcUsbIntelPortSwitch`). On Windows 2000 and later it does not move them while Windows Setup runs, or in the Windows session in which the switchover was first turned on, so they can move at a later start. If it keeps waiting after Windows Setup has finished, set `RdcUsbIntelPortSwitchSetup` to `1` and restart. Do not rely on it for a drive Windows starts from on one of those ports.

Where the values are (`NNNN` is the subkey whose `DriverDesc` names the controller):

| Driver | 98 SE, ME | 2000 to 10 | Windows 95 and NT 3.1 to 4.0 (under rdc-winwdm) |
|---|---|---|---|
| `rdcuxhci.sys`, `rdcuehci.sys` | `HKLM\System\CurrentControlSet\Services\Class\USB\NNNN` | `HKLM\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}\NNNN` | Windows 95: the same key as on 98 SE. NT: rdc-winwdm's `Devices\<key>`, filled from the installation file at each start, so set a value machine-wide instead |
| `rdcucm.sys` | `HKLM\System\CurrentControlSet\Services\Class\System\NNNN` | `HKLM\SYSTEM\CurrentControlSet\Control\Class\{4D36E97D-E325-11CE-BFC1-08002BE10318}\NNNN` | NT only (not on Windows 95), as for the USB drivers |
| All three, machine-wide | `HKLM\System\CurrentControlSet\Services\RdcUsb` | `HKLM\System\CurrentControlSet\Services\RdcUsb` | `HKLM\System\CurrentControlSet\Services\RdcUsb` |
| Function drivers (`rdcumsc.sys` storage, `rdcuser.sys` serial, `rdcuas.sys` UAS) | The device's own driver key (UAS: its hardware key; `RdcUsbUasMaxRequestKB` machine-wide) | The same | The device's own driver key |

The most important values:

| Value | What it does | Values | Default |
|---|---|---|---|
| `RdcUsbLogVerbosity` | The USB 3 and USB 2.0 drivers' log level, read by the USB Tree | `0` off, `1` log, `2` adds kernel addresses, for a maintainer's report | `1` |
| `RdcUsbLogDebugView` | Sends the USB 3 driver's log to DebugView as well | `0`, `1` | `0` |
| `RdcUsbInterruptMode` | How the controller's events arrive. The USB 3 driver and the USB 2.0 driver take `0`, `1` and `2`; the USB 3 driver also takes `3` (a message-signalled interrupt only, Vista and 7) and `4` (an unsupported test feature, leave it) | `0` automatic: the interrupt line, and polling where the line is missing or cannot be connected; `1` the interrupt line only, and a controller with no usable line fails to start (Code 10); `2` always poll | `0` |
| `RdcUsbSelectiveSuspend` | `1` suspends idle devices when Windows asks | `0`, `1` | `0` |
| `RdcUsbResumeKeep` | `1` keeps a drive on a root port, with its drive letter and open files, across standby or hibernation that starts the controller afresh; `0` removes it and finds it again | `0`, `1` | `1` |
| `RdcUsbMaxTransferKB` | The largest UAS command, in KiB (a multiple of 4) | `64` to `2048` | `1024` |
| `RdcUsbForceBulkOnly` | `1` uses Bulk-Only for a drive that offers both UAS and Bulk-Only; `0` uses UAS. A UAS-only drive stays on UAS | `0`, `1` | `0` as installed (`1` if the value is absent) |
| `RdcUsbBulkOnlyOwnId` | `1` gives a drive that offers both and is used as Bulk-Only a Device Manager entry of its own; `0` one entry | `0`, `1` | `1` |
| `RdcUsbUasMaxRequestKB` | Windows 98 SE and ME: the largest disk request the UAS driver takes in one piece, in KiB; any other number is `64`. Takes effect when the drive is plugged in again or Windows restarts | `64`, `128`, `256`, `512`, `1024` | `64` |
| `RdcUsbIntelPortSwitch` | Intel 7-, 8- and 9-series port switchover: `1` on for the listed controllers, `0` off, `2` any Intel controller, **at your own risk** | `0`, `1`, `2` | `1` as installed (`0` if absent) |
| `RdcUsbIntelPortSwitchSetup` | Whether the switchover waits while Windows Setup runs (2000 and later): `0` automatic, `1` move the ports whatever Windows says, `2` never move them while the switchover is on | `0`, `1`, `2` | `0` |
| `RdcUsbDmaStaging` | `1` passes every transfer's data through the driver's own memory, so a controller that stops answering lets every request finish, at some cost in speed; `0` gives the controller the programs' memory | `0`, `1` | `0` |
| `RdcUsbSilentInstall` | Windows 98 SE and ME: `1` installs a device whose class is in the `SilentClasses` list with no wizard. Off unless you set it | `0`, `1` | `0` |
| `RdcUsbHubMultiTt` | USB 2.0 driver: `1` runs a high-speed hub that has a translator for each port with one for each port; `0` with one for all | `0`, `1` | `0` |
| `RdcUsbDisableControllers` | USB 2.0 driver: controller types left alone, added together (`1` UHCI, `2` OHCI, `4` EHCI, `8` xHCI); on 98 SE to XP only `4` has an effect | `0` to `15` | `0` |
| `RdcUsbCmMode` | Thunderbolt and USB4: `0` off (the controller is left alone), `1` automatic; `2` and `3` are **at your own risk** | `0` to `3` | `1` |
| `RdcUsbCmApprove` | Thunderbolt and USB4: `1` approves every device, `0` none | `0`, `1` | `1` |
| `RdcUsbCmSafeEject` | Thunderbolt and USB4: `1` offers the devices behind a tunnel for safe removal (98 SE and ME: in the USB Tree and the script installer only) | `0`, `1` | `1` |
| `RdcUsbCmLogVerbosity` | The connection manager's log level, read by the USB Tree | `0` to `2` | `1` |
| `RdcUsbCmNet` | `1` turns on Thunderbolt and USB4 networking between two computers (`2`: native-client mode on Windows 95, written by Setup); set by Setup's networking choice | `0`, `1`, `2` | `0` |

[USB 3 controller settings](docs/using/settings.md) (every value of `rdcuxhci.sys`, `rdcucm.sys`, the UAS driver and the others), [USB 2.0 controller settings](docs/using/settings-ehci.md), [Thunderbolt and USB4](docs/using/thunderbolt-usb4.md), [USB storage](docs/using/storage.md) and [USB serial ports](docs/using/serial-ports.md) give each value's range, default and effect, and [Using the drivers](docs/using/README.md) lists every document.

## Windows 95 and Windows NT 3.1 to 4.0

Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 are supported. These systems have no WDM of their own, so this package's drivers run on rdc-winwdm, which provides WDM to them. Install rdc-winwdm 1.5 or later first and restart, then run this package's Setup; where rdc-winwdm is missing, Setup stops before any change and says where to find it. [Installing on Windows 95 and NT 3.1 to 4.0](docs/using/install-winwdm.md)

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

- Windows 98 SE with RDC USB storage: unplugging a disk while Windows is still writing to it can end in a blue screen and lost data. Let copies finish and use Safely Remove in the USB Tree first.
- USB4 networking: it does not work on Windows 95 yet. On Windows 98 first edition, no traffic passes after the adapter is disabled and enabled again. On Windows NT 3.5 to 4.0, restart Windows after stopping the adapter or adding it again.
- Windows Me with USB4 networking installed: some starts can stop at a blue screen ("Error: 0E"). Switch off and on, then restart from Safe mode.
- NT 3.1 to 3.51, USB disk at startup: when rdc-winwdm's host starts with Windows, a USB disk attached while Windows starts does not get a drive letter. Plug the disk in after Windows has started.
- 8, 8.1 and 10: the RDC USB 3 driver is offered but not supported; Thunderbolt and USB4 only.

The full list is in the [0.1.9.0 release notes](docs/using/release-notes-0.1.9.0.md#known-limits).

## Architecture

![rdc-usb-windows architecture](docs/architecture.svg)

How the drivers, Setup and the tools fit together on each Windows, and what comes from rdc-winwdm, rdc-usb-function-drivers and rdc-usb-core: [Architecture](docs/architecture.md).

## Building

The drivers are built on Windows with each system's toolchain. The scripts need Windows PowerShell 5.1, git and Python 3.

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

0.1.5.0 and later are cut with `-ReleaseScope noboot`. The wrapper stops at the first failure. Full procedure: [Build and test](docs/build-and-test.md) and the [script index](scripts/README.md).

## Repository layout

| Path | Contents |
|---|---|
| `src/include` | Interfaces shared between the drivers and user-mode programs |
| `src/wdm` | WDM for Windows 98 to 10, and for 95 and NT 3.1 to 4.0 under rdc-winwdm: xHCI, `ehci`, `hlpr`, `cm`, `net`, `pfw`, `mark`, `usbd` and `class` (INFs for rdc-usb-function-drivers' drivers on 95 and NT 3.1 to 4.0) |
| `src/vxd` | `RDCUPFW.VXD` for 95, 98 SE and ME |
| `src/bootconv`, `src/ntboot` | USB boot pieces for later releases |
| `src/installer`, `src/tree` | The installers and the RDC USB Tree |
| `tests/` | Host programs, emulator rigs, the QEMU fixture, the WDM 1.0 test driver and the `usbd.sys` mutation run |
| `scripts/` | Build, check and packaging scripts |
| [releases/](releases/README.md) | Published releases by version |
| `docs/` | User documents, architecture, roadmaps, design records, issues, build and test, test records and provenance |
| `external/`, `tools/` | Reference mirrors and toolchains, git-ignored except a README |
| `AGENTS.md` | Contributor and AI agent guide |

## Documentation

Start with the [documentation index](docs/README.md).

- **Using the drivers.** [User guides](docs/using/README.md), [Controller coexistence](docs/using/controller-coexistence.md), [Troubleshooting](docs/using/troubleshooting.md)
- **Contributing.** [Working rules](AGENTS.md), [Architecture](docs/architecture.md), [Roadmap](docs/roadmap.md), [Design records](docs/design/README.md), [Issues](docs/issues/README.md), [Build and test](docs/build-and-test.md)
- **Test records.** [Test records](docs/testing/README.md)
- **Source history.** [Legal and provenance](docs/legal-provenance.md), [Where the code comes from and where it goes](docs/arrival-plan.md)

## AI usage

This project is developed with substantial help from AI coding agents. Its developers direct the work and approve what goes in. [AGENTS.md](AGENTS.md)

## Credits

- **Yeo Kheng Meng**, co-developer. [@yeokm1](https://github.com/yeokm1)
- **Atakan Gesmeli**, co-developer. [@ages2001](https://github.com/ages2001)

## Licence

Copyright (c) 2026 Retro Driver Consortium.

The copyright line covers this repository's own code and documents. Documents carried from xHCI98 keep xHCI98's copyright line. [LICENSE-docs.md](LICENSE-docs.md)

- The code is licensed under the GNU General Public License version 2 or (at your option) any later version (SPDX-License-Identifier: GPL-2.0-or-later). [LICENSE](LICENSE)
- The documentation is licensed under the Creative Commons Attribution 4.0 International License (CC BY 4.0). [LICENSE-docs.md](LICENSE-docs.md)

### Third-party work used

The repository tracks no third-party documents or binaries and holds no Microsoft file. The provenance record explains what came from xHCI98, WINUSB and other open-source projects and the rules for using it. [Legal and provenance](docs/legal-provenance.md)
