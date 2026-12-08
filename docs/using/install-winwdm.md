# Installing on Windows 95 and NT 3.1 to 4.0

Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 are supported from 0.1.4.0, on rdc-winwdm 1.2, and on each only what rdc-winwdm supports there. This page describes how to install this package on those systems. The limits this package inherits from rdc-winwdm 1.2 are in [the limits below](#limits-inherited-from-rdc-winwdm-12).

The USB drivers for Windows 95 and for Windows NT 3.1 to 4.0 are this package's WDM drivers, loaded by rdc-winwdm, the WDM host those systems do not have. This page covers how rdc-winwdm is found, the package's `95` and `nt3-4` folders, the commands that install from it, the stacks that stop the install, and where the settings are. The console and the script installer serve Windows NT 3.1, 3.5, 3.51 and 4.0 (on NT 3.1 and 3.5 their missing names are supplied at run time, design record 0057, section 15); on NT 3.1 and 3.5, SETUP.EXE starts the early Setup window.

The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## rdc-winwdm prerequisite for the ordinary installer

The driver images in the `95` and `nt3-4` folders are the same x86 builds as the Windows 98 SE and ME package's. rdc-winwdm loads them as bus drivers. Install rdc-winwdm 1.2 or 1.3 separately before running the ordinary installer (maintainers: "Work with 1.2 and 1.3"); this package neither bundles nor installs it.

Before it changes anything, Setup looks for the host rdc-winwdm installs:

- On Windows NT 3.1 to 4.0, its service `WDMHOST`, with a `Start` of 0 to 3, and the file its `ImagePath` names.
- On Windows 95, its `WDMKIT` entry (the VxD `WINWDM.386`) and the file its `StaticVxD` names.

Where the host is not found, Setup stops: it installs no driver and changes nothing, names rdc-winwdm as what to install first and where it is found (the releases of the Retro-Driver-Consortium rdc-winwdm repository on GitHub; the `SETUP.EXE` in its `NT3` folder on NT 3.1 to 3.51, in its `DESKTOP` folder on Windows 95 and NT 4.0). **Draft wording**: the message's words are for the maintainers to approve. Install rdc-winwdm, restart Windows, then run this Setup again. Where a key or a file cannot be read, Setup says what it could not check and changes nothing.

The separate Windows NT Setup disk below carries the pinned rdc-winwdm host.

## The package's 95 and nt3-4 folders

The package carries one folder for each of these families beside `98-me`, `nt-x86` and `nt-x64` (maintainers: "95\ and nt3-4\ (Recommended)"): `95` for Windows 95 and `nt3-4` for Windows NT 3.1 to 4.0 ([the package's folders](integration.md)). The two hold the same x86 images where a file is in both. The storage driver, which is also the UAS driver on these systems, is beside the controller drivers, as in `98-me`; the other offered class drivers are in `USBDRV\<class>\95` and `USBDRV\<class>\nt3-4`.

| File | Folder | What it is |
|---|---|---|
| `rdcuxhcw.inf`, `rdcuxhci.sys` | `95`, `nt3-4` | the USB 3 (xHCI) controller driver |
| `rdcuehcw.inf`, `rdcuehci.sys` | `95`, `nt3-4` | the USB 2.0 (EHCI) controller driver; its INF also binds UHCI and OHCI controllers on NT 3.1 to 4.0 and on Windows 95 (**draft wording**) |
| `rdcucmw.inf`, `rdcucm.sys` | `95\cm`, `nt3-4\cm` | Thunderbolt and USB4, when the package carries the connection manager |
| `rdcunetw.inf`, `rdcunet.sys` | `95\cm\tbnet`, `nt3-4\cm\tbnet` | USB4 networking through rdc-winwdm's NDIS host |
| `rdcuusbd.sys` | `95`, `nt3-4` | this project's `usbd.sys`, placed where the Windows has none |
| `rdcuhdu.inf`, `rdcuhdu.sys`, `hidclass.sys` | `USBDRV\hid\95`, `USBDRV\hid\nt3-4` | the HID minidriver and its HID class stand-in, for a USB keyboard and mouse |
| `rdcupg.dll`, `RDCUPFW.VXD` | `95` | the property-page provider and the safe-removal part, for Windows 95 Setup |
| `rdcucmf.inx` | `nt3-4\cm` | the tunnel ports' filter for HOSTCTL on NT 3.1 to 4.0 |
| `rdcumscw.inf`, `rdcumsc.sys` | `95`, `nt3-4` | the mass storage driver, for a USB stick or disk; it also runs a UAS drive through UAS, and through Bulk-Only where UAS cannot run |
| `rdcumsiw.inf`, `rdcumsio.pdr` | `95` | the Windows 95 INF and port driver file of the storage driver |
| `rdcuserw.inf`, `rdcuser.sys` | `USBDRV\serial\95`, `USBDRV\serial\nt3-4` | the serial driver, for a USB serial adapter as a COM port |
| `rdcuprnw.inf`, `rdcuprn.sys`, `rdcuprmn.dll` | `USBDRV\printer\95`, `USBDRV\printer\nt3-4` | the USB printer driver |
| `rdcuauwn.inf`, `rdcumdwn.inf`, `rdcuaud.sys`, `rdcumidi.sys` | `USBDRV\audio\nt3-4`, `USBDRV\midi\nt3-4` | optional USB audio and MIDI for NT 3.1 to 4.0 |
| `rdcuau95.inf`, `rdcumd95.inf`, `rdcuaud.sys`, `rdcumidi.sys` | `USBDRV\audio\95`, `USBDRV\midi\95` | optional USB audio and MIDI for Windows 95 |

The class drivers (`rdcuhdu`, `rdcumsc` and `rdcuser` with `hidclass.sys`) are carried when the class-drivers build has made them. These INFs serve Windows 95 and NT 3.1 to 4.0 under rdc-winwdm.

On Windows 95, Setup installs a controller where `rdcuxhcw.inf`, `rdcuehcw.inf` or `rdcucmw.inf` names one of its ids. The first release of Windows 95 gives a USB controller no class code with its programming interface; there Setup reads the controller's type from the controller itself and installs it by its type's class-code model (UHCI, OHCI, EHCI or xHCI) when no model names its ids (design record 0257; **draft wording**). The plan shows a controller installed neither way as "Skip (its INF names none of its ids)".

For USB4 networking, install rdc-winwdm with its optional NDIS component
first. Follow rdc-winwdm's `docs/using/ndis.md`: on NT, add the translator
from OEMSETUP.INF with WKNDIS3 or WKNDIS31 in the network settings; on
Windows 95, use WKNDIS95.INF when the translator wizard appears after
the hosted network adapter starts. Select Thunderbolt networking when Setup asks, or run
`RDCUINST.EXE /thunderbolt /tbnet` from the package's `tools\rdcuinst`
folder. Setup installs `rdcunetw.inf` and `rdcunet.sys` only when networking
is selected and writes `RdcUsbCmNet` as 1. `/notbnet` writes 0 and stops
selecting the networking pair; an already installed pair stays recorded
for uninstall. Restart to apply the choice. `/yes` keeps the current choice
unless `/tbnet` or `/notbnet` is given; networking starts off on a new install.

On NT the choice is retained under
`Services\WDMHOST\Drivers\rdcucm\Parameters` and applied to the function
IDs' `AddReg\<id>\Driver` keys for WDMHOST. On Windows 95 it is written
as four binary bytes in the connection-manager devnode's driver key and
retained in Setup's record for update. An existing machine-wide
`RdcUsbCmNet` follows the choice too. With no connection-manager devnode
on Windows 95, Setup saves the choice in the machine-wide key for a
subsequently bound controller. `/defaults` keeps the networking choice.
Setup records the miniport files and
owned setting for update and uninstall; remove the native translator
adapter separately using rdc-winwdm's instructions.

## Limits inherited from rdc-winwdm 1.2

This package runs on rdc-winwdm 1.2 on these systems, so the limits rdc-winwdm 1.2 lists for them are this package's too (rdc-winwdm's `README.md`, "Known limitations", and its release notes). The readings of this package on these systems are made on rdc-winwdm 1.2, with the connection manager layout also read on a test kit of a later rdc-winwdm; this release does not wait for a later rdc-winwdm. **Draft wording** for the maintainers.

- **Windows 95 retail is open.** The stop before `Init_Complete` that rdc-winwdm's issue 0001 records is answered on Windows 95 OSR2 by one emulator reading; on the first release it is open. Issues 0002 to 0004 (Windows 95 OSR2 and the first release, on an emulator) are open too.
- **WDM levels.** By default rdc-winwdm reports WDM 1.0 on Windows 95 and WDM 1.10 on NT 3.1 to 4.0; WDM 1.20 is reported only where the user chooses approximate WDM 1.20 in rdc-winwdm's Setup. Some drivers need that option to load. Full WDM 6.0 compatibility is open: which drivers load depends on the services rdc-winwdm has implemented.
- **The Windows 95 gateway is limited.** `METHOD_NEITHER` and overlapped controls are refused, `ReadFile` and `WriteFile` do not reach a hosted driver, a buffer is at most 256 KB, at most 8 controls run at once and a control not completed in 30 seconds is cancelled.
- **Audio.** The class modules `PORTCLS.SYS` and `KS.SYS` on native NT leave open the PortCls wave and topology ports and adapter registration, and hardware playback on NT before WDM; hosted PortCls on Windows 95 needs the loader's second stage that rdc-winwdm lists. Use USB audio and MIDI only where rdc-winwdm's own pages say it works.
- **Cameras and capture.** Hosted KS provides AVStream capture only for selected x86 Windows XP minidrivers on NT, and the Windows 95 images refuse the video operations of rdc-winwdm's kit.
- **Wireless networking.** rdc-winwdm's WPA and WPA2 supplicant does WPA-PSK and WPA2-PSK, besides open and WEP networks: no WPA-Enterprise and no WPA3-only network. Where CryptoAPI is absent (NT 3.x and Windows 95 without it) its random values come from a fallback that credits no entropy, which the maintainers accepted so that WPA and WPA2 work there at all.
- **Large pings on Windows 95 OSR2.** With a hosted CDC-ECM adapter, one or more requests in a burst of 100 pings with 8000-byte payloads can time out before the adapter is unplugged and reconnected.
- **Suspend on Windows 95.** Normal APM suspend can stall under an emulator with an APM BIOS and emulated VGA, with or without rdc-winwdm (rdc-winwdm's issue 0003).
- **WINUSB and hosted drivers together.** Installing, enabling or starting WINUSB while hosted drivers drive controllers can give a controller to both stacks. Do not install this package beside WINUSB (USBNT, USBWIN): both drive the USB controllers directly; uninstall it first (**draft wording**). Setup does not check for it on these systems.
- **Drivers stay loaded on NT 3.1 to 4.0.** After the last device on a controller is removed, rdc-winwdm 1.2 keeps the driver image loaded instead of unloading it; the next plug starts it again without reloading. This is rdc-winwdm 1.2's behaviour, inherited, and does not affect use.
- **NT 3.5 and NT 3.51 stop in the boot loader after a start in which a driver left a volatile registry key under `Services` (draft wording).** The loader of these two systems cannot start when the SYSTEM registry file records a volatile subkey of the `Services` key: it stops before the kernel, at "OS Loader" with a page fault, on the next start after the one that made the key; Last Known Good does not help, as it runs after the loader. It is not a limit on the size of the registry file (files of up to 16 MB start). The cause in 0.1.4.0's earlier readings was the hosted storage driver `rdcumsc.sys` of the older function-driver release, which made the volatile key `Services\RdcUsbDiskClassAlias`; the `rdcumsc.sys` that 0.1.4.0 ships makes that key under `HKLM\HARDWARE`, which the loader never reads, so a fresh 0.1.4.0 install does not trigger the stop. A system on which a package with the older `rdcumsc.sys` was installed and started once may already hold the volatile count in its SYSTEM file and stop at its next start; install 0.1.4.0 before the older driver runs (before the first start in which it loads a disk class), or repair the file offline (rdc-winwdm's test record `nt35-volatile-services-key.md` shows the count that is to be zero). Any other driver that makes a volatile key under `Services` stops these two systems the same way. Windows NT 3.1 and NT 4.0 are not affected.
- **The OSR 2.1 USB supplement.** On Windows 95 with the OSR 2.1 USB supplement Setup stops before any change and leaves the supplement serving every controller ([controller coexistence](controller-coexistence.md)).

Where a limit above is an open issue of rdc-winwdm, it stays open there; this package does not work around it.

## What each Windows gets

Planned for a later release. The same package folder serves all of these Windows; the installer offers the same drivers on each, with the differences below.

| | Windows 95 | NT 3.1 and 3.5 | NT 3.51 and 4.0 |
|---|---|---|---|
| USB 3 (xHCI), USB 2 (EHCI), UHCI and OHCI controllers | yes | yes | yes |
| Thunderbolt and USB4, and USB4 networking | yes | yes | yes |
| Keyboard and mouse | yes | yes | yes |
| USB disks | yes | yes | yes |
| USB serial adapters | yes | yes | yes |
| USB printers | yes | yes | yes |
| USB audio and MIDI (optional) | yes | yes | yes |
| Windows NT text-mode Setup driver disk | no | yes | yes |
| The Setup window | says to use the console | not made; the console is used | shows the plan; the console installs |

Windows 95's first release (build 950) has no USB support of its own; the install is the same. A Windows 95 that has `NTKERN.VXD` in the Windows folder's `SYSTEM\VMM32`, as with the OSR 2.1 USB supplement, is stopped before any change (see [Stops before any change](#stops-before-any-change)).

USB network adapters (Ethernet and wireless) and USB video are not part of this package on these Windows. On NT 3.1, connect a USB disk before starting Windows: a disk connected later does not get a drive letter there.

## Installing Windows NT from the driver disk

The maintainers approved the wording inventoried at the revision named in roadmap question 30.

The driver disk is for text-mode Setup of Windows NT 3.1, 3.5, 3.51 and 4.0. In the base download, take `BOOT\SETUP-NT\NT31` for NT 3.1, `BOOT\SETUP-NT\NT35` for NT 3.5 or 3.51, or `BOOT\SETUP-NT\NT4` for NT 4.0. For an xHCI controller use the corresponding NT31X, NT35X or NT4X folder.
Each disk carries one controller, mass storage and USB keyboard and mouse
support. Each folder holds `TXTSETUP.OEM`, `RDCUBOOT.TAG`, `RDCUBOOT.SYS`, `RDCUBOOT.CAT` and the pinned rdc-winwdm `WDMHOST.SYS`. The boot piece, `rdcuboot.sys`, carries the disk's hosted images and their keys, offers the images to rdc-winwdm, writes the missing keys and lends the PS/2 keyboard's class connection to the USB keyboard during Setup. A USB keyboard in Setup needs a PS/2 keyboard controller, even where no PS/2 keyboard is attached.

The 1.44 MB ready EHCI images in BOOT\IMAGES are RDCUNT31.IMG, RDCUNT35.IMG
and RDCUNT4.IMG. The matching xHCI images are RDCUN31X.IMG, RDCUN35X.IMG
and RDCUNT4X.IMG where listed as present in BOOT\IMAGES\NTSETUP.TXT. Keep WDMHOST first and RDCUBOOT last among the driver
lines in TXTSETUP.OEM. Keep RDCUBOOT.CAT at the disk root alongside
the OEM file.

The command below uses NT31. For a different family or an xHCI disk, change both the last folder in the `-Package` path and the `-BootFamily` value. The script creates the driver disk in a new folder at `-Out`, outside the source folder.

    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-nt-setup-disk.ps1 -Package <base-download>\BOOT\SETUP-NT\NT31 -BootFamily NT31 -Out <driver-disk-folder>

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

After a boot start the piece asks the host again once system files and the host are available, so drivers configured under `WDMHOST\Drivers` can load from files even when their images were not carried by the piece. This does not make hot-plugged USB disks visible on NT 3.1 to 4.0: `disk.sys` finds its ports once at its start. Have the disk connected before starting Windows.

After Setup, run the installer from the complete base download. Where `Services\rdcuboot` is present, the installer takes the replacement `RDCUBOOT.SYS` from `BOOT\CONVERT\NT`. It writes the hosted drivers' keys by your choices and clears the pending mark. If the replacement file is absent, the installer leaves the installed file in place. It keeps the boot start of the piece and the host. Its uninstall leaves the piece, the host's boot start and the hosted drivers' keys in place, since Windows may start from a USB disk through them.

To remove those remaining parts by hand on a system that does not start from a USB disk, first set `Start` under `Services\rdcuboot` to 4, so that the next boot start cannot restore the keys. Then remove `Services\rdcuboot` and `Services\WDMHOST\Drivers`, and remove the WDMHOST service as rdc-winwdm documents. These paths are under `HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet`. Keep the boot stack in place on a system that starts from a USB disk.

## Converting an installed Windows NT system

The installed-system converter refuses NT 3.1, 3.5, 3.51 and 4.0
in release 1 before showing a conversion plan or writing changes.
The converter checks the Windows disk identity and explains where the
controller or storage-port check stops. No WDMHOST supplied in
release 1 provides the controller inventory. The USB-system upgrade
guard still applies when the controller and storage port can be
verified.

The driver disk above serves Windows Setup. A USB system disk on
these NT versions needs a BIOS
`multi()` boot route. Connect it before starting Windows from it.

See [conversion availability](boot-usb.md#prepare-the-installed-system)
and the [converter recovery steps](boot-usb.md#recover-or-undo), which
apply once conversion there is supported.
Use the earlier manual removal steps for an installation made with the driver disk alone.

## Installing on Windows NT 3.1 to 4.0

On NT 3.1 and 3.5, `SETUP.EXE` starts `tools\rdcuinst\RDCUWZ31.EXE` for interactive runs and `RDCUSCR.EXE` with `/unattended` or `/yes`. On NT 3.51 and 4.0 the Setup window installs and uninstalls through the hosted route (design record 0232, section 9). To use the console or script installer instead, run one of these from a command prompt in the package:

    INSTALL /console
    tools\rdcuinst\RDCUINST.EXE

The first is the package's command-line front end; the second is the console program. `/list` shows the plan and changes nothing. `RDCUSCR.EXE`, the script installer, takes the same route.

The plan shows a box for each controller type the package serves: UHCI, OHCI, EHCI and xHCI. No controller can be listed on these Windows, so each box starts ticked. The UHCI, OHCI and EHCI boxes act as one: `/uhci`, `/ohci` or `/ehci` ticks all three, each `/no` form unticks all three, and `/xhci` is its own. The optional **USB audio and MIDI** Class row starts unchecked when the package carries it.

After the console's question (or `/yes` for a script), the install:

- copies each driver's image to `System32\drivers`;
- writes each driver's keys under `Services\WDMHOST\Drivers\<name>` in the form rdc-winwdm reads: `ImagePath`, `HardwareIds` and its INF's values;
- installs the class drivers the folder carries the same way: `rdcuhdu.sys` with its HID class stand-in `hidclass.sys`, `rdcumsc.sys` and `rdcuser.sys`, copied to `System32\drivers` and written under `Services\WDMHOST\Drivers`, so a USB keyboard, mouse, stick and serial adapter work through them;
- installs the optional hosted audio and MIDI pair when selected, using the same NT driver-key route;
- copies `rdcuusbd.sys` as `usbd.sys` where the Windows has none, and leaves another maker's file of that name alone;
- keeps the INFs and a record of the install (`rdcuwwnt.txt`), in `<system drive>:\RDCUSB` by default or the folder `/to` names;
- asks for a restart where the host is running or starts with Windows; a host that is stopped and started on demand is left to its demand start, and the console says so.

`/uninstall` removes what this route wrote, after the word REMOVE (`/yes` for a script), and asks for a restart where one is needed. `/devices` and `/eject` are refused before any change on these systems. `/set` writes the machine-wide settings described below.

### USB audio and MIDI on NT

In the console installer, choose **USB audio and MIDI** or run
`INSTALL /console /audio`. The choice starts unchecked. Use
`/list /audio` to see the plan or `/noaudio` to skip this component
for the current install or update. Restart Windows after installation.

Use an rdc-winwdm kit with the hosted MIDI support from its design
record 0049. In the kit's HOST folder, run `HOSTCTL wave install` for
audio and `HOSTCTL midi install` for MIDI. On NT 3.1, wave registration
saves an existing primary wave driver, and MIDI registration requires
a free primary MIDI slot. Reopen the application to select a hosted
device.

RDC USB uninstall uses its install record to remove the hosted USB
drivers and staged INFs. Without a readable record, Setup leaves the
hosted keys and files in place. The shared WinMM registrations can
serve other hosted devices. To remove them separately, run `HOSTCTL wave remove`
and `HOSTCTL midi remove` from the rdc-winwdm kit.

WDMHOST copies the audio defaults to each matching device from the
hosted INF. `RdcUsbAudioQueueMs` is 32, `RdcUsbAudioAltHoldMs` is 200,
and `RdcUsbAudioAltReleaseMs` is 2000. `RdcUsbAudioFeedbackLoss`,
`RdcUsbAudioQueueGrow` and `RdcUsbAudioUac3` are 0. Both hosted drivers
use `RdcUsbMidiUmp` with a default of 0.

## Installing on Windows 95

With rdc-winwdm found, the Setup window changes nothing: it says to run `INSTALL /console` from the package's top folder. The console and the script installer make the install; these systems get no pages.

- The plan shows a box for each controller type and a row for each controller. The UHCI, OHCI and EHCI boxes act as one, as on NT; `/xhci` is its own.
- The separate Thunderbolt / USB4 choice installs the connection manager from `rdcucmw.inf` on its matching host interfaces. The console asks whether to install it; `/thunderbolt` answers yes. `/yes` and `/list` use the choice's default: leave a new install out, update an installed connection manager unless another driver serves the host. Answering no keeps an installed driver. Its image `rdcucm.sys` goes in `SYSTEM32\DRIVERS`, its INF in `INF\OTHER`; both are recorded for update and uninstall. The NT bridge filter is not installed on Windows 95.
- With Thunderbolt / USB4 selected, Setup installs RDCUPFW.VXD in the Windows SYSTEM folder and enables it at the next start. Use /thunderbolt /rdcupfw to select it explicitly, or /thunderbolt /nordcupfw to omit or remove it. Setup removes its own copy on uninstall.
- The optional **USB audio and MIDI** Class row starts unchecked when the package carries the Windows 95 set.
- A controller another driver runs is left to it unless its box is ticked, as on Windows 98 SE and ME.
- When it installs, Setup puts the INFs in the Windows folder's `INF\OTHER` - the controllers' and, where the folder carries them, the class drivers' (`rdcuhdu.inf`, `rdcumscw.inf`, `rdcumsiw.inf` and `rdcuserw.inf`) with their images (`rdcuhdu.sys`, `hidclass.sys`, `rdcumsc.sys` and `rdcuser.sys`) in `SYSTEM32\DRIVERS`, and the storage port driver file `rdcumsio.pdr` in `SYSTEM\IOSUBSYS` - and copies `rdcuusbd.sys` as `usbd.sys` where the Windows has none, leaving another maker's file alone.
- It installs each ticked controller through `RDCUDI.EXE`, the helper that also serves Windows 98 SE and ME, from the INF in `95\`.
- The switches include `/audio` and `/noaudio` for the optional class row. The other switches are `/uninstall`, `/list`, `/yes`, `/defaults`, `/force`, `/nopause`, `/log`, `/thunderbolt`, `/set` and the four controller switches with their `/no` forms. It does not take `/devices`, `/eject`, `/to` or `/from`; each is refused before any change.
- It keeps a record of the install, `RDCUW95.REC` in the Windows folder, and asks for a restart where one is needed.
- `/uninstall` removes the controllers the record names, the INFs Setup placed, the images and this project's `usbd.sys`; Windows finds each controller again at its next start.

The controller can also be installed by hand, the way WINUSB's documents describe: remove its entry in Device Manager, let Windows find it again, and give it the INF from the package's `95` folder. The console route above makes the same install without the removal, and also places `usbd.sys`, the INFs and the record. On the first release of Windows 95, a UHCI or OHCI controller (and an EHCI or xHCI controller the INF does not name by its ids) is matched by no model of the INF by hand: install it with the console route, which installs it by its type's class-code model (design record 0257; **draft wording**).

### USB audio and MIDI on Windows 95

Use the console installer with `/audio` to include the optional USB audio
and MIDI component. Use `/list /audio` to see the selected plan or
`/noaudio` to skip the component for this run. Setup places the audio and
MIDI drivers and their hardware INFs. Windows uses those INFs when it
enumerates the devices. The drivers require rdc-winwdm's Windows 95
PortCls library. They use the settings and defaults in the NT audio
and MIDI section above.

For WinMM playback, capture and MIDI on Windows 95, see the external
rdc-winwdm kit's hosted WinMM instructions. Its desktop Setup stages
WDMWAV16.DRV and its MEDIA INF in the kit's AUDIO folder. The kit manages
the shared WinMM registration and its removal. RDC Setup's `/uninstall`
removes its own recorded audio and MIDI files where their bytes still
match. Without a readable record, Setup leaves those files in place.

## Stops before any change

Setup stops, says what it found and changes nothing where:

- rdc-winwdm is missing, or a key or file of it cannot be read (above);
- a read of the system fails, or another Setup is running;
- Windows 95 has the OSR 2.1 USB supplement, found by `NTKERN.VXD` in the Windows folder's `SYSTEM\VMM32`: the message says the supplement is installed and this package's drivers are not installed beside it yet. The supplement's own USB drivers keep working;

Setup does not check for WINUSB on these systems: do not install this package beside WINUSB (USBNT, USBWIN) on Windows 95 or NT 3.1 to 4.0, as both drive the USB controllers directly; uninstall it first (**draft wording**). A WINUSB installed after this package is not noticed either ([what stops the installer](controller-coexistence.md#what-stops-the-installer)).

## Settings

The common connection-manager settings, such as `/set RdcUsbCmMode=1`
and `/set RdcUsbCmNetE2E=1`, are accepted on Windows 95 as on NT. The
system-specific connection-manager settings keep their existing restrictions.
`RdcUsbCmNet` itself is controlled separately: `/set RdcUsbCmNet` is refused
on every route. Follow the networking instructions above to enable it.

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
