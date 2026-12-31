# Installing on Windows 95 and NT 3.1 to 4.0

This package supports Windows 95 (first release and OSR2) with rdc-winwdm 1.7 or later, and Windows NT 3.1, 3.5, 3.51 and 4.0 with rdc-winwdm 1.5 or later. Support on each system is subject to [the limits below](#limits-inherited-from-rdc-winwdm).

The USB drivers for Windows 95 and for Windows NT 3.1 to 4.0 are this package's WDM drivers, loaded by rdc-winwdm, the WDM host those systems do not have. This page covers how rdc-winwdm is found, the package's `95` and `nt3-4` folders, the commands that install from it, the stacks that stop the install, and where the settings are.

The console and the script installer serve Windows NT 3.1, 3.5, 3.51 and 4.0 (on NT 3.1 and 3.5 their missing names are supplied at run time); on NT 3.1 and 3.5, SETUP.EXE starts the early Setup window.

## rdc-winwdm prerequisite for the ordinary installer

The driver images in the `95` and `nt3-4` folders are the same x86 builds as the Windows 98 SE and ME package's. rdc-winwdm loads them as bus drivers. Install rdc-winwdm separately before running the ordinary installer: 1.7 or later on Windows 95, 1.5 or later on Windows NT. This package does not bundle or install it.

On Windows NT 3.1 to 3.51 with rdc-winwdm 1.7 or earlier, the kit's Setup does not register the host service. After installing rdc-winwdm and restarting, run `HOSTCTL host register` from the kit's `nt3-4\host\` folder, then run this package's Setup. rdc-winwdm 1.8 and later register it.

Before it changes anything, Setup looks for the host rdc-winwdm installs:

- On Windows NT 3.1 to 4.0, its service `WDMHOST`, with a `Start` of 0 to 3, and the file its `ImagePath` names.
- On Windows 95, its `WDMKIT` entry (the VxD `WINWDM.386`) and the file its `StaticVxD` names.

Where the host is not found, Setup stops: it installs no driver and changes nothing, names rdc-winwdm as what to install first and where it is found (the releases of the Retro-Driver-Consortium rdc-winwdm repository on GitHub; the `SETUP.EXE` at the top of the unzipped folder). Install rdc-winwdm, restart Windows, then run this Setup again. Where a key or a file cannot be read, Setup says what it could not check and changes nothing.

On Windows 95, Setup also reads the version of rdc-winwdm. With 1.6 or earlier, or a version it cannot read, it stops before it changes anything and names the version it found and the version it needs. With those versions a start of Windows can stop at the desktop background while a USB serial adapter is plugged in ([issue 0115](../issues/0115-w95-osr2-start-stops-serial-adapter-plugged.md)). An rdc-usb-windows that is already installed keeps working, and `SETUP.EXE /uninstall` still removes it. Install the newer rdc-winwdm over 1.5 or 1.6, restart Windows, then run this Setup again.

In builds that carry `BOOT`, the separate Windows NT Setup disk below carries the pinned rdc-winwdm host.

## The package's 95 and nt3-4 folders

The package carries `95` for Windows 95 and `nt3-4` for Windows NT 3.1 to 4.0 alongside `98-me`, `nt-x86` and `nt-x64` ([the package's folders](integration.md)). The two folders hold the same x86 images where a file is in both.

The storage driver, which also handles UAS on these systems, is beside the controller drivers, as in `98-me`. The other class drivers are in `USBDRV\<class>\95` and `USBDRV\<class>\nt3-4`.

| File | Folder | What it is |
|---|---|---|
| `rdcuxhcw.inf`, `rdcuxhci.sys` | `95`, `nt3-4` | the USB 3 (xHCI) controller driver |
| `rdcuehcw.inf`, `rdcuehci.sys` | `95`, `nt3-4` | the USB 2.0 (EHCI) controller driver; its INF also binds UHCI and OHCI controllers on NT 3.1 to 4.0 and on Windows 95 |
| `rdcucmw.inf`, `rdcucm.sys` | `95\cm`, `nt3-4\cm` | Thunderbolt and USB4, when the package carries the connection manager |
| `rdcun95.inf`, `rdcun95.sys` | `95\cm\tbnet` | The Windows 95 native adapter |
| `oemsetup.inf`, `rdcunet.sys` | `nt3-4\cm\tbnet` | The Windows NT 3.5 to 4.0 adapter |
| `oemsetup.inf`, `rdcun31.sys` | `nt3-4\cm\tbnet\nt31` | The Windows NT 3.1 adapter |
| `rdcuusbd.sys` | `95`, `nt3-4` | this project's `usbd.sys`, placed where the Windows has none |
| `rdcuhdu.inf`, `rdcuhdu.sys`, `hidclass.sys` | `USBDRV\hid\95`, `USBDRV\hid\nt3-4` | the HID minidriver and its HID class stand-in, for a USB keyboard and mouse |
| `rdcupg.dll`, `RDCUPFW.VXD` | `95` | the property-page provider and the safe-removal part, for Windows 95 Setup |
| `rdcucmf.inx` | `nt3-4\cm` | the tunnel ports' filter for HOSTCTL on NT 3.1 to 4.0 |
| `rdcumscw.inf`, `rdcumsc.sys` | `95`, `nt3-4` | the mass storage driver, for a USB stick or disk; it also runs a UAS drive through UAS, and through Bulk-Only where UAS cannot run |
| `rdcumsiw.inf`, `rdcumsio.pdr` | `95` | the Windows 95 INF and port driver file of the storage driver |
| `rdcuserw.inf`, `rdcuser.sys`, `rdcusrpd.vxd` | `USBDRV\serial\95` | the serial driver, for a USB serial adapter as a COM port |
| `rdcuserw.inf`, `rdcuser.sys` | `USBDRV\serial\nt3-4` | the serial driver, for a USB serial adapter as a COM port |
| `rdcuprnw.inf`, `rdcuprn.sys`, `rdcuprmn.dll` | `USBDRV\printer\95`, `USBDRV\printer\nt3-4` | the USB printer driver |
| `rdcuauwn.inf`, `rdcumdwn.inf`, `rdcuaud.sys`, `rdcumidi.sys` | `USBDRV\audio\nt3-4`, `USBDRV\midi\nt3-4` | optional USB audio and MIDI for NT 3.1 to 4.0 |
| `rdcuau95.inf`, `rdcumd95.inf`, `rdcuaud.sys`, `rdcumidi.sys` | `USBDRV\audio\95`, `USBDRV\midi\95` | optional USB audio and MIDI for Windows 95 |

The class drivers (`rdcuhdu`, `rdcumsc` and `rdcuser` with `hidclass.sys`) are carried when the class-drivers build has made them. These INFs serve Windows 95 and NT 3.1 to 4.0 under rdc-winwdm.

On Windows 95, Setup installs a controller where `rdcuxhcw.inf`, `rdcuehcw.inf` or `rdcucmw.inf` names one of its ids. The first release of Windows 95 gives a USB controller no class code with its programming interface; there Setup reads the controller's type from the controller itself and installs it by its type's class-code model (UHCI, OHCI, EHCI or xHCI) when no model names its ids. The plan shows a controller installed neither way as "Skip (its INF names none of its ids)".

USB4 networking is off by default. See the adapter steps below for [Windows NT 3.1 to 4.0](#usb4-networking-on-windows-nt). Before you install a newer rdc-winwdm over 1.4 or earlier, remove the old one with its own uninstaller and restart. A newer one installs over 1.5 or later.


## Limits inherited from rdc-winwdm

This package needs rdc-winwdm 1.7 or later on Windows 95, and 1.5 or later on Windows NT 3.1 to 4.0. The limits below are those of rdc-winwdm; see its release notes for the ones a later version lifts.

- **Windows 95 OSR2 shutdown.** The shutdown screen can stall before rdc-winwdm's shutdown callback (rdc-winwdm issue 0004).
- **WDM levels.** By default rdc-winwdm reports WDM 1.0 on Windows 95 and WDM 1.10 on NT 3.1 to 4.0; WDM 1.20 is reported only where the user chooses approximate WDM 1.20 in rdc-winwdm's Setup. Some drivers need that option to load. rdc-winwdm does not provide full WDM 6.0 compatibility; which drivers load depends on the services it implements.
- **The Windows 95 gateway is limited.** `METHOD_NEITHER` and overlapped controls are refused, `ReadFile` and `WriteFile` do not reach a hosted driver, a buffer is at most 256 KB, at most 8 controls run at once and a control not completed in 30 seconds is cancelled.
- **Audio.** The class modules `PORTCLS.SYS` and `KS.SYS` on native NT still leave open the PortCls wave and topology ports, adapter registration, and hardware playback on NT before WDM. Hosted PortCls on Windows 95 needs the loader's second stage that rdc-winwdm lists. Use USB audio and MIDI only where rdc-winwdm's own pages say it works.
- **Cameras and capture.** Hosted KS provides AVStream capture only for selected x86 Windows XP minidrivers on NT, and the Windows 95 images refuse the video operations of rdc-winwdm's kit.
- **Suspend on Windows 95.** Normal APM suspend on Windows 95 can stall, with or without rdc-winwdm (rdc-winwdm issue 0003).
- **WINUSB and hosted drivers together.** Installing, enabling or starting WINUSB while hosted drivers drive controllers can give a controller to both stacks. Do not install this package beside WINUSB (USBNT, USBWIN): both drive the USB controllers directly; uninstall it first. Setup does not check for it on these systems.
- **NT 3.5 and NT 3.51 stop in the boot loader after a start in which a driver left a volatile registry key under `Services`.** When the SYSTEM registry file records a volatile subkey of `Services`, the next start stops before the kernel at "OS Loader" with a page fault.

  Last Known Good does not help because it runs after the loader.

  The stop is due to the volatile subkey. Registry files of up to 16 MB start.

  On these two systems this package's hosted storage driver `rdcumsc.sys` puts its volatile keys, `RdcUsbDiskClassAlias` and `RdcUsbCdClassAlias`, under `HKLM\HARDWARE`, which the loader never reads. A fresh install therefore does not trigger the stop. On Windows NT 4.0 the same keys are under `Services`, where that system needs them and starts with them.

  An older `rdcumsc.sys` that made the volatile key `Services\RdcUsbDiskClassAlias` may already have left the volatile count in the SYSTEM file, causing the next start to stop. Install this package before the older driver runs (before the first start in which it loads a disk class), or repair the file offline. The rdc-winwdm record `nt35-volatile-services-key.md` shows which count must be zero.

  Any other driver that makes a volatile key under `Services` stops these two systems the same way.

  Windows NT 3.1 and NT 4.0 are not affected.
- **The OSR 2.1 USB supplement.** On Windows 95 with the OSR 2.1 USB supplement Setup stops before any change and leaves the supplement serving every controller ([controller coexistence](controller-coexistence.md)).

This package inherits these rdc-winwdm limits.

## What each Windows gets

The same package folder serves all of these Windows; the installer offers the same drivers on each, with the differences below.

| | Windows 95 | NT 3.1 and 3.5 | NT 3.51 and 4.0 |
|---|---|---|---|
| USB 3 (xHCI), USB 2 (EHCI), UHCI and OHCI controllers | yes | yes | yes |
| Thunderbolt and USB4 connection manager | yes | yes | yes |
| Keyboard and mouse | yes | yes | yes |
| USB disks | yes | yes | yes |
| USB serial adapters | yes | yes | yes |
| USB printers | yes | yes | yes |
| USB audio and MIDI (optional) | yes | yes | yes |
| Windows NT text-mode Setup driver disk (builds that carry `BOOT`) | no | yes | yes |
| The Setup window | shows the plan; installs | not made; the console is used | shows the plan; the console installs |

Windows 95's first release (build 950) has no USB support of its own; the install is the same. A Windows 95 that has `NTKERN.VXD` in the Windows folder's `SYSTEM\VMM32`, as with the OSR 2.1 USB supplement, is stopped before any change (see [Stops before any change](#stops-before-any-change)).

USB network adapters (Ethernet and wireless) and USB video are not part of this package on these Windows.

On NT 3.51, a USB disk attached while Windows starts gets a drive letter, but it can be missing from the list of drives, for example in File Manager. Open it by its letter, for example `dir F:` at a command prompt.

## Installing Windows NT from the driver disk

The `noboot` download carries no `BOOT` folder, no installed-system converter and no driver disk for Windows NT 3.1 to 4.0. The driver-disk steps below apply to builds that carry `BOOT`.

The download includes `txtsetup.oem` in `nt-x86` and `nt-x64` for [the F6 floppy for Windows 2000, XP and Server 2003](integration.md#the-f6-floppy).

The driver disk is for text-mode Setup of Windows NT 3.1, 3.5, 3.51 and 4.0. In a build that carries `BOOT`, take `BOOT\SETUP-NT\NT31` for NT 3.1, `BOOT\SETUP-NT\NT35` for NT 3.5 or 3.51, or `BOOT\SETUP-NT\NT4` for NT 4.0. For an xHCI controller use the corresponding NT31X, NT35X or NT4X folder.

Each disk carries one controller, mass storage and USB keyboard and mouse
support. Each folder holds `TXTSETUP.OEM`, `RDCUBOOT.TAG`, `RDCUBOOT.SYS`, `RDCUBOOT.CAT` and the pinned rdc-winwdm `WDMHOST.SYS`. The boot piece, `rdcuboot.sys`, carries the disk's hosted images and their keys, offers the images to rdc-winwdm, writes the missing keys and lends the PS/2 keyboard's class connection to the USB keyboard during Setup. A USB keyboard in Setup needs a PS/2 keyboard controller, even where no PS/2 keyboard is attached.

The 1.44 MB ready EHCI images in BOOT\IMAGES are RDCUNT31.IMG, RDCUNT35.IMG
and RDCUNT4.IMG. The matching xHCI images are RDCUN31X.IMG, RDCUN35X.IMG
and RDCUNT4X.IMG where listed as present in BOOT\IMAGES\NTSETUP.TXT. Keep WDMHOST first and RDCUBOOT last among the driver
lines in TXTSETUP.OEM. Keep RDCUBOOT.CAT at the disk root alongside
the OEM file.

The command below uses NT31. For a different family or an xHCI disk, change both the last folder in the `-Package` path and the `-BootFamily` value. The script creates the driver disk in a new folder at `-Out`, outside the source folder.

    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-nt-setup-disk.ps1 -Package <package-with-BOOT>\BOOT\SETUP-NT\NT31 -BootFamily NT31 -Out <driver-disk-folder>

If the Windows NT CD supplies `DISK.SYS`, add
`-CdI386 <the-I386-folder-of-your-Windows-NT-CD>` to include it as
`RDCUDISK.SYS` at the disk root. The script requires an x86 native PE
driver image. The provider uses this copy during text-mode Setup onto a
USB disk when it needs a separate disk class instance. No Microsoft file is
included in this project's tree or downloads. The separate disk class
instance serves Setup only; Setup installs its normal `disk.sys` copy for
the installed system. Keep the driver floppy inserted until Setup has found
the USB disk. The boot piece checks Floppy0, then Floppy1.

The output folder holds the files at its root. Copy them to a medium Setup can read as its driver disk. Add `-Image <image-file>` to make a 1.44 MB floppy image where they fit. For a standalone build, give the output of `scripts\build-ntboot.ps1` to `-Package` and the rdc-winwdm release folder to `-Winwdm`.

1. Before starting Setup, partition the target USB disk using the BIOS's disk translation. For example, run MS-DOS FDISK on the same machine to create an active FAT16 partition and write the MBR boot code.
2. On NT 3.1, 3.5 and 3.51, start Setup from its boot floppies and choose Custom Setup. At the SCSI adapter list press S, choose "Other", insert the driver disk and choose "RDC USB drivers under WINWDM - Windows NT 3.1 to 4.0".
3. On NT 4.0, at "Setup will detect mass storage devices" press ENTER, then S at the list (or S at once), then choose "Other" and the same disk entry.
4. Choose the existing partition on the USB disk as the installation target. Keep the driver disk available when Setup asks for it. The boot piece carries the hosted drivers; the host waits for USB devices before returning to Setup. After that wait in Setup, the boot piece calls the loaded disk class initialization once to scan again, where the kernel provides driver lookup and the initialization address is inside the disk driver image. This rescan is skipped at a boot start. A device not ready within that wait is not seen by the class drivers at that start. WDMHOST uses a quiet wait of 4,000 ms and an initial total wait of 10,000 ms.

On Windows NT 3.51 started from a USB disk with no IDE disk in the machine, the IDE disk driver `Atdisk` fails at every start, and "At least one service or driver failed during system startup" appears after each logon. Set `Start` under `Services\Atdisk` to 4 (`HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet`) on such a system to stop it; set it back to its earlier value before adding an IDE disk.

In the installed system, the piece writes its key list at the first boot start where `Services\WDMHOST\Drivers` is absent. It sets `RdcUsbBootKeysPending` before writing and clears it once every line is written; a pending mark makes the next boot start try again. Deleting the Drivers key makes the next boot start restore the whole list carried by the installed provider. The full replacement provider carries both controllers and serial support.

After a boot start the piece asks the host again once system files and the host are available, so drivers configured under `WDMHOST\Drivers` can load from files even when their images were not carried by the piece. The late request does not rerun the boot-time `disk.sys` port scan.

When starting Windows from USB, connect the system disk before startup.

After Setup, run the installer from the package that carries `BOOT`. Where `Services\rdcuboot` is present, the installer takes the replacement `RDCUBOOT.SYS` from `BOOT\CONVERT\NT`. It writes the hosted drivers' keys by your choices and clears the pending mark. If the replacement file is absent, the installer leaves the installed file in place. It keeps the boot start of the piece and the host. Its uninstall leaves the piece, the host's boot start and the hosted drivers' keys in place, since Windows may start from a USB disk through them.

To remove those remaining parts by hand on a system that does not start from a USB disk, first set `Start` under `Services\rdcuboot` to 4, so that the next boot start cannot restore the keys. Then remove `Services\rdcuboot` and `Services\WDMHOST\Drivers`, and remove the WDMHOST service as rdc-winwdm documents. These paths are under `HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet`. Keep the boot stack in place on a system that starts from a USB disk.

## Converting an installed Windows NT system

The installed-system converter is available in builds that carry `BOOT`.
It refuses NT 3.1, 3.5, 3.51 and 4.0
before showing a conversion plan or writing changes.
The converter checks the Windows disk identity and explains where the
controller or storage-port check stops. The supplied WDMHOST does not
provide the controller inventory.

The USB-system upgrade guard still applies when the controller and
storage port can be verified.

The driver disk above serves Windows Setup. A USB system disk on
these NT versions needs a BIOS
`multi()` boot route. Connect it before starting Windows from it.

The [converter recovery steps](boot-usb.md#recover-or-undo) apply to
conversions on supported Windows 2000, XP and Server 2003 systems in
builds that carry `BOOT`. See [conversion availability](boot-usb.md#prepare-the-installed-system).

Use the earlier manual removal steps for an installation made with the driver disk alone.

## Installing on Windows NT 3.1 to 4.0

On NT 3.1 and 3.5, `SETUP.EXE` starts `tools\rdcuinst\RDCUWZ31.EXE` for interactive runs and `RDCUSCR.EXE` with `/unattended` or `/yes`. On NT 3.51 and 4.0 the Setup window installs and uninstalls through the hosted route. To use the console or script installer instead, run one of these from a command prompt in the package:

    INSTALL /console
    tools\rdcuinst\RDCUINST.EXE

The first is the package's command-line front end; the second is the console program. `/list` shows the plan and changes nothing. `RDCUSCR.EXE`, the script installer, takes the same route.

The plan shows a box for each controller type the package serves: UHCI, OHCI, EHCI and xHCI. No controller can be listed on these Windows, so each box starts ticked. The UHCI, OHCI and EHCI boxes act as one: `/uhci`, `/ohci` or `/ehci` ticks all three, each `/no` form unticks all three, and `/xhci` is its own. The optional **USB audio and MIDI** Class row starts unchecked when the package carries it.

<a id="class-driver-boxes"></a>Three more boxes start ticked: **USB Mass Storage drivers (including UAS)**, **USB serial ports** and **USB printer**. Untick one to leave its driver out. If the driver is installed, Setup then removes it, with its files, its registry keys and the COM port numbers it assigned. The switches are `/storage` and `/nostorage`, `/drv:rdcuser` and `/nodrv:rdcuser`, `/drv:rdcuprn` and `/nodrv:rdcuprn`. Setup remembers the choice, so an update does not bring the driver back; tick the box to install it again. The storage driver also runs USB floppy, CD and DVD drives. Keyboard and mouse support has no box and is always installed. On a system installed from the RDC USB driver disk the storage driver is always installed, because Windows may start through it.

After the console's question (or `/yes` for a script), the install:

- copies each driver's image to `System32\drivers`;
- writes each driver's keys under `Services\WDMHOST\Drivers\<name>` in the form rdc-winwdm reads: `ImagePath`, `HardwareIds` and its INF's values;
- installs the class drivers the same way, except those you unticked: `rdcuhdu.sys` with its HID class stand-in `hidclass.sys`, `rdcumsc.sys` and `rdcuser.sys`, copied to `System32\drivers` and written under `Services\WDMHOST\Drivers`, so a USB keyboard, mouse, stick and serial adapter work through them;
- installs the optional hosted audio and MIDI pair when selected, using the same NT driver-key route;
- copies `rdcuusbd.sys` as `usbd.sys` where the Windows has none, and leaves another maker's file of that name alone;
- keeps the INFs and a record of the install (`rdcuwwnt.txt`), in `<system drive>:\RDCUSB` by default or the folder `/to` names;
- asks for a restart where the host is running or starts with Windows; a host that is stopped and started on demand is left to its demand start, and the console says so.

`/uninstall` removes what this route wrote, after the word REMOVE (`/yes` for a script), and asks for a restart where one is needed. `/devices` and `/eject` are refused before any change on these systems. `/set` writes the machine-wide settings described below.

If Setup fails after removing the hosted Thunderbolt network driver, run Setup again to finish staging the native adapter.

### USB4 networking on Windows NT

1. Run Setup with `/thunderbolt /tbnet`. Note the staged `tbnet` folder shown by Setup. On NT 3.1, Setup takes the pair from `nt3-4\cm\tbnet\nt31` in the package.

   /tbnet without /thunderbolt requires an installed connection manager. Setup updates it from the package.
2. In Control Panel, open Network, select Adapters, then Add and Have Disk. Open the staged folder and select the RDC adapter. Restart Windows when asked.
3. To remove the adapter, return to Network, Adapters, select the RDC adapter and choose Remove. Restart Windows when asked, then run Setup's uninstall or use `/notbnet` to turn networking off and leave the staged files in place.

### USB audio and MIDI on NT

In the console installer, choose **USB audio and MIDI** or run
`INSTALL /console /audio`. The choice starts unchecked. Use
`/list /audio` to see the plan or `/noaudio` to skip this component
for the current install or update. Restart Windows after installation.

Setup connects sound and MIDI to Windows programs by itself with rdc-winwdm 1.7 or later on Windows NT 4.0, and with rdc-winwdm 1.8 or later on Windows NT 3.1 to 3.51. Restart Windows afterwards. On NT 3.1, which loads one wave and one MIDI driver, Setup leaves the driver of another sound card in place and says so.

With an earlier rdc-winwdm, or where Setup says that sound is not connected, run `HOSTCTL wave install` for audio and `HOSTCTL midi install` for MIDI from the kit's `nt3-4\host\` folder. On NT 3.1, `HOSTCTL wave install` replaces the primary wave driver and `HOSTCTL wave remove` puts it back; MIDI needs a free primary MIDI slot.
Reopen the application to select a hosted device.

RDC USB uninstall uses its install record to remove the hosted USB
drivers and staged INFs. Without a readable record, Setup leaves the
hosted keys and files in place. Uninstalling takes back what Setup connected, unless another hosted sound driver uses it. What you connected yourself with HOSTCTL stays; remove it with `HOSTCTL wave remove` and `HOSTCTL midi remove` from the rdc-winwdm kit.

WDMHOST copies the audio defaults to each matching device from the
hosted INF. `RdcUsbAudioQueueMs` is 32, `RdcUsbAudioAltHoldMs` is 200,
and `RdcUsbAudioAltReleaseMs` is 2000. `RdcUsbAudioFeedbackLoss`,
`RdcUsbAudioQueueGrow` and `RdcUsbAudioUac3` are 0. Both hosted drivers
use `RdcUsbMidiUmp` with a default of 0.

## Installing on Windows 95

With rdc-winwdm found, the Setup window installs on Windows 95. On its Components page, choose the USB controllers, Thunderbolt and USB4 support, USB audio and MIDI, and the drivers for USB storage, USB serial ports and USB printers; the Summary then shows the plan, and Install carries it out. The console and the script installer offer the same choices. The last three start ticked; what an unticked box does is [the same as on NT](#class-driver-boxes). When you plug in a device whose driver you left out, Windows 95 asks for a driver once: click Next and Finish on OSR2, or choose **Do not install a driver** on the first release.

- The plan shows a box for each controller type and a row for each controller. The UHCI, OHCI and EHCI boxes act as one, as on NT; `/xhci` is its own.
- The separate Thunderbolt / USB4 choice installs the connection manager from `rdcucmw.inf` on its matching host interfaces. The console asks whether to install it; `/thunderbolt` answers yes. `/yes` and `/list` use the choice's default: leave a new install out, update an installed connection manager unless another driver serves the host. Answering no keeps an installed driver. Its image `rdcucm.sys` goes in `SYSTEM32\DRIVERS`, its INF in `INF\OTHER`; both are recorded for update and uninstall. The NT bridge filter is not installed on Windows 95.
- With Thunderbolt / USB4 selected, Setup installs RDCUPFW.VXD in the Windows SYSTEM folder and enables it at the next start. Use /thunderbolt /rdcupfw to select it explicitly, or /thunderbolt /nordcupfw to omit or remove it. Setup also installs it with any USB controller driver, to keep the address the BIOS gave the controller; /nordcupfw leaves it out, and in a run that installs a USB or Thunderbolt driver it also removes a copy that Setup installed earlier. Setup removes its own copy on uninstall.
- The optional **USB audio and MIDI** Class row starts unchecked when the package carries the Windows 95 set.
- A controller another driver runs is left to it unless its box is ticked, as on Windows 98 SE and ME.
- When it installs, Setup puts the INFs in the Windows folder's `INF\OTHER` - the controllers' and, where the folder carries them, the class drivers' (`rdcuhdu.inf`, `rdcumscw.inf`, `rdcumsiw.inf` and `rdcuserw.inf`) with their images (`rdcuhdu.sys`, `hidclass.sys`, `rdcumsc.sys` and `rdcuser.sys`) in `SYSTEM32\DRIVERS`, the storage port driver file `rdcumsio.pdr` in `SYSTEM\IOSUBSYS`, and the serial port driver `rdcusrpd.vxd` in `SYSTEM` - and copies `rdcuusbd.sys` as `usbd.sys` where the Windows has none, leaving another maker's file alone.
- It installs each ticked controller through `RDCUDI.EXE`, the helper that also serves Windows 98 SE and ME, from the INF in `95\`.
- The switches include `/audio` and `/noaudio` for the optional class row, `/storage` and `/nostorage`, and `/drv:` and `/nodrv:` with `rdcuser` or `rdcuprn`. The other switches are `/uninstall`, `/list`, `/yes`, `/defaults`, `/force`, `/nopause`, `/log`, `/thunderbolt`, `/set` and the four controller switches with their `/no` forms. It does not take `/devices`, `/eject`, `/to` or `/from`; each is refused before any change.
- It keeps a record of the install, `RDCUW95.REC` in the Windows folder, and asks for a restart where one is needed.
- `/uninstall` removes the USB serial ports and adapters, the controllers the record names, the INFs Setup placed, the images and this project's `usbd.sys`; Windows finds each controller again at its next start. Without that record, it keeps the serial driver and its INF while `rdcusrpd.vxd` is there.

The controller can also be installed by hand, the way WINUSB's documents describe: remove its entry in Device Manager, let Windows find it again, and give it the INF from the package's `95` folder. The console route above makes the same install without the removal, and also places `usbd.sys`, the INFs and the record. On the first release of Windows 95, a UHCI or OHCI controller (and an EHCI or xHCI controller the INF does not name by its ids) is matched by no model of the INF by hand: install it with the console route, which installs it by its type's class-code model.

### First release: the New Hardware Found boxes

On the first release of Windows 95, Windows does not find the drivers by itself, although Setup has put them in place. It asks in a **New Hardware Found** box, first for the root hub of the USB controller and then for each new device. Until you answer the root hub's box, nothing behind that controller works: no keyboard, no disk and no serial adapter.

If your keyboard is a USB keyboard on that controller, connect a PS/2 keyboard to answer the boxes: step 3 needs typing, and a USB mouse on that controller does not work either.

1. Run Setup and restart. The **New Hardware Found** box names **USB 3 Root Hub (RDC)**, or **USB Root Hub (RDC)** for a USB 1.1 controller.
2. Leave **Driver from disk provided by hardware manufacturer** selected and click **OK**.
3. In **Install From Disk**, type `C:\WINDOWS\INF\OTHER` under **Copy manufacturer's files from** and click **OK**. If Windows is in another folder, type that folder instead of `C:\WINDOWS`.
4. Plug in the device. Each time a **New Hardware Found** box names a device, repeat steps 2 and 3. After an upgrade from an earlier release, this can also be the box for **USB Serial Port (RDC)** with its COM number.
5. If **Select Device** opens, click the name that matches the device and click **OK**. For a CDC-ACM device, such as an Arduino board or a USB modem, that is **USB serial port (CDC-ACM) (RDC)**.

Do not choose **Do not install a driver**: Windows does not ask again.

### USB audio and MIDI on Windows 95

Use the console installer with `/audio` to include the optional USB audio
and MIDI component. Use `/list /audio` to see the selected plan or
`/noaudio` to skip the component for this run. Setup places the audio and
MIDI drivers and their hardware INFs. Windows uses those INFs when it
enumerates the devices. The drivers require rdc-winwdm's Windows 95
PortCls library. They use the settings and defaults in the NT audio
and MIDI section above.

For WinMM playback, capture and MIDI on Windows 95, see the external
rdc-winwdm kit's hosted WinMM instructions. The kit has `HOSTCTL.EXE` in
`95\`. Its desktop Setup stages WDMWAV16.DRV and its MEDIA INF in the
kit's AUDIO folder. The kit manages
the shared WinMM registration and its removal. RDC Setup's `/uninstall`
removes its own recorded audio and MIDI files where their bytes still
match. Without a readable record, Setup leaves those files in place.

## Stops before any change

Setup stops, says what it found and changes nothing where:

- rdc-winwdm is missing, or a key or file of it cannot be read (above);
- a read of the system fails, or another Setup is running;
- Windows 95 has the OSR 2.1 USB supplement, found by `NTKERN.VXD` in the Windows folder's `SYSTEM\VMM32`. Setup names the supplement and leaves its USB drivers in place.

Setup does not check for WINUSB on these systems: do not install this package beside WINUSB (USBNT, USBWIN) on Windows 95 or NT 3.1 to 4.0, as both drive the USB controllers directly; uninstall it first. A WINUSB installed after this package is not noticed either ([what stops the installer](controller-coexistence.md#what-stops-the-installer)).

## Settings

The drivers here are `rdcuxhci.sys`, `rdcuehci.sys` and, when the package carries it, `rdcucm.sys`. Their settings are the `RdcUsb` values [Settings of the USB 3 controller driver](settings.md) documents, under the same names; that page gives each one's meaning, range and default. Setup writes the values the INFs carry; on Windows 95, whose setup has no `DWORD` type, each as four bytes of binary, the lowest byte first, which the drivers read as the `DWORD`.

Where each value lives on Windows 95 and NT 3.1 to 4.0, and the installer's `/set` there, are [Settings of the USB 3 controller driver](settings.md), "Where each setting lives on NT 3.1 to 4.0 and Windows 95": the drivers read the machine-wide key `Services\RdcUsb` and each device's driver key, and `/set` writes machine-wide, as on 98 SE to 10.

## Other documents

- [Installing with the Setup window](install.md): the graphical installer's pages and choices on Windows 98 SE to 10.
- [Installing from Windows Setup and from integrated install media](integration.md): the package's folders, including `95` and `nt3-4`.
- [Controllers this project's drivers take, and those they leave](controller-coexistence.md): the controllers Setup offers here and the stacks that stop it.
- [Settings of the USB 3 controller driver](settings.md): every `RdcUsb` setting, its range and default.
- [The install log](install-log.md): where each front end writes its log and what it holds.
- [The unattended mode and the script installer](install-unattended.md): the switches and exit codes of the console and script installers.
- [Release notes](release-notes.md): what a release carries and its known limitations.
- [What each older system carries, and what it does not](older-systems.md): what works on Windows 95 and NT 3.1 to 4.0, and every feature each does not carry, with its record.
