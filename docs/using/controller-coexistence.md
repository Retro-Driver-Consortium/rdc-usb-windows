# Controllers this project's drivers take, and those they leave

The Windows 95, Windows NT 3.1 to 4.0 and rdc-winwdm routes described here are planned for a later release.

The maintainers approved the wording inventoried at the revision named in roadmap question 30.

A Windows system may already have a USB driver for a host controller: the system's own, a controller maker's, NUSB's (a third-party package for Windows 98 SE), WINUSB's, or rdc-usb-dos's on Windows 95. This page says which controllers this project's drivers take on each system, which they leave to another driver, the other USB stacks that stop the installer, and how to change a controller's driver after the install. Where the installer or the drivers of this release do not yet do what the design says, the page says so.

The other driver packages that exclude or coexist with this project's drivers are listed, system by system with the reason, in [otherpkgs.txt](otherpkgs.txt), which is also at the root of the release download. The installer does not read it: it reads each controller's bound driver from the system.

A controller is served when its driver is bound and started with no problem; on Windows 98 SE and ME its driver file must also be present.

## The rule

The design's rule (design record 0061, section 2):

- A controller another driver serves keeps that driver. This project's driver is installed on it only where the user ticks the box of its controller type and the box may take it.
- A controller nothing serves is offered to this project's driver, with its box ticked, where the package carries a driver for that type on that system.
- A controller the user has disabled in Device Manager is left as it is.
- Where another USB stack cannot be told controller by controller, or cannot give one controller up, the installer offers no change: it stops before any change and names the stack.
- An installed xHCI98 is not a case of these boxes: the installer upgrades it in place, or stops the run before any change.

Where Windows chooses a controller's driver itself, at a device's install, at an unforced update or at Windows Update, the boxes do not prevent that choice. To change a controller's driver, use the installer (see "After the install").

## By system and controller type

"This project's, ticked" is a box that starts ticked because nothing serves the type on that system. "Kept" means the driver in the cell stays unless the user ticks the box. "No box" means the package carries no driver for that type on that system.

| System | UHCI | OHCI | EHCI | xHCI | What stops the installer |
|---|---|---|---|---|---|
| NT 3.1, 3.5, 3.51, 4.0 | This project's, ticked (`rdcuehci.sys`, the UHCI core) | This project's, ticked (`rdcuehci.sys`, the OHCI core) | This project's, ticked (`rdcuehci.sys`, the EHCI core) | This project's, ticked (`rdcuxhci.sys`) | WINUSB 1.4's NT driver (`winusbnt`, or its earlier name `usbnt`), unless its service is disabled and stopped. No controller can be listed on NT, so a third-party stack other than WINUSB's is not seen. |
| Windows 95, first release, OSR2, OSR 2.5 | This project's, ticked | This project's, ticked | This project's, ticked | This project's, ticked | WINUSB stops it; rdc-usb-dos's Windows 95 driver is to, and is not checked yet (see "What stops the installer") |
| Windows 95 with the OSR 2.1 USB supplement | The supplement's `uhcd.sys` | The supplement's `openhci.sys` | Nothing of the supplement's | Nothing | The OSR 2.1 USB supplement |
| Windows 98 first edition | Its own `uhcd.sys`; kept, no box | Its own `openhci.sys`; kept, no box | This project's, ticked when offered (see "The EHCI box"); the companions keep the system's drivers | This project's, ticked | NUSB does not install on this edition |
| Windows 98 SE without NUSB's USB 2.0 part (NUSB's storage part alone included), and ME | Kept; no box | Kept; no box | This project's, ticked when offered (see "The EHCI box"); the companions keep the system's drivers | This project's, ticked; a maker's driver kept, the box unticked and the driver named | - |
| Windows 98 SE with NUSB's USB 2.0 part, or after NUSB's own uninstall | Kept (the system's own, or NUSB 3.6's replacements); no box | Kept; no box | Kept: NUSB's; not offered. After NUSB's own uninstall: not offered, "could not be read" | As without NUSB | - |
| 2000 before SP4, XP's first release | Kept; no box | Kept; no box | This project's, ticked when offered (see "The EHCI box") | This project's, ticked; a maker's driver kept | - |
| 2000 SP4, XP SP1 to SP3, XP x64, Server 2003 (x86/x64), Vista, 7 | Kept; no box | Kept; no box | Kept; not offered on 2000 SP4 and XP SP1 to SP3; no EHCI line on 64-bit Windows and on Vista and later | This project's, ticked; a maker's driver kept, the box unticked and the driver named | - |
| 8, 8.1, 10 | Kept; no box | Kept; no box | Kept; no EHCI line | Kept: Windows' own `USBXHCI`, the box unticked; ticked, it takes Windows' own `USBXHCI`'s controllers but one with the Windows disk behind it, and another maker's only with the takeover chosen as well | - |

A "Kept" cell that names no driver is whatever serves the controller there: the system's own driver where it has one, or nothing. The UHCI and OHCI cores are in the same image as the EHCI core, but the only INF that binds them is the one used on NT 3.1 to 4.0 and Windows 95; on 98 SE to XP this project's INF names EHCI alone, so no UHCI or OHCI box is shown there.

On NT 3.1 to 4.0 and Windows 95, if rdc-winwdm (the WDM host those systems need) is not installed, the installer installs nothing.

## What the boxes do

The installer shows a box for a controller type only where the package carries a driver for that type on that system. The EHCI box on 98 SE, ME, 2000 before SP4 and XP's first release follows the checks below. On NT 3.1 to 4.0 no controller can be listed, so each box starts ticked. On Windows 95 there is no window: the switches are the boxes, and the console shows the plan.

For the other boxes on 98 SE to 10, the label and first state reflect what detection found for each controller type.

- No driver runs them: ticked.
- This project's driver runs them (an update): ticked, "the RDC driver runs it (it is updated)". A controller bound to this project's driver counts so even where it is not working or disabled.
- Windows' own driver runs them: unticked, "Windows' own driver runs it".
- NUSB's or another driver runs them: unticked, the driver named.
- Another driver is bound but not working, or its file is missing: unticked, the driver and the problem code named (or "its file is missing").
- Disabled in Device Manager, with another driver or none: unticked, the label saying so; the controller is left as it is.
- What runs them could not be read: unticked, the label saying so.

Where some controllers of a type have no driver and others have another driver, the box starts ticked, its label saying how many have no other driver; on 8, 8.1 and 10 the xHCI box then starts unticked. The design's second box, unticked, for the controllers another driver runs is not built.

On NT 3.1 to 4.0 and Windows 95 the UHCI, OHCI and EHCI boxes act as one: a tick or an untick of one is made on all three, and each of `/uhci`, `/ohci` and `/ehci` ticks all three while each of `/nouhci`, `/noohci` and `/noehci` unticks all three; on Windows 95 the plan says under the boxes that the three act as one. The xHCI box is its own. On every other system the boxes act per controller type.

The xHCI box, ticked, includes this project's USB drivers in the run. On 8, 8.1 and 10 they are installed over Windows' own `USBXHCI` on its controllers, but not on a controller with the Windows disk behind it, which keeps its driver. A controller another maker's driver runs is taken only where the takeover is chosen as well.

### The EHCI box

On Windows 98 SE, ME, Windows 2000 before SP4 and 32-bit Windows XP before SP1, the installer logs what it finds and offers the EHCI box, ticked, when it finds an eligible controller. With the box ticked, Setup installs `rdcuehci.sys` and leaves the UHCI and OHCI companions on their drivers. Setup checks the controllers, the files on disk and the service pack before offering the box.

- No EHCI controller is bound to another driver.
- No Windows or third-party EHCI driver file or INF is on disk.
- Setup can read the detection inputs.
- On 2000 and XP, the service pack agrees with what Setup found. If the service pack should include `usbehci.sys` and Setup finds none of the files it checks, it reports "Windows' own driver expected, not found". A file found below that service pack level counts as an EHCI driver.

Where Windows' own EHCI driver, NUSB's USB 2.0 part or another EHCI stack is found, the line names it and Setup withholds the box. After NUSB's own uninstall on 98 SE, or when detection is unreadable, Setup withholds the box and reports that it could not read the stack.

Use `/ehci` to select the driver where offered and `/noehci` to leave it out. Setup refuses `/ehci` where it withholds the offer, except when explicitly keeping the RDC driver during a handback to Windows' own driver. When RDC EHCI already serves a controller and the box is offered, it stays ticked for the update. If RDC EHCI already serves a controller, `/noehci` stops Setup before any change (question 1720). Run `INSTALL.BAT /uninstall` to remove the package and its EHCI driver and give the controllers back.

## USB storage on Windows 98 SE

When Setup finds a supported, complete NUSB storage installation, Components, the console plan and Summary show "NUSB's USB storage found and kept". Setup offers no storage choice, leaves storage as it is, and logs and ignores `/storage` and `/nostorage`. While Setup keeps NUSB, removing an earlier RDC storage installation requires uninstalling the RDC USB package. On Windows 98 SE, run `INSTALL.BAT /uninstall` from the package or remove the RDC USB 3 drivers entry in Add/Remove Programs. Where NUSB storage is absent, the storage box starts ticked and Setup installs `rdcumsc.sys` with the USB drivers. The switches select or clear the choice where offered. When Setup finds incomplete or mixed storage, it reports what it found and leaves storage as it is. Moving drives off NUSB belongs to release 2.

## The companion controllers

An EHCI controller and its UHCI or OHCI companions are functions of one PCI device and share its ports. On Windows 98 SE to XP, this project's EHCI INF binds EHCI alone and leaves the companion controllers to their drivers.

On Windows 98 SE to XP's first release, the companions keep the system's drivers. Where this project's EHCI driver runs there, at its start it routes every port to the EHCI, and a full- or low-speed device is handed back to its companion; at its stop every port is routed back to the companions. Where the system's or a third party's EHCI driver serves, nothing of this project's touches the EHCI or its companions.

On NT 3.1 to 4.0 and Windows 95, one image, `rdcuehci.sys`, serves UHCI, OHCI and EHCI with one core instance. Its companion rules hold only within that instance; that is why the three boxes act as one there (see "What the boxes do"): a companion left with no driver beside a working EHCI would leave the full- and low-speed devices of its ports with no driver, and an EHCI left out beside working companions would leave its high-speed devices at full speed. Unticked, the three leave their controllers with no driver that the installer knows of, once the stops below have passed.

On Windows 95 with the OSR 2.1 USB supplement the run stops before any change (see below).

## What stops the installer

The installer checks for these stacks before any change. Finding one, it stops and changes nothing.

- **WINUSB on NT 3.1 to 4.0.** WINUSB 1.4's NT driver is found by its service, `winusbnt` or its earlier `usbnt`. Unless the service is disabled and stopped, the installer stops, naming the service, and says to uninstall WINUSB with its own uninstaller and restart Windows first. A service that cannot be read stops the run as well.
- **The OSR 2.1 USB supplement on Windows 95.** Found by its `NTKERN.VXD`, the installer stops, naming the file, and says that this package's drivers are not installed beside it yet. A file that cannot be read stops the run as well.
- **WINUSB on Windows 95.** The design (design record 0061, section 5) stops the run where `SYSTEM.INI`'s `[386Enh]` section names `winusb.vxd` on a `device=` line, or `CONFIG.SYS` names `WINUSB.SYS` on a `DEVICE=` line, or a controller's driver key names WINUSB's VxD. The installer looks for these three marks before it changes anything; where one is found, or one cannot be read and none of the others is found, it stops and says so; where WINUSB is found, the message names `UNINUSB`, WINUSB's uninstaller, to run first.

One stop of the design is not built yet:

- **rdc-usb-dos's Windows 95 driver.** The two packages are not to be installed together (rdc-usb-dos's question 5; task 19.8); neither installer checks for the other yet. Do not install both.

On NT 3.1 to 4.0 no controller can be listed from the system, so the only third-party stack the installer knows there is WINUSB 1.4's NT driver. Another third-party USB stack is not detected.

## After the install

The installer run again (an update) is the way to change which driver serves a controller. Its boxes show each controller's current driver as the detection reads it, and a box ticked over a controller another driver serves takes it as the install does (see "What the boxes do": another maker's controller only with the takeover chosen, and none with the Windows disk behind it). A box gives controllers back only when the user unticks it (its untick switch, or the window's box that started ticked); a box the rule starts unticked gives nothing back. What an untick does differs by system:

- **NT 3.1 to 4.0.** A driver of this package all of whose boxes are unticked is taken out as the uninstall takes it out: its key under the host's `Drivers`, its file where it still holds the bytes this package put there, and its INF. Since the UHCI, OHCI and EHCI boxes act as one, unticking them takes `rdcuehci.sys` out whole; unticking the xHCI box takes `rdcuxhci.sys` out. Their controllers are then left with no driver. `usbd.sys` stays while a driver of this package stays. A run that would take out every driver installed and install none stops before any change and says to run `tools\rdcuinst\RDCUINST.EXE /uninstall` instead.
- **Windows 95.** Each controller this package's driver runs, of a type unticked by its switch, is given back by the uninstall's own way for one controller: its entry is removed, and Windows finds the controller again at its next start and installs what it finds. A controller of that type that could not be read stops the run before any change. A driver's INF and file go once no controller of its types stays on it. A run that would give back every controller of this package's and install none stops before any change, naming `/uninstall`.
- **Windows 2000 to 10, 98 SE and ME.** Unticking the xHCI box over controllers this package's driver runs stops the run before any change: the installer says to run `INSTALL.BAT /uninstall`, and, to keep the Thunderbolt driver where it is installed, `INSTALL.BAT /cmonly` after it. The uninstall then gives each controller back by its own path. In an upgrade from xHCI98, with `/cmonly`, and where the rule left the box unticked, an untick changes nothing.

The package's uninstall gives every controller it serves back.

If Windows has since gained its own EHCI driver, for example through a service pack, Setup reports it and hands the RDC EHCI controllers to Windows' driver on the next normal run (question 171). An explicit `/ehci` when the handback is available keeps the RDC binding, and `/cmonly` leaves it alone. If Setup cannot read Windows' EHCI INF, it reports the failure and leaves the controllers on the RDC EHCI driver.

Device Manager's own Update Driver is outside these boxes: use the installer. The USB Tree names the driver of a controller even when this project does not run it.

## What the drivers check at their start

On NT 3.1 to 4.0, `rdcuxhci.sys` and `rdcuehci.sys` take no controller while WINUSB's NT driver is loaded. At every controller start that reaches this check (`rdcuxhci.sys` first refuses a start on a controller already started or whose DMA map was quarantined), on an NT whose version (`CurrentVersion`) is below 5 or cannot be read, the driver opens WINUSB's device, `\Device\WinUsbDev`, and, where that name is not found, its earlier name `\Device\UsbNtDev`. A name not found means WINUSB is absent; any other failure of the open counts as present. Where WINUSB is present the controller's start fails, and the driver's log says why. The check is skipped where `CurrentVersion` is read as 5 or later (Windows 2000 and later).

On Windows 95 the drivers make no such check: the installer's stops are the only guard there, and a WINUSB installed after this package is not noticed. Beside rdc-usb-dos's Windows 95 driver, each driver is to take no controller at its start when it finds the other (rdc-usb-dos's question 5; task 19.8); neither driver makes that check yet.
