==============================================================================
                         RDC USB for Windows  0.1.2.0
 USB host controller drivers for Windows 98 SE to 10, Thunderbolt 3 and USB4
==============================================================================

Released 2026-12-02.

Draft wording: the [PENDING-n] notes below are for the maintainers to settle
before it is published.

This package is for people running older Windows on a PC with USB 3.x
ports, or adding Thunderbolt 3 and USB4 support. It contains the Retro
Driver Consortium's USB host controller drivers, installer and tools.

  - Windows 98 SE and ME.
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
  - With the RDC USB drivers left out, it starts ticked on Windows 98 SE
    through 7 even if no host is found. On Windows 8, 8.1 and 10, it starts
    ticked only if Setup finds a Thunderbolt or USB4 host.

On an update with Intel's driver out of use, installed RDC Thunderbolt and
USB4 support also makes the box start ticked, even if Setup finds no host. If
Secure Boot is on, it suppresses that update default on 32-bit Windows 8, 8.1
and 10.
Setup refuses Windows 11 before making any changes.

Windows 95, Windows 98 first edition, Windows NT 3.1 to 4.0, Windows 3.x
and USB boot are outside this release.

On Windows 8, 8.1 and 10 the RDC USB 3 (xHCI) driver is offered but is not
tested or supported in this release. Windows' own USB 3 driver is expected
there; the supported use of this package on these systems is Thunderbolt /
USB4.

On Windows XP, when the driver signing policy is Warn, staging USB Audio
(rdcuaud.inf) during Setup brings up Windows' standard unsigned-driver
prompt. An unattended install waits at the prompt until you click
"Continue Anyway".

This file is the short guide. The full release notes, including the known
limitations, are in docs/using/release-notes-0.1.2.0.md in the source repository.

      https://github.com/Retro-Driver-Consortium/rdc-usb-windows


THIS DOWNLOAD
------------------------------------------------------------------------------

  rdc-usb-windows-0.1.2.0.zip
      The single download with the controller drivers, Setup and tools.
      [PENDING-1] Any function-driver sets included depend on the final
      rdc-usb-function-drivers pin and package inventory.

CONTENTS OF THIS FILE
------------------------------------------------------------------------------

  1. What is new in 0.1.2.0
  2. Install
  3. Uninstall
  4. Integrate
  5. Reporting a problem
  6. What is in this directory


==============================================================================
 1. WHAT IS NEW IN 0.1.2.0
==============================================================================

This is the first public release.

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
    marks ports busy when descriptor reads are held up. Host tests
    cover the child-node selection fix, including recognition of
    Bulk-Only and UAS disks on the Windows 98 SE/ME path. Guest checks
    of disk and device selection are still due.
  - The EHCI driver fixes the Windows XP stop error after Safely Remove
    and unplug.
  - Eligible Bulk-Only drives on root ports can keep their drive
    letters and open files across standby when the xHCI controller is
    re-initialized. Windows checks the drive identity and medium.
    Bulk-Only keep defaults to standby on XP through 10, hibernation
    on Windows 2000 and off on Windows 98 SE and ME.

[PENDING-1] If the final pin includes the first-write fix, it will
address the Windows 98 SE fault on newly mounted Bulk-Only USB sticks.

Bulk-Only standby keep is in the base xHCI driver.
[PENDING-1] Standby keep for eligible UAS drives with matching medium
identity requires the UAS standby update in the final function-driver pin.

==============================================================================
 2. INSTALL
==============================================================================

Unzip the whole download first. Double-click SETUP.EXE in the top
directory. On Windows 2000 and XP, sign in as an administrator. On Vista
and later, answer Yes when Windows asks. For the console installer, run
INSTALL.BAT /console from the top directory.

Welcome shows the system, devices, plan and log file. Components lets you
choose the drivers, settings and install folder. When you tick support
for Thunderbolt and USB4, the next page has its options, including
Thunderbolt networking.

  - Function drivers appears when the USB drivers are selected. It
    shows the Basic, Class, Manufacturer and applicable Test choices.
    The offered drivers start unticked, except that UAS starts ticked
    where it is offered and you have chosen the USB 3 driver.

Review the plan on Summary and click Install to make the changes.
Progress shows each step. Follow any instructions on Steps left for
you. Finish shows the result and offers a restart when needed.
Windows 8, 8.1, 10: use Restart after install, not Shut down (Fast Startup).

On Windows 98 SE and ME, if Windows asks for its files, use the Windows
CD's WIN98 (98 SE) or WIN9X (ME) CAB folder. Finish every hardware wizard
and never choose Cancel.

On Windows 2000 and XP, point Windows file prompts at I386 on the matching
Windows CD. At XP's Windows Logo testing prompt, choose "Continue Anyway".

On Windows 98 SE, connect USB drives and docks before running Setup.
If a USB disk still uses an old xHCI98 entry, remove that device in
Device Manager or use Update Driver, then restart. Leave the device
holding the Windows drive alone. For UAS, browse to USBDRV\98-ME
under the install folder, or USBDRV\uas\98-me in the extracted
download. Use the same folder for the IOS disk child.

If xHCI98 3.6.0.0 is installed, Setup offers to replace it in place
in two stages with one restart. Unattended mode and the script installer
need /upgrade. Without it they stop with exit 5 before making changes.
Setup verifies the controller and applicable UAS bindings after the
restart and uses its saved settings and bindings for rollback if needed.
During unattended Setup on Windows XP, Windows can still ask for
"Continue Anyway" for each unsigned driver. See docs/using/upgrade.md
in the source repository.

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

[PENDING-1] If the download carries function drivers signed by
rdc-usb-function-drivers, trust their shared certificate with:

      certutil -addstore Root USBDRV\rdc-usb-function-drivers.cer
      certutil -addstore TrustedPublisher USBDRV\rdc-usb-function-drivers.cer

Restart Windows. The desktop then shows "Test Mode". Check that
bcdedit /enum {current} shows "testsigning Yes". If Windows Security asks
during installation, choose "Install this driver software anyway".

[PENDING-1] If the download includes Experimental USB Audio, it starts
unticked in Class. For Have Disk, use the matching family folder under
USBDRV\audio.

INSTALLING BY HAND

For USB 3 on Windows 8, 8.1 and 10, use Windows' own driver.

In Device Manager, open the controller's properties, select the Driver
tab, choose Update Driver, then Have Disk. Browse to the INF in the
folder that matches your Windows in the unzipped download.

      98-me\    Windows 98 SE and ME
      nt-x86\   32-bit Windows 2000 to 10
      nt-x64\   XP x64, Server 2003 x64 and 64-bit Vista to 10

On 98 SE and ME, use the matching download folder for Have Disk.
[PENDING-1] If Setup stages function-driver files, use
USBDRV\98-ME under the install folder, or USBDRV\storage\98-me if Setup
offers Realtek storage.

If XP asks about Windows Logo testing, choose "Continue Anyway".


==============================================================================
 3. UNINSTALL
==============================================================================

In Add/Remove Programs, remove "RDC USB 3 drivers 0.1.2.0".
For a connection-manager-only install, remove
"RDC USB Thunderbolt 3 / USB4 connection manager 0.1.2.0".
From the download's top directory, run INSTALL.BAT /console /uninstall
for the console uninstall, and type REMOVE when asked.

On Vista and 7, after removing the driver by hand in Device Manager, use
pnputil -e at an administrator's prompt to find the old RDC USB package,
then pnputil -f -d oemN.inf with its listed INF name to prevent rebinding.


==============================================================================
 4. INTEGRATE
==============================================================================

For Windows 7, mount the image and use DISM /Add-Driver with
/Driver: pointing at nt-x86\ or nt-x64\ to match the image. Add
/Recurse /ForceUnsigned.

When adding the x64 driver to boot.wim with DISM or NTLite, import
nt-x64\rdcutest.cer into the Local Computer Root and TrustedPublisher
stores of each boot.wim image that gets the driver. Mount each image,
load its offline SOFTWARE hive, copy the certificate's two registry
keys from the servicing PC, then unload the hive and commit the image.
See "x64 WinPE test signing for NTLite and DISM" in
docs/using/integration.md in the source repository for commands.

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
The command RDCUTR32 /eject "id=<instance id>" also asks for confirmation.

Suspend and resume (S3) with the RDC drivers has not been verified on
Windows 2000 SP4. For storage recovery limits, upgrade coverage and
current known issues, see docs/using/release-notes-0.1.2.0.md in the
source repository.

See docs/issues/README.md in the source repository for known problems.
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

  98-me\    - Controller drivers for Windows 98 SE and ME.
  nt-x86\   - Controller drivers for 32-bit Windows 2000 to 10.
  nt-x64\   - Controller drivers for XP x64, Server 2003 x64
              and 64-bit Windows Vista to 10.

  [PENDING-1] These folders also hold any basic drivers supplied by
  the final function-driver package.

  In each of these folders, cm\ holds the Thunderbolt and USB4 connection
  manager and cm\tbnet\ holds the Thunderbolt networking drivers.

  [PENDING-1] Any offered function drivers go under
  USBDRV\<kind>\<family>\ by kind and Windows family.
  [PENDING-1] If the webcam set includes its viewer, rdcucam.exe is under
  USBDRV\video\.

  tools\rdcutree\ holds RDC USB Tree.
  tools\ holds the installer programs, the safe-removal mark service and
  the DOS controller check. See tools\rdcuinst\README.TXT for the
  installer's command-line options.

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
