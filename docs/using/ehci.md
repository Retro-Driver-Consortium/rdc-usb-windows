# The USB 2.0 (EHCI) controller driver

`rdcuehci.sys` is the driver for a USB 2.0 (EHCI) controller on Windows 98 SE, ME, Windows 2000 before Service Pack 4 and 32-bit Windows XP before Service Pack 1. It is a WDM host controller driver with its own root hub: it is the function driver of each EHCI controller it is installed on, and the bus driver of everything behind it. The controller is driven on rdc-usb-core's EHCI core. The image is x86 only.

The maintainers approved the wording and names inventoried at the revision named in roadmap question 30.

## Which systems it is installed on

- Windows 98 first edition, 98 SE and ME have no EHCI driver of their own. NUSB adds one to 98 SE and ME (it does not install on the first edition); a system with NUSB's USB 2.0 part is not one this driver is installed on.
- Windows 2000 before Service Pack 4 and Windows XP before Service Pack 1 are the versions it is for; Service Pack 4 and Service Pack 1 bring Windows' own EHCI driver.
- 64-bit Windows is not served: it all has Windows' own EHCI driver.
- 32-bit Vista and later are not served. `rdcuehci.inf` carries a models section for them that is present and empty, so it matches no controller there. (Design record 0015, sections 2.1, 2.3 and 6.2.)

## When the installer offers it

The rule for offering `rdcuehci.sys` is that it is offered only where the system has no EHCI driver of its own and no third party's EHCI stack. It is never offered where Windows' own EHCI driver or a third party's is present, bound or not. Where the detection cannot be read, no offer is made either. (Design record 0015, sections 2.2 and 2.3; the installer's `owner` and `inst_stk_classify` in `src/installer/rdcu_inst_stk.c`.)

Setup detects existing EHCI drivers and logs the result. When Setup
finds an eligible USB 2.0 controller, its plan and the Components page
offer the EHCI driver with the box ticked. Run `INSTALL.BAT` for Setup,
or use `/ehci` or `/noehci` to choose on the command line. The installer
binds each eligible controller to `rdcuehci.sys` and leaves companion
UHCI and OHCI controllers on Windows' own drivers. If this package's
EHCI driver already serves a controller, the box stays ticked. Use
`INSTALL.BAT /uninstall` to remove the package and its EHCI driver.

For the controller, `rdcuehci.inf` matches `PCI\CC_0C0320` alone: the class code of an EHCI controller, with no vendor or device id. The same file names the root hub, hubs and composite devices the driver makes, which no system INF names. (Design record 0015, section 6.2; `src/wdm/ehci/rdcuehci.inf`.)

Where Windows' own INF names that class code (Windows 2000 SP4, Windows XP SP1 and later), Windows' driver wins every ranking: a controller found again, an unforced update and the Update Driver wizard's search all take it. On Windows 98 SE a ranking exists, but no tie-break by date or version is established; the installer does not rely on it: where NUSB's USB 2.0 part is present, nothing of this project's is offered or staged. (Design record 0015, section 6.2; `docs/design/notes-driver-ranking.md`.)

The F6 floppy carries the USB 3 controller driver (and, on the 32-bit floppy, its helper `rdcuhlpr.sys`) and no EHCI driver. Install the EHCI driver by running the installer from within Windows. (Design record 0015, section 7.4.)

Do not install it by hand on a system that has an EHCI driver of its own: where one is present, the installer offers nothing for EHCI, and Windows' own stack is the one to use.

## When Windows asks for its installation files

If Windows' own `usbd.sys` is missing, `rdcuehci.inf` uses Windows' `layout.inf` to copy it from the Windows installation source. Some Windows USB class drivers need this file to start. If you are also installing the USB 3 (xHCI) driver, Windows may ask for `usbui.dll` for that driver. See [When Windows asks for its installation files](install.md#windows-installation-files).

- On Windows 98 SE and ME, if **Insert Disk** appears, insert the CD for the Windows version you are running and click **OK**. In **Copy files from**, type or browse to the folder with the Windows cabinet files (`*.CAB`), then click **OK**. On the CD use `WIN98` for Windows 98 SE (for example, `E:\WIN98`) or `WIN9X` for ME (for example, `E:\WIN9X`). If the cabinets are on your hard disk, use the folder Windows was installed from. Common locations are `C:\WINDOWS\OPTIONS\CABS` on Windows 98 SE and `C:\WINDOWS\OPTIONS\INSTALL` on ME.
- On Windows 2000 and 32-bit Windows XP, Windows can also ask for the source. If Windows asks for the source and offers a location field, point it to the folder containing the requested file, such as the matching CD's `I386` folder (`E:\I386`) or the folder where you keep the Windows source files.

If you cancel and Windows cancels the device install, Setup reports a failure for the controller. If Windows skips the copy and finishes installing the controller, USB devices that need `usbd.sys` may still fail to start. On Windows 2000 and XP, Setup checks for the file after installing the controller and reports a failure if it is still missing. Run Setup again with the Windows source available.

## What it serves

- High-speed (USB 2.0) devices on the controller's root ports, at high speed.
- Every hub the controller enumerates, high-speed or not. Each is the driver's own device, served by the core's hub class.
- Full- and low-speed devices behind a high-speed hub, through the hub's transaction translator. By default one translator serves all of a hub's ports; `RdcUsbHubMultiTt` `1` gives a hub that has one translator for each port a translator for each. The setting is documented in [Settings of the USB 2.0 controller driver](settings-ehci.md).
- Composite devices, split into their functions.
- The devices and functions under it, presented to Windows' class drivers (storage, HID, audio and the rest) as under Windows' own USB stack.

A full- or low-speed device on a root port is not the root hub's: it is handed to its companion controller. A controller with no companions (`HCSPARAMS` N_CC 0: some chipsets whose root ports lead to a rate-matching hub, and QEMU's `usb-ehci` alone) serves only high-speed devices on its root ports. A full- or low-speed device found there is logged and not served. A USB 2.0 hub on such a controller gives its full- and low-speed devices a place through its translator. (Design record 0015, section 4; rdc-usb-core's `ReleasePort`.)

## Device Manager and the USB Tree

| What | The name Device Manager shows |
|---|---|
| The USB 2.0 (EHCI) controller, of any make | USB 2.0 Enhanced Host Controller (RDC) |
| The root hub beneath it | USB 2.0 Root Hub (RDC) |
| A hub behind it | USB 2.0 Hub (RDC) |
| A composite device it splits | USB Composite Device (RDC) |
| Each device or function | the name its class driver's INF gives it, once installed |
| The companion UHCI or OHCI controllers | Windows' own names, under Windows' own drivers |

The controller has its own property page; on Windows 2000 and XP it is the Advanced tab. The root hub and each hub have a Power tab. A composite device has no page. On Windows 2000 and XP the service's display name is "RDC USB 2.0 Enhanced Host Controller Driver". The names are listed with the project's other controller names in [Controller names](controller-names.md). (Design record 0015, section 8; design record 0020, section 7.3; `src/wdm/ehci/rdcuehci.inf`.)

Device Manager's view by connection is the tree Windows' own stack builds: the controller, the root hub, hubs and composite devices, then each device or function. A device handed to a companion appears under that companion's root hub, not under the EHCI controller. (Design record 0016, section 2.)

The USB Tree walks the controller as it walks any controller: its root hub, each hub and each device under them, with the names matched by the controller's driver key. On Windows 98 SE and ME it opens the controller by `\\.\HCD<n>`; on Windows 2000 and XP by the alias `\\.\HCD<m>` or by the host controller interface. Under each controller this driver runs, whatever its type, the Tree shows a "Driver log (rdcuehci)" item: the driver's log, read through its log request (`IOCTL_RDCU_LOGX`), with the controller's type, PCI ID and state. The log is one for all the driver's controllers, so its lines are shown under the first and the others' items say so. The Tree's other requests (its query, holds, recovery state, firmware tables and snapshot) go only to a controller whose service is `rdcuxhci`. This driver refuses them, so an EHCI controller shows the connection tree, its driver log and what the pages read, and no other Tree-only state. The Tree does not scan `\\.\RDCUEHC<k>`; on Windows 2000 or XP a machine with more than ten USB host controllers is reached through the host controller interface. (Design record 0020, section 8; `src/wdm/ehci/rdcu_ehci_door.c`.)

## Interrupts and polling

The installation writes `RdcUsbInterruptMode` as `0`. `rdcuehci.sys` offers three values. `0` is automatic and uses the default for the controller type. `1` uses the interrupt line on every controller where a line is available and polls where it is unavailable. `2` polls every controller. The driver reads the value from the controller's own key, and from the machine-wide key when the controller's key holds none or holds a value that is not a number. A missing value reads as `0`, and so does any number other than `0`, `1` and `2`. The shipped INF binds EHCI alone on Windows 98 SE, ME, 2000 and XP. On Windows 95 and NT 3.1 to 4.0 the shipped INF binds UHCI, OHCI and EHCI. In automatic mode each bound controller uses its interrupt line when granted and connected, and polls otherwise. Polling continues alongside the line as a backup. See [Settings of the USB 2.0 controller driver](settings-ehci.md).

0: if Windows grants a line that cannot be connected, the controller is polled; 1: the start fails instead. If the core fails to start with a connected line, mode 0 can retry in polling mode. Mode 1 fails the start.

## The driver's log

The driver keeps its log in memory, 16 KB for all its controllers, and writes each line to the kernel debugger too. The USB Tree shows it: select a controller's "Driver log (rdcuehci)" item, or save the report, which carries it. `RdcUsbLogVerbosity` chooses how much it writes: `0` off, `1` the log (the default), `2` the most detailed lines, for a maintainer's report. The USB Tree's View > Logging level... sets it; it applies once a controller starts again: disable and enable the controller, or restart Windows. `RdcUsbLogVerbosity` replaces `RdcUsbDebugLevel`, which this driver no longer reads. The setting is documented in [Settings of the USB 2.0 controller driver](settings-ehci.md). For what the installer did, see [The install log](install-log.md).

## The companion controllers

This section describes the EHCI-only installation on Windows 98 SE, ME, 2000 and XP.

The companion UHCI or OHCI controllers of a USB 2.0 controller keep Windows' own drivers. The driver never binds to a companion and never writes its registers. A full- or low-speed device plugged into a port of the USB 2.0 controller is handed to its companion and runs on Windows' own driver there, so a keyboard or mouse on a companion works through that driver. (Design record 0015, sections 5.1 and 6.1.)

When the driver starts, it takes the controller from the firmware and routes every port of the controller to the EHCI. A low-speed device is handed back to its companion before the port's reset, and a full-speed one after it; the companion's driver then sees a connect and enumerates the device. So at the driver's first start, and at every start after, each full- and low-speed device on the controller's ports is unplugged from its companion and plugged back once. A keyboard or mouse is enumerated again; a full-speed disk is surprise-removed, and on Windows 98 SE and ME removed without warning. Close files on such a disk before the install. (Design record 0015, section 5.2; rdc-usb-core's `src/ehci/hcehci.c`, `EhciHandoff` and `ReleasePort`.)

On a controller with companions whose halt the stop sees, a stop, a disable, a removal and an uninstall route every port back to the companions: the core's stop halts the controller and writes `CONFIGFLAG` 0. Every high-speed device then appears to its companion as a full-speed device and runs if the device supports full speed, so full-speed USB stays on every port with no restart. Where the halt is not seen, the stop keeps the controller's memory and leaves `CONFIGFLAG` as it was: its ports stay with the EHCI, served by nothing, and only a restart of Windows serves them again. The driver logs that case; restart Windows if USB stays away after such a stop. (Design record 0015, section 5.3; rdc-usb-core's `src/ehci/hcehci.c`, `EhciStop`; `src/wdm/ehci/rdcu_ehci_os.c`, `RdcuSvcDmaKeep`.)

A controller with no companions has no such route. Halted, its ports and every device behind them stop working, keyboards and mice included, until the controller is started again. (`src/wdm/ehci/README.md`, "Limits of this image"; rdc-usb-core record 0040, section 2; design record 0015, section 5.3.)

## Sleep and shutdown

At a sleep, the controller is suspended with its devices kept and resumed at the wake. Where it lost its state it is started again and its devices are enumerated again. At a shutdown or restart it is stopped; where it has companions and its halt is seen, its ports go to them, and a halt not seen leaves its ports with the EHCI until Windows restarts. Nothing on USB wakes the computer. (Design record 0015, sections 5.3, 5.4 to 5.4.5 and 5.4.11; `src/wdm/ehci/rdcu_ehci_pnp.c`, `FdoPower`.)

## What it does not do

- On Windows 98 SE, ME, 2000 and XP, companion UHCI and OHCI controllers stay with Windows' own drivers.
- It does not use Windows' hub driver: `usbhub.sys` is never loaded on a device of this driver. Every hub is the driver's own.
- It does not serve a full- or low-speed device on a root port of a controller with no companions; such a device is logged and not served.
- It does not wake the computer over USB.
- It does not make an entry for an empty hub: a hub's entry is there while a device below it is present.
- It answers the USB Tree's log request alone of the Tree's own controller requests, so an EHCI controller shows its driver log and no other Tree-only state.
- It is not offered on any other system: 64-bit Windows, and 32-bit Vista and later.

The statements in this list are from design record 0015, sections 4, 5.3, 6.1 and 6.2, and `src/wdm/ehci/README.md`, "Limits of this image".

## If a device is not found

1. In Device Manager, find the controller, "USB 2.0 Enhanced Host Controller (RDC)". A controller that is disabled or shows a problem serves no device; enable it, or restart Windows if the device stays away (design record 0015, sections 3.1 and 5.3).
   On Windows 95, 98 SE and Me, the driver takes over the USB 2 controller
   only after Windows has finished starting. Until then, devices on the
   USB 2 ports are served by the computer's USB 1 controllers where it has
   them, and the USB 2 root hub and its devices appear once the take-over
   has run. If the computer goes to sleep before that, the take-over is
   cancelled: after wake, disable and enable the controller in Device
   Manager, or restart Windows.
2. Look under the companion controller as well as under the EHCI controller. A full- or low-speed device on a root port is handed to a companion where one exists, and Windows' own driver names it there; devices behind a high-speed hub remain under EHCI. A device that was attached at the install or at the driver's start was unplugged and plugged back once; unplug and plug it again if it did not return (design record 0015, section 5.2).
3. On a controller with no companions, a full- or low-speed device on a root port is not served. Put a USB 2.0 hub on the controller, or use a port of a controller that has companions (design record 0015, section 4).
4. On Windows ME, a read from a USB disk can wait and not end, and disabling the controller with a USB disk mounted can stop the system (`docs/issues/0016-me-usb-ehci-stick-read-not-queued.md`; `docs/issues/0020-me-hang-at-controller-disable-stick-mounted.md`). Unplug USB disks before disabling the controller, and restart Windows after a read that does not end.
5. For startup faults on Windows ME and Windows 98 SE, see `docs/issues/0021-me-kernel32-fault-at-start-with-ehci.md`. Whether this driver causes them is not established.
6. The system may have an EHCI driver of its own; then the installer offers nothing for EHCI and Windows' own stack serves the device. The installer's EHCI line names what it found (design record 0015, section 2.2).
7. For anything left, set the level to `2` in the USB Tree's View > Logging level..., start the controller again, and read its "Driver log (rdcuehci)" item, or save the report. The setting is documented in [Settings of the USB 2.0 controller driver](settings-ehci.md), and the installer's own log in [The install log](install-log.md).

## Where these statements come from

- The systems, the planned installer offer and the implemented detection: design record 0015, sections 2 and 6.3; `src/installer/rdcu_inst_stk.c` (`owner`, `inst_stk_classify`).
- The controller's ids, the empty Vista models section and the ranking: design record 0015, section 6.2; `docs/design/notes-driver-ranking.md`; `src/wdm/ehci/rdcuehci.inf`.
- What the driver serves, its hubs and the devices on them: design record 0015, sections 3.2 and 4.
- The start and the hand to a companion, the stop, the halt it waits for and the return of the ports: design record 0015, sections 5.1 to 5.3; rdc-usb-core's `src/ehci/hcehci.c` (`EhciHandoff`, `ReleasePort`, `EhciStop`); `src/wdm/ehci/rdcu_ehci_pnp.c` (each controller's start and stop); `src/wdm/ehci/rdcu_ehci_os.c` (`RdcuSvcDmaKeep`, the log line a halt not seen leaves).
- Sleep and shutdown: design record 0015, sections 5.3, 5.4 to 5.4.5 and 5.4.11; `src/wdm/ehci/rdcu_ehci_pnp.c` (`FdoPower`).
- Polling and the log: `src/wdm/ehci/README.md`, "Limits of this image"; [Settings of the USB 2.0 controller driver](settings-ehci.md); the log in memory, its request and its level: design record 0064, sections 4.3 and 9.
- The names, the property pages, the Tree and the requests it may make: design record 0015, section 8; design record 0020, sections 7 and 8; `src/wdm/ehci/rdcuehci.inf`; `src/wdm/ehci/rdcu_ehci_door.c`.
- The failures: `docs/issues/0016-me-usb-ehci-stick-read-not-queued.md`, `docs/issues/0020-me-hang-at-controller-disable-stick-mounted.md` and `docs/issues/0021-me-kernel32-fault-at-start-with-ehci.md`.
