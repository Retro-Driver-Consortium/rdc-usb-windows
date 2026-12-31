# Installing with the Setup window

The graphical installer of the RDC USB drivers and tools: the Windows it runs on, the pages it shows, what each choice does, the controllers it offers, the settings and the log it writes, its checks, and what is different on Windows 98 SE and ME.

## What it is

RDC USB Setup is the graphical installer of this package's drivers, tools and settings. The same window installs, updates and uninstalls them. To start it:

1. Unzip the whole package. Setup runs only from its own `tools\rdcuinst` folder, and it checks that the driver files belong to this release, this architecture and this build.
2. Double-click `SETUP.EXE` at the top of the package. It starts the window and ends at once. `INSTALL.BAT`, double-clicked, opens the same window and keeps a console window open until the window closes.
3. Windows 2000 and XP: sign in as an administrator first. Windows Vista to 10: answer Yes to the approval Windows asks for, once, for the window.
4. The window opens on Welcome. Nothing is changed until you click Install on the Summary page.
5. Help (or F1) on every page opens a short window on what each choice on that page does; its "Open the readme" button opens `tools\rdcuinst\README.TXT` in the package.

Remove in Add/Remove Programs runs the same window's uninstall.

## Unattended Setup

On Windows XP, the default unsigned-driver policy, Warn, can pause an
unattended install or xHCI98 upgrade at Windows' **Software Installation**
Logo prompt. Click **Continue Anyway** for each unsigned driver Windows
asks about, or set the driver signing policy to **Ignore** before
starting the run. Setup never changes that policy.

On Windows XP, when the driver signing policy is Warn, staging USB Audio
(rdcuaud.inf) during Setup brings up Windows' standard unsigned-driver
prompt. An unattended install waits at the prompt until you click
"Continue Anyway".

See [unattended Setup and its switches](install-unattended.md#the-unattended-mode).

## Which Windows it runs on

See also [the release notes' Windows compatibility list](release-notes.md#the-systems).

Run Setup with compatibility mode off. A compatibility mode can change the Windows version Setup reads, so Setup may refuse to start or offer drivers for the reported version.

The launcher, wizard, console and script installer show "Turn off compatibility mode for Setup and run it again." when Windows reports a Windows 9x platform and the loaded `ntdll.dll` exports `NtClose`. An NT version report goes through the usual system checks. See [Troubleshooting](troubleshooting.md#setup-refused-to-start-or-chose-the-wrong-drivers).

On Windows 8, 8.1 and 10 the RDC USB 3 (xHCI) driver is offered but is not supported in this release. Windows' own USB 3 driver is expected there. The supported use of this package on these systems is Thunderbolt / USB4.

Windows 98 first edition is supported for ordinary USB and EHCI, with the limits under [Windows 98 first edition](#windows-98-first-edition) below. USB4 networking is offered on it. Booting it from a USB system disk is unavailable.

Setup installs on Windows 98 first edition, 98 SE and ME, and on Windows 2000, XP, XP x64, Server 2003, Vista, 7, 8, 8.1 and 10, 32-bit and 64-bit. On 64-bit Windows the 32-bit program starts `RDCUWZ64.EXE` from its own folder. Windows Server 2016, 2019 and 2022 are treated as Windows 10.

On Windows 8, 8.1 and 10, Setup offers the Thunderbolt / USB4 connection manager. The RDC USB drivers start unticked on a new install when Windows' own driver runs the xHCI controllers. On an update, the box starts ticked if Setup can read the xHCI controllers, this package's driver runs one, and no other driver runs or has failed on any of them.

Setup requires rdc-winwdm 1.7 or later on Windows 95 and 1.5 or later on Windows NT 3.1 to 4.0 ([Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)). If rdc-winwdm is missing, or too old on Windows 95, Setup stops before any change and tells you where to find it. Setup does not install on:

- Windows 95 with the OSR 2.1 USB supplement: Setup stops before any change and leaves the supplement serving every controller.
- Windows 11 (build 22000 and later): Setup stops before any change, saying the package does not support this Windows.

## The pages, in order

| Page | Shown | What it holds |
|---|---|---|
| Welcome | always | the Windows found, the log file, each supported device and what Setup will do, and the plan |
| Components | always | the drivers and tools to install, the Thunderbolt / USB4 support, the install folder and the settings' entry |
| Thunderbolt and USB4 | only while the Thunderbolt / USB4 support is ticked | its above-4-GB filter, how plugged-in PCIe devices are treated, Thunderbolt networking, its settings |
| Basic drivers | while the USB drivers are selected and a Basic driver is offered | USB Mass Storage and UAS on applicable systems |
| Class drivers | while the USB drivers are selected and a Class driver is offered | audio, video, MIDI, printer, floppy, PTP and other class drivers |
| Manufacturer drivers | while the USB drivers are selected and a Manufacturer driver is offered | drivers for detected devices, plus a box for the remaining drivers |
| Summary | always | everything Install will do, and the warnings again |
| Progress | after Install | each step as it runs |
| Steps left for you | only when a device could not be installed | what to finish after the restart |
| Finish | always | the result and the restart |

### Welcome

The title names what Setup will install, with its version. The page shows the Windows version and architecture, the log file's path as `Log file: <path>`, and a table of each device this package has a driver for: its name, its current driver, and the action Setup will take. When the table would otherwise be empty and another driver runs every USB 3 controller, it says "USB 3 controllers found; another driver runs them." The text under the table is Setup's plan and any warning. Nothing is chosen on this page. Next goes on; Cancel ends with nothing changed.

### Components

1. **RDC USB 3 driver (`rdcuxhci.sys`).** The box is labelled with what Setup found for the xHCI controllers. It starts ticked where no driver serves a controller, and where this package's own driver runs one (an update); it starts unticked where the controllers could not be read. The box also starts unticked where every controller has another driver, including the built-in driver on Windows 8, 8.1 and 10.

   On those three systems the box is all or nothing: a tick installs on every xHCI controller, so where another driver runs one of them, or has one that is not working, the box starts unticked even where this package's own driver runs another, and an update of it needs the box ticked.

   A tick there also replaces Windows' own driver on every xHCI controller, including the one the keyboard and mouse may use, after which Windows' own USB notifications and settings no longer apply; another manufacturer's driver is replaced only with the takeover box ticked.

   Untick the box to skip the USB 3 driver. Earlier RDC USB 3 installs are kept. The USB 2.0 and Thunderbolt / USB4 choices apply independently.

   Where a manufacturer's driver or the recognised Microsoft backport on Windows 7 runs every USB 3 controller, the label shows the shared provider, service and INF where the details fit, for example "Microsoft USBXHCI (oem4.inf)". Manufacturer details can also appear on Windows 8, 8.1 and 10. For USB 3, "Windows' own driver" refers to the built-in driver on those three systems. To go on from there:

   1. Read the label and the line under the box. The line follows the tick.
   2. Leave the USB 3 box unticked to skip storing or changing its driver. The line under the box says Setup adds the RDC USB tools. With the Thunderbolt / USB4 box ticked, the line says Setup adds the connection manager.
   3. Tick the box to store the RDC USB 3 driver for later when the line says the controllers keep their current driver. Leave takeover unticked if it is offered. Windows may ask you to allow the driver.
   4. To switch a controller to the RDC USB 3 driver, open Device Manager, right-click the controller, choose **Update Driver** > **Browse my computer** > **Let me pick**, and choose the RDC USB 3 driver.

2. **Replace another manufacturer's driver on N USB 3 controllers.** Shown on Windows 2000 to 10 when Setup finds a USB 3 driver eligible for takeover. The line under the box names that driver. Candidates include Microsoft's USB 3 driver on Vista and USBXHCI on Windows 7. On Windows 7, Setup leaves only the recognised Microsoft Windows 8 backport (6.2.9200) outside the takeover among USBXHCI drivers. The box is unticked at first: those controllers are left to that driver. Ticked, Setup replaces it with RDC USB on each, one at a time, and stops at the first that fails; it leaves a controller the Windows disk is behind. USB keyboards and mice on them stop working while each restarts, and can stay unavailable until Windows restarts if the 32-bit boot helper still needs to load. A filter driver of that manufacturer stays on the controller. The uninstall gives the controllers back to that driver. On Windows 98 SE and ME the box is not offered.
3. **RDC USB 2.0 driver (`rdcuehci.sys`).** The box is labelled with what Setup found for the EHCI controllers. Offered on Windows 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1 when Setup finds an eligible EHCI controller. The box starts ticked. If the RDC driver already serves a controller, the box stays ticked for the update and cannot be unticked. Setup leaves the UHCI and OHCI companions on their drivers. The plan and Summary say what Setup found. Windows' own EHCI driver, NUSB's USB 2.0 part, another EHCI stack or unreadable detection rules out the offer.
4. **USB Mass Storage drivers (Windows 98 SE).** The box starts ticked when Windows needs the driver. If Setup finds signs of NUSB storage, the box appears unticked. Tick it or use /storage to install RDC's driver with its bridge. Use /nostorage to leave it unticked. Windows may keep NUSB's binding for drives it already knows. To change a drive's driver, choose Update Driver in Device Manager and open the installed USBDRV\bot\98-me folder. To remove an earlier RDC storage install while keeping NUSB, uninstall the RDC package.
5. **Experimental support for Thunderbolt / USB4 (`rdcucm.sys`).** Tick it if the computer has a Thunderbolt or USB4 port; the next page has its options. The line under the box says whether a controller was found. With the RDC USB drivers selected, the box starts unticked on a new install. On Windows 98 SE and ME it starts ticked if Setup finds a host by its switch ports before Windows lists its router.

   With the RDC USB drivers left out on a new install, the box starts ticked when Setup finds a Thunderbolt or USB4 host by its controller or a known port. Otherwise it starts unticked unless /thunderbolt was given, or /cmonly was given on Windows 98 first edition through 7. Where Intel's Thunderbolt driver runs the controller, the box starts unticked.

   On an update with Intel's driver out of use, installed RDC Thunderbolt / USB4 support also makes the box start ticked, even if Setup finds no host. The same holds where a Thunderbolt or USB4 host interface, or a tunnel port, or the xHCI controller of an Intel Thunderbolt 3 or 4 host or of the ASM4242 board, is bound now to xHCI98's driver (any version) or to this package's: Setup reads the bound driver, not the files on disk.

   If Secure Boot is on, it suppresses that update default on 32-bit Windows 8, 8.1 and 10.

   Unticked, a Thunderbolt driver from another manufacturer is kept as it is. The box is greyed where the package has no Thunderbolt / USB4 support for this Windows. On Windows 98 SE and ME, Setup warns at Next when the USB 3 driver is left out. Those systems have no USB 3 driver of their own.
6. **Start RDC USB Tree (tray icon) at login.** Setup installs the RDC USB Tree for this Windows from `tools\rdcutree` in the extracted package. The box controls whether the Tree starts at login. **Notify me when a USB device can run faster** is the Tree's notification for a device on a port slower than it supports.
7. **Replace the driver files Windows has stored for this package.** Shown on Windows Vista and later; it can be ticked when Windows' driver store holds this version with different files. Ticked, that copy is replaced and the devices are installed again.
8. **Remove what an earlier xHCI98 left on this computer.** Shown when files and settings of an uninstalled xHCI98 are found. Ticked, Setup removes them; it never removes what Windows or NUSB uses.
9. **Settings...** opens the USB settings, with the USB drivers ticked. **Change folder...** opens the install folder's dialog.

   The folder holds the tools and Setup, and on Windows 98 SE and ME the drivers too. The default is `C:\RDCUSB` on the drive Windows is on, or the folder an earlier install used.

   It must be a full path on a local hard disk, not a drive's root, not inside the Windows folder and not inside the package; on Windows 98 SE and ME each folder name must be an 8.3 name with no spaces, because the hardware wizard uses it for the staged drivers. Setup creates the folder if it is missing, and records it in `HKLM\Software\RdcUsb`, value `InstallDir`.

### Thunderbolt and USB4

Shown only while the Thunderbolt / USB4 support is ticked.

1. **Find Thunderbolt / USB4 controllers and devices placed above 4 GB.** On Windows 98 SE and ME this is `RDCUPFW.VXD`; on 32-bit Windows 2000, XP, Vista, 7, 8, 8.1 and Windows 10 from version 2004 it is `RDCUPFW.SYS`. No 64-bit Windows is offered it. It is ticked whenever the Thunderbolt / USB4 support is ticked, and you may untick it.

   At each start it closes the PCI bridge windows above 4 GB that this Windows cannot use, so the controllers and devices behind them are found; it changes nothing where there are none.

   On Windows 98 SE and ME Setup also installs `RDCUPFW.VXD` with the USB 2 and USB 3 drivers alone. It then keeps the address the BIOS gave a USB controller, which Windows can otherwise replace with one that does not work. `/nordcupfw` leaves it out. In a run that installs a USB or Thunderbolt driver it also removes a copy that Setup installed earlier.

   On Windows 2000 and XP it closes nothing while more than one processor runs, because it cannot pause the others: start Windows with `/NUMPROC=1` in `BOOT.INI` on a computer that needs it.

   On 32-bit Vista, 7, 8, 8.1 and 10, where the firmware setup offers "Above 4G Decoding", turn it off: with it on, those systems can stop at start on a board with a lot of memory space above 4 GB, and nothing in this package can help; with it off, `RDCUPFW.SYS` closes the windows the firmware still leaves above 4 GB.

   On Windows 8, 8.1 and 10 it acts only at a full start: restart Windows after installing or updating.
2. **When a Thunderbolt / USB4 device is plugged in (`RdcUsbCmApprove`).** "Connect PCIe devices automatically" is the default: each device plugged in is connected and can read and write this computer's memory, so plug in only devices you trust; some controller firmware can control this instead. "Do not connect PCIe devices" makes no new PCIe connection; a device may still work over USB, and connections made before Windows starts are kept unless `RdcUsbCmPreOsCleanup` is set. A change takes effect only after restart.
3. **Thunderbolt networking.** Greyed when the package has no network driver for this Windows. Ticked, the network adapter appears after restart; unticked later, it is removed after the next restart.
4. **Settings...** opens the Thunderbolt / USB4 settings.

NVMe drives behind Thunderbolt or USB4 need a separate NVMe driver. On Windows 98 SE and ME, NVMENT ships its speed layer as NVMENTVS.VXD and installs it through its own nvment9x.inf. See [Thunderbolt and USB4 devices](thunderbolt-usb4.md#large-requests-to-nvment-on-windows-98-se-and-me).

### Basic, Class and Manufacturer drivers

Setup copies all drivers for this Windows to the install folder. Only the ticked drivers are staged so Windows can install them automatically. For Have Disk or Update Driver, browse to the driver's folder under USBDRV in the install folder. Choose 98-me on Windows 98 SE or ME, nt-x86 on 32-bit NT, or nt-x64 on 64-bit NT. Unticking a driver on a later run keeps its Have Disk files.

- Basic drivers start ticked where Windows needs them. UAS starts ticked on 98 SE, ME, 2000, XP, Vista and 7 when carried. Windows 8 and later use their own UAS driver. Where RDC UAS is offered, its initial selection follows the USB 3.0 (xHCI) choice.
- Class drivers start ticked on a first install. USB audio and USB MIDI are one box, "USB Audio and MIDI (UAC 1.0, 2.0 and 3.0)": ticking it stages both rdcuaud and rdcumidi, so a device that offers only a MIDI interface still binds rdcumidi, and clearing it stages neither. An earlier install that had only one of the two staged starts with the box ticked, and the next run stages both. The USB Audio 1.0 test driver (rdcuuac1) is not offered anywhere: on 98 SE Setup copies it to the USBDRV\test folder in the install folder and never stages or binds it.
- Manufacturer drivers start unticked on a first install. Setup names the matching devices it detects. The Manufacturer drivers with no device present are listed under Other manufacturer drivers, one box each. Each box carries a generic label for the driver (for the Windows 2000 CDC driver, "USB serial boards (RDC)"), not a caption taken from the INF. The Other manufacturer drivers header box ticks or clears only those boxes, the drivers of absent devices; the drivers of detected devices have their own boxes. The page is not shown on Windows 7 and later, which have none.

Setup remembers earlier selections. Each page's header box ticks or clears every driver on that page, except on the Manufacturer page, where the header under Other manufacturer drivers covers only the absent-device boxes. The NT floppy INF has its own choice. Use /allclass to select every eligible Class and Manufacturer driver and UAS from a script, and /uas or /nouas to set the UAS choice.

On Windows 98 SE and ME, Windows searches the shared `USBDRV\98-ME` folder for the ticked ordinary drivers when DevicePath has room. Setup names the shared folder for a manual search when it cannot add it. The storage front end and the matching Realtek card reader have their own staging routes. On Windows 2000 and later, Setup uses Windows' existing staging or pre-install route for the ticked drivers.

For Have Disk with USB Audio, open rdcuaud.inf in the installed audio folder. Keep the x64 catalog beside the INF and image. On Vista and later x64, trust the function-driver certificate as described under Installation above.

### Summary

The page lists everything Install will do: the devices and the action for each, the components (the USB 3 driver, the USB 2.0 driver, the UAS driver's state, the Thunderbolt / USB4 support, the function-driver choices, the USB Tree and its notification), the settings Setup will save for all controllers, the install folder, and the warnings again. Nothing has been changed yet. Back changes a choice; Install makes the changes.

The warnings include that USB keyboards and mice on a controller whose driver changes stop working for a moment: have a keyboard or mouse that uses alternative connections like PS/2. On Windows 98 SE and ME the page also says that Windows may open its Add New Hardware wizard after the restart: click Next, Next, Finish. The wizard copies staged RDC files from the install folder. Finish every wizard even if it finds no driver.

### Progress

The steps as they run. Windows may open its own windows, such as Found New Hardware or a driver-signing question: answer them (Next, Yes or Continue, then Finish); Setup waits for them. Cancel stops at the next step; what was done is kept. While Setup waits for a Thunderbolt drive to reconnect, Cancel skips only that wait and Setup continues.

### Steps left for you

Shown when Setup could not install a device by itself. It lists the devices and the steps to follow after the restart. **Save as text file...** saves the steps; **Open Device Manager** is where they are done.

### Finish

The page says what was done, what is left and where the log file is. **Restart Windows now** restarts Windows when you click Finish, and what was installed starts. **Restart Windows later** is for saving your work or following the steps first; restart before using the devices.

## Which controllers Setup offers

Setup offers its driver for the USB 3 (xHCI) controllers it finds: the controller, then its root hub, hubs and devices. The package has no driver for USB 1.1 controllers (UHCI, OHCI) on these Windows, and `/uhci` and `/ohci` are refused. On Windows 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1, the plan and Summary show what Setup found for the USB 2.0 (EHCI) controllers. Where the box is offered, Setup installs the driver by default and accepts `/ehci`. Setup refuses `/ehci` where it withholds the offer, except when explicitly keeping the RDC driver during a handback to Windows' own driver. To skip a new EHCI install, untick the box or use `/noehci`. If this package's EHCI driver already runs a controller, `/noehci` stops Setup before any change and directs you to `INSTALL.BAT /uninstall`. See [The USB 2.0 controller driver](ehci.md) for the offer rules.

The USB 3 box follows the rule that a controller another driver runs is left to it:

- No driver runs a controller: the box starts ticked.
- When this package's own driver runs a controller, the box starts ticked and Setup updates it.

  On Windows 8, 8.1 and 10, a tick installs on every xHCI controller. If another driver runs an xHCI controller or any xHCI controller has a driver that is not working, the box starts unticked. The default run then does not update this package's driver.

  Tick it to update it; on these systems the tick also replaces Windows' own driver on the other controllers (unsupported), and another manufacturer's only with the takeover box.
- Windows' own driver runs them (Windows 8, 8.1 and 10): the box starts unticked and Windows' own USB 3 driver is expected to stay. Replacing it with this package's driver is unsupported.
- When another driver supplies USB 3, Setup leaves the controller on that driver by default. The takeover box starts unticked where offered. Ticked, it replaces that driver one controller at a time, as the Components page describes.
- The controllers could not be read: the box starts unticked.

A controller you disabled in Device Manager is left as it is.

The [xHCI98 upgrade](upgrade.md) proceeds without checking which
controller serves the Windows disk.

## The settings it saves

**Settings...** on the Components page opens the USB tab; **Settings...** on the Thunderbolt and USB4 page opens the Thunderbolt / USB4 tab. Each tab shows the settings the hardware present uses, with the current value, each allowed value and its meaning, and the default; **Advanced...** has the rest; a setting for another system is greyed.

Only the settings you change are saved, for all controllers, under `HKLM\System\CurrentControlSet\Services\RdcUsb`. A controller with a value of its own shows it too. The change takes effect at the driver's next start: restart Windows, or disable and enable the device. The USB tab offers `RdcUsbIntelPortSwitch` where an Intel 7-, 8- or 9-series controller is present, and on Windows 98 SE and ME it also offers `RdcUsbSilentInstall`, off by default.

Each driver's installation file writes its defaults into each controller's own key where a value is missing, so a value you set is not written over.

The UAS request size on Windows 98 and ME, `RdcUsbUasMaxRequestKB`, is a number under `HKLM\System\CurrentControlSet\Services\RdcUsb`, the machine-wide value for every UAS drive (a drive's own value, where one is set, wins over it); the UAS driver's installation file writes it as 64, on Windows 98 and ME as four bytes of binary, and the USB Tree writes a `DWORD` when you change it. Setup does not show it: change it in the RDC USB Tree's settings window, RDC USB Settings ([The USB Tree](usb-tree.md), "The settings window"). It takes effect when the drive is plugged in again or Windows restarts.

On Windows 98 SE and ME Setup adds the shared function-driver folder and then the install folder to `DevicePath` (`HKLM\Software\Microsoft\Windows\CurrentVersion`), as space allows. The hardware wizard searches those folders.

Every value, its key, range and default is in [Settings of the USB 3 controller driver](settings.md).

## The log

Every run that installs, updates or uninstalls writes a log; the Welcome page shows its path as `Log file: <path>`. Where the log is written and what it holds is in [The install log](install-log.md).

## The checks before any change

### Secure Boot

On Windows 8, 8.1 and 10 Setup reads whether Secure Boot is on. Where it is on, Setup stops before any change when the USB 3 drivers are in the run: Windows would load none of them, and every USB 3 controller, the keyboard's and mouse's included, would stop working. On 32-bit Windows it also stops when the Thunderbolt / USB4 support is in the run: Windows makes the connection manager a boot driver while it installs its filter, and a start that cannot load it does not finish. Setup says so and stays on the page, so the box can be unticked. Turn Secure Boot off in the computer's firmware setup to install them.

Setup installs no game pad driver: for USB game pads use
[rdc-winhid](https://github.com/Retro-Driver-Consortium/rdc-winhid). A pad that an
earlier release set up keeps its driver when you update.

On Windows Vista through 10 x64, the signed UAS, MIDI, audio and
serial drivers require Test Mode. When Setup installs UAS or you select one of the
other signed offers, Setup verifies and adds
`USBDRV\rdc-usb-function-drivers.cer` to the machine Root and
TrustedPublisher stores. Uninstall removes only entries Setup added and
only when no driver that uses the certificate remains installed.

On 64-bit Windows Vista through 10, Setup requires a test-signed connection manager package and a boot with test-signing mode or driver signature enforcement disabled. With Secure Boot on, Setup refuses the installation. Keep Test Mode enabled for later boots.

### Memory integrity

On 64-bit Windows 10 Setup reads whether memory integrity is on (Windows Security, Device security, Core isolation). It never changes it. Where it is on, and the USB drivers or the Thunderbolt / USB4 connection manager are in the run, Setup says:

- With the connection manager in the run, that Windows stops in Automatic Repair if memory integrity blocks the connection manager while Windows has it as a boot driver. Turn memory integrity off and restart before you install.
- Otherwise, that Windows blocks a driver it finds incompatible, and the device then shows Code 39. If a driver is blocked, turn memory integrity off and restart.

### Windows 11

Windows 11 reports itself as Windows 10 from build 22000, and it has a USB4 connection manager of its own. Setup refuses it before any change, with a message that this package does not support this Windows.

## Windows 98 SE and ME

1. Setup copies the controller and basic drivers it will install to the install folder (`C:\RDCUSB` unless you choose another). Each device is installed through Windows' own device installer, by the helper `RDCUDI.EXE`; Setup runs it, never you.
2. Setup adds `USBDRV\98-ME` for selected function drivers first and the install root for controller INFs second, as space allows in `DevicePath`. Each folder name must be an 8.3 name with no spaces.
3. After the restart Windows may open its Add New Hardware wizard for the controller's devices. Click Next, Next, Finish. The wizard copies staged RDC files from the install folder. If the wizard asks where to find an offered driver, use the folder in [Installing by hand](#installing-by-hand). Finish every wizard, even one that finds no driver: a cancelled wizard hides its device until Windows restarts.
4. If Windows shows **Insert Disk** while installing a USB controller or the RDC webcam driver, follow [When Windows asks for its installation files](#windows-installation-files).
5. A device the helper cannot install gets the "Steps left for you" page; save the steps and follow them after the restart.
6. The silent install is off by default: `RdcUsbSilentInstall` on the USB tab. A first install turns it on by itself where Windows already installs USB disks without the wizard, as after Windows 9x QuickInstall. A value that is there is kept, and an update never turns it on: on a PC updated from an earlier version, set it to 1 in the USB Tree (**View > Settings > USB**). Turned on by itself, it uses the `SilentClasses` list that is there: after QuickInstall that is hubs, keyboards, mice and Bulk-Only disks. Turned on by you, it also puts its own list in place, for the same devices; turned off, it sets the value back to 0 and leaves the list. It takes effect after restart.
7. The takeover box is not offered: a USB 3 controller that another manufacturer's driver runs is left to that driver.
8. After the uninstall's restart, Windows 98 SE and ME find the USB 3 controller again and open their New Hardware wizard; click Next until Finish (Windows then leaves the controller without a driver), then run the uninstall again each time Setup asks for a restart, until it no longer does; a run refuses until that wizard is finished.
9. If `SYSTEM.INI` has the line `mouse=*vmd`, which WINUSB can leave behind, Setup puts Windows' own line back: `mouse=*vmouse, msmouse.vxd`. With `*vmd`, Windows 98 stops with a blue screen when a USB mouse is used, and on Me the mouse does not move. Setup changes nothing while WINUSB or another maker's mouse driver is in use. Uninstall keeps Windows' own line.

## Windows 98 first edition

Windows 98 first edition (version 4.10.1998, the original release) takes the steps of [Windows 98 SE and ME](#windows-98-se-and-me) above, with the `98-me` drivers, and the same install folder and `DevicePath` rules. Its limits:

- It has no USB 2.0 (EHCI) driver, no USB mass storage driver, no USB composite driver and no USB serial driver of its own. NUSB does not install on it. Setup offers the RDC EHCI driver on a controller that has none, and installs the RDC Bulk-Only and UAS storage drivers where no USB storage driver is found (the first edition has none of its own). Its own UHCI and OHCI drivers stay on those controllers.
- Its audio and video frameworks (`ks.sys`, `portcls.sys`, `stream.sys`) are older than those of 98 SE and export fewer functions. The RDC audio, MIDI and webcam drivers import only functions the first edition's files export; a device that needs a function it lacks does not start.
- The UAS driver is offered.
- Setup in this download offers no USB system-disk conversion. In builds that carry the Windows 9x conversion route, Setup converts 98 SE and ME and refuses the first edition.
- Setup does not need rdc-winwdm on this edition: the drivers load through the edition's own `NTKERN.VXD`.
- The USB 3 (xHCI) controller installs with no extra step. The first edition has no `usbui.dll`, so Setup gives it a copy of `rdcuxhci.inf` (the package's `98-me\fe` folder) that does not copy that file; an unattended Setup does not wait at an "Insert Disk" box. The controller's Device Manager property pages that `usbui.dll` provides are missing on this edition.

  This removes only the `usbui.dll` request. Windows can still ask for its own files, such as `usbd.sys`, as in the last item below.

  To install the xHCI controller by hand with Have Disk on this edition, browse to the package's `98-me\fe` folder, not `98-me`, whose INF asks for `usbui.dll`.
- For the other files Windows asks for, as 98 SE does, use the Windows CD's `WIN98` folder: see [When Windows asks for its installation files](#windows-installation-files).

## Installing by hand

In Device Manager, open the device's driver update wizard. Choose **Have Disk** and browse to the folder that contains the INF. On Windows 98 SE and ME, use the same folder if the Add New Hardware wizard asks where to search.

After the first Have Disk install of the RDC USB 3 driver on 32-bit Windows Vista or later, restart Windows to load the boot helper, even if Device Manager does not ask.

- For a controller or basic driver, use `98-me`, `nt-x86` or `nt-x64` in the extracted package. The UAS driver is there too: for UAS on 32-bit Windows 7 use `nt-x86\rdcuas.inf`. For USB 3 on Windows 8, 8.1 and 10, use Windows' own driver.
- For an offered driver, use its exact `USBDRV\<kind>\<family>` folder. For example, for a supported Realtek card reader on Windows 98 SE or ME use `USBDRV\storage\98-me\rdcurtsm.inf`. Under the install directory, use the driver's `USBDRV\<kind>\<family>` folder for Have Disk. On Windows 98 SE and ME, the hardware wizard can also search the shared `USBDRV\98-ME` folder for ordinary drivers staged by Setup.

See [The class INFs](integration.md#the-class-infs) for the folders for floppy, printer, PTP, CDC and RNDIS.

### What to expect on each system

- **Windows 98 SE and ME.** After the controller's wizard and a restart, a USB disk shows in Device Manager under **Other devices** as an Unknown Device with Code 28, and gets no drive letter. Install its driver by hand: choose **Update Driver** for the Unknown Device, **Display a list of all the drivers in a specific location**, then **Have Disk**, and browse to the `98-me` folder. The list offers "USB disk (RDC)", from `rdcumsio.inf`. The drive letter appears without a restart.
- **32-bit Windows XP.** After the controller, Windows opens a Found New Hardware wizard for "USB 3 Root Hub (RDC)". Click Next, then Finish. Under the default driver signing policy Windows also asks twice, while it installs, whether to continue because the software "has not passed Windows Logo testing". Click **Continue Anyway** each time.
- **64-bit Windows Vista, 7, 8, 8.1 and 10.** Before you use Have Disk, trust the package's certificate in the Root and TrustedPublisher stores and turn Test Mode on, with the steps in [64-bit Windows Vista to 10: the test signature](integration.md#64-bit-windows-vista-to-10-the-test-signature). Restart after turning Test Mode on. With the certificate trusted and Test Mode on, the install completes without a prompt.

<a id="windows-installation-files"></a>

## When Windows asks for its installation files

### Windows 98 SE and ME

When Setup installs the USB 2.0 (EHCI) driver from `rdcuehci.inf` or the USB 3 (xHCI) driver from `rdcuxhci.inf`, Windows uses `layout.inf` to find and copy its own `usbd.sys` if it is missing. The xHCI INF also asks Windows for `usbui.dll` if it is missing. When Windows installs the RDC webcam driver from `rdcuvdu.inf`, it uses Windows' `layout.inf`, `layout1.inf` and `layout2.inf` to find `stream.sys` and the capture files (`vfwwdm.drv`, `kstvtune.ax`, `ksxbar.ax`, `kswdmcap.ax`). Windows keeps any installed copy of `stream.sys`. If Windows cannot find the file it needs, it may show **Insert Disk**.

Insert the CD for the Windows version you are running and click **OK**. In **Copy files from**, type the path to the folder with the Windows cabinet files (`*.CAB`) or use **Browse** to select it. For Windows 98 SE, use the CD's `WIN98` folder (for example, `E:\WIN98`). For ME, use `WIN9X` (for example, `E:\WIN9X`). If the cabinets are on your hard disk, use the folder Windows was installed from. Common locations are `C:\WINDOWS\OPTIONS\CABS` on Windows 98 SE and `C:\WINDOWS\OPTIONS\INSTALL` on ME. Click **OK** to continue.

When Setup upgrades from xHCI98 on Windows 98 SE and ME, it asks Windows to skip copying the controller's files when `usbd.sys`, `usbui.dll` and the package driver are verified in place. If Windows still asks for installation files, answer the prompt as above. Windows can also ask for files for a child device, such as a USB input device.

During stage 1 of the xHCI98 upgrade, a cancelled helper job stops the upgrade and Setup puts back what it can. If Setup says the controller may be without a driver, open **Device Manager**, select the controller and use **Update Driver** to install xHCI98 or this package.

During an ordinary install, if you cancel and Windows cancels the device install, Setup reports a failure for the EHCI controller or lists the xHCI controller under **Steps left for you**. If Windows skips the copy and continues, USB devices that need `usbd.sys` may fail to start.

If the webcam install skips a needed file, run the camera's hardware wizard again with the Windows source available. If the wizard asks for the RDC webcam driver files staged by Setup, browse to `USBDRV\98-ME` under the install folder (by default, `C:\RDCUSB\USBDRV\98-ME`). If the device install is left for you, follow the steps Setup gives after restarting. Otherwise, run Setup again with the Windows source available.

On Windows 98 first edition, Windows 98 Second Edition and ME, the
Have Disk folder for a USB serial adapter is
`USBDRV\serial\98-me`, with `rdcuser9.inf`, `rdcuser.sys` and
`rdcusrpd.vxd` together. If Windows asks for the serial files after Setup
has staged them, browse to `USBDRV\98-ME` under the install folder.
See [USB serial ports](serial-ports.md).

### Windows 2000 and 32-bit Windows XP

Keep `rdcuser2.inf`, `rdcuserc.inf` and `rdcuser.sys` together in
`USBDRV\serial\nt-x86`. Install the adapter with Have Disk using
`rdcuser2.inf`. Setup stages `rdcuserc.inf` when USB serial ports is ticked
on the function drivers page (a Class driver, ticked on a first install) or
`/drv:rdcuser` is given. Windows can then open the Found New Hardware
wizard for each COM port. If it opens, the port works after you finish its
wizard. Let it install the software automatically and click
**Continue Anyway** at the Windows Logo message. Without Setup, point the
wizard to the same folder.
When upgrading from 0.1.9.0, Setup moves a recognised adapter to
**Multi-port serial adapters**. A restart may be needed. The wizard can
open for each COM port then too, and Setup does not wait for it. Its ports appear
under **Ports (COM & LPT)**. At the upgrade, each port takes the lowest free
COM number starting at `RdcUsbSerialMinPort`, usually the one it had, and saves it for the adapter. Check the COM number in Device Manager.
CDC-ACM devices use Windows' own `usbser.sys` through `rdcucdc.inf`.
See [USB serial ports](serial-ports.md).

### Windows XP x64 and 64-bit Windows Vista and 7

Keep `rdcuser2.inf`, `rdcuserc.inf`, `rdcuser.sys` and `rdcuser.cat`
together in `USBDRV\serial\nt-x64`. Setup offers and stages them as on
32-bit Windows XP, and the adapter is installed the same way.
See [USB serial ports](serial-ports.md).

Windows can also ask for its installation files on these systems. The EHCI INF queues `usbd.sys`, and the xHCI INF queues both `usbd.sys` and `usbui.dll`, through `layout.inf`. If Windows asks for the source and offers a location field, point it to the folder containing the requested file, such as the matching CD's `I386` folder (`E:\I386`) or the folder where you keep the Windows source files.

After the uninstall's restart, Windows 2000 can find the USB 3 controller again and open its New Hardware wizard. Click Next until Finish. If Setup asked for a restart to finish the removal automatically, the finishing service takes up the uninstall at startup. See [Uninstall](uninstall.md) for pending removal and manual retries.

If cancelling makes Windows fail the device install, Setup reports the failure. For EHCI, Setup also reports a failure if Windows finishes installing the controller but leaves `usbd.sys` missing. If the USB 3 driver install finishes with `usbd.sys` still missing, USB devices that need it may fail to start. Run Setup again with the Windows source available.

## Other documents

- [The install log](install-log.md): where each front end of the installer writes its log, and what the log holds.
- [Settings of the USB 3 controller driver](settings.md): every registry setting, its key, range and default.
- [Installing from Windows Setup and from integrated install media](integration.md) describes slipstreaming and the xHCI F6 floppy made from `txtsetup.oem` in `nt-x86` and `nt-x64`.
