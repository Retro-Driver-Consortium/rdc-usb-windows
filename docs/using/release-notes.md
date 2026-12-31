# Release notes

These notes describe the package and its known limitations. `docs/testing/` holds the test records.

See the [0.1.2.0 release notes](release-notes-0.1.2.0.md) for the first public download.

Later release notes: [0.1.3.0](release-notes-0.1.3.0.md), [0.1.4.0](release-notes-0.1.4.0.md), [0.1.5.0](release-notes-0.1.5.0.md), [0.1.6.0](release-notes-0.1.6.0.md), [0.1.7.0](release-notes-0.1.7.0.md), [0.1.8.0](release-notes-0.1.8.0.md), [0.1.9.0](release-notes-0.1.9.0.md), [0.2.0.0](release-notes-0.2.0.0.md), [0.2.1.0](release-notes-0.2.1.0.md), [0.2.2.0](release-notes-0.2.2.0.md), [0.2.3.0](release-notes-0.2.3.0.md), [0.2.4.0](release-notes-0.2.4.0.md).

## Changes in 0.2.4.0

See also the [0.2.4.0 release notes](release-notes-0.2.4.0.md).

- **Windows 98 SE with later Microsoft USB files, as after Windows 9x QuickInstall.** An update left an earlier RDC USB storage driver in place, so a USB CD or DVD drive had no drive letter and Windows asked about each new flash drive. A first install could leave the storage driver out. Setup now recognises these files and updates or installs the storage driver.
- **Windows 98 SE, MS-DOS mode.** After "Restart in MS-DOS mode", going back to Windows with WIN or EXIT could leave every USB controller with an exclamation mark in Device Manager and no working USB device. The drivers now leave the controllers as Windows needs them.
- **USB sound behind a USB 2.0 hub.** On a USB 2.0 (EHCI) port, a USB sound device behind a USB 2.0 hub did not play on Windows 98 SE when the RDC driver ran that port. It could not be opened on Windows XP with the RDC driver, which Setup offers only on XP's first release. It now plays, also with a keyboard and a mouse behind the same hub, and a stereo microphone at 48 kHz records.
- **Windows 98 SE, USB keyboard or mouse beside Windows' own USB 1.1 driver.** After some starts a USB keyboard or mouse did not work until it was plugged in again, on a PC where the RDC driver runs the USB 2.0 controller and Windows' driver the USB 1.1 ones.
- **Windows 95 now needs rdc-winwdm 1.7 or later.** With 1.6 and earlier, a start of Windows 95 OSR2 could stop at the desktop background with a busy pointer while a USB serial adapter was plugged in. rdc-winwdm 1.7 changed the part that caused it. If the version is older, Setup stops before it changes anything and says which one it found; the rdc-usb-windows you have keeps working. Install the newer rdc-winwdm over 1.5 or 1.6, restart, then run this Setup. Windows NT 3.1 to 4.0 still need 1.5 or later.
- **Windows 95, USB disks.** Safely Remove now has the disk write out its own cache before Windows says that it can be unplugged. If the disk cannot confirm this within 8 seconds, the first try is refused and the disk stays usable; the second try goes on.
- **Windows 95, Setup's window.** It now has a Components page: choose the drivers for USB 1.1 and 2.0 and for USB 3 controllers, Thunderbolt / USB4 support, and USB audio and MIDI. Until now that needed switches on the command line. If another driver runs only some of the USB 1.1 and 2.0 controllers, an update now also renews the RDC driver on the others.
- **Windows 95 and NT 3.1 to 4.0, choice of drivers.** Setup now asks which drivers to install: USB storage, USB serial ports and USB printers each have a box, ticked by default. Untick one to leave its driver out, or to remove it later. Setup remembers this at updates. On the command line: `/storage`, `/drv:rdcuser` and `/drv:rdcuprn`, and `/nostorage`, `/nodrv:rdcuser` and `/nodrv:rdcuprn`. Keyboard and mouse support is always installed.
- **Fixed: Windows NT 3.1 and 3.5, Setup without a mouse.** On the Components page, the Tab key did not reach the boxes, so you could not choose anything with the keyboard. Now you can use Tab and the arrow keys on all of Setup's pages.
- **Windows NT 3.1 to 4.0, programs that look at USB hubs.** Opening a USB hub without asking for read or write access failed. It now works.
- **Windows 95, 98 and Me, USB CD and DVD drives.** A slow disc no longer makes a disk in the same device time out as easily, a drive that writes a disc gets more time, and an older drive that stops answering is reset.
- **Windows 98 and Me, USB CD and DVD drives on the RDC storage driver.** Unplugging a drive while a program has a file on the disc open no longer stops Windows. Windows shows its own message about open files, and a key goes on.
- **Windows 95 and NT 3.1 to 4.0, USB keyboards, mice and other HID devices.** A device whose start fails, or that starts while memory is short, no longer stays half started, and reading goes on after a shortage of memory.
- **Windows 98 and Me, updating from 0.1.2.0 to 0.1.9.0.** Setup 0.2.0.0 to 0.2.3.0 ended such an update with "Not everything is done", because an older USB serial file stayed in the install folder. The update now completes, also on a PC where an earlier one ended that way.
- **Windows 98 SE and Me from Windows 9x QuickInstall.** Where Windows is already set up to install new devices without the wizard, a first install of this package now does the same for devices on its USB 3 controllers, and the Summary says so. Turning silent install on in Setup's Settings failed with "Not everything is done"; it now works. There is a new guide page for QuickInstall.
- **Windows 98 SE and Me, uninstall.** A USB disk on another driver's controller had no driver and no drive letter after the uninstall when the RDC storage driver had served it. Windows now finds its other storage driver again.
- **Windows NT 4.0, USB4 networking.** Stopping the network adapter's driver with `net stop` while no network protocol used it could hang.
- **Windows XP, USB 2.0 controller.** With the RDC driver, disabling the controller in Device Manager stopped Windows (blue screen, stop 0xCA) when the wizard for its root hub had been cancelled.
- **Setup.** It says more clearly where to find rdc-winwdm. The guides now say how to uninstall on Windows 95 and NT 3.1 to 4.0, which have no entry in Add/Remove Programs: run `SETUP.EXE /uninstall` from the unzipped package.
- **File properties.** Every driver and program of the package that can carry version information now names Retro Driver Consortium in Properties > Version.

## Changes in 0.2.3.0

See also the [0.2.3.0 release notes](release-notes-0.2.3.0.md).

- **Windows 95, 98 SE and Me, USB controller with Code 33 or Code 10.** Windows could give a USB 2 or USB 3 controller an address that belongs to another part of the PC. Setup now installs a small start-up file, RDCUPFW.VXD, that keeps the address the BIOS gave the controller. The USB 2 driver also checks an address more strictly before it uses it.
- **Windows NT 3.1 to 4.0, USB Tree with a USB 3 controller.** The USB Tree showed no devices behind a USB 3 controller, so Safely Remove was not available there. It now shows them.
- **Windows 98, 98 SE and Me, blue screen or no movement with a USB mouse.** If `SYSTEM.INI` has the line `mouse=*vmd`, which WINUSB can leave behind, a USB mouse stops Windows 98 with a blue screen and does not move on Me. Setup now puts Windows' own line back.
- **Windows 95, NT 3.51 and NT 4.0 (with rdc-winwdm), USB serial adapters with WCH's own CH341 driver.** After such an adapter was unplugged, Windows NT no longer noticed any USB device until a restart, and Windows 95 could hang. This is fixed.
- **USB 3 driver loaded from the F6 image,** for example in BartPE or during Windows Setup. The controller reported finished transfers only once a millisecond, which slows down fast disks. It now reports them as often as with the installed driver.
- **Game pads.** The game pad driver is no longer included. Use RDC WinHID for USB game pads. A game pad driver that is already installed keeps working. There is no replacement for Xbox One and Series pads that were set up by hand on Windows 8 to 11.
- **USB devices that stopped after the PC had stood still.** If the whole PC stood still for a quarter of a second or longer, the drivers could take a working USB controller for a broken one, and all its USB devices stopped. This no longer happens.
- **Windows 95 and 98, USB CD and DVD drives.** A USB CD or DVD drive now gets a drive letter. Disc changes, ejecting from Windows or with the drive's button, and unplugging work. This also holds for drives that use UAS on Windows 98 SE and ME.
- **Windows 95, 98 and ME, a CD or DVD drive that stops answering.** The driver resets the drive and goes on. If that does not help, programs get an error after about a minute and a half. Unplug the drive and plug it in again to use it.
- **Windows 95 and NT 3.1 to 4.0, ordinary USB game pads.** The HID driver now reads ordinary USB game pads, up to four at a time, and gives them to RDC WinHID, which makes them joysticks.
- **Windows 98 SE and Me.** A USB drive is now told to save its data before Windows says it can be unplugged.
- **Windows NT 3.1 to 4.0, a drive or card taken out too early.** If it is taken out before its data is safely saved, the next Safely Remove is now refused once, without giving the reason; before, it reported success. Asking again works. The driver also asks a drive to save its data shortly after the last write.
- **Windows NT 3.1 to 4.0, drive letters and safe removal.** A USB stick or floppy disk that has a FAT file system and no partition table now gets a drive letter. A card put into a slot that was empty now gets one too. An empty card reader slot no longer stops Safely Remove.
- **USB sticks of the same model.** A stick is now told apart by its whole serial number and vendor ID, so another stick is not taken for the one that was there.
- **Windows 95, mouse clicks.** A button no longer stays pressed after a very quick press and release.
- **Core.** The drivers build against rdc-usb-core 0.2.6.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.3.0.

## Changes in 0.2.2.0

See also the [0.2.2.0 release notes](release-notes-0.2.2.0.md).

- **Windows NT 3.1 to 4.0, USB sound and MIDI.** With the USB audio and MIDI row selected (it starts unchecked), Setup now connects hosted USB audio and MIDI to Windows programs by itself; restart Windows afterwards. This needs rdc-winwdm 1.7 or later on Windows NT 4.0, and rdc-winwdm 1.8 or later on Windows NT 3.1 to 3.51. With an earlier rdc-winwdm, or where Setup says that sound is not connected, run `HOSTCTL wave install` and `HOSTCTL midi install` as before; on NT 3.1, `HOSTCTL wave install` replaces the primary wave driver and `HOSTCTL wave remove` puts it back. On NT 3.1, Setup leaves the driver of another sound card in place and says so. Uninstall takes back what Setup connected; it leaves it where another hosted sound driver uses it, or where Setup cannot tell or cannot remove it.
- **Windows NT 3.1 to 3.51 with rdc-winwdm 1.7 or earlier.** Where rdc-winwdm's host service is not registered, Setup now says so and names the command, `HOSTCTL host register`.
- **Drivers from earlier downloads.** When it updates or uninstalls, Setup now knows the unchanged class driver INF files of every release from 0.1.8.0 on as its own.
- **Windows 95, USB keyboards, mice and other HID devices.** Setup now puts hidclass.sys in rdc-winwdm's folder instead of SYSTEM32\DRIVERS. An update removes the old copy where it is unchanged.
- **Windows 95 and NT 3.1 to 4.0, USB touch pads and touch screens.** The HID driver now records which device is a touch pad or a touch screen, so that the Setup of RDC WinHID can find it.
- **Core.** The drivers build against rdc-usb-core 0.2.3.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.2.0.

### Known limits

- Windows 95: after a tap on a USB touch pad, mostly a right tap (two fingers), the button can stay pressed until the next click or movement; a right-click menu then opens only at that moment.
- Windows 98 SE, USB 3 controller: once in testing, the system stopped just after the first USB stick was plugged in, and the screen and the clock stood still. The cause is not known. Switch the computer off and on again.
- Windows 98 SE: at shutdown, Windows can stay on its shutting-down screen. Earlier releases do this too. Switch the computer off.

## Changes in 0.2.1.0

See also the [0.2.1.0 release notes](release-notes-0.2.1.0.md).

- Windows NT 3.1 to 4.0: a USB CD or DVD drive gets a drive letter when the USB driver starts after Windows, also when the PC has no other CD drive.
- **64-bit Windows, USB serial adapters.** They now also work on Windows XP x64 and 64-bit Windows Vista and 7. The files are in `USBDRV\serial\nt-x64\`. Vista and 7 need Test Mode.
- **Windows NT 3.1 to 4.0 (with rdc-winwdm), USB serial ports keep their COM numbers.** An adapter that is unplugged and plugged in again gets the same COM number, and the number stays reserved for it while it is away.
- **USB serial ports use less memory.** CDC-ACM ports, and on Windows 95, 98 and ME all ports except FTDI ones, now set aside only one USB packet for each read. `RdcUsbSerialRxSize` has no effect on them.
- **Setup and a power cut.** If the power goes off while Setup is copying files, run Setup again: it mends or replaces what was left and finishes.
- **Windows 98 and Me, a stopped first installation.** Running Setup again keeps the choices of the stopped run, so the USB storage driver is not left out.
- **Cancelled transfers.** In rare cases a USB 1.1 or 2.0 driver could hang when a transfer was cancelled, for example when a device was unplugged. This is fixed.
- **Renesas uPD720201 and uPD720202 USB 3 controllers.** Two new settings, `RdcUsbXhciPacketAlign` and `RdcUsbXhciDoorbellReadback`, are on for these controllers by default and off for all others.
- **Windows 95 first release.** Setup now says how to answer the New Hardware Found box for the root hub after the restart.
- **Text-mode Setup (F6), 64-bit floppy image.** The 64-bit floppy image is renamed from `rdc-usb-f6-2kxp-x64-<version>.img` to `rdc-usb-f6-xp-x64-<version>.img`, because Windows 2000 has no 64-bit version. The 32-bit image keeps its name, `rdc-usb-f6-2kxp-x86-<version>.img`.
- **Core.** The drivers build against rdc-usb-core 0.2.2.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.1.0.

## Changes in 0.2.0.0

See also the [0.2.0.0 release notes](release-notes-0.2.0.0.md).

- **Windows 95, Windows 98 first edition, Windows 98 SE and Me, USB serial ports.** Each port is a port of Windows' own kind: listed under Ports (COM & LPT) in Device Manager, with a COM number that avoids the computer's own COM ports and stays with the adapter, and open to 16-bit programs. Setup installs the port driver `rdcusrpd.vxd` with `rdcuser.sys`, and uninstall removes it when its bytes match the trusted install record or release inventory. [USB serial ports](serial-ports.md), [design record 0280](../design/0280-serial-port-driver-vxd-packaging.md)
- **Windows 2000 and 32-bit Windows XP, USB serial ports.** The adapter now appears under Multi-port serial adapters, and each COM port under Ports (COM & LPT). Setup moves adapters from 0.1.9.0 over; a restart may be needed. Windows may then ask to install each COM port: answer its wizard. A new adapter needs Have Disk. A port usually keeps its COM number, but check it in Device Manager after the upgrade. For Have Disk, keep `rdcuser2.inf`, `rdcuserc.inf` and `rdcuser.sys` in one folder. [USB serial ports](serial-ports.md)
- **Windows 95 and NT 3.1 to 4.0 (with rdc-winwdm), Windows 98 first edition, Windows 98 SE and Me, more USB serial chips.** MCT U232, Belkin and Peracom, ARK3116, OTi6858, Fintek F81232, MosChip, Exar and CH340/CH341 adapters, and more FTDI, Prolific and Silicon Labs ids.
- **USB 1.1 and 2.0 controllers, cancelled transfers.** A sound or video transfer that was cancelled, or on USB 2.0 controllers a device request that timed out, is no longer reported as completed.
- **USB 3 controller driver, isochronous transfers.** Packets above one page are carried on SuperSpeed and SuperSpeedPlus links.
- **USB 3 controller driver, start waits.** The start register polls, the firmware-settle wait and the port-power wait end after a finite count where Windows' clock stands still.
- **AMD chipsets.** A USB 3 controller no longer fails after a device error that the controller reports on a stalled endpoint.
- **`RdcUsbInterruptMode` 4.** It is a message-signalled interrupt using MSI4NT, on 2000, XP and XP x64 and on NT 3.1 to 4.0 through rdc-winwdm. The limits are as before: no fallback, and automatic never chooses it. [Settings](settings.md)
- On Windows 95, USB serial ports need rdc-winwdm 1.6 or later. With an earlier version, Setup installs the rest and leaves USB serial as it is.
- **Core.** The drivers build against rdc-usb-core 0.2.1.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.0.0.

## Changes in 0.1.9.0

See also the [0.1.9.0 release notes](release-notes-0.1.9.0.md).

- **Text-mode Setup (F6).** On Windows 2000, XP and Server 2003, `nt-x86\` and `nt-x64\` hold `txtsetup.oem`, and two ready floppy images, `rdc-usb-f6-2kxp-x86-0.1.9.0.img` and `rdc-usb-f6-2kxp-x64-0.1.9.0.img`, are published beside the download with their `.sha256` files. On the 32-bit image, add four files of your Windows CD; `INTEGRATE.TXT`, "TEXT-MODE SETUP (F6)", has the steps. Installing Windows onto a USB disk is not in this release.
- **USB4 networking on Windows 95.** USB4 and Thunderbolt networking does not work on Windows 95; it is not supported in this release. On Windows 95, `RDCUPFW.VXD` leaves the Thunderbolt or USB4 controller's IRQ as the BIOS gave it, and it publishes the network adapter's mailbox address at startup ([design record 0275](../design/0275-rdcupfw-windows-95-line-pass-and-mailbox.md), [issue 0106](../issues/0106-w95-usb4-nhi-line-and-mailbox.md)). The adapter's INF (`95\cm\tbnet\rdcun95.inf`) no longer copies its driver file, because Setup already places `rdcun95.sys` where Windows loads it, so Windows 95 OSR2 no longer asks for the "RDC USB Driver Disk" during the adapter's install (design record 0276).
- **AMD chipsets and processors.** Where the USB 3 controller reports more than four port groups, such as AMD X570, the driver no longer refuses the controller at its start with Code 10 ([issue 0105](../issues/0105-amd-matisse-xhci-five-protocol-groups-code-10.md)).
- **USB4 networking on Windows 98 first edition.** USB4 and Thunderbolt networking is offered on Windows 98 first edition through its own NDIS. [Setup steps](install.md#thunderbolt-and-usb4)
- **USB 3 controller driver, interrupt line.** In automatic mode, when Windows grants an interrupt line that cannot be connected, the driver polls the controller on every Windows, where it failed to start before except on 2000 and XP. `RdcUsbInterruptMode=1` makes the start fail instead.
- **USB 3 controller driver, Bus Master Enable.** On Windows 95, 98 SE, Me and NT 3.1 to 4.0, a controller that the firmware left without Bus Master Enable now starts. If a PCI bridge above it has Bus Master Enable off, the driver turns it on, except on NT 3.1 to 4.0 with more than one processor.
- **Registers above 4 GB.** On Windows 95, 98 SE and Me, a controller whose registers lie above 4 GB is refused before the driver touches it, and, for a USB 3 controller, USB Tree says to turn off Above 4G Decoding in the firmware setup.
- **USB 2.0 and 1.1 controller driver (`rdcuehci.sys`).** A controller whose initialisation fails is now shown with a problem code in Device Manager. It was shown as working before.
- **USB 1.1 controllers.** On Windows 95 and NT 3.1 to 4.0, USB 1.1 controllers use their interrupt line by default where Windows grants one, as USB 2.0 controllers already did.
- USB 1.1 controllers (OHCI): a transfer slot of an audio or video stream could be reused too early. This is fixed.
- **USB Tree.** When the initialisation of a USB 3 controller fails, the start-failure record also holds the controller registers read at that point.
- **Setup, Windows 98 SE and Me.** An update also replaces the previous release's INF of serial, MIDI and gamepad devices ([issue 0100](../issues/0100-w98me-upgrade-keeps-previous-owned-inf.md)).
- **Setup, Windows 2000 and XP.** An update moves a device that was bound by hand to the previous release's package onto the new one. On Windows XP, Setup could end with exit 4 before ([issue 0102](../issues/0102-xp-upgrade-midi-bound-by-hand-exit-4.md)).
- **Setup, Windows 2000.** Uninstalling could leave the `LEGACY_RDCUFIN` registry key. This is fixed ([issue 0101](../issues/0101-legacy-rdcufin-residue-after-uninstall.md)).
- **Setup, Components page.** The page says more clearly what the USB 3 box does when another USB 3 driver is installed.
- **SETTINGS.TXT.** At the top of the download, it lists every registry setting the drivers read. `otherpkgs.txt` is no longer in the download.
- **Core.** The drivers build against rdc-usb-core 0.1.7.0.
- **Windows 98 SE and Me, USB storage.** A disk under load could stop after a cache flush with "Error Reading Disk". The cause is fixed in rdc-usb-function-drivers 0.1.9.0 ([issue 0103](../issues/0103-w98se-bulk-only-load-error-reading-disk-at-flush.md)). A file-system read that Windows 98 runs inside one of the driver's own transfers could still wait about 20 seconds.
- **Windows NT 3.1, replugged disk.** `rdcumsc.sys` reads the disk geometry before the partition layout on NT 3.1, so a replugged disk gets its drive letter back (function drivers 0.1.9.0).

### Known limits

- After the USB4 network adapter is disabled and enabled again on Windows 98 first edition, no traffic passes, and network programs on the other computer can stop responding. This is not fixed yet. ([issue 0114](../issues/0114-98fe-usb4-net-no-traffic-after-disable-enable.md))
- **Windows Me, blue screen at a start with USB4 networking installed.** Some starts of Windows Me can stop before the desktop at a blue screen that says "An error has occurred" and "Error: 0E". Switch the computer off and on again. Windows Me then usually starts in Safe mode. Restart from there. If the blue screen comes again, repeat these steps. [Issue 0112](../issues/0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md)
- **USB4 networking, connected but no traffic.** On Windows 98 to Me, NT 3.1 to 4.0, 2000, XP and Server 2003, two computers joined by a Thunderbolt 3 cable can in rare cases choose the same network address; both then show a connection but exchange nothing. Try restarting one of the two. This can happen, for example, with two copies of one virtual machine started at the same moment.

## Changes in 0.1.8.0

See also the [0.1.8.0 release notes](release-notes-0.1.8.0.md).

- **USB4 networking.** USB4 and Thunderbolt networking is offered on Windows 95, Windows NT 3.1 to 4.0, Windows 98 SE and Windows Me through each system's own NDIS. Each system family uses a native network driver. The drivers use no rdc-winwdm NDIS component. Run Setup with `/thunderbolt /tbnet`. Add the adapter in the Network applet on NT. Windows 95 binds it through a Net-class INF. Before moving to rdc-winwdm v1.4, remove v1.3 first with its own uninstaller. [Windows 95](install-winwdm.md#installing-on-windows-95), [Windows NT](install-winwdm.md#usb4-networking-on-windows-nt)
- **UAS watchdog timer.** Fixed in the function drivers (0.1.8.0).
- **Tree.** The Tree shows bulk transfer timing counters when `RdcUsbUasPerf` is on. If the controller record lacks the clock rate, the Tree shows counts without elapsed times or averages (issue 0093). Save Report now holds everything for a problem report (records 0261 and 0262).
- **USB 2.0 controller interrupt (GitHub issue 7).** `rdcuehci.sys` uses a USB 2.0 controller's interrupt line by default on Windows 95, 98 SE, Me, 2000, XP and NT 3.1 to 4.0, where Windows grants one; UHCI and OHCI stay polled. `RdcUsbInterruptMode` is `0` automatic, `1` the line, `2` polling. See issue 0095.
- **Windows Me start-up fault.** On Windows 95, 98 SE and Me the EHCI driver takes over the controller only after `KERNEL32INITED`, and is quiet until then (issue 0021).
- **Setup.** Names the helper's INF by its short path, so the EHCI driver installs from a long folder path on Windows 98 SE (issue 0092). Setup no longer shows the rdc-winwdm WPA supplicant line because rdc-winwdm 1.4 no longer has a WPA supplicant.
- **Core.** `rdcuehci.sys` builds against rdc-usb-core 0.1.6.0 (pin `9c407d0c`, host contract 0.41); `rdcuxhci.sys` stays on rdc-usb-core 0.1.5.0 (pin `e2e4f52f`, host contract 0.40).
- **Function drivers.** rdc-usb-function-drivers 0.1.7.0 and 0.1.8.0 (pin `ee353977`). From 0.1.7.0, a failed or short write is no longer forgotten by the cache flush (a write is marked as holding unflushed data when it is issued, and a refused flush of a write-protected or ejected drive is reported unless nothing was written). From 0.1.8.0, the UAS and storage drivers read a millisecond clock in their per-command path on every system they serve. USB storage on Windows NT 3.1 to 4.0: fixed a blue screen (STOP 0x50) at startup when rdc-winwdm's host starts with Windows and a USB disk is attached; a disk plugged in after Windows has started gets a drive letter again.

### Known limits

- **USB4 networking.** USB4 and Thunderbolt networking does not work on Windows 95. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again.
- **Windows NT 3.1 to 3.51, USB disk at startup.** On Windows NT 3.1 to 3.51, a USB disk that is attached while Windows starts gets no drive letter when rdc-winwdm's host starts with Windows: plug the disk in after Windows has started. On Windows NT 3.1, a disk that is unplugged and plugged in again gets no drive letter; restart Windows without the disk attached, then plug it in.

- **Windows 98 SE, unplugging a USB disk during a write.**
  With RDC USB storage (`rdcumsc.sys`), unplugging a USB disk while Windows
  is still writing to it, as during a large copy, can end in a fatal
  exception 0E in the I/O Supervisor and lose data on the disk. Let copies
  finish, then select the disk in the USB Tree window and choose Action >
  Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id
  from `RDCUTR32 /devices`, and unplug once its drive letter is gone. A fix
  is planned for a later function-driver release. See
  rdc-usb-function-drivers, `docs/issues/0004-98se-storage-pull-during-write.md`.

- **Windows Me, standby does not wake (field report).** The cause is not known. [Issue 0094](../issues/0094-me-standby-does-not-wake-field-report.md)

## Changes in 0.1.7.0

See also the [0.1.7.0 release notes](release-notes-0.1.7.0.md).

- Both controller drivers build against rdc-usb-core 0.1.5.0 (pin `e2e4f52f`, host contract 0.40). The xHCI image carries the call sites for the core's optional port routing hook (0.39) in start, stop, resume and shutdown; Windows leaves the hook unbound and continues to use its existing Intel port routing code. It does not use the optional Bus Master Enable grant (0.40).
- **Function drivers.** This release bundles the function drivers of rdc-usb-function-drivers 0.1.6.0 (pin `254e12b4`). On Windows 98 SE and ME, the worker-thread joins of the shared host, the storage power worker and the UAS front end wait on the thread object only where the kernel is NT and reports WDM 1.10 or later, and otherwise keep their exit-event joins. This fixes faults when disabling or removing the controller on Windows 98 SE and ME. The video stream's thread ends through a tail call on Windows 9x, and the HID minidriver sets its platform answer before it picks a join. No other driver changes.

### Known limits

- **Windows 98 SE, unplugging a USB disk during a write.**
  With RDC USB storage (`rdcumsc.sys`), unplugging a USB disk while Windows
  is still writing to it, as during a large copy, can end in a fatal
  exception 0E in the I/O Supervisor and lose data on the disk. Let copies
  finish, then select the disk in the USB Tree window and choose Action >
  Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id
  from `RDCUTR32 /devices`, and unplug once its drive letter is gone. A fix
  is planned for the next function-driver release. See
  rdc-usb-function-drivers, `docs/issues/0004-98se-storage-pull-during-write.md`.

## Changes in 0.1.6.0

See also the [0.1.6.0 release notes](release-notes-0.1.6.0.md). The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

- **RDC USB Settings for USB 2.0 and 1.1 controllers.** The USB Tree's Settings window has a "USB 2.0 and 1.1" tab when it finds a controller run by `rdcuehci.sys` with a readable driver key. The tab shows the Bulk-Only choices and the driver's own settings for each controller. The current value falls back to the machine-wide setting if the controller key has no usable value. Use the Logging level window for logging. The tab is unavailable on Windows NT 3.5 to 4.0, where the Tree does not read the driver keys. [Design record 0255](../design/0255-tree-ehci-settings.md)
- **xHCI version in the USB Tree.** A controller run by `rdcuxhci.sys` shows its xHCI specification version, such as `xHCI 1.00` or `xHCI 1.10`, in its details and in Save Report. The version is unknown for controllers run by another driver. [Design record 0256](../design/0256-tree-xhci-version.md)
- **UHCI and OHCI on the first release of Windows 95.** When the INF names none of the controller's IDs, Setup reads the controller type from PCI configuration space and selects the matching class-code model if the INF has one. This fixes the skip in 0.1.5.0. [Design record 0257](../design/0257-w95-class-route.md)
- **Upgrading an existing xHCI98 installation.** Setup removes xHCI98's Tree startup entries, including disabled copies it can identify. If a controller rollback fails, Setup leaves the old Tree and uninstall registrations removed. If a UAS drive fails to move to the new driver, Setup asks Windows to reinstall the drive and reports the result or asks you to reconnect it. A UAS drive problem leaves the controller upgrade in place. [Issue 0089](../issues/0089-x98-tree-still-starts-after-upgrade.md)
- **Kernel shared data on older Windows.** `rdcuxhci.sys` and `rdcucm.sys` read the kernel shared data page only on Windows 2000 and later. This fixes an xHCI startup crash on Windows 95 OSR2 with rdc-winwdm's WDM 6.00 option. [Issue 0088](../issues/0088-w95-wdm600-shared-page-fault.md)
- **`usbd.sys` exports for Windows 95 and NT 3.1 to 4.0.** The package's `rdcuusbd.sys` adds `USBD_QueryBusTime`, `USBD_GetRegistryKeyValue`, `USBD_GetPdoRegistryParameter` and `USBD_ValidateConfigurationDescriptor`, following the behavior recorded for Windows 7's `usbd.sys`. [Design record 0024, section 3.4](../design/0024-usbd-sys.md#34-windows-7s-four-rdc-usb-windows-release-0160)
- **Storage on Windows 95 and NT 3.1 to 4.0.** Setup takes `rdcumsc.sys` and `rdcumscw.inf` from the roots of `95\` and `nt3-4\`, beside the controller drivers. `95\` also carries `rdcumsiw.inf` and `rdcumsio.pdr`. `rdcumsc.sys` already serves UAS on these systems and uses Bulk-Only where its UAS engine cannot open the drive. The set moved from the family folders under `USBDRV\storage\`. [Design record 0072, section 2.5](../design/0072-storage-and-uas-carried.md#25-the-storage-set-of-windows-95-and-nt-31-to-40-beside-the-controller-drivers-amendment)
- **Thunderbolt and USB4 on Windows 95 and NT 3.1 to 4.0.** The connection manager (`rdcucmw.inf` and `rdcucm.sys`) is in `95\cm\` and `nt3-4\cm\`. On NT 3.1 to 4.0 its `rdcucmf.inx` is there too. The networking pair (`rdcunetw.inf` and `rdcunet.sys`) is in `cm\tbnet\` under each family folder. [Package layout record](../testing/cm-layout-older-readings.md)
- **Function drivers.** This release bundles the function drivers of rdc-usb-function-drivers 0.1.5.0 (pin `70f45ec2`), unchanged.

### Known limits

- **Windows 98 SE and ME, UAS throughput.** Reported Windows 98 SE throughput was about 80 to 90 MB/s with RDC USB and about 200 MB/s with xHCI98 on the same laptop and drive. [Issue 0079](../issues/0079-w98me-uas-throughput.md)
- **Windows 95 after restart.** On OSR2, choose Next and Finish if the Update Device Driver Wizard opens for a USB stick or keyboard. On the first release, the New Hardware Found box can leave the root hub without a driver even after Setup installs the controller. Devices behind that hub are then unavailable. [Issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md), [class-route record](../testing/w95-class-route-readings.md)
- **Windows 95 OSR2, UAS drive attached from power-on.** Windows may hang at shutdown. The cause remains open. See rdc-usb-function-drivers, `docs/testing/storage-uas-path.md` at `21596f22`.
- **Windows 95 OSR2, disks on xHCI.** A disk behind a SuperSpeed hub may fail to appear as a drive. The same symptom can occur at a root port. [Hub and storage record](../testing/w95-osr2-hubs-and-network.md)
- **Windows 2000, CDC ACM board with an interface association.** `rdcuehci.sys` names a single-configuration board of this kind as composite. Windows' own hub keeps it whole. [Design record 0251](../design/0251-whole-device-compatible-ids.md)
- **Windows 2000 SP4 standby.** S3 suspend and resume with the RDC USB drivers remains unverified. [Standby test record](../testing/power-standby-2000.md)
- The [limits inherited from rdc-winwdm 1.2](install-winwdm.md#limits-inherited-from-rdc-winwdm) still apply on Windows 95 and NT 3.1 to 4.0.

## Changes in 0.1.5.0

See also the [0.1.5.0 release notes](release-notes-0.1.5.0.md). The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for the first time (the 0.1.4.0 download left them out by mistake, although its notes described them), and Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 use rdc-winwdm 1.2 in this release. Booting Windows from a USB disk is not in this release; it comes in a later release.

- **USB printer monitor, uninstall.** On Windows 95, 98 first edition, 98 SE and ME, uninstall removes the "USB Printer Port (RDC)" registration and `rdcuprmn.dll` when Setup can show both are this package's, and leaves in place anything it cannot show is this package's (issue 0087, design record 0250).
- **RDC USB Settings.** The row for `RdcUsbUasMaxRequestKB`, the UAS request ceiling on Windows 98 SE and ME, is shown and set in the window.
- **Compatible ids on the NT family.** A device that is one whole CDC device takes the compatible ids of its first interface, as Windows' hub names it. Windows 98, ME and systems the driver cannot identify keep the ids they had. `rdcuehci.sys` reports `USB\COMPOSITE` on the NT family only for a device of a single configuration (design record 0251).
- **Where UAS is in the download.** The UAS driver is in `98-me\`, `nt-x86\` and `nt-x64\`, beside the controller drivers. There is no `USBDRV\uas` in the download; `USBDRV\uas\<family>` is only the install folder's Have Disk copy.
- **INTEGRATE.TXT** at the root of the download says which folder is for which Windows, how to add the drivers with nLite, NTLite and DISM, and what to run after an integrated install.
- **Field report.** `tools\rdcuqual\QUALREP.BAT` is the field-report batch file for the RDCUQUAL probe. The bug report form on GitHub asks for the Windows version, download folder, install route, controller, USB Tree report, Setup log and the probe's output.
- **Release cut.** The cut checks the readme and package texts against the release scope, so a text cannot name a folder or claim a system the scope leaves out (here, USB boot).
- The function drivers are those of rdc-usb-function-drivers 0.1.5.0 (pin 70f45ec2): on Windows 98 SE and ME the UAS driver turns each finished piece inline and removes one deferred hop per piece; CDC serial ports bind by the ACM protocol, so an RNDIS control interface is not given to a serial driver; the RNDIS INF is unchanged apart from its version stamp.

### Known limits

- **Windows 98 SE and ME, UAS throughput.** UAS throughput remains a known limit in 0.1.5.0. Reported Windows 98 SE throughput was about 80 to 90 MB/s with RDC USB and about 200 MB/s with xHCI98 on the same laptop and drive. The gap is not closed by this release. See [issue 0079](../issues/0079-w98me-uas-throughput.md).
- **Windows 95 after restart.** See [issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md) and the [0.1.4.0 known issues](release-notes-0.1.4.0.md#known-issues).
- On Windows 2000, a single-configuration CDC ACM board with an interface association is named composite by `rdcuehci.sys` where Windows' own hub keeps it whole; recorded, not changed (design record 0251).
- The limits rdc-winwdm 1.2 lists for Windows 95 and NT 3.1 to 4.0, named in the [0.1.4.0 notes](release-notes-0.1.4.0.md).

## Changes in 0.1.4.0

See also the [0.1.4.0 release notes](release-notes-0.1.4.0.md).

- Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 are supported on rdc-winwdm 1.2, which you install first, and on each only what rdc-winwdm supports there. Setup no longer stops on these systems where rdc-winwdm is installed. Where it is missing Setup stops before any change, installs nothing, and names rdc-winwdm and where it is found. With the OSR 2.1 USB supplement on Windows 95 Setup still stops before any change. See [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md).
- **Correction.** The 0.1.4.0 download did not carry the `95` and `nt3-4` folders for Windows 95 and NT 3.1 to 4.0. The 0.1.5.0 download includes them.
- The limits rdc-winwdm 1.2 lists for these systems are this package's too; they are listed in [the install page](install-winwdm.md#limits-inherited-from-rdc-winwdm) and in the README.
- The package's older-systems folder `winwdm` is replaced by `95` and `nt3-4`, beside `98-me`, `nt-x86` and `nt-x64`; the offered class drivers are in `USBDRV\<class>\95` and `USBDRV\<class>\nt3-4`.
- Setup no longer checks for WINUSB on Windows 95 and NT 3.1 to 4.0: do not install this package beside WINUSB (USBNT, USBWIN) there, as both drive the USB controllers directly; uninstall it first.
- **USB Tree, Safely Remove of a USB disk on NT 3.1 to 4.0.** The USB Tree now offers Safely Remove for a USB stick's disk under rdc-winwdm. The removal flushes, locks and dismounts the disk's volumes and is refused while a file on it is open. The Tree shows a refusal for access denied as such (design record 0246).
- **Networking on Windows 95 and NT 3.1 to 4.0.** The package includes the Thunderbolt and USB4 networking driver. USB Ethernet adapters require a separate driver.
- **USB disks on NT 3.5 and 3.51.** A fresh install avoids the startup failure caused by the older USB disk driver. If that driver has already run, see the recovery instructions in the [install guide](install-winwdm.md).
- **Performance counters.** Set `RdcUsbUasPerf` before starting the controller to include xHCI counters in the USB Tree report. On Windows 98 SE and ME, the same setting enables registry snapshots for the RDC UAS and mass-storage drivers. The counters are off by default.
- **Interrupt diagnostics.** The xHCI log now records the result of each startup when the experimental interrupt mode 4 is selected.
- **USB printers.** The printer driver rejects read responses that report more bytes than requested.
- **UAS on Windows 98 SE and ME.** `RdcUsbUasMaxRequestKB` sets the disk request ceiling to 64, 128, 256, 512 or 1024 KiB. The default is 64 KiB. The driver copies each deferred piece once and skips routine I/O Supervisor callback and submit messages.
- **Write-protected drives.** The mass-storage driver treats a write-protection response to a cache flush as success only if no write to the drive has succeeded since the previous flush.
- The function drivers are those of rdc-usb-function-drivers 0.1.4.0 (pin 40dff0cd).

### Known limits

- **Windows 98 SE and ME, UAS throughput.** UAS throughput remains a known limit in 0.1.4.0. Reported Windows 98 SE throughput was about 80 to 90 MB/s with RDC USB and about 200 MB/s with xHCI98 on the same laptop and drive. See [issue 0079](../issues/0079-w98me-uas-throughput.md).
- **Windows 98 and Me, uninstall can leave the RDC USB printer monitor.** On Windows 98 first edition and SE, uninstall leaves the "USB Printer Port (RDC)" registration and `rdcuprmn.dll` in the SYSTEM folder if the RDC monitor was installed. On Me, Setup uses Windows' USB printing driver and leaves any pre-existing RDC monitor in place. Windows 95 Setup removes both RDC items when it verifies ownership. For manual cleanup, follow the checks in [issue 0087](../issues/0087-w98me-uninstall-leaves-printer-monitor.md), then delete the RDC key, restart Windows, and delete the DLL from SYSTEM. A fix is planned for the next release.
- The limits rdc-winwdm 1.2 lists for Windows 95 and NT 3.1 to 4.0, named above.

## Changes in 0.1.3.0

- The installation instructions now say to run Setup with compatibility mode off. A compatibility mode can change the Windows version Setup uses to decide whether to continue and which drivers to offer. See [Troubleshooting](troubleshooting.md#setup-refused-to-start-or-chose-the-wrong-drivers).
- Thunderbolt/USB4 NVMe on Windows 98 SE/ME needs RDC NVMe driver 3.5 or later; an older driver may fail to start (Code 10) on a machine where the tunnel gives no interrupt.

On 32-bit Windows 2000 and XP, one
uninstall run is enough when Setup asks for a restart to finish the
removal automatically. Restart Windows and removal continues before
logon. When Setup verifies that the restart is needed only for deletion
of both the UAS service and its driver file, it removes the other drivers
in the same run. Other restart gates and remaining cleanup can need a further restart.
The Add/Remove Programs entry's Comments value shows the pending removal or asks you to run
`INSTALL.BAT /uninstall` again if automatic removal could not finish.
See [Uninstall](uninstall.md).

## This release

The internal baseline brings together rdc-usb-core, rdc-usb-windows and rdc-usb-function-drivers.

Package version: 0.1.1.0. The included function-driver files are from rdc-usb-function-drivers 0.1.1.0 (pin ed39bc44) and retain their release DriverVer.

The function drivers include USB Audio (experimental), USB MIDI, USB
printing, USB serial ports, USB gamepads, USB floppy drives, Bulk-Only
storage, USB Attached SCSI (UAS), CDC ACM serial, RNDIS networking, PTP
cameras and Realtek card readers. The webcam driver and viewer are available on supported
x86 systems, and the USB Audio 1.0 test driver is available on Windows
98 SE. Setup shows the options that apply to the system.

When upgrading from 0.1.0.0 to 0.1.1.0, Setup automatically replaces older drivers on Windows 2000 and XP. On Windows 98 SE and ME, automatic replacement covers Bulk-Only storage and the controller drivers. On Windows 98 SE, you may need to stage the UAS driver for a UAS disk using the steps in [issue 0064](../issues/0064-w98se-uas-driver-staging.md).

After upgrading to 0.1.1.0, manually update devices already using the affected function drivers. Setup fixes this image update error in 0.1.2.0. See [issue 0063](../issues/0063-w98me-function-driver-image-update.md).

On Vista through 10, run `INSTALL.BAT /restage` after installing over 0.1.0.0, or uninstall 0.1.0.0 first. Use Device Manager Update Driver from the package folder for the drivers Setup names. On these systems, Setup still updates INF-only selections automatically, and gamepad selections on Vista. From 0.1.2.0 Setup also upgrades the other drivers on Vista through 10 itself; the notes for 0.1.2.0 name the one case that still needs Device Manager.

Source commit: `bcf186819e0f0d60af30f43652afe29c819ab432`. See [the release directory index](../../releases/README.md).

## What this is

The USB host controller drivers of the Retro Driver Consortium for Windows, with their installer and tools: what each file is and on which systems it runs (`README.md`; `architecture.md`).

The download includes the [RDC USB Tree](usb-tree.md) in `tools\rdcutree\`, with 32-bit and 64-bit programs and a readme. Setup installs the program for your version of Windows and offers to start it at login.

## The systems

Windows 98 SE, ME, 2000 SP4, XP SP3, XP x64 SP2 and Server 2003 (x86/x64), and Vista SP2, 7 SP1, 8, 8.1 and 10 below build 22000 (32-bit and 64-bit).

On Windows 8, 8.1 and 10, the RDC USB drivers start unticked on a new install when Windows' own driver runs the xHCI controllers. On an update, the box starts ticked if Setup can read the xHCI controllers, this package's driver runs one, and no other driver runs or has failed on any of them.

With the RDC USB drivers selected, the Thunderbolt and USB4 box starts unticked on a new install.

- On Windows 98 SE and ME it starts ticked if Setup finds a host by its switch ports before Windows lists its router.
- With the RDC USB drivers left out, the box starts ticked on Windows 98 SE through 7 even if no host is found.
- For a new install on Windows 8, 8.1 and 10, it starts ticked when Setup finds a Thunderbolt or USB4 host and otherwise starts unticked.
- Where Intel's Thunderbolt driver runs the controller, the box starts unticked.

On an update with Intel's driver out of use, installed RDC Thunderbolt and USB4 support also makes the box start ticked, even if Setup finds no host. If Secure Boot is on, it suppresses that update default on 32-bit Windows 8, 8.1 and 10.

Windows 95 (retail and OSR2) and Windows NT 3.1, 3.50, 3.51 and 4.0 use rdc-winwdm. The 0.1.9.0 download requires rdc-winwdm 1.5 or later on these systems. See [the install page](install-winwdm.md#limits-inherited-from-rdc-winwdm) for their limits.

Windows 98 first edition is supported for ordinary USB and EHCI through its own NTKERN, with the limits in the [installation guide](install.md#windows-98-first-edition); booting it from a USB system disk is unavailable.

The download is cut with scope `noboot` and carries no `BOOT` folder, installed-system converter or driver disk for Windows NT 3.1 to 4.0. Steps for those apply to builds that carry `BOOT`.

For Windows 2000, XP and Server 2003, the download includes `txtsetup.oem` in `nt-x86` and `nt-x64` for [the F6 floppy](integration.md#the-f6-floppy).

## What this does not carry, beside xHCI98

This package narrows what xHCI98 does in three deliberate ways.

- **No NVMe driver of its own.** The package carries no NVMe driver for a drive behind a Thunderbolt or USB4 connection, and the installer neither bundles nor installs one; xHCI98 bundles Stor98. The driver this project points to is NVMENT, by the author of WINUSB and WINUSB 1.4, at https://github.com/ages2001/NVMENT; nothing of it is bundled, installed or tracked here ([Thunderbolt and USB4 devices](thunderbolt-usb4.md), "NVMe drives behind a tunnel").
- **New setting names, and no import of xHCI98's.** Every setting here has a name of this project's, `RdcUsb` and xHCI98's wording under it, and a value set for xHCI98's drivers is neither read nor carried into this project's. The upgrade from xHCI98 lists every setting whose value differs in its log and on its result page, and keeps all of them for the rollback ([Settings](settings.md); [The upgrade from xHCI98](upgrade.md)).
- **No separate msi4nt.** No msi4nt driver, INF or package is carried in the release or installed. The one thing xHCI98 uses it for, a message-signalled interrupt on Windows 2000 and XP, is this project's own code, inside `rdcuxhci.sys` and the connection manager, as a message-signalled interrupt using MSI4NT (`RdcUsbInterruptMode` `4`; `RdcUsbCmRingInterrupt` `2` for the connection manager); on Vista and later Windows' own message-signalled interrupts are used as xHCI98 uses them ([Settings](settings.md), "Polling and message-signalled interrupts").

## What's new

The list below describes user-visible changes in the internal baseline.

- **The controller's Advanced tab lists each device's bandwidth on Vista and later.** Each device, and each composite device's parent, answers the USB performance block that Vista's and 7's page reads, so the page lists each device with periodic bandwidth in use (interrupt or isochronous pipes open; a bulk-only stick or an idle audio device is not listed), not only "System reserved". The block is read-only: a program that tries to change it is refused. Its security is Windows 7's own (users read, administrators full control), set by both INFs on the Vista and later root hub only. The page on Windows 2000 and XP is unchanged.
- **A device's removal no longer resets the controller when the controller already confirmed the removal.** When the Disable Slot command that ends a device was the one the controller confirmed, the driver gives the device's record back instead of sending Disable Slot a second time; before, the second command could make the driver reset the controller, for example when Windows XP Setup reinstalled the root hub.
- **A setting for the command time-out, `RdcUsbXhciCommandTimeoutMs`.** How long the driver lets the controller take over one command before it aborts it, `5000` ms by default, `1000` to `60000`. Both INFs write it, and it is read at each start of the controller ([Settings](settings.md)).
- **A USB 2.0 (EHCI) controller driver, `rdcuehci.sys`.** On Windows 98 SE, ME, Windows 2000 before Service Pack 4 and 32-bit Windows XP before Service Pack 1, where the system has no USB 2.0 driver of its own or another's, it drives a USB 2.0 controller and everything behind it: high-speed devices, hubs, the devices behind them through a hub's translator, and composite devices. `RdcUsbHubMultiTt` `1` gives a hub that has a translator for each port one ([The USB 2.0 controller driver](ehci.md); [Settings](settings.md), "The USB 2.0 controller driver's settings").
- **Thunderbolt and USB4 support.** The connection manager, `rdcucm.sys`, serves the Thunderbolt 1, 2 and 3 and USB4 host interfaces and the docks, enclosures and devices behind them, with the PCI port filter (`RDCUPFW.VXD` on Windows 98 SE and ME, `RDCUPFW.SYS` on Windows 2000 to the 32-bit 10) and the safe-removal mark service, `rdcumark`, on Windows 2000 to 10 ([Thunderbolt and USB4 devices](thunderbolt-usb4.md); [Settings](settings.md), "The Thunderbolt and USB4 driver's settings").
- **USB4 networking.** Two computers joined by one Thunderbolt or USB4 cable can share a network connection, in Linux's Thunderbolt networking frame format. It is off until the installer's networking choice turns it on; the adapter is `rdcunet.sys`, or `rdcunet6.sys` on Windows 8, 8.1 and 10 ([Thunderbolt and USB4 devices](thunderbolt-usb4.md), "USB4 networking").
- **The installer upgrades an installed xHCI98 in place.** Where xHCI98 is installed, the installer offers to replace it, in two stages with one restart: the window and the console show the upgrade and ask before anything is changed, and the unattended mode and the script installer need `/upgrade` on the command line (without it they stop, as before, and change nothing). The installer stages this package, keeps every value of the settings xHCI98's drivers had, moves each controller to this project's driver by an install on that device, takes out xHCI98's Tree entry at login, installs `RDC USB Tree` and asks for a restart. At the first start after it, before anyone logs on, the installer checks the moved devices and then removes xHCI98's remains; if the check fails it puts xHCI98 back from what it kept, and the outcome is shown at the next logon. Where the package holds the connection manager, xHCI98's connection manager, PCI port filter and mark service are replaced by this project's. xHCI98's own uninstall stays the way back on a system the upgrade has not touched.
- **USB Audio (EXPERIMENTAL).** Windows 0.1.1.0 offers `rdcuaud.sys` in the Class group when the function-drivers pin supplies it. It starts unticked. Select all and `/allclass` include it when eligible.
- **Offered USB drivers in `USBDRV\`.** The INF-only class packages bind Windows' own drivers to USB floppy drives, USB printers and PTP cameras on ME, CDC-ACM serial devices and RNDIS network devices on XP to 7. For the individual folders, see [The class INFs](integration.md#the-class-infs).
- **USB storage on Windows 98 SE and ME.** The installer stages the storage front end `rdcumsc.sys` where NUSB is cleanly absent or its only storage binding is this project's own. The package carries the UAS files only when the installer build carries the UAS part (`INST_CARRIES_UAS`, task 11.30).
- **UAS or Bulk-Only, chosen for each drive.** This project's USB 3 controller driver, `rdcuxhci.sys`, chooses the transport for each drive; `RdcUsbForceBulkOnly` forces Bulk-Only on a drive that offers both ([USB storage](storage.md), "UAS drives").
- **NVMENT on Windows 98 SE and ME.** On Windows 98 SE and ME, NVMENT ships its speed layer as NVMENTVS.VXD and installs it through its own nvment9x.inf.
- **The driver's log as one export, for a diagnostic program.** Both controller drivers, `rdcuxhci.sys` and `rdcuehci.sys`, answer one request on each controller's device, `IOCTL_RDCU_LOGX`, with the log of that controller in one self-describing image: for `rdcuxhci.sys` the controller's identity, its log's state, its counters and its log ring; for `rdcuehci.sys` the driver's log lines and the controller's identity. A program may ask for the newest lines, for all that are held, or for those after an earlier answer. The USB Tree reads it: a "Driver log" item under each controller either driver runs, the USB 2.0 driver's whatever the controller's type, in the window and in the report.
- **One logging level for every driver.** `rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` read their level on one scale: `0` off, `1` normal, the default (the log, the counters and, for `rdcuxhci.sys`, the port status changes and the snapshot's port registers), `2` diagnostic (adds memory addresses, for a maintainer's report); a value above `2` is read as `2`. `rdcuehci.sys` reads `RdcUsbLogVerbosity`, as `rdcuxhci.sys` does, the machine-wide key first, in place of `RdcUsbDebugLevel`. The USB Tree's Logging level window has a row for each of the three. A physical hardware address, a BAR or a chipset base, is logged at level `1`; level `2` adds the kernel memory addresses.
- **The Publisher shown in Add/Remove Programs is Retro Driver Consortium.**
- **The copyright line of this project's files.** The version information of the drivers and programs, and the notices in the files, read "Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng."; a line that credits the author of xHCI98 or of msi4nt stays as it came.

## The downloads

Release 1 download names use `<name>-<version>.zip`.

- `rdc-usb-windows-0.1.1.0.zip` contains the controller drivers and tools, with the basic, class and manufacturers' drivers from rdc-usb-function-drivers.
- `rdc-usb-windows-0.1.1.0-external.zip` is optional and includes the base download's files plus `EXTDRV\` with drivers from other makers. When `EXTDRV\` is present, Setup shows the External drivers page with the choices unticked.

Extract either download into its own folder. Both have `readme.txt`, `LICENSE`, `LICENSE-docs.md` and `SHA256.TXT` at the root.

The controller and basic drivers are in `95\`, `nt3-4\`, `98-me\`, `nt-x86\` or `nt-x64\`, with the basic drivers and the UAS driver beside `rdcuxhci.inf` (UAS in `98-me\`, `nt-x86\` and `nt-x64\`) and the connection manager under `cm\`. `INTEGRATE.TXT` at the root says which folder is for which Windows. Setup installs a basic driver by default when Windows has no driver for that function.

Both downloads have the offered class and manufacturers' drivers in `USBDRV\<kind>\<family>\`. Each folder is a complete Have Disk set. UAS is carried beside the controller drivers, not under `USBDRV\`; `USBDRV\uas\<family>\` is only the install folder's Have Disk copy. Its box starts ticked on applicable systems when you choose the USB 3 (xHCI) driver on the earlier page. Otherwise it starts unticked, and Setup greys it out when the build omits UAS. The other offered drivers start unticked. The webcam driver and its viewer, when included, are under `USBDRV\video\`. The manual USB audio test set is under `USBDRV\test\uac1\98-me\`.

## Before you install

- The requirements: the controller (an xHCI controller, PCI class `0C0330`, its register window below 4 GB), the systems above, and the service packs.
- The release 1 x64 drivers and catalogs are test-signed. On 64-bit Windows Vista to 10, enable Test Mode and trust `nt-x64/rdcutest.cer` (thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`). The rdc-usb-function-drivers project signs the pinned x64 UAS, gamepad, MIDI and audio drivers. Trust `USBDRV\rdc-usb-function-drivers.cer` (thumbprint `C5F1C722B3E28529F6AD3494106112E72E316CF9`). Setup verifies and adds it to the machine Root and TrustedPublisher stores when an applicable offer is selected. See [the test-signature instructions](integration.md#64-bit-windows-vista-to-10-the-test-signature).
- An installed xHCI98 is upgraded in place, in two stages with one restart: the window and the console show the upgrade and ask before anything is changed, and the unattended mode and the script installer need `/upgrade` to go on. The upgrade proceeds without checking which controller serves the Windows disk ([The upgrade from xHCI98](upgrade.md)).

## Installing

- With the installer, and its unattended mode; with the script installer. On Windows 98 SE and ME, Setup supplies the install folder to the hardware wizard for staged RDC files. Windows still uses its own setup source for system files.
- In Device Manager, choose **Have Disk** and browse to the INF in the matching family folder for a controller or basic driver. For an offered driver, browse to its INF under `USBDRV\<kind>\<family>\`. See [Installing by hand](install.md#installing-by-hand).
- Use slipstreaming to add the applicable controller, EHCI, class and UAS drivers to release 1 install media.
- For the [F6 floppy for Windows 2000, XP and Server 2003](integration.md#the-f6-floppy), the 0.1.9.0 ZIP contains `txtsetup.oem` and the USB 3 controller driver files in `nt-x86` and `nt-x64`. The release page offers ready 32-bit and 64-bit floppy images beside the ZIP. The floppy also serves the Recovery Console started from the Windows CD.
- Integration into install media. [Integration guide](integration.md).
- Updating, upgrading from xHCI98, and uninstalling.
- The install log, and where it is written: [The install log](install-log.md).

## Using it

- What Device Manager shows: the names on [Controller names](controller-names.md).
- The controller's Advanced tab and the hubs' Power tab.
- The USB Tree. The only command-line eject form is `/eject "id=<instance id>"`.
- USB storage: UAS and Bulk-Only.
- The Intel 7-, 8- and 9-series port switchover ([Settings](settings.md), "The Intel 7/8/9-series port switchover").
- When a device or the controller keeps failing.

## Thunderbolt 3 and USB4

The connection manager, `rdcucm.sys`, with the PCI port filter (`RDCUPFW.VXD` on 98 SE and ME, `RDCUPFW.SYS` on 2000 to the 32-bit 10), is in each system folder's `cm\`; USB4 networking, `rdcunet.sys`, and `rdcunet6.sys` on 8, 8.1 and 10, is in each system folder's `cm\tbnet\`. Their settings: [Settings](settings.md), "The Thunderbolt and USB4 driver's settings", the two sections on the PCI port filter, and "USB4 networking".

## Settings

Every setting, where it is, its range and default: [Settings](settings.md).

## Reporting a problem

When reporting a problem, include the USB Tree's report and snapshot and the driver's log. `RdcUsbLogVerbosity` sets the log level. Check what the report contains before sharing it.

## Known limitations

Each item is carried from xHCI98 3.6.0.0's list where the same code or the same behaviour of Windows or of the hardware lies behind it. Items that rest on what this project does not carry (NUSB's storage files, Stor98, xHCI98's driver packs) are left out. xHCI98's issues and their bearing here are in `docs/issues/` (0003 to 0011); the issues found here are in the same folder, and its index lists them.

### Windows 98 SE and ME

- A USB disk left plugged in when the computer starts can hold Windows at startup for minutes, or stop it: plug USB disks in after Windows has started.
- Rarely, a start stops with a fatal exception 0E at a `KERNEL32` address in a ring 3 segment before the desktop, and the next start works. It was reported on Windows ME and Windows 98 SE with the USB 2.0 driver `rdcuehci.sys` loaded. Whether the driver causes it is not established (issue 0021).
- The USB Tree does not restart a controller while a USB storage device is on it, while Windows has a drive the tool cannot place (a drive in MS-DOS compatibility mode), while a network adapter on it may carry a network drive in use, or after the controller has stopped after repeated failures.
- Do not run DebugView on Windows 98 on a real machine (`RdcUsbLogDebugView`; issue 0003).
- In 0.1.1.0, selecting many kinds of Windows 98 SE and ME function drivers can exhaust the space in `DevicePath`. When the wizard asks for a driver, use the per-kind folder Setup names, such as `C:\RDCUSB\USBDRV\video\98-me`. Fixed in 0.1.2.0 (issue 0062).
- On Windows 98 SE and ME in 0.1.2.0, Setup uses one local folder for selected function-driver offers. When both entries fit in `DevicePath`, the shared `USBDRV\98-ME` folder goes first and the install root follows. When only one entry fits, Setup keeps the install root and tells you where to browse for the function drivers. The extracted download keeps its per-kind Have Disk folders.
- In 0.1.1.0 on Windows 98 SE and ME, selecting an affected function driver can make Setup report "installed image update failed" and exit with code 2. Setup still copies the driver files. You can ignore exit code 2 for this error. After an upgrade, use Device Manager > Update Driver and point it at `C:\RDCUSB\USBDRV\<kind>\98-me` (use `C:\RDCUSB\USBDRV\test\uac1\98-me` for experimental UAC1). For a device with no driver, plug it in and point the hardware wizard at the same folder when prompted. Then restart Windows. Use the same subfolder under the install folder chosen in Setup if it differs. You can also leave the affected rows unticked. Fixed in 0.1.2.0 (issue 0063).
- On Windows 98 SE and ME, an upgrade with a locked Bulk-Only storage driver could end with exit code 2. Setup 0.1.2.0 queues the replacement for the next Windows start. See [issue 0066](../issues/0066-w98me-locked-storage-upgrade.md).
- **UAS speed.** UAS throughput remains a known limit in 0.1.4.0 and the next release's work: reported Windows 98 SE throughput was about 80 to 90 MB/s with RDC USB and about 200 MB/s with xHCI98 on the same laptop and drive ([issue 0079](../issues/0079-w98me-uas-throughput.md)).
- **UAS disk without a drive letter on Windows 98 SE or ME.** Connect the dock and USB drives before running Setup. Setup 0.1.2.0 reports disconnected USB bindings and offers to clear verified stale bindings. It logs the storage transport and driver. The automatic IOS disk and drive-letter check after restart and logon is deferred. If the drive has no letter, keep the dock and drive connected. Check `CompatibleIDs` under `HKLM\Enum\USB` and the current driver in Device Manager. `Prot_62` identifies UAS. For `Prot_50`, use a Bulk-Only driver.
  1. For a UAS device, choose Update Driver in Device Manager and select `rdcuas.inf` from `USBDRV\98-ME` under the install folder. Restart Windows.
  2. For the `RDCUUAS\IosDisk` child, use the hardware wizard or Update Driver with `rdcuasio.inf` from the same folder. Restart again.
  3. If the disk still has no letter, check that it has an MBR and a FAT16 or FAT32 partition.

  If the local INFs are missing, use the `98-me\` folder of the extracted download. Keep the device that holds the Windows drive. See [issue 0064](../issues/0064-w98se-uas-driver-staging.md).

### Windows 98 SE

- On Windows 98 SE and ME, installing the webcam driver from 0.1.1.0 can make the hardware wizard ask for Windows files it does not find on the Windows CD: `vfwwdm.drv` (reported on 98 SE) and `kstvtune.ax`, `ksxbar.ax` and `kswdmcap.ax`. 0.1.2.0 fixes this in `rdcuvdu.inf`. For 0.1.1.0, extract the file from the CD with `EXTRACT /L C:\TEMP D:\WIN98\DRIVER16.CAB vfwwdm.drv` (on ME, `D:\WIN9X\DRIVER6.CAB`) and point the wizard at `C:\TEMP`. If it also asks for `kstvtune.ax`, `ksxbar.ax` or `kswdmcap.ax`, they are in `DRIVER11.CAB` (ME: `DRIVER5.CAB`). See [issue 0065](../issues/0065-w98se-webcam-asks-for-vfwwdm-drv.md).

- On Windows 98 SE, Action > Safely Remove was reported greyed out in the USB Tree window for a UAS disk (release 0.1.1.0). In 0.1.2.0 the window offers Safely Remove when you select the disk or its USB device: it was greyed out when a node under the device was selected, and on Windows 98 SE and Me Bulk-Only and UAS disks were not counted as disks; both are fixed in the code.

  `RDCUTR32 /eject "id=<instance id>"` is an alternative from a command prompt; it asks for confirmation and now also takes the id of a child node.
- On Windows 98 SE with a USB 2.0 (EHCI) controller, the first write to a USB stick right after it mounts can fail. After the copy appears to succeed, Windows can report a "Disk Write Error" saying data or files may be lost. The written file can be corrupt. On USB 3.0 (xHCI), a "Permission denied" error without data loss was reported. This issue also affects 0.1.0.0. After plugging in a stick on Windows 98 SE, wait a few seconds before writing and check important copies. The suspected cause is a timing problem between mounting and the first write in the Windows 98/Me storage drivers. The cause is under investigation and a fix is planned for the next release.
- The first USB audio device plugged in after a start can freeze Windows, whatever its driver, as under Windows' own USB stack: plug it in before switching on and leave it plugged in.
- With Windows' own `usbaudio.sys`, a USB audio device whose streaming endpoint is synchronous can stop Windows with a fatal exception 00 in `USBAUDIO(01) + 00002ED4` as its first sound plays; attaching the device before the start does not avoid this, and Windows' own USB stack stops sooner, so the fault is not this driver's. This driver has no workaround for the fault. [Issue 0019](../issues/0019-w98se-usbaudio-divide-after-first-iso-urb.md) records that usb-wdm-free's `uac1wdm.sys`, installed in place of `usbaudio.sys`, plays through this driver.
- With Windows' own `usbaudio.sys` and such an audio device attached, a USB keyboard may stop answering after the controller is disabled and enabled again ([issue 0032](../issues/0032-w98se-usb-keyboard-dead-after-controller-reenable.md)).
- Stop playback and recording before unplugging a USB audio device; with two USB audio devices connected, close the recording program before unplugging or disabling the one it records from.
- A device that holds a shared IRQ with no working driver makes Windows crawl or freeze once this driver uses that IRQ: give the device a driver or remove it, or set `RdcUsbInterruptMode` `2` (polling).
- Finish the Add New Hardware wizard before unplugging the device it is for.
- Unplugging a USB disk while Windows is writing to it can, after its "Disk Write Error" message, leave Windows 98 SE or Windows Me not responding or restarting, and a disk plugged in again may not be asked for: finish copies before unplugging a disk. The cause is not established (issue 0002).
- Remove USB disks that were attached at start before Stand by.
- A keyboard's media keys other than volume and mute need the keyboard maker's software.
- With `RdcUsbDmaStaging` `1`, the computer can stop responding for minutes at the end of long copies.
- `rdcuehci.sys` can stay unstarted on an EHCI controller; the cause is not established (issue 0036).
- The upgrade from xHCI98 can finish with its journal left "rolling back" and a failed rollback, while the controller is using `rdcuxhci.sys` and USB devices work (issue 0037).

### Windows ME

- Plugging and unplugging a USB mouse or other HID device rapidly, over and over, can stop the machine, as under ME's own USB stack.
- Do not unplug a device while Windows is installing it.
- Finish copies to a USB disk before standby or hibernation.
- Shut Down can hang with a USB disk not opened since the start, or after the controller was disabled and enabled in the same session.
- Shut Down can stop at a black text screen, with or without the USB Tree having changed a logging level before it; switch the computer off at its button (issue 0031; the cause is not established).
- Windows ME can veto standby while this package's EHCI driver is loaded. The veto's cause is unknown. It is not attributed to the EHCI driver. See [issue 0025](../issues/0025-me-fault-at-shut-down-after-refused-standby.md) for the related shutdown fault.
- A standby that Windows ME refuses can end, at the shut down after it, with a fatal exception 0E in VMM; the fault can occur with either image of `rdcuehci.sys` or with none of this project's drivers loaded (issue 0025).
- With the USB 2.0 driver `rdcuehci.sys`, a read from a USB disk can wait and not end, and disabling the controller in Device Manager with a USB disk mounted can stop Windows. The cause is narrowed: the disk's last request completed at the controller, and Windows ME did not run the driver's worker thread again to collect it; why ME does not is not established (issues 0016 and 0020).
- A UAS drive plugged in before any ordinary USB stick shows Code 2: plug in an ordinary stick once, then plug the UAS drive in again.
- With `RdcUsbDmaStaging` `1`, a device that was starting on a controller that stops answering at start stays at Code 10 until Windows is restarted.
- When a device keeps failing and the controller is reset several times in a row, Windows can stop responding at its "Unsafe Removal of Device" message.

### Windows 2000, XP and later

- 2000, XP and XP x64: a USB 3 controller the BIOS gives no interrupt (some HP laptops with the Intel 7 Series controller) is offered the chipset's line or polled (`RdcUsbIntelNoRouteIrq`); Windows 2000 with an ACPI computer type can still stop at start there (STOP 0x000000A5).
- The default choice on the [32-bit F6 floppy](integration.md#the-f6-floppy) for Windows 2000, XP and Server 2003 needs four files from the Windows CD being installed. The 64-bit F6 floppy needs none of those files.
- With the F6 floppy, Windows XP Setup may need a PS/2 keyboard. On some ACPI computers the graphical part of Windows 2000 Setup from the F6 floppy may restart repeatedly.
- On an Intel 7 Series controller, a UAS drive under Windows' own UAS driver can disconnect and reconnect when a monitoring program queries it (`RdcUsbForceBulkOnly`).
- On 32-bit NT, Setup asks for a restart when a driver it installs is waiting for the boot helper to load, or when Setup replaces or queues the helper image. Setup keeps that request if you run it again before restarting. On 32-bit 2000 and XP, the finer timer (`RdcUsbPollFineTimer`) becomes available once the helper loads.
- 64-bit Windows Vista to 10 require the bundled certificate to be trusted and Test Mode enabled for the release 1 drivers. Secure Boot must be off on Windows 8, 8.1 and 10. XP x64 and Server 2003 x64 can load them without Test Mode, though Windows may prompt during installation. See [the test-signature instructions](integration.md#64-bit-windows-vista-to-10-the-test-signature).
- Windows 2000 and XP: the controller's Advanced tab is unchanged and does not list each device's bandwidth; that list is for Vista and later.
- Windows 7: after the controller is restarted without restarting Windows, a USB disk already plugged in may not get its drive letter back; unplug it and plug it in again.
- 8.1 and 10: after the controller is removed in Device Manager (or by a remove and rescan), Windows' own USB 3 driver takes the controller again at the next rescan or start; run the installer again with the USB drivers ticked (`/xhci` on its command line) to put this project's driver back (issue 0030). If Windows' driver starts successfully, attached devices continue to use it.
- 2000 to 8.1: a USB Audio 2.0 device that Windows already installed with its own USB Audio 1.0 driver keeps that driver.
- Unplugging a USB Audio 2.0 device while it plays or records can leave the program using it waiting and the device's removal unfinished on Windows 2000, also with Windows' own USB 2.0 stack. On Windows XP, a stop 0x8E may follow an unplug during playback or recording. Its cause is unknown. These symptoms concern devices using usb-wdm-free's `uac2wdm.sys`, which this package does not carry ([issue 0026](../issues/0026-audio-unplug-while-streaming-2000-xp.md)).

### Every system

- A device the controller faults on is unplugged and plugged in again by the driver: a file copy to a drive fails part way, and a drive should be checked as after any surprise removal; after three on one port the device stays gone until it is unplugged.
- If every device on one USB controller disappears, open the USB Tree: it shows the controller as stopped after repeated failures and, where the driver recorded it, the port and device involved. Unplug that device and leave it unplugged for a few seconds. The driver may try the controller again by itself; it does not when automatic retries are off (`RdcUsbFailedRetrySec` `0`), and unplugging a device behind a hub does not bring an attempt sooner. Otherwise restart the controller from the USB Tree (on 98 SE and ME it does not restart a controller that has stopped after repeated failures) or in Device Manager (disable and enable it), or restart Windows. A controller shown as closed off is never tried again and should not be restarted: save your work and restart Windows. Programs that were using a device may need to open it again. On Windows ME, a device that does not come back may need to be unplugged and plugged in again.
- After the driver closes off a controller it could not prove stopped, do not disable the controller (that hangs), and save your work: Windows may not be able to shut down or restart afterwards, so if it does not finish, switch the computer off at the power button. This is only where the controller stopped answering altogether, or a recovery could not stop it, and the driver could not prove it had stopped writing to memory: a later stop of the controller (disabling it, or updating or removing its driver) waits for ever on what the driver kept. `RdcUsbDmaStaging` `1` lets such a stop finish, and is `0` by default ([Settings](settings.md)).
- After a resume that starts the controller afresh, some devices are still found again: a hub and everything behind it, a Bulk-Only drive (but for the one `RdcUsbResumeKeepBot` keeps), a drive with no serial number or one that could not finish its requests before the sleep, a drive whose medium cannot be checked after the wake, a device with an audio or video stream open, and a device selective suspend held. A file open on such a drive across the sleep is lost, and cached writes with it.
- Intel 7-, 8- and 9-series with the port switchover on: a device on a shared connector is disconnected and found again when the controller starts or stops. Do not have a drive busy there at that moment.
- Intel 7 Series (`8086:1E31`): too many periodic devices at once (audio, mice, keyboards, hubs) may lose data instead of being refused: the controller accepts schedules it cannot serve, and this driver relies on the controller's own admission.
- A device with more than one configuration is split by its first one where the split rules allow it, so a manufacturer's driver that takes the whole device no longer binds.
- Selective suspend is off unless turned on (`RdcUsbSelectiveSuspend`), and hubs, the root hub and the controller are never suspended.
- A SuperSpeed device declaring more than 510 mA reads 510 mA on the Power tab.

### Thunderbolt and USB4

- Standby and hibernation with a Thunderbolt or USB4 drive attached are supported on Windows 2000 and later where the drive was connected when Windows started or the computer's firmware sets up its USB4 ports again at the wake. On Windows 98 SE and ME, stop and unplug the drive first; a drive that was connected when Windows started cannot be stopped, so shut down instead. On Windows 98 SE, a drive on a dock, or in an enclosure with its own PCIe switch, that stays plugged in during standby is kept; otherwise (a daisy chain, for example) it disconnects when the computer wakes and comes back a few seconds later. Before standby, close all files on the drive: data written to a file left open is lost, and a drive that disconnects with a file open may not come back until Windows is restarted. On a computer whose firmware does not restore the Thunderbolt or USB4 connection at resume, stop the drive before standby or hibernation.
- On Windows 7 to 10, standby or hibernation disconnects a Thunderbolt or USB4 drive that was plugged in after Windows started, as if it had been unplugged, on a computer whose firmware does not set up its USB4 ports again at the wake; any file being written to it is lost. Stop the drive before sleeping, and after the wake unplug it and plug it in again.
- Windows ME (and rarely 98 SE): with a Thunderbolt dock or chain attached at power-on, the first start after the install can stop with a fatal exception 0E.
- Approval is automatic by default (`RdcUsbCmApprove`), and a tunnelled device can reach all of memory: set it to `0` where the port is within reach of people you do not trust.
- Stop a dock before unplugging it when a keyboard, mouse, tablet, network adapter or similar device is on the dock's own USB controller (on 98 SE and ME, and on 2000 to 7 under a firmware connection manager), in the USB Tree: Windows' own Safely Remove Hardware may not list such a dock. Otherwise Windows may never finish removing the dock: it is not found again when plugged back, and Windows does not shut down; on Vista and 7, plugging it in again can stop the computer responding.
- 2000 to 7: ejecting a dock, or an enclosure with its own PCIe switch, stops it safely, but its connection stays up until you physically disconnect it, where the host does not say which port leads to it, or where ACPI's bus filter stays on the ejected bridge. Unplug it.
- 98 SE and ME: close every file on a Thunderbolt or USB4 drive, and every window showing it, before you unplug it, or use Safely Remove first, which refuses while a file is open. Closing a program that still had a file open on an unplugged drive can, rarely, make Windows 98 SE's own mouse driver (`VMOUSE.VXD`) stop every timed wait in Windows: the drive does not come back, no further plug is seen, and on 98 SE the desktop can freeze. Only a restart recovers.
- 98 SE and ME: a device plugged in after the start needs an interrupt from the BIOS. If it stays at Code 29, attach it at power-on with pre-boot support on. A USB controller run by `rdcuxhci.sys` and a dock's second and further USB controllers start without one, polled (`RdcUsbCmNoIrqStart`, on by default). While a hardware wizard is left open, the Thunderbolt driver's other work on the tunnel ports (plug, removal) waits too.
- 98 SE and ME: a Thunderbolt or USB4 drive that was already connected when Windows started cannot be stopped from the USB Tree: the stop is refused. Shut down Windows before you unplug it. A drive plugged in after Windows started is stopped as usual.
- 98 SE and ME: after Safely Remove of a device with its own PCIe switch, unplug it before using it again. Scan for hardware changes without an unplug leaves the drive at Code 29 until it is unplugged and plugged in again, or Windows restarts. With the USB4 connection manager a removal leaves the tunnel up until the unplug, so a Refresh can find the device again.
- 98 SE and ME: once the controller has started, `rdcucm.sys` stays loaded until Windows restarts: a disable, update or removal takes full effect at the next start.
- Windows 98 SE: answer No to the restart when an enclosure is first plugged in. Windows asks to restart after it installs each of the enclosure's PCI bridges; if you answered Yes, Windows may skip the enclosure's bridge from then on and the drive does not appear. To undo it, run `asd` from Start, Run, tick "Enumerating a device => PCI standard PCI-to-PCI bridge", click OK and restart Windows.
- Windows 2000: the first time a Thunderbolt dock is plugged in, Windows asks to restart for each of its PCI bridges; until the restart some of the dock's devices do not start. The first install of the PCI port filter also takes the Thunderbolt switch's other devices away until the restart (its upstream port shows Code 12 meanwhile): do the restart the installer asks for before using the controller.
- 2000, XP and XP x64: the first plug of a dock or an enclosure with a switch can stop and start its devices once, a few seconds after the plug, when the safe-removal mark service restarts it after its Found New Hardware windows are answered. If a drive behind it is already in use, the restart is refused: unplug it safely and plug it in again. A device added later behind a port that has no I/O range (a network adapter behind a chained dock) is placed after the dock is unplugged and plugged in again.
- 2000 to 7: a device tunnelled before the driver started (by the BIOS's pre-boot support), or connected while the package was installed, is offered for safe removal only after a restart or a re-plug; the USB Tree stops it before that, as an administrator.
- A USB4 host that stops answering stays stopped until the controller is disabled and enabled, or Windows restarts: if the platform powers it off or resets it without telling Windows, the driver reports every device behind it gone and leaves it alone. Under a firmware connection manager it resumes when the controller answers again.
- A tunnel dropped under a transfer to a USB controller behind it, run by `rdcuxhci.sys` with `RdcUsbDmaStaging` at its default `0`, leaves the programs' requests to that controller's devices waiting and Windows not finishing its shutdown: switch the computer off at its power button. `RdcUsbDmaStaging` `1` fails those transfers back instead ([Settings](settings.md)).
- A dual-mode NVMe enclosure (Thunderbolt or USB4, and USB) may come up as a USB (UAS) disk instead. Unplug it and plug it in again to get the Thunderbolt or USB4 connection.
- 32-bit Windows 10 before version 2004, on a board that leaves the USB4 ports' memory windows above 4 GB (some do even with "Above 4G Decoding" off): the PCI port filter is not offered there, and the devices behind such ports cannot be used.
- 32-bit Windows 8 and 8.1: a PCI root bus that names the PCI port filter with its file gone stops Windows at the start. The installer takes the filter off every root bus before it removes the file; if the file was deleted or damaged by other means, System Restore may recover such a start on 8.

## Windows 2000 SP4 standby

- Windows 2000 SP4 standby (S3 suspend and resume) with this package's drivers was left unread for release 1. See the [standby test record](../testing/power-standby-2000.md).

## Licensing

The licences of the files the release carries (`README.md`, "Licence"; `LICENSE`; `LICENSE-docs.md`).
