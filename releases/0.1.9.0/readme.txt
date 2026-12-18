==============================================================================
                         RDC USB for Windows  0.1.9.0
 USB host controller drivers for Windows 95 to 10, plus Thunderbolt 3 and USB4
==============================================================================

Released 2026-12-18.

This package is for people running older Windows on a PC with USB 3.x
ports, or adding Thunderbolt 3 and USB4 support. It contains the Retro
Driver Consortium's USB host controller drivers, installer and tools.

  - Windows 95 (retail and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0,
    on rdc-winwdm, which you install first.
  - Windows 98 first edition, Windows 98 SE and Windows ME.
  - Windows 2000 SP4, XP SP3, XP x64 SP2 and Server 2003 (x86 and x64).
  - Windows Vista SP2 and 7 SP1 (32-bit and 64-bit).
  - Windows 8, 8.1 and 10 below build 22000 (32-bit and 64-bit).
  - Windows Server 2016, 2019 and 2022 use the Windows 10 drivers.

On Windows 8, 8.1 and 10, the RDC USB drivers start unticked on a new install
when Windows' own driver runs the xHCI controllers. On an update, the box
starts ticked if Setup can read the xHCI controllers, this package's driver
runs one, and no other driver runs or has failed on any of them.

On a fresh install, the Thunderbolt and USB4 box starts unticked if Intel's
driver runs the controller. Otherwise, where the option is available:

  - With the RDC USB drivers selected, it starts unticked except on Windows
    98 SE and ME, when Setup finds the host by its switch ports before Windows
    lists its router.
  - With the RDC USB drivers left out, it starts ticked if Setup finds a
    Thunderbolt or USB4 controller or a known switch or tunnel port. The
    /thunderbolt option also selects it, as does /cmonly on Windows 98
    first edition through 7.

On an update with Intel's driver out of use, installed RDC Thunderbolt and
USB4 support also makes the box start ticked, even if Setup finds no host.
The box also starts ticked when Setup finds a qualifying Thunderbolt or USB4
host interface, tunnel port or host xHCI controller already using the xHCI98
or RDC driver. If
Secure Boot is on, it suppresses that update default on 32-bit Windows 8, 8.1
and 10.
Setup refuses Windows 11 before making any changes.

Windows 3.x is outside this release. Booting Windows from a USB disk is not
in this release; it comes in a later release.

Use Windows' own USB 3 driver on Windows 8, 8.1 and 10. This package
supports Thunderbolt and USB4 on those systems.

On Windows XP, when the driver signing policy is Warn, staging USB Audio
(rdcuaud.inf) during Setup brings up Windows' standard unsigned-driver
prompt. An unattended install waits at the prompt until you click
"Continue Anyway".

This file is the short guide and this release's notes: section 1 lists what
is new in 0.1.9.0 and its known issues, and sections 2 to 5 hold the
instructions. Notes of the earlier releases are not part of this download.

      https://github.com/Retro-Driver-Consortium/rdc-usb-windows


THIS DOWNLOAD
------------------------------------------------------------------------------

  rdc-usb-windows-0.1.9.0.zip
      The single download with the controller drivers, Setup and tools.
      It also carries drivers from rdc-usb-function-drivers under
      USBDRV\ (audio, cdc, floppy, gamepad, midi, network, printer, ptp,
      serial, storage, test and video) and their shared certificate,
      USBDRV\rdc-usb-function-drivers.cer. The UAS driver is beside the
      controller drivers, in 98-me\, nt-x86\ and nt-x64\. On Windows 95
      and NT 3.1 to 4.0, the storage driver also serves UAS and is in 95\
      or nt3-4\, respectively.
      INTEGRATE.TXT, at the top, says which folder to use for which
      Windows when you add the drivers to a Windows setup.
      SETTINGS.TXT, at the top, lists every registry setting the drivers
      read, where it is, its range and default, and what it does.

  rdc-usb-f6-2kxp-x86-0.1.9.0.img, rdc-usb-f6-2kxp-x86-0.1.9.0.img.sha256
      A 1.44 MB F6 floppy image for text-mode Setup of Windows 2000 and
      32-bit XP and Server 2003, made from nt-x86\, and its SHA-256.
      Copy USBD.SY_, HIDCLASS.SY_, HIDPARSE.SY_ and USBSTOR.SY_ from the
      I386 folder of the Windows CD being installed to the floppy's root
      after writing it.

  rdc-usb-f6-2kxp-x64-0.1.9.0.img, rdc-usb-f6-2kxp-x64-0.1.9.0.img.sha256
      The same for XP x64 and Server 2003 x64, made from nt-x64\.
      INTEGRATE.TXT, "TEXT-MODE SETUP (F6)", has the steps.

CONTENTS OF THIS FILE
------------------------------------------------------------------------------

  1. What is new in 0.1.9.0
  2. Install
  3. Uninstall
  4. Integrate
  5. Reporting a problem
  6. What is in this directory


==============================================================================
 1. WHAT IS NEW IN 0.1.9.0
==============================================================================

Changes since 0.1.8.0:

  - Text-mode Setup (F6) of Windows 2000, XP and Server 2003: nt-x86\
    and nt-x64\ hold txtsetup.oem, and two ready floppy images,
    rdc-usb-f6-2kxp-x86-0.1.9.0.img and rdc-usb-f6-2kxp-x64-0.1.9.0.img,
    are published beside this download with their .sha256 files. On the
    32-bit image, add four files of your Windows CD; INTEGRATE.TXT,
    "TEXT-MODE SETUP (F6)", has the steps. Installing Windows onto a USB
    disk is not in this release.
  - Windows 95: USB4 and Thunderbolt networking does not work yet and
    is not supported in this release. RDCUPFW.VXD leaves the
    controller's IRQ as the BIOS gave it and publishes the network
    adapter's mailbox address at startup. The adapter's INF no longer
    asks OSR2 for the "RDC USB Driver Disk".
  - AMD chipsets and processors whose USB 3 controller reports more than
    four port groups, such as AMD X570: the driver no longer refuses the
    controller at its start with Code 10 (issue 0105).
  - Windows 98 first edition: USB4 and Thunderbolt networking now works.
  - USB 3 controller driver: in automatic mode, when Windows grants an
    interrupt line that cannot be connected, the driver polls the controller
    on every Windows, where it failed to start before except on 2000 and XP.
    RdcUsbInterruptMode=1 makes the start fail instead.
  - USB 3 controller driver, Bus Master Enable: on Windows 95, 98 SE, Me
    and NT 3.1 to 4.0, a controller that the firmware left without Bus
    Master Enable now starts. If a PCI bridge above it has Bus Master
    Enable off, the driver turns it on, except on NT 3.1 to 4.0 with more
    than one processor.
  - Windows 95, 98 SE and Me: a controller whose registers lie above 4 GB is
    refused before the driver touches it, and, for a USB 3 controller, USB
    Tree says to turn off Above 4G Decoding in the firmware setup.
  - USB 2.0 and 1.1 controller driver (rdcuehci.sys): a controller whose
    initialisation fails is now shown with a problem code in Device Manager.
    It was shown as working before.
  - USB 1.1 controllers on Windows 95 and NT 3.1 to 4.0 use their interrupt
    line by default where Windows grants one, as USB 2.0 controllers
    already did.
  - USB 1.1 controllers (OHCI): a transfer slot of an audio or video stream
    could be reused too early. This is fixed.
  - USB Tree: when the initialisation of a USB 3 controller fails, the
    start-failure record also holds the controller registers read at that
    point.
  - Setup, Windows 98 SE and Me: an update also replaces the previous
    release's INF of serial, MIDI and gamepad devices (issue 0100).
  - Setup, Windows 2000 and XP: an update moves a device that was bound by
    hand to the previous release's package onto the new one. On Windows XP,
    Setup could end with exit 4 before (issue 0102).
  - Setup, Windows 2000: uninstalling could leave the LEGACY_RDCUFIN
    registry key. This is fixed (issue 0101).
  - Setup: the Components page says more clearly what the USB 3 box does
    when another USB 3 driver is installed.
  - SETTINGS.TXT, at the top of the download, lists every registry setting
    the drivers read. otherpkgs.txt is no longer in the download.
  - The drivers build against rdc-usb-core 0.1.7.0.
  - Windows 98 SE and Me, USB storage: a disk under load could stop after a
    cache flush with "Error Reading Disk". The cause is fixed in
    rdc-usb-function-drivers 0.1.9.0 (issue 0103). A file-system read that
    Windows 98 runs inside one of the driver's own transfers could still
    wait about 20 seconds.
  - Windows NT 3.1, USB storage: a disk that is unplugged and plugged in
    again now keeps its drive letter. It got none before.

Known issues, new or carried from 0.1.8.0:

  - Windows 95, 98 SE and Me: if the computer goes to sleep before the USB 2
    controller's take-over has run, the take-over is cancelled. After wake,
    disable and enable the controller in Device Manager, or restart
    Windows.
  - On Windows NT 3.1 to 3.51, a USB disk that is attached while Windows
    starts gets no drive letter when rdc-winwdm's host starts with
    Windows: plug the disk in after Windows has started.
  - Windows 98 SE, unplugging a USB disk during a write: with RDC USB
    storage (rdcumsc.sys), unplugging a USB disk while Windows is still
    writing to it, as during a large copy, can end in a fatal exception
    0E in the I/O Supervisor and lose data on the disk. Let copies finish,
    then select the disk in the USB Tree window and choose Action >
    Safely Remove, or run RDCUTR32 /eject "id=<instance id>" with the id
    from RDCUTR32 /devices, and unplug once its drive letter is gone. A
    fix is planned for a later function-driver release. It is a known issue
    of rdc-usb-function-drivers.
  - Windows Me, standby: a user reports a laptop with rdc-winwdm and these
    drivers that goes into standby and does not wake. The cause is not
    known. See issue 0094.
  - After the USB4 network adapter is disabled and enabled again on
    Windows 98 first edition, no traffic passes, and network programs on
    the other computer can stop responding. This is not fixed yet.
    (issue 0114)
  - Windows Me, blue screen at a start with USB4 networking installed. Some
    starts of Windows Me can stop before the desktop at a blue screen that
    says "An error has occurred" and "Error: 0E". Switch the computer off
    and on again. Windows Me then usually starts in Safe mode. Restart from
    there. If the blue screen comes again, repeat these steps.
  - USB4 networking, connected but no traffic. On Windows 98 to Me, NT 3.1
    to 4.0, 2000, XP and Server 2003, two computers joined by a Thunderbolt
    3 cable can in rare cases choose the same network address; both then
    show a connection but exchange nothing. Try restarting one of the two.
    This mostly concerns two copies of one virtual machine started at the
    same moment.
  - On Windows 95 OSR2, Windows may open the Update Device Driver
    Wizard for the USB controller before you run Setup. Choose Next
    and Finish to complete the wizard. If you cancel the wizard,
    Setup has no controller to install and its plan says "none found".
  - Windows 95 after restart: on OSR2, choose Next and Finish if the
    Update Device Driver Wizard opens for a USB stick or keyboard. On
    Windows 95 retail, the New Hardware Found box can leave the USB 3
    root hub without a driver. See issue 0082.
  - Windows 95 OSR2 with a UAS drive attached from power-on: Windows
    may hang at shutdown. The cause is open. It is described in the
    function drivers' test record of the UAS path, in rdc-usb-function-drivers.
  - The limits that rdc-winwdm lists for Windows 95 and NT 3.1 to 4.0
    are this package's too. The main ones: on Windows 95 retail, the
    stop before Init_Complete is open; rdc-winwdm reports WDM 1.0 on
    Windows 95 and WDM 1.10 on NT 3.1 to 4.0, WDM 1.20 only where you
    choose approximate WDM 1.20 in its Setup, and some drivers need that
    option; the Windows 95 gateway refuses METHOD_NEITHER and overlapped
    controls, passes no ReadFile or WriteFile to a hosted driver, takes
    a buffer of at most 256 KB and 8 controls at once, and cancels a
    control not completed in 30 seconds; USB audio, MIDI and cameras
    work only where rdc-winwdm's own pages say they do; after the last
    device on a controller is removed, rdc-winwdm keeps the driver image
    loaded on NT 3.1 to 4.0, which does not affect use. On NT 3.5 and
    3.51, a driver that leaves a volatile registry key under Services
    makes the next start stop in the boot loader; install this package
    before an older rdcumsc.sys has run there. On Windows 95 with the
    OSR 2.1 USB supplement, Setup stops before any change. Do not
    install this package beside WINUSB (USBNT, USBWIN) on these systems:
    both drive the controllers directly.
  - On Windows 2000, a single-configuration CDC ACM board with an
    interface association (device class EF) is named composite by
    rdcuehci.sys, while Windows' own hub keeps it whole. This is a
    recorded difference, not changed in this release (record 0251).
  - On Windows 98 SE, unplugging a USB MIDI device while a program has its
    MIDI input open can hang the system. Close MIDI programs before
    unplugging. Windows ME is not affected.
  - On Windows ME, a UAS drive under long write load with the 16 KiB piece
    setting (RdcUsbUasMaxPieceKB=16) can end in a Windows fatal exception
    (issue 0001). The cause is not known and it is not fixed; diagnosis
    continues for the next release.
  - On Windows ME, pulling a USB stick out during a large copy can hang the
    system after the "Unsafe Removal" message (also with Microsoft's
    USBSTOR; use Safely Remove Hardware).
  - Thunderbolt or USB4 NVMe on 98 SE and ME needs RDC NVMe driver 3.5 or
    later.
  - On Windows 8.1 and 10 x64, removing an xHCI controller and scanning for
    hardware changes can put it back on Windows' own USB 3 driver. To
    restore the RDC driver, run Setup with the USB 3 driver selected, or run
    the console installer with /xhci.
  - Windows does not offer Disable in Device Manager for a USB controller
    or its root hub while a keyboard is attached below it. This is Windows'
    own rule. Unplug the USB keyboard first.

Carried from earlier releases:

  - rdcuxhci.sys runs USB 3.x (xHCI) controllers. rdcuehci.sys runs
    USB 2.0 (EHCI) controllers on eligible older Windows systems.
  - rdcucm.sys brings up devices behind Thunderbolt and USB4 docks and
    enclosures. Thunderbolt networking joins two computers over a
    Thunderbolt or USB4 cable. NVMe over a tunnel needs a separate driver.
  - Setup stages selected Windows 98 SE and ME function drivers in
    one shared local folder. It prepares UAS devices that arrive after
    restart and can clear verified stale bindings. It can also move
    xHCI98 UAS bindings during an in-place upgrade.
  - RDC USB Tree keeps the window available during Safely Remove and
    marks ports busy while descriptor reads wait, and accepts a USB
    device or an available disk node for Safely Remove.
  - The EHCI driver fixes the Windows XP stop error after Safely Remove
    and unplug.
  - Eligible Bulk-Only drives on root ports can keep their drive
    letters and open files across standby when the xHCI controller is
    re-initialized. Windows checks the drive identity and medium.
    Bulk-Only keep defaults to standby on XP through 10, hibernation
    on Windows 2000 and off on Windows 98 SE and ME.

The bundled function drivers include the Windows 98 SE first-write fix
(record 0079, from rdc-usb-function-drivers 0.1.2.0). It addresses the
Disk Write Error on the first write to a newly mounted Bulk-Only USB
stick.

Bulk-Only standby keep is in the base xHCI driver.
Standby keep for eligible UAS drives with matching medium identity is in
the bundled UAS driver (record 0078, from rdc-usb-function-drivers
0.1.2.0).

==============================================================================
 2. INSTALL
==============================================================================

Unzip the whole download first. Run Setup with compatibility mode off. If
Setup refuses to start or offers drivers for the wrong version of Windows,
open the installer's Properties, clear "Run this program in compatibility
mode for" on the Compatibility tab, then run it again. Double-click
SETUP.EXE in the top directory. On Windows 2000 and XP, sign in as an administrator. On Vista
and later, answer Yes when Windows asks. For the console installer, run
INSTALL.BAT /console from the top directory.

Which Windows, and whether rdc-winwdm (WINWDM) comes first. WINWDM is the
separate WDM host that Windows 95 and NT 3.1 to 4.0 lack; where it is needed,
install rdc-winwdm 1.5 or later first, then this package. Setup stops before any
change where it is not found, and names it. This package does not carry it.

  Windows                         This release   WINWDM first
  ------------------------------  -------------  ------------
  NT 3.1, 3.5, 3.51, 4.0          Yes            Yes
  95 (retail and OSR2)            Yes            Yes
  98 first edition                Yes            No
  98 Second Edition, Me           Yes            No
  2000 SP4, XP SP3, XP x64 SP2    Yes            No
  2000 before SP4, XP RTM         Yes            No
  Other earlier service packs     Yes            No
  Server 2003 (x86, x64)          Yes            No
  Vista SP2, 7 SP1 (x86, x64)     Yes            No
  8, 8.1, 10 below build 22000    Yes            No
  11                              No             No

On Windows 95 with the OSR 2.1 USB supplement, Setup stops before making
changes. On Windows 95 and NT 3.1 to 4.0, uninstall WINUSB before
installing this package. Setup does not check for WINUSB on these
systems.

On 98 first edition the drivers load through the edition's own NTKERN.VXD,
so WINWDM is not needed; booting from USB comes in a later release. Server 2016 to 2022
count as Windows 10. On 8, 8.1 and 10 only Thunderbolt and USB4 are
supported; use Windows' own USB 3 driver there.

Welcome shows the system, devices, plan and log file. Components lets you
choose the drivers, settings and install folder. When you tick support
for Thunderbolt and USB4, the next page has its options, which include
Thunderbolt networking.

  - When USB drivers are selected, Setup shows the applicable Basic,
    Class and Manufacturer pages. Basic drivers start selected where
    needed, Class drivers start selected, and Manufacturer drivers start
    unticked on a fresh install. Windows 8 and later use their own UAS
    driver.

Review the plan on Summary and click Install to make the changes.
Progress shows each step. Follow any instructions on Steps left for
you. Finish shows the result and offers a restart when needed.
Windows 8, 8.1, 10: use Restart after install, not Shut down (Fast Startup).
On 32-bit Windows Vista and later, Setup asks for a restart when the boot
helper needs to load or its driver has been replaced.

During an ordinary install on Windows 98 and ME, Windows may show "Insert
Disk" for files such as usbd.sys. In "Copy files from", use the matching
CD's WIN98 folder on Windows 98 or WIN9X on Windows ME, or browse to the
local folder containing the CAB files. The first-edition xHCI INF skips
usbui.dll. If copying usbd.sys is skipped, USB devices that need it may
fail to start. Finish every Add New Hardware wizard and never choose
Cancel.

On Windows 2000 and XP, point Windows file prompts at I386 on the matching
Windows CD. At XP's Windows Logo testing prompt, choose "Continue Anyway".

On Windows 98 SE, connect USB drives and docks before running Setup.
If a USB disk still uses an old xHCI98 entry, remove that device in
Device Manager or use Update Driver, then restart. Leave the device
holding the Windows drive alone. For UAS, browse to USBDRV\98-ME
under the install folder, or to 98-me\ in the extracted download. Use the same folder for the IOS disk child.

If xHCI98 3.6.0.0 is installed, Setup offers to replace it in place
in two stages with one restart. Unattended mode and the script installer
need /upgrade. Without it they stop with exit 5 before making changes.
On Windows 98 SE, Setup skips the controller's Windows-file prompts when
usbd.sys and usbui.dll are readable and the RDC controller driver is
verified in place. If required rollback files are missing or unreadable,
Setup stops before making changes. Windows can still ask for files for a
child device. If Setup reports that rollback may have left the controller
without a driver, use Device Manager > Update Driver to install xHCI98 or
RDC USB.
Setup verifies the controller and applicable UAS bindings after the
restart and uses its saved settings and bindings for rollback if needed.
During unattended Setup on Windows XP, Windows can still ask for
"Continue Anyway" for each unsigned driver.

SECURE BOOT. On Windows 8, 8.1 and 10, 32-bit or 64-bit, turn Secure
Boot off in the firmware setup first: with it on, Setup stops before any
change when you select the USB 3 drivers or, on 32-bit Windows, the
Thunderbolt and USB4 support. On 64-bit Windows, Secure Boot prevents
you from enabling test-signing mode.

64-BIT WINDOWS. XP x64 and Server 2003 x64 load the drivers as supplied.
On every x64 Windows system from Vista through 10, including the listed
Windows Server releases that use the Windows 10 drivers, install the
bundled test certificate and enable test-signing mode. If BitLocker
protects the system drive, suspend it before changing the boot setting.
Open a Command Prompt as administrator in the top directory and run:

      certutil -addstore Root nt-x64\rdcutest.cer
      certutil -addstore TrustedPublisher nt-x64\rdcutest.cer
      bcdedit /set testsigning on

The download carries x64 UAS, gamepad, MIDI and audio drivers signed by
rdc-usb-function-drivers. Setup adds their shared certificate when you
install one of them. To install one by hand, trust it with:

      certutil -addstore Root USBDRV\rdc-usb-function-drivers.cer
      certutil -addstore TrustedPublisher USBDRV\rdc-usb-function-drivers.cer

Restart Windows. The desktop then shows "Test Mode". Check that
bcdedit /enum {current} shows "testsigning Yes". If Windows Security asks
during installation, choose "Install this driver software anyway".

INSTALLING BY HAND

For USB 3 on Windows 8, 8.1 and 10, use Windows' own driver.

In Device Manager, open the controller's properties, select the Driver
tab, choose Update Driver, then Have Disk. Browse to the INF in the
folder that matches your Windows in the unzipped download.

      95\       Windows 95 (needs rdc-winwdm first)
      nt3-4\    Windows NT 3.1 to 4.0 (needs rdc-winwdm first)
      98-me\    Windows 98 SE and ME (98-me\fe: Windows 98 first edition)
      nt-x86\   32-bit Windows 2000 to 10
      nt-x64\   XP x64, Server 2003 x64 and 64-bit Vista to 10

On 98 SE and ME, use the matching download folder for Have Disk.
Setup stages the selected ordinary function drivers in USBDRV\98-ME under
the install folder, and Realtek storage in USBDRV\storage\RDC-STG. In the
extracted download, use the driver's own folder, such as
USBDRV\storage\98-me; the UAS driver is in 98-me\ with the controller
drivers.

After the first manual install of the RDC USB 3 driver on 32-bit Windows
Vista or later, restart Windows to load the boot helper, even if Device
Manager does not ask.

If XP asks about Windows Logo testing, choose "Continue Anyway".


==============================================================================
 3. UNINSTALL
==============================================================================

In Add/Remove Programs, remove "RDC USB 3 drivers 0.1.9.0".
For a connection-manager-only install, remove
"RDC USB Thunderbolt 3 / USB4 connection manager 0.1.9.0".
From the download's top directory, run INSTALL.BAT /console /uninstall
for the console uninstall, and type REMOVE when asked.

On Vista and 7, after removing the driver by hand in Device Manager, use
pnputil -e at an administrator's prompt to find the old RDC USB package,
then pnputil -f -d oemN.inf with its listed INF name to prevent rebinding.

On 32-bit Windows 2000 and XP, start the uninstall once. If Setup asks you
to restart to finish removal automatically, restart Windows. Removal
continues before logon. Follow any further restart or retry instructions
Setup gives you.


==============================================================================
 4. INTEGRATE
==============================================================================

INTEGRATE.TXT, at the top of the download, says which folder is for which
Windows, how to add the drivers with nLite, NTLite and DISM, and what to do
after an integrated install. Test signing for 64-bit Windows is in section 2
of this file.

For Windows 7, mount the image and use DISM /Add-Driver with
/Driver: pointing to rdcuxhci.inf in nt-x86\ or nt-x64\, matching the
image. Add /ForceUnsigned.

When adding the x64 driver to boot.wim with DISM or NTLite, import
nt-x64\rdcutest.cer into the Local Computer Root and TrustedPublisher
stores of each boot.wim image that gets the driver. Mount each image,
load its offline SOFTWARE hive, copy the certificate's two registry
keys from the servicing PC, then unload the hive and commit the image.
INTEGRATE.TXT, at the top of this download, has the commands under "TEST
SIGNING, 64-BIT".

Turn off Secure Boot on the test computer. Set test signing on the media:

      bcdedit /store "<media>\boot\bcd" /set {default} testsigning on

Replace <media> with the media path. For UEFI boot, use the media's
efi\microsoft\boot\bcd store. After Windows Setup, run RDC SETUP.EXE
for the RDC USB Tree, applicable filters and Add/Remove Programs entry.


==============================================================================
 5. REPORTING A PROBLEM
==============================================================================

USB STORAGE

Finish copies before unplugging a USB disk. In RDC USB Tree, select the
USB device or an available disk node and choose Action > Safely Remove.
To ask for safe removal from the command line, run RDCUTR32 /eject
"id=<instance id>". On NT 3.1 and 3.5, use RDCUTR31 with the same
arguments.

Known issues are listed in section 1, under "Known issues".

When you report a problem, give your Windows version, the controller or
device involved and what you did to make it happen. Attach the relevant
files below.

  - For a driver problem, make it happen again, then use File > Save
    Report in RDC USB Tree. The text file includes the tree, driver logs,
    PCI configuration and the driver's snapshot. Read it before sharing.
  - For an install problem, attach RDCUINST.LOG. Setup shows its path on
    Welcome. It is usually at the root of the Windows drive, for example
    C:\RDCUINST.LOG. On 98 SE and ME, Setup tries the temp folder if it
    cannot write the log at the root.


==============================================================================
 6. WHAT IS IN THIS DIRECTORY
==============================================================================

  95\       - Controller drivers for Windows 95 (with rdc-winwdm).
  nt3-4\    - Controller drivers for Windows NT 3.1 to 4.0 (with
              rdc-winwdm).
  98-me\    - Controller drivers for Windows 98 SE and ME; 98-me\fe holds
              those for Windows 98 first edition.
  nt-x86\   - Controller drivers for 32-bit Windows 2000 to 10, and
              txtsetup.oem for text-mode Setup (F6).
  nt-x64\   - Controller drivers for XP x64, Server 2003 x64
              and 64-bit Windows Vista to 10, and txtsetup.oem for
              text-mode Setup (F6).

  98-me\ also holds the storage front end (rdcumsc, rdcumsio). 98-me\,
  nt-x86\ and nt-x64\ each hold the UAS driver (rdcuas.inf); nt-x86\
  and nt-x64\ each hold the floppy INF rdcuflpn.inf.

  The roots of 95\ and nt3-4\ hold the storage driver (rdcumscw.inf
  and rdcumsc.sys). The root of 95\ also holds the storage port driver
  pair (rdcumsiw.inf and rdcumsio.pdr).

  In each Windows family folder, cm\ holds the connection manager, and cm\tbnet\ holds its networking
  drivers (nt3-4\cm\tbnet\nt31\ for NT 3.1).

  The other offered function drivers go under USBDRV\<kind>\<family>\ by
  kind and Windows family. The webcam viewer, rdcucam.exe, is in
  USBDRV\video\98-me\ and USBDRV\video\nt-x86\.

  tools\rdcutree\ holds RDC USB Tree.
  tools\rdcuqual\ holds the DOS controller check and QUALREP.BAT.
  tools\ holds the installer programs and the safe-removal mark service.
  See tools\rdcuinst\README.TXT for the installer's command-line options.

  INTEGRATE.TXT is the plain-text guide to adding the drivers to a Windows
  setup.
  SETTINGS.TXT is the plain-text list of the registry settings the drivers
  read.
  SETUP.EXE starts the wizard. INSTALL.BAT /console starts the console
  installer. This guide is readme.txt. SHA256.TXT lists the SHA-256 hash
  of every other file in the download.
  LICENSE is the GPL version 2 text. LICENSE-docs.md is the licence of
  the documents (CC BY 4.0).


==============================================================================
 LICENCE
==============================================================================

This project's code is under the GNU General Public License version 2
or later (GPL-2.0-or-later). See LICENSE, beside this readme, for the
licence text. The documents are under CC BY 4.0 (LICENSE-docs.md).


Release prepared by Yeo Kheng Meng (@yeokm1) for the Retro Driver Consortium.
