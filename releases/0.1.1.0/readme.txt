==============================================================================
                         RDC USB for Windows  0.1.1.0
 USB host controller drivers for Windows 98 SE to 10, Thunderbolt 3 and USB4
==============================================================================

Released 2026-11-30.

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

With the RDC USB drivers selected, the box starts unticked on a new install.
On Windows 98 SE and ME it starts ticked if Setup finds a host by its switch
ports before Windows lists its router. With the RDC USB drivers left out, the
box starts ticked on Windows 98 SE through 7 even if no host is found. For a
new install on Windows 8, 8.1 and 10, it starts ticked when Setup finds a
Thunderbolt or USB4 host and otherwise starts unticked. Where Intel's
Thunderbolt driver runs the controller, the box starts unticked.

On an update with Intel's driver out of use, installed RDC Thunderbolt and
USB4 support also makes the box start ticked, even if Setup finds no host. If
Secure Boot is on, it suppresses that update default on 32-bit Windows 8, 8.1
and 10.
Setup refuses Windows 11 before making any changes.

Windows 95, Windows 98 first edition, Windows NT 3.1 to 4.0, Windows 3.x
and USB boot are outside this release.

This file is the short guide. The full release notes, including the known
limitations, are in docs/using/release-notes.md in the source repository.

      https://github.com/Retro-Driver-Consortium/rdc-usb-windows


THIS DOWNLOAD
------------------------------------------------------------------------------

This readme is in both downloads of RDC USB for Windows 0.1.1.0. The
name of the zip you opened tells you which one you have. Each download
holds everything in the one before it.

  rdc-usb-windows-0.1.1.0.zip
      The base download with the drivers, installer, tools and offered
      USB function drivers from rdc-usb-function-drivers.

  rdc-usb-windows-0.1.1.0-external.zip
      Adds EXTDRV\, with drivers written by other makers from
      rdc-usb-external-drivers. See EXTDRV\NOTICE.md for their notices.
      Setup offers them and installs only the ones you tick.

Use one download. The -external download is complete on its own.


CONTENTS OF THIS FILE
------------------------------------------------------------------------------

  1. What is new in 0.1.1.0
  2. Install
  3. Uninstall
  4. Integrate
  5. Reporting a problem
  6. What is in this directory


==============================================================================
 1. WHAT IS NEW IN 0.1.1.0
==============================================================================

This is the first release.

  - rdcuxhci.sys runs USB 3.x (xHCI) controllers. rdcuehci.sys runs
    USB 2.0 (EHCI) controllers on eligible older Windows systems.
  - rdcucm.sys brings up devices behind Thunderbolt and USB4 docks and
    enclosures. You can also select Thunderbolt networking to connect
    two computers over a Thunderbolt or USB4 cable.
  - This download carries no NVMe driver of its own. An NVMe drive behind
    Thunderbolt or USB4 needs a separate driver such as NVMENT, which
    is not bundled.
  - The offered USB function drivers include UAS storage and webcams.
    Setup also installs RDC USB Tree, which shows the controllers and
    devices, changes settings and saves reports and snapshots.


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
  - External drivers appears when the USB drivers are selected and
    EXTDRV\ is present at the top. Its choices start unticked.

Review the plan on Summary and click Install to make the changes.
Progress shows each step. Follow any instructions on Steps left for
you. Finish shows the result and offers a restart when needed.
Windows 8, 8.1, 10: use Restart after install, not Shut down (Fast Startup).

On Windows 98 SE and ME, if Windows asks for its files, use the Windows
CD's WIN98 (98 SE) or WIN9X (ME) CAB folder. Finish every hardware wizard
and never choose Cancel.

On Windows 2000 and XP, point Windows file prompts at I386 on the matching
Windows CD. At XP's Windows Logo testing prompt, choose "Continue Anyway".

Installing 0.1.1.0 over 0.1.0.0 on Windows 98 SE, Me, 2000 or XP
automatically replaces older drivers. On Vista through 10, run
INSTALL.BAT /restage after installing 0.1.1.0 over 0.1.0.0, or uninstall
0.1.0.0 first. Fresh installs are unaffected. Automatic upgrades on
Vista through 10 are planned for the next release.

If xHCI98 is installed, Setup offers to replace it in place in two stages
with one restart. Unattended mode and the script installer need /upgrade.
Without it they stop with exit 5 before making any changes. See
docs/using/upgrade.md in the source repository.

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

The rdc-usb-function-drivers project signs the x64 UAS, gamepad, MIDI
and Audio sets. To trust their shared certificate, also run:

      certutil -addstore Root USBDRV\rdc-usb-function-drivers.cer
      certutil -addstore TrustedPublisher USBDRV\rdc-usb-function-drivers.cer

Restart Windows. The desktop then shows "Test Mode". Check that
bcdedit /enum {current} shows "testsigning Yes". If Windows Security asks
during installation, choose "Install this driver software anyway".

Experimental USB Audio starts unticked in Class. For Have Disk, use
the matching family folder under USBDRV\audio.

INSTALLING BY HAND

In Device Manager, open the controller's properties, select the Driver
tab, choose Update Driver, then Have Disk. Browse to the INF in the
folder that matches your Windows in the unzipped download.

      98-me\    Windows 98 SE and ME
      nt-x86\   32-bit Windows 2000 to 10
      nt-x64\   XP x64, Server 2003 x64 and 64-bit Vista to 10

On 98 SE and ME, give the Add New Hardware wizard the same folder if
asked where to search. If XP asks about Windows Logo testing, choose
"Continue Anyway".


==============================================================================
 3. UNINSTALL
==============================================================================

In Add/Remove Programs, remove "RDC USB 3 drivers 0.1.1.0".
For a connection-manager-only install, remove
"RDC USB Thunderbolt 3 / USB4 connection manager 0.1.1.0".
From the download's top directory, run INSTALL.BAT /console /uninstall
for the console uninstall, and type REMOVE when asked.

On Vista and 7, after removing the driver by hand in Device Manager, use
pnputil -e at an administrator's prompt to find the old RDC USB package,
then pnputil -f -d oemN.inf with its listed INF name to prevent rebinding.


==============================================================================
 4. INTEGRATE
==============================================================================

For Windows 7 to 10, mount the image and use DISM /Add-Driver with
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

KNOWN ISSUE ON WINDOWS 98 SE

On Windows 98 SE with a USB 2.0 (EHCI) controller, the first write to a
USB stick right after it mounts can fail. After the copy appears to
succeed, Windows can report a "Disk Write Error" saying data or files
may be lost. The written file can be corrupt. This happened in about one
in seven test runs in emulation. On USB 3.0 (xHCI), it was seen once as
a "Permission denied" error reported to the program, with no data loss.
This issue also affects 0.1.0.0. After plugging in a stick on Windows 98
SE, wait a few seconds before writing and check important copies. The
suspected cause is a timing problem between mounting and the first write
in the Windows 98/Me storage drivers. The cause is under investigation
and a fix is planned for the next release.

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

  98-me\    - Controller and basic drivers for Windows 98 SE and ME.
  nt-x86\   - Controller and basic drivers for 32-bit Windows 2000 to 10.
  nt-x64\   - Controller and basic drivers for XP x64, Server 2003 x64
              and 64-bit Windows Vista to 10.

  In each of these folders, cm\ holds the Thunderbolt and USB4 connection
  manager and cm\tbnet\ holds the Thunderbolt networking drivers.

  USBDRV\<kind>\<family>\ holds the offered function drivers by kind and
  Windows family. The webcam viewer rdcucam.exe is under USBDRV\video\.

  tools\rdcutree\ holds RDC USB Tree.
  tools\ holds the installer programs, the safe-removal mark service and
  the DOS controller check. See tools\rdcuinst\README.TXT for the
  installer's command-line options.

  SETUP.EXE starts the wizard. INSTALL.BAT /console starts the console
  installer. This guide is readme.txt. SHA256.TXT lists the SHA-256 hash
  of every other file in the download.
  LICENSE is the GPL version 2 text; LICENSE-docs.md is the licence of
  the documents (CC BY 4.0).

  EXTDRV\ is in the -external download. Its NOTICE.md records whose
  files they are and points to their provenance and licence information.
  The RTL8150 driver also carries its own LICENSE\LICENSE.RTF.


==============================================================================
 LICENCE
==============================================================================

This project's code is under the GNU General Public License version 2
or later (GPL-2.0-or-later). See LICENSE, beside this readme, for the
licence text. The documents are under CC BY 4.0 (LICENSE-docs.md).

The external drivers are other makers' files. See EXTDRV\NOTICE.md for
their notices and licence information.

Release prepared by Yeo Kheng Meng (@yeokm1) for the Retro Driver Consortium.
