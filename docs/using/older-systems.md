# What each older system carries, and what it does not

Windows 95 and Windows NT 3.1 to 4.0 are supported from 0.1.5.0 on rdc-winwdm 1.2 or 1.3, and on each only what rdc-winwdm supports there; the limits this package inherits from rdc-winwdm 1.2 are in [the install page](install-winwdm.md#limits-inherited-from-rdc-winwdm-12). This page describes the support for those systems.

The USB drivers for Windows 95 and for Windows NT 3.1 to 4.0 are this package's WDM drivers, loaded by rdc-winwdm ([Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)). The same driver images serve these systems through their respective hosts. This page describes the routes the package offers, their limits, and the feasibility records in [design record 0077](../design/0077-older-systems-parity-rows.md).

The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## Every system

These hold for Windows 95 and for NT 3.1, 3.5, 3.51 and 4.0 alike.

**What the package offers.** The xHCI controller driver; the EHCI controller driver with its UHCI and OHCI binding (on the first release of Windows 95 since 0.1.6.0); hubs and SuperSpeed devices; a USB keyboard, a mouse and a stick, USB floppy drive or disk, including a UAS drive served by `rdcumsc.sys` ([USB storage](storage.md)); a USB serial adapter as a COM port; printer transport; the Thunderbolt and USB4 connection manager; optional hosted USB audio and MIDI; the console installer and the script installer; the settings; the USB Tree and its report; and the shutdown.

**Printing** (records 0077, section 2.4, and 0082). The older systems' printer
set is `rdcuprnw.inf`, `rdcuprn.sys` and `rdcuprmn.dll`. Windows 95 uses
the USB Printer Port (RDC) monitor, which offers USB001 and later ports;
install the printer maker's rendering driver and select its USB port.
On NT 3.1 to 4.0, add a custom local port named `\\.\USBPRN1` and select
it for the printer's rendering driver. USBPRN numbers follow device start
order and can change after reconnect or restart; choose the current port.
The NT route installs no Windows 95 monitor. `RdcUsbPrinterResetOnCancel`
is a DWORD under `System\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)`
in HKLM. The Windows 95 section of `rdcuprnw.inf` and the Windows 95
installer both set it to zero if it is absent. A nonzero value asks the
monitor to reset the printer when cancelling a job.

USB4 and Thunderbolt networking is offered on Windows 98 first edition, Windows 95 and Windows NT 3.1 to 4.0 through each system's own NDIS.

USB4 and Thunderbolt networking does not work on Windows 95 yet. USB4 and Thunderbolt networking does not work on Windows 98 first edition yet. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again.

Before moving to rdc-winwdm v1.4, remove v1.3 first with its own uninstaller.

## Optional drivers written by others

From 0.1.2.0 the release carries no external drivers for
Windows 95 or NT 3.1 to 4.0.

The earlier offers and their limits are in [design record 0083](../design/0083-older-systems-external-drivers.md). See also [the Windows 95 FTDI issue](../issues/older-external-ftdi.md).

## Limits shared by these systems

- **Native USB class bindings and Bulk-Only storage** (design record 0077, section 2.6). Hosted class drivers supply the USB class bindings in place of later Windows USB drivers such as `usbstor.sys`. RDC storage uses `rdcumsc.sys` for Bulk-Only, CBI and UAS. xHCI uses streams where supported, and UAS can run without streams over USB 2.0. See [USB storage](storage.md) for drive settings and upper drivers.
- **UAS command size** (design record 0077, section 2.8). The hosted storage driver's UAS path takes its command limit of 64 KiB from the WDM adapter. The xHCI controller setting `RdcUsbMaxTransferKB` does not change that limit.
- **Graphical Setup** (design record 0057, sections 5, 6, 11 and 15). On Windows 95 the Setup window installs and uninstalls: Welcome, Summary (the plan, with an Install button), Progress and Finish, with the restart left to you at Finish; it offers no component choice, so the Thunderbolt and audio answers are the plan's own, and `INSTALL /console` still offers the questions (design record 0232, section 9). On NT 3.1 and 3.5, SETUP.EXE opens RDCUWZ31.EXE for interactive runs and RDCUSCR.EXE for /unattended or /yes (design record 0232, section 9). On NT 3.51 and 4.0 the Setup window installs and uninstalls (design record 0232, section 9). Unattended Setup can also install on those two systems.
- **Installer updates** (design record 0077, section 2.10). The installer allows one run at a time. The older install routes do not compare the installed release against the package before updating. On Windows 95, the controller helper accepts the force choice. The NT hosted install uses its ordinary update path.
- **Device list and eject** (design records 0057 and 0065). Use the USB Tree's command-line modes on these systems. The installer supplies the install plan and settings.
- **Tunnel safe removal** (design records 0017, 0065 and 0066). Use the USB Tree for safe removal. The separate mark service belongs to Windows 2000 to 10.
- **Webcams** (design record 0077, section 2.1). Webcam class integration is deferred to rdc-usb-function-drivers.
- **Game pads** (design record 0077, section 2.1). The HID class stand-in installed for keyboards and mice (task 25.5) drops game pad collections. Applications would need a HID-client interface and a game-controller upper side (rdc-usb-function-drivers, design record 0023, section 2.6).
- **NVMe drives behind a Thunderbolt or USB4 tunnel** (design record 0077, section 2.9, and question 2020). The package carries no NVMe driver. On Windows 98 SE and ME, NVMENT ships its speed layer as `NVMENTVS.VXD` and installs it through its own `nvment9x.inf`.
- **Controller log output** (design records 0064 and 0077, section 2.6). The driver sends its optional debug copy through rdc-winwdm. Windows 95 uses the host debug port and NT uses the hosted debugger output.
- **Controller event delivery** (design records 0053 and 0009, sections 13.1 and 13.2). The line interrupt and polling are available. On Windows 95, xHCI interrupt mode 4 runs as automatic. On NT 3.1 to 4.0, mode 4 is a conditional, unsupported xHCI test feature through rdc-winwdm, with a qualifying host and HAL. It requires explicit strategy 1 and a physically private line. See [Polling and message-signalled interrupts](settings.md#polling-and-message-signalled-interrupts) for prerequisites and refusal behavior. The separate x86 helper is for later systems.
- **The hidusbf installer, program and filter** ([design record 0077, row 31 and section 2.5](../design/0077-older-systems-parity-rows.md#25-hid-polling-intervals-row-31)). The HCD accepts a changed polling interval on every system listed here, and `rdcuxhci.sys` carries the fast modes described below. The package does not install the filter. Windows 95's rdc-winwdm route has no attachment point for the lower filter. On NT, the lower filter requires a hosted registration that the supplied installer does not create. Windows 95 and NT 3.1, 3.5 and 3.51 lack the supplied Setup program's SETUPAPI.DLL dependency. NT 4.0 lacks its required interface-detail entry point.
- **Restarting a controller from the USB Tree** (design record 0065, section 4). Safe removal is carried; restarting a controller is not offered on these systems.
- **A device's resources in the USB Tree** (design record 0065, section 4). The Tree does not read a device's memory and I/O ranges or its IRQ on these systems, and says so in the device's details.
- **The drivers' rows and logging levels in the USB Tree's Settings window, and each device's driver key in the report** (design record 0065, section 4). On NT 3.1 to 4.0 the Tree does not find the drivers' keys, so the Settings window offers no driver row or logging level there, and the report says "Driver key: not read on this version of Windows." for each device.
- **Standby and hibernation** (design record 0067, section 6). NT 3.1 to 4.0 have no system sleep, and Windows 95's APM path has no separate hibernation state. Suspend-to-disk depends on the firmware or OEM software. The shutdown is carried, and Windows 95's APM standby and suspend use rdc-winwdm's translation (below). Selective suspend is an xHCI option for USB 2.0 devices whose driver sends an idle request.
- **Shell balloons** (design record 0065, sections 2 and 6). Where a tray icon is available, the USB Tree supplies its own notices.
- **The RDCUPFW bridge-window fix** (design record 0077, section 2.9). Windows 95 Setup installs RDCUPFW.VXD from the `95` folder with Thunderbolt / USB4 support. It closes prefetchable PCI bridge windows wholly above 4 GB at the next start. On NT 3.1 to 4.0 the tunnel filter places devices within firmware-reserved windows. Those systems have no RDCUPFW startup repair.
- **PCI hot plug of a port no tunnel serves** (design record 0066, sections 4 and 7). Planned for a later release on NT 3.1 to 4.0 and Windows 95.
- **WINUSB** (design record 0057; maintainers: "Drop the detection"). Setup does not check for WINUSB (USBNT, USBWIN) on Windows 95 or NT 3.1 to 4.0. Do not install this package beside it: both drive the USB controllers directly; uninstall it first.

## A HID device's polling interval

On Windows 95 and NT 3.1 to 4.0, the same `rdcuxhci.sys` accepts a
filter's changed endpoint `bInterval` in the select request, including a
composite parent's selection. The HCD needs no hidusbf registry key. A
filter or client supplies the changed descriptor; the fast-mode setting
alone does not supply a changed descriptor or rate code.

The console and script installers accept `/set RdcUsbFastPollFsLs=2`, `3`
and `4`, and `0` to turn the extension off, on all these systems. For example,
`RDCUINST /set RdcUsbFastPollFsLs=4` sets it for every xHCI controller;
restart Windows before selecting the filter's rate code. The default is
`0`, as on the later systems. [Settings](settings.md#hid-polling-intervals)
gives the modes and their limits. The controller can refuse an interval,
and the mouse may supply reports more slowly than the requested interval.

`rdcuehci.sys` accepts ordinary descriptor intervals; the xHCI fast modes
are not an EHCI, UHCI or OHCI feature. Low- and Full-Speed traffic through
those controllers remains frame based.

## Windows NT 3.1 to 4.0

When the package carries the optional set for this route, Setup installs
hosted USB audio and MIDI under rdc-winwdm (design record 0097).
See [USB audio and MIDI for Windows NT 3.1 to 4.0](install-winwdm.md#usb-audio-and-midi-on-nt)
for selection and WinMM registration.

These versions have no Device Manager entries or tabs for the hosted
controllers, hubs or Bulk-Only devices. The installer and USB Tree show
the controller names. Use the USB Tree for device information and the
installer or registry for machine-wide driver
[settings](settings.md). The Tree cannot find hosted driver keys on NT,
so its per-controller settings rows and logging controls are unavailable
(design records 0065, sections 4 and 6, and 0077, section 2.6).

## Windows NT 3.1 and NT 3.5

- See "Every system". The console and the script installer serve these systems (design record 0057, section 15); SETUP.EXE opens RDCUWZ31.EXE for interactive runs. The driver disk covers text-mode Setup.
- Open limitation: on OSR2, after the restart Windows opens an "Update Device Driver Wizard" for the package's mass storage device, searches the floppy drive and asks for a disk labelled "Retro Driver Consortium drivers" ("the file rdcumsc.sys ... could not be found"). Cancelling the wizard or skipping the file leaves the controller working; the class INF's file source is being corrected separately.
- Does not carry, beside "Every system":
  - **UHCI and other functions hot plugged behind a tunnel** (design record 0066, section 7): placed and left off, not published.
  - **OHCI, EHCI and xHCI hot plugged behind a tunnel** (design record 0066, section 7): placed only inside a firmware-reserved memory window on a hot-plug-capable port without a power controller. W2 cannot supply access on a multiprocessor system whose HAL cannot reach the tunnel's buses.
  - **Device Manager, including controller installation, controller Advanced and hub Power tabs** (design record 0077, section 2.6). Use the console installer, settings and the USB Tree.
  - **The USB Tree's window**: on NT 3.1 and 3.5 the tree view cannot be made, so the Tree runs its one-shot modes (report, device list, eject and snapshot). The window, tray icon and window's quick save are unavailable (design record 0065, section 6).

## Windows NT 3.51 and NT 4.0

- See "Every system". These systems use the console installer and the script installer, and the driver disk for text-mode Setup (design record 0068).
- Does not carry, beside "Every system":
  - **UHCI and other functions hot plugged behind a tunnel** (design record 0066, section 7).
  - **OHCI, EHCI and xHCI hot plugged behind a tunnel** (design record 0066, section 7): placed only inside a firmware-reserved memory window on a hot-plug-capable port without a power controller. W2 cannot supply access on a multiprocessor system whose HAL cannot reach the tunnel's buses.
  - **Device Manager, including controller installation, controller Advanced and hub Power tabs** (design record 0077, section 2.6). Use the console installer, settings and the USB Tree.

- The USB Tree window and quick save are available on both systems. On NT 4.0 the Tree can use the taskbar notification area. NT 3.51 under Program Manager has no notification area, so a tray start opens the Tree window (design record 0065, sections 4 and 6).

## Windows 95

When the package carries the optional set for this route, Setup installs
hosted USB audio and MIDI under rdc-winwdm (design record 0097).
See [USB audio and MIDI for Windows 95](install-winwdm.md#usb-audio-and-midi-on-windows-95)
for selection and WinMM registration.

Open the controller's **Advanced** tab in Device Manager for estimated
periodic USB bandwidth and to change its driver logging level. Apply
the change, then restart Windows so the driver reads it. A machine-wide
logging setting overrides the device's level.
Open a root or external hub's **Power** tab to see its power source,
port count and the current its attached devices request (design record
0095). The pages depend on the running rdc-winwdm gateway and the
information returned by the controller and hub.

The first release, OSR2 and OSR 2.5 use the same install route; the OSR 2.1 USB supplement stops the install (below).

- See "Every system". To install a supported controller by hand: remove its entry in Device Manager, let Windows find it again and give it the INF from the package's `winwdm` folder ([Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)). APM standby and suspend are carried by rdc-winwdm's translation of `CONFIG_APM` into system power requests, merged there (design record 0067, section 6).
- On Windows 95 OSR2, Windows may open the Update Device Driver Wizard for the USB controller before you run Setup. Choose Next and Finish to complete the wizard. If you cancel the wizard, Setup has no controller to install and its plan says "none found".
- **The Update Device Driver Wizard on OSR2** (design record 0238, issue 0082). After the restart, OSR2 opens the Update Device Driver Wizard for a device that Windows matches by compatible id, for example a USB stick or a keyboard. Answer it with Next and Finish: the drivers are already in place, so it asks for no driver disk and no Windows CD (earlier builds showed an Insert Disk box here).
- **UHCI and OHCI controllers on the first release** (design record 0257). The first release's PCI enumerator gives a controller its vendor and device ids and no class code with its programming interface, so no model of `rdcuehcw.inf` matches a UHCI or OHCI controller there. Setup reads the controller's type from the controller and installs it by the type's class-code model; OSR2 gives the class code with its interface and Windows matches it directly.
- **The first release's root hub box** (issue 0082). On the first release (RTM) the restart shows the New Hardware Found box for "USB 3 Root Hub (RDC)" with four choices and no driver installed for the hub. Closing it leaves the hub without a driver; no answer to the box that installs the hub has been read (the driver-from-disk choice did not finish in the readings), so USB devices behind the controller are not served on the first release. Not cured in this release; single emulator readings.
- Does not carry, beside "Every system":
  - **The OSR 2.1 USB supplement** (design record 0061, section 4.4): Setup stops before any change and leaves the supplement's own USB drivers serving their controllers.
  - **CD or DVD drives** (design record 0071 and [USB storage](storage.md)). The Windows 95 storage port driver supplies disk units. The CD/DVD upper side is available on NT.
  - **A USB storage device on an xHCI controller** ([readings](../testing/w95-osr2-hubs-and-network.md)). In the readings on OSR2 with rdc-winwdm 1.2, a USB disk on `rdcuxhci.sys` was seen by the driver but did not become a drive: after the storage driver started, rdc-winwdm made no device for the disk, and no drive letter appeared. A disk on an EHCI hub became a drive. This is recorded as a limit inherited from rdc-winwdm 1.2, whose ownership is not shown.
  - **PCI hot plug behind a tunnel** (design record 0066, section 6). Re-enumeration requires the CONFIGMG guard to pass. Numbering a chain the firmware did not number also requires the `PCI.VXD` guard to pass, and device placement depends on `PCI.VXD`. Windows 95 keeps control of PCI enumeration, so the hosted NT bridge filter does not take over its ports.
