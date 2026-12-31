RDCUWIZ and RDCUINST - install, update or uninstall the RDC USB drivers
======================================================================

What it is for
--------------

To install or update, double-click SETUP.EXE at the top of the package: it
opens the Setup window. To uninstall, use Remove in Add/Remove Programs
(or SETUP /uninstall); Windows 95 and NT 3.1 to 4.0 have no entry there,
so run SETUP /uninstall from the unzipped package. INSTALL.BAT, beside it, is for the command line and
scripts (INSTALL /console ...); run with no arguments it opens the same
window.

On Windows 2000, XP, XP x64, Vista and 7 (and on 8, 8.1 and 10 with the USB
drivers ticked) it installs or updates every driver of the package on the
devices it finds - the xHCI controller first, then its root hub, hubs and
composite entries, then UAS disks and a Thunderbolt or USB4 controller - and
puts the package's INFs (all but one whose driver has a newer release
installed) where Windows finds them for a device plugged in later; the
release notes say when Windows may still ask for the medium an earlier
install came from. It does what the release notes tell you to do in Device
Manager, including the traps of an update (Windows 2000 keeping the old
driver unless Have Disk is used; Vista and 7 keeping an old build of the
same version; the root hub's own update).

Windows 98 first edition is treated as 98 SE wherever this file says 98 SE
and ME, except that it has no NUSB and no boot conversion.

On Windows 98 SE and ME it copies the package's drivers to the install
folder (C:\RDCUSB unless you choose another), adds that folder to the
places Windows' hardware wizard searches, and installs each device's
driver through Windows' own device installer, with a small helper,
RDCUDI.EXE. A device the helper cannot install gets its Device Manager
steps on a page of their own, which you can save to a text file; the rest
of the install completes.

Windows 95 installation, including use of RDCUDI.EXE on Windows 95, is
planned for a later release.

On Windows 95 the drivers run under rdc-winwdm, which you install first;
Setup looks for it and installs nothing where it is missing. The Setup
window installs there; INSTALL /console from the top of the package does
the same. Setup stops, changing nothing, where Windows 95's USB supplement
is installed. Otherwise it puts the INFs of the package's 95 folder in
the INF\OTHER folder of Windows, copies usbd.sys where Windows has none,
and installs each USB controller whose box is ticked through Windows' own
device installer with the helper RDCUDI.EXE. A controller another driver
runs is left to it unless you tick its box (/uhci, /ohci, /ehci, /xhci).
INSTALL /console /uninstall removes the drivers from those controllers,
the INFs and the files again; Windows then finds each controller at its
next start. By hand, Device Manager's Remove and Refresh on the controller
install it from the INF Windows finds. What was installed is recorded in
RDCUW95.REC in the Windows folder.

On Windows 95 OSR2, choose Next and Finish if the Update Device Driver
Wizard opens for the USB controller before Setup, since cancelling it
leaves Setup with no controller to install.

On the first release of Windows 95, after the restart, Windows asks for
the driver of the USB root hub, and later of each new USB device. In the
New Hardware Found box, leave "Driver from disk provided by hardware
manufacturer" selected and choose OK. Then type C:\WINDOWS\INF\OTHER
(the INF\OTHER folder of this Windows) and choose OK. USB does not work
until the root hub's box is answered.

USB4 and Thunderbolt networking is offered on Windows NT 3.1 to 4.0
through its own NDIS.
Windows 95 needs rdc-winwdm 1.7 or later, Windows NT 3.1 to 4.0 need 1.5
or later. Before you install a newer rdc-winwdm over 1.4 or earlier,
remove the old one with its own uninstaller and restart. A newer one
installs over 1.5 or later. Run Setup with /thunderbolt /tbnet. Add the
adapter in the Network applet on NT. On Windows 95 and NT 3.1 to 4.0,
/tbnet without /thunderbolt requires an installed connection manager.
Setup updates it from the package. Windows 95 binds the adapter through
a Net-class INF.
USB4 and Thunderbolt networking does not work on Windows 95 yet.
On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4
network adapter or adding it again.

On Windows 98 SE and ME the Thunderbolt and USB4 page also offers "Find
Thunderbolt / USB4 controllers and devices placed above 4 GB":
RDCUPFW.VXD, a small part Windows loads at each start, before it
reads the PCI bridges, which closes every bridge's prefetchable memory
window that lies wholly above 4 GB. Those systems cannot use such a
window, and a board that leaves one there (a USB4 controller's ports with
"Above 4G Decoding" off, for one) otherwise leaves the devices behind it
without resources. It comes with the Thunderbolt / USB4 support: ticked
with that box, unticked and greyed without it. It changes nothing on a
computer without such windows, and records what it did under
HKLM\System\CurrentControlSet\Services\VxD\RDCUPFW, in values whose names
begin with RdcUsbPfw. Untick it, or uninstall, to remove it.

On Windows 2000, XP and the 32-bit Vista, 7, 8, 8.1 and 10 (version 2004
or later) the same box, "Find Thunderbolt / USB4 controllers and devices
placed above 4 GB", offers RDCUPFW.SYS. It is a small driver Windows loads
at each start before its PCI driver, and it does the same. On 8, 8.1 and
10 it is a filter of each PCI
root bus (the "PCI Express Root Complex" or "PCI bus" in Device Manager),
named in that device's UpperFilters as the service rdcupff, and it acts as
that bus starts. As on 98 SE and ME it is ticked whenever the Thunderbolt
/ USB4 box is. Without that box it is unticked and greyed. You may untick
it. A USB4 or Thunderbolt controller behind a bridge with such a window is
not found until the window is closed. Device Manager then shows the bridge
with "This device cannot find enough free resources" (code 12). On such a
computer tick the Thunderbolt / USB4 box yourself (or use /thunderbolt).
That also ticks this one. The console says so when it sees such a bridge.
On Windows 2000 and XP it acts only when one processor runs. On a computer
with several, start them with /NUMPROC=1 in BOOT.INI if they need this. It
records what it did under
HKLM\SYSTEM\CurrentControlSet\Services\rdcupfw\Parameters (on 8, 8.1 and
10 under Services\rdcupff\Parameters). No 64-bit Windows is offered it. On
8, 8.1 and 10 it acts only at a full start: restart Windows after
installing or updating (with fast startup on, Shut down and power on is
not a full start).

If Windows 8, 8.1 or 10 stops at start after RDCUPFW.SYS was installed (its
file gone or damaged while a PCI root bus still names it, or Secure Boot
turned on, which keeps it from loading), Automatic Repair shows "Windows
couldn't load correctly" (or the stop reads INACCESSIBLE_BOOT_DEVICE). Its
Restore (System Restore) may give a working start back. With Secure Boot
turned on after the install, turning it off again in the firmware setup is
enough. Otherwise start the computer from the Windows setup DVD or USB stick
and choose Next, Repair your computer, Troubleshoot, Advanced options,
Command Prompt (where Automatic Repair offers Advanced options, the same
path is there). Type regedit. Select HKEY_LOCAL_MACHINE, then File, Load
Hive, open the system's Windows\System32\config\SYSTEM and give it any name;
its drive there need not be C: (dir C:\Windows shows whether it is). In that
hive read Select\Default for the control set the next start uses
(ControlSet00n), select that set's Enum key and search from it for rdcupff
(Edit, Find, Values and Data ticked), and remove the line rdcupff from every
UpperFilters that has it, keeping any other line (an UpperFilters left with
no line is fine). Find Next (F3) reaching the rdcupff service's own key,
outside Enum, means none is left. Then select the hive, choose File, Unload
Hive, and restart. Do not set the rdcupff service to disabled while a root
bus names it: that stops the start the same way. Without the filter the
windows above 4 GB are no longer closed: on a board that leaves them there,
set "Above 4G Decoding" off in the firmware setup for Windows to start, then
run Setup again with the box ticked.

The 32-bit Windows 10 before version 2004 is not offered RDCUPFW.SYS. On a
board that leaves the USB4 ports' windows above 4 GB, it cannot use the
devices behind those ports. An RDCUPFW.SYS that Setup placed there before
is removed. /rdcupfw and /nordcupfw are not accepted there.

On the 32-bit Vista, 7, 8, 8.1 and 10, set "Above 4G Decoding" off in the
computer's firmware setup where it offers that. With it on, those systems
can stop at start on a board with a lot of memory space above 4 GB, and
nothing here can help. With it off, RDCUPFW.SYS closes the windows the
firmware still leaves above 4 GB.

It uses only routines Windows documents for this. It is not devcon, and
this base package's own files include no Microsoft file.

The names in Device Manager: each USB 3 controller Setup knows is named
with its manufacturer and product, as in "USB 3 Controller (Renesas
uPD720202) (RDC)". Every install or update run writes that name (the device's
FriendlyName), even one that had nothing to reinstall, and the uninstall
removes it; a name you gave the controller yourself is kept. Installed
from the INF alone, a controller the table knows takes the same name on
Windows 98 SE, ME, 2000 and XP, and any other controller, or any on Vista
and later, the plain "USB 3 Controller (RDC)". Thunderbolt and USB4
controllers take theirs from the INF, as in "TB3 Controller (Intel
Titan Ridge) (RDC)" and "USB4 Router (Intel Meteor Lake) (RDC)" - TB2 and TB3
are Thunderbolt 2 and Thunderbolt 3.

Another manufacturer's driver: Setup leaves a USB 3 controller that another
manufacturer's driver runs as it is, unless you tick "Replace another
manufacturer's driver" on the Components page (shown only when there is
such a controller) or give INSTALL /console /takeover (on Windows 8, 8.1
and 10 with /usb; not on 98 SE and ME). Setup then replaces that driver
with RDC USB on each such controller, one at a time, and stops at the first
that fails; it leaves a controller the Windows disk is behind. USB
keyboards and mice on the controller stop working while it restarts, and
on 32-bit Vista and 7 until Windows restarts. A filter driver of that
manufacturer stays on the controller. The uninstall gives the controller
back to that driver while Windows still has it; Windows Update or the
manufacturer's software may also put it back.

On Windows 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1, Setup
offers the RDC USB 2.0 driver on eligible controllers and starts with
its box ticked. An existing Windows or third-party EHCI stack stays in
place.

To skip the USB 3 driver, untick it on the Components page. The UAS row
on Basic drivers starts selected where Windows needs the driver. The USB 2.0 and
Thunderbolt / USB4 choices still apply. To install the connection manager
alone, leave USB 2.0 unticked where the box can be changed, or run
INSTALL /console /cmonly. To install just the tools, leave USB 2.0 and
Thunderbolt / USB4 unticked too. On Windows 98 SE and ME Setup warns
when USB 3 is unticked: those systems have no USB 3 driver of their own.
On Windows 8, 8.1 and 10 the USB drivers are unticked by default,
Windows' own driver running the controllers; ticking them (or /usb)
replaces Windows' own on every xHCI controller, with a warning that
says so.
Windows 11 (build 22000 and later) is not supported: it has a USB4
connection manager of its own. Every box of the Components page is shown
on every system; one that does not apply there gets a warning when you
click Next, and Cancel on it takes you back to the page. See "Connection
manager only" below.

Which file
----------

  RDCUWIZ.EXE    the window: Windows 98 first edition, 98 SE, ME, 2000, XP, 32-bit Vista
                 to 10 (on 64-bit Windows it starts RDCUWZ64.EXE itself)
  RDCUWZ64.EXE   the window: Windows XP x64, and Vista x64 to 10 x64
  RDCUINST.EXE   the console tool, for scripts: 32-bit Windows
  RDCUIN64.EXE   the console tool: 64-bit Windows
  RDCUDI.EXE     Windows 95, 98 SE and ME only: the helper that installs a
                 driver on a device; run by the other two, never by you

SETUP.EXE, at the top of the package, starts the right window and ends at
once; offered drivers are under USBDRV by kind and Windows family. On 98 SE
and ME, Setup copies selected offers to USBDRV\98-ME in the install
folder and adds that folder to DevicePath if it fits. Uninstall removes
the entry and the copies. For Have Disk from the extracted download,
browse to the driver's own USBDRV folder.
INSTALL.BAT picks the right one and the right folder (98-me on 98 SE
and ME, nt-x86 on 32-bit 2000 to 10, nt-x64 on 64-bit Windows) and waits
for it. Either passes its arguments on (SETUP /uninstall, INSTALL /console
/list).

On Windows 98 first edition (4.10.1998), Setup stages 98-me\fe\rdcuxhci.inf
as rdcuxhci.inf beside the controller driver. This INF omits the usbui.dll
copy and its property-page entries.

The Setup window
----------------

Unzip the WHOLE package first: Setup runs only from its own tools\rdcuinst
folder of an unzipped package, and checks that every file of the driver
folder belongs to this release, this architecture and this build.

  Windows 98 SE, ME: double-click SETUP.EXE.
  Windows 2000, XP:  sign in as an administrator, then double-click
                     SETUP.EXE.
  Windows Vista to 10:
                     double-click SETUP.EXE and answer Yes when Windows
                     asks for an administrator's approval (once, for the
                     window; SETUP.EXE itself does not ask).

SETUP.EXE leaves no console window behind; INSTALL.BAT, double-clicked,
keeps one open until the window closes. If the window cannot be started (a
file missing, or the approval declined) SETUP.EXE says so in a message.

The window walks you through:

  Welcome          the system found, the log file, and what was
                   found: each supported device, its current driver
                   and what Setup will do, and any warning
  Components       the USB controller drivers,
                   Thunderbolt / USB4 support, the storage
                   drivers (98 SE only, where the download has them),
                   whether RDC USB Tree starts at
                   login (it is installed either way), the removal of what an
                   uninstalled xHCI98 left (where any was found), and
                   the install folder (Change folder...); a warning on
                   Next for a box that does not apply there.
                   Settings... opens the
                   USB settings (with the USB drivers ticked);
                   Advanced... there has the rest of them
  Thunderbolt and USB4
                   (only with Thunderbolt / USB4 support ticked)
                   RDCUPFW where the system supports it, whether
                   PCIe devices connect automatically (RdcUsbCmApprove),
                   and Thunderbolt networking.
                   Settings... opens one dialog with a tab for Thunderbolt;
                   Advanced... on a tab has the rest of its settings
  Summary          everything that will happen, the warnings again;
                   nothing is changed before you click Install
  Progress         each step as it runs; Cancel stops at the next step
  Steps            (98 SE and ME) a device Setup could not install
  Finish           the result, and Restart now or Restart later

Help (or F1) on every page opens a short window that says what each choice
on that page does and when to change it; its "Open the readme" button
opens this file.

Experimental support for Thunderbolt / USB4

With the RDC USB drivers selected, the box starts unticked on a new
install. On Windows 98 SE and ME it starts ticked if Setup finds a host
by its switch ports before Windows lists its router. With the RDC USB
drivers left out on a new install, Setup ticks the box when it finds an
NHI or a known switch or tunnel port. Otherwise the box starts unticked
unless /thunderbolt was given, or /cmonly was given on Windows 98 SE
through 7. Where Intel's Thunderbolt driver runs the controller, the
box starts unticked unless /thunderbolt was given.

On an update with Intel's driver out of use, installed RDC Thunderbolt /
USB4 support also makes the box start ticked, even if Setup finds no
host. If Secure Boot is on, it suppresses that update default on 32-bit
Windows 8, 8.1 and 10. Setup greys out the box when the package has no
connection manager for this Windows. The line under the box says whether
Setup found a host.
Some machines only activate the controller if a
device is plugged in or via a BIOS setting, so tick it only if you are
sure this machine has one. With it, PCIe devices plugged into its ports
are connected automatically and can read and write to memory on this
machine: these systems have no Thunderbolt control panel to ask first, so
only plug in devices you trust. Where people you do not trust can reach
the port, choose "Do not connect PCIe devices" on the Thunderbolt and USB4
page (RdcUsbCmApprove 0); a device plugged in then gets no new PCIe
connection, and connections made before Windows starts are kept unless
RdcUsbCmPreOsCleanup is set. Unticked, a Thunderbolt driver already
installed is kept, and this package's is kept out of Windows' reach.

NVMe drives behind Thunderbolt or USB4 need an NVMe driver; this package
carries none.
On Windows 98 SE and ME, NVMENT ships its speed layer as NVMENTVS.VXD and
installs it through its own nvment9x.inf.

USB Mass Storage drivers (Windows 98 SE). The box starts ticked when
Setup can install the RDC storage driver (rdcumsc.sys). Signs of NUSB
storage leave the box unticked. Tick it to also install RDC's driver.
Windows may keep NUSB's binding for drives it already knows. When Windows'
INF folders hold USBSTOR.INF without USBNTMAP.INF, the storage report
can warn that Windows' own NTMAP.INF may take a new USB disk and stop
Windows. Setup leaves a step if USBSTOR.INF is still alone at the end
of the run.

Basic, Class and Manufacturer drivers. Setup copies all
drivers for this Windows to the install folder. Only the ticked drivers
are staged so Windows can install them automatically. For Have Disk or
Update Driver, browse to the driver's folder under USBDRV in the install
folder. Clear a choice later to keep the copy and withdraw staging.

Basic drivers start selected where Windows needs them. Setup offers UAS
on 98 SE, ME, 2000, XP, Vista and 7. Windows 8 and later use their own
UAS driver. Class drivers start ticked on a first install. Manufacturer
drivers start unticked. Setup lists matches for connected devices by name
and shows one box for the remaining Manufacturer drivers.

On 98 SE and ME, Setup puts the selected ordinary drivers in the shared
USBDRV\98-ME folder under the install folder and adds it to DevicePath
if it fits. If DevicePath has room only for the install root, Setup
keeps that entry and gives the shared folder for a manual search.
The storage front end and Realtek card reader stage separately.
On 2000 and later, Setup stages or pre-installs the ticked
drivers using Windows. Uninstall removes Setup's copies.

On Windows 98 SE, the USB printer port appears after you restart Windows
once the printer driver is installed.

Setup refuses /ext, /noext and the /wdmfree and /wdmnonfree forms.
The /drv:<id> and /nodrv:<id> switches take function-driver IDs.

Switches the window takes: /uninstall (the uninstall, below), /to path (the
install folder, preselected), /thunderbolt, /rdcupfw and /nordcupfw (98 SE, ME, 2000,
XP and the 32-bit Vista to 10: RDCUPFW.VXD or RDCUPFW.SYS, which finds
controllers and devices above 4 GB, ticked or unticked; /rdcupfw only with
/thunderbolt or /cmonly), /tbnet and /notbnet (Thunderbolt networking ticked
or unticked), /faster and
/nofaster (the "can run faster" notification on or off),
/notray, /nouas,
/allclass (select all eligible offered function drivers from USBDRV),
/takeover (the box that replaces another manufacturer's driver, ticked),
/xhci and /noxhci (the box of the USB 3 controllers, ticked or unticked;
/xhci is /usb), /uhci and /ohci (refused: this package has no driver for
those controllers on this Windows), /nouhci and /noohci (accepted; they
change nothing), /ehci (selects the USB 2.0 driver where Setup offers it;
refused elsewhere except to keep the RDC driver during a handback to
Windows' own driver),
/noehci (leaves the USB 2.0 driver out; if the RDC EHCI driver already runs
a controller, Setup stops and asks you to run INSTALL.BAT /uninstall),
/storage, /nostorage, /cmonly, /usb, /set Name=Value
(a setting, preselected), /defaults (every setting kept as it is; not with
/set), /force (reinstall this release, or go back to it from a newer one),
/allowunsteady (continue unattended if the first device tree does not
settle, on NT install and uninstall or 98 SE and ME install; Windows
may still be setting up a device, and Setup could install over it),
/restage (Vista to 10: replace the driver files Windows has stored for this
package), /leftovers (the box that removes what an uninstalled xHCI98 left,
ticked; never what Windows or NUSB uses; unattended, the one way they are
removed), /log path.

On the Windows 98 to 10 route, /tbnet requires /thunderbolt or /cmonly.

Unattended: /unattended, or /yes, runs the window with no page and no
message. Every choice is the switches' or its default, as INSTALL /console
/yes takes it; every line goes to the log; the window ends with the exit code
(below). INSTALL /unattended waits for it and ends with that code; SETUP.EXE
ends at once. Not with /list, /devices, /eject or /dir. On Windows 98 and ME it
stops before any change where Windows would ask for the Windows CD
(usbd.sys is missing, or usbui.dll is missing on 98 SE or ME, and no setup
files are at Windows' source path). It stops waiting for a dialog after
15 minutes, leaving it running:
Setup then starts no other run until that installer has ended. Where
xHCI98 is installed it upgrades it only with /upgrade; without the switch
it stops, exit 5, before any change. The xHCI98 upgrade proceeds without
checking which controller serves the Windows disk.

On Windows XP, the default unsigned-driver policy (Warn) can pause the
run at Windows' "Software Installation" Logo prompt, including with
/unattended /upgrade. Click Continue Anyway for each unsigned driver
Windows asks about, or set the driver signing policy to Ignore before
starting Setup. Setup never changes that policy.

On Windows 2000 and XP, have the Windows installation source available if
usbd.sys is missing. During EHCI installation, Windows can prompt for its
installation media and wait for a response, even in an unattended run.

The console tool
----------------

  INSTALL /console              shows what it will do, asks the questions
                                below, then asks once before it changes
                                anything: Y or Enter continues, N cancels
  INSTALL /console /list        shows what it would do; changes nothing,
                                asks nothing, writes no log
  INSTALL /console /yes         asks nothing, and keeps every setting
                                /set does not name; it still waits
                                for Enter at the end (/nopause: it
                                does not)
  INSTALL /console /uninstall   removes the drivers (see below)
  RDCUINST.EXE /dir 98-me       the console tool run directly names its
                                package folder: 98-me on 98 SE and ME,
                                nt-x86 on 32-bit 2000 to 10, nt-x64 for
                                RDCUIN64.EXE; another Windows' folder is
                                not accepted; without /dir it takes its
                                own Windows' folder
  INSTALL /console /thunderbolt installs the experimental Thunderbolt / USB4
                                support without asking. Without this
                                switch, Enter or /yes takes the default
                                when the console offers a choice. With
                                the USB drivers left out, 98 SE through
                                7 includes the support without asking
                                if a controller or known port is found,
                                the RDC support is already installed or
                                /cmonly was given on Windows 98 SE
                                through 7, where Intel's driver is out
                                of use. On 8, 8.1 and 10 with
                                the USB drivers left out, finding a
                                controller or known port makes the
                                default Y.
                                On 98 SE and ME, finding a host by its
                                switch ports before Windows lists its
                                router also makes the default Y.
                                Installed RDC Thunderbolt / USB4 support
                                also makes the default Y. If Secure Boot
                                is on, it suppresses that update default
                                on 32-bit Windows 8, 8.1 and 10. The
                                default is N over Intel's driver.
  INSTALL /console /cmonly      installs only the Thunderbolt / USB4
                                connection manager, without the
                                USB drivers (with a warning on 98 SE and
                                ME); on 8, 8.1 and 10 it keeps installed
                                USB drivers as they are, and the console
                                asks about the connection manager as
                                without it
  INSTALL /console /usb         Windows 8, 8.1 and 10: installs the USB
                                drivers too, over Windows' own
  INSTALL /console /thunderbolt /tbnet
                                turns Thunderbolt networking on without
                                asking;
                                without /tbnet the console asks, Enter
                                and /yes for N on a new install and for
                                the choice in force on an update
  INSTALL /console /notbnet     turns it off; the driver stays installed
  INSTALL /console /nouas       installs without the UAS disk driver
                                (rdcuas.sys); an installed one is
                                kept
  INSTALL /console /takeover    replaces another manufacturer's driver on
                                USB 3 controllers, one at a time (not on
                                98 SE and ME; on 8, 8.1 and 10 with
                                /usb); without it they keep that driver
  INSTALL /console /storage     selects RDC storage on Windows 98 SE where
                                offered; /nostorage clears the choice.
                                With complete NUSB storage, both switches
                                are ignored and recorded in the log.
  INSTALL /console /notray      installs without starting RDC USB Tree
                                at login
  INSTALL /console /faster      turns the "can run faster" notification
                                on;
                                /nofaster turns it off (each user's own
                                choice in the USB Tree overrides it)
  INSTALL /console /to path     installs the RDC USB tools in that
                                folder without asking

Its other switches are the window's, and /nopause (no Enter at the end, for
scripts). On Windows 98 SE and ME, INSTALL.BAT takes eight arguments at
most, seven after /console, and COMMAND.COM splits them at = and at commas:
/set Name=Value counts as three. With more it does not run a shortened
command: it stops with exit code 1. Run TOOLS\RDCUINST\RDCUINST.EXE
/dir 98-me with the same arguments instead for a longer one. On 98 SE and ME
the console tool installs each device through the helper too; a Windows
dialog may open (the Windows CD for usbd.sys): answer it as below.

The script installer
--------------------

TOOLS\RDCUINST\RDCUSCR.EXE runs the install, update or uninstall as INSTALL
/console /yes /nopause does, with the same switches: it never asks and never
waits for Enter, prints what the console prints, writes the same log and ends
with the same exit code. /list shows what it would do; /set Name=Value
changes a setting. Not /devices or /eject: the USB Tree lists the devices
(RDCUTR32 /devices) and stops one (RDCUTR32 /eject "id=<instance id>").
Where xHCI98 is installed, give /upgrade to replace it; without the switch
it stops, exit 5, before any change. On 64-bit Windows it runs RDCUSC64.EXE,
beside it, and ends with its exit code.

The connection manager alone
----------------------------

What it gives on a computer whose USB 3 driver is another one (Windows'
own on 8, 8.1 and 10): the Thunderbolt / USB4 controllers are run by this
package's connection manager - the devices are approved (see
RdcUsbCmApprove), connected and disconnected - and what a device brings is
driven by whatever driver Windows has for it: an NVMe drive by an NVMe
driver (Windows 8.1 and 10 have their own; Windows 8 has none), the USB
controller inside a dock by Windows' own USB 3 driver on 8,
8.1 and 10 (on 2000 to 7 by another manufacturer's driver only where it
supports that controller), and the USB devices of a USB4 port's USB 3
connection on the computer's own USB controller. Safely Remove (RDC USB
Tree, INSTALL /console /eject) works as with the whole package. The connection
manager needs nothing of rdcuxhci.sys.

A connection-manager-only run keeps installed RDC USB controller drivers.
To go from the whole package to the connection manager alone, uninstall
(Add/Remove Programs, or INSTALL /console /uninstall) and install again
with the USB 3 and USB 2.0 driver boxes unticked where offered, or run
INSTALL /console /cmonly. To add the controller drivers, run Setup again
with their boxes ticked where offered. Add/Remove Programs lists one entry
either way, named for what is installed.

On Windows 8, 8.1 and 10, the RDC USB drivers start unticked on a new
install when Windows' own driver runs the xHCI controllers. On an
update, the box starts ticked if Setup can read the xHCI controllers,
this package's driver runs one, and no other driver runs or has failed
on any of them. With the RDC USB drivers left out, Setup selects the
connection manager as described above.

When another driver runs every USB 3 controller, the box names the shared
driver by provider, service and INF where the details fit. This includes
a manufacturer's driver on Windows 8, 8.1 and 10 and the recognised
Microsoft backport on Windows 7. For USB 3, the label "Windows' own
driver" applies to the built-in driver on Windows 8, 8.1 and 10.
When ticking the USB 3 box stores the RDC driver for later, the line
under it says that the controllers keep their current driver. To switch
one, use Device Manager (Update Driver). The console plan gives the same
information.

Clear the Thunderbolt / USB4 box or answer N in the console and Setup
installs only the RDC USB tools. Setup admits every
release of Windows 10, 1507 to 22H2 and the LTSC releases, and Windows
Server 2016, 2019 and 2022, which it treats as Windows 10; Windows 11 is
not supported. Should an uninstall with the USB drivers stop part-way, it
says so: restart and run it again. When Setup asks for a restart, use
Restart, not Shut down: Windows 8's and 10's Shut down does not restart
the drivers. Windows 10 has no Thunderbolt or USB4 driver of its own (USB4
support came with Windows 11), but many computers come with Intel's
Thunderbolt driver. Where it runs the Thunderbolt controller, Setup says
so and leaves the Thunderbolt support unticked (the console asks, N the
default); ticked (/thunderbolt), it replaces Intel's driver on that
controller after a warning. The uninstall gives the controller back to
Intel's driver, and Windows Update may also put Intel's driver back.

On 64-bit Windows 8, 8.1 and 10 this package's drivers, being test-signed,
load in test-signing mode, which those systems let you turn on only with
Secure Boot off in the computer's firmware setup, or on a start with
driver signature enforcement disabled (Advanced startup, Troubleshoot,
Advanced options, Startup Settings, 7). They are not Microsoft-signed. The
64-bit package has a catalog for each driver (rdcuxhci.cat and the others),
signed with the same test certificate: in test-signing mode these systems
do not install a 64-bit driver package without one, so keep the .cat files
beside the INFs. With Secure Boot on, Windows 10 from 1607 loads only
drivers Microsoft has signed (and some older cross-signed ones), and
Windows 8, 8.1 and 10 block unsigned drivers on 32-bit too.

The connection manager on 64-bit Vista, 7, 8, 8.1 and 10. Setup requires
a test-signed package and accepts a start in test-signing mode or with
driver signature enforcement disabled. Windows makes the connection
manager a boot driver when it installs its filter on a PCI bridge.
Setup sets it back to start on demand where it can; the mark service
does the same after an install Setup did not run. If the Windows boot
disk is below a device with the filter, the manager remains a boot
driver and Setup says so. Windows can also make it a boot driver again,
for example when you hot-plug a Thunderbolt device on a new bridge.
A normal boot with signature enforcement on and test-signing mode off
then does not finish. Keep Secure Boot off and keep test-signing mode
on (bcdedit /set testsigning on), or choose Disable Driver Signature
Enforcement at every boot (F8 on Vista and 7; on 8 to 10 Advanced
startup, Troubleshoot, Advanced options, Startup Settings, 7).

While the manager starts on demand, a boot with enforcement on and
test-signing off can reach the desktop with the Thunderbolt devices
and this package's USB controllers at Code 52 (Code 39 on Vista).
If a boot stops in Automatic Repair or undoes the install, start with
enforcement disabled, turn test-signing mode on, restart and run
Setup again.

Where Setup reads Secure Boot as on (Windows 8, 8.1 and 10), it stops
before changing anything when the USB drivers are ticked (Windows would
load none of them, and every USB 3 controller, the keyboard's and mouse's
included, would stop working) and the connection manager on 32-bit Windows
(Windows would not load it, and Windows makes it a boot driver while it
installs its filter: a start then would stop in Automatic Repair), as it
already does for the connection manager on 64-bit Windows. Turn Secure
Boot off in the computer's firmware setup first. On 64-bit Windows 10 it
also reads whether memory integrity (Windows Security, Device security,
Core isolation) is turned on, and if it is, says that Windows blocks a
driver it finds incompatible.

Before you start
----------------

USB keyboards and mice on this controller stop working for a moment while
it is updated. Have a keyboard/mouse that uses alternative connections like
PS/2.

On Windows 98 SE and ME, Windows' Add New Hardware wizard opens for the
controller's devices after it starts: click Next, Next, Finish. The
wizard copies staged RDC files from the install folder. Finish every
wizard, even if it finds no driver. On 98 SE a cancelled wizard hides
its device until Windows restarts.
Before the devices, and again between them, it asks you to finish any such
wizard when it sees one of those wizards open, or when it cannot look; on
a Windows not in English (whose wizards' titles it does not know), or
whose language it cannot read, it also asks once before the first device.
/yes asks nothing.

If asked for the Windows CD (Windows' own files, such as usbd.sys), insert
it and type its WIN98 folder (WIN9X on ME) with your CD drive's letter,
for example E:\WIN98; the prompt offers D:\WIN98 whatever your drive is.
If the files are on the hard disk, use the folder Windows was installed
from. Common locations are C:\WINDOWS\OPTIONS\CABS on Windows 98 SE
and C:\WINDOWS\OPTIONS\INSTALL on ME.

On Vista x64 and 7 x64 the host drivers are test-signed: they load in
test-signing mode (bcdedit /set testsigning on, then restart) or on a
start where F8 chose "Disable Driver Signature Enforcement"; on 8, 8.1 and
10 x64 test-signing mode needs Secure Boot off first (above). Setup
checks the current boot options and leaves them alone. For Thunderbolt /
USB4 on 64-bit Vista to 10, the boot-driver requirements are above.

The rdc-usb-function-drivers project signs the pinned x64 UAS, MIDI and
audio drivers. Enable Test Mode on Vista through 10 x64. Setup
verifies and adds the shared
USBDRV\rdc-usb-function-drivers.cer to the machine Root and
TrustedPublisher stores when it installs UAS or you select one of
the other signed offers.

Known issue on Windows 98 SE
--------------------------

On Windows 98 SE, connect your USB drives and docks before running
Setup so Setup can bind them. If a drive was used with xHCI98 before,
Windows may keep its old driver entry. In Device Manager, remove that
drive or use Update Driver and point it at C:\RDCUSB\USBDRV\98-ME,
then restart. Do not remove the device that holds the Windows drive.

On Windows 98 SE and ME, a UAS disk can bind without a drive letter
(issue 0064). Setup 0.1.2.0 reports disconnected USB bindings and offers
to clear verified stale bindings.

1. Keep the dock and drive connected. Check CompatibleIDs under
   HKLM\Enum\USB and check the current driver in Device Manager.
   Prot_62 identifies UAS. For Prot_50, use a Bulk-Only driver.
2. For a UAS device, choose Update Driver in Device Manager and browse
   for rdcuas.inf in USBDRV\98-ME under the install folder. Restart.
3. For the RDCUUAS\IosDisk child, use the hardware wizard or Update
   Driver with rdcuasio.inf from the same folder, then restart again.
   The child may appear under Other devices with a yellow mark.
4. If the disk still has no letter, check that it has an MBR and a
   FAT16 or FAT32 partition.

If the local INFs are missing, use the 98-ME folder of the extracted
download. Keep the device that holds the Windows drive.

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

The options
-----------

The Settings dialogs' tabs (and the console's questions) show a few of the
driver's settings, each only where the hardware it affects is present,
with the current value, each allowed value with what it means, and the
default. Only the settings you change are saved, for all controllers
(HKLM\System\CurrentControlSet\Services\RdcUsb), which every controller's
driver reads first; both places are shown where they differ. They are
RdcUsbIntelPortSwitch (only with an Intel 7-, 8- or 9-series controller),
RdcUsbSilentInstall (Windows 98 SE and ME only, off by default: on installs
new USB devices of common kinds without the wizard), RdcUsbCmMode, RdcUsbCmApprove and
RdcUsbCmSafeEject (with the Thunderbolt support), and
RdcUsbCmAsm4242Structural (98 SE and ME, with an ASMedia ASM4242 whose
firmware Setup does not know as a known build). SETTINGS.TXT, at the root
of the download, says what each does. A change takes effect at the
driver's next start; with RdcUsbIntelPortSwitch on, on Windows 2000 and
later, the shared connectors can move at a later start of Windows, once
Windows Setup has finished and Windows has been restarted since the
switchover was first turned on (SETTINGS.TXT says when). Advanced...
on each tab has the settings to change only if the release notes advise
it. On the USB tab: RdcUsbIntelPortSwitchSetup (with an Intel 7-, 8- or
9-series controller), RdcUsbInterruptMode,
RdcUsbLinkKeep, RdcUsbSsFlapFallback, RdcUsbUsb2FlapGuard,
RdcUsbUsb2FlapCount, RdcUsbUsb2FlapWindowMs, RdcUsbUsb2FlapBackoffMs,
RdcUsbResumeKeep, RdcUsbUsb2Bos,
RdcUsbXhciImodInterval250ns, the driver's log (RdcUsbLogVerbosity,
RdcUsbLogDebugView), the polling periods (RdcUsbPollIdleMs, RdcUsbPollActiveMs)
and RdcUsbPollFineTimer on 2000 to 7,
RdcUsbSelectiveSuspend, RdcUsbForceBulkOnly, RdcUsbBulkOnlyOwnId,
RdcUsbFastPollFsLs, RdcUsbMaxTransferKB, RdcUsbWideMap on 2000 to 7, and the
first report's waits (RdcUsbFirstEnumWaitMs, RdcUsbFirstEnumPortMs). On the
Thunderbolt tab:
RdcUsbCmRingInterrupt, RdcUsbCmReenum, RdcUsbCmUsb3Tunnel,
RdcUsbCmLaneBonding, RdcUsbCmPreOsCleanup, RdcUsbCmUsb4V2, the connection
manager's period, its waits and its log, RdcUsbCmBridgeNumbering,
RdcUsbCmNoIrqStart and RDCUPFW.VXD's RdcUsbPfwNhiLine on 98 SE and ME,
RdcUsbCmBridgeReq on 2000 and XP, and the
mark service's Restart on 2000 to 10. A value of another system is shown
greyed. The console sets them only with /set Name=Value. The drivers' own
install writes each value SETTINGS.TXT lists at its default
where it is missing, so it is already in the controller's key, every
value the drivers read (each on the systems that read it:
RdcUsbCmBridgeNumbering and RdcUsbCmNoIrqStart on 98 SE and ME alone,
RdcUsbCmBridgeReq on 2000 and XP); RdcUsbCmTunnelBridge is written as "auto",
the driver's own finding of the tunnel ports. A value you set is never
written over.

When Windows starts installing a device by itself while Setup runs (a
Found New Hardware window, perhaps behind Setup's), Setup waits for it (up
to 10 minutes) and then continues; answer that window. It never installs a
device while Windows' own install of it is under way.

At the end it says "Done. Please restart Windows now." (exit code 3) when
it changed anything and finished, "Not everything is done" when it stopped
with steps left for you (follow those first), and "No changes were made."
when it changed nothing. The window then offers to restart Windows; the
console tool never does.

The install directory
---------------------

Setup asks where to install the RDC USB tools: RDC USB Tree (RDCUTR32.EXE,
or RDCUTR64.EXE on 64-bit Windows), which starts at login, Setup itself,
which Add/Remove Programs runs to remove the package, and on Windows 98 SE
and ME the package's drivers (the INF and SYS files), which Windows'
hardware wizard searches. An update replaces them all at once; a file of
the same name that Setup did not put there stops it, and the uninstall
removes only what Setup put there. The default is C:\RDCUSB on the drive
Windows is on, or, on an update, the folder an earlier install used.

The folder must be a full path on a local hard disk, not a drive's root,
not inside the Windows folder and not inside the package. On Windows 98 SE
and ME each folder name must be a short (8.3) name with no spaces, because
the hardware wizard uses that folder for the staged drivers. Setup creates the folder if
it is missing, and records it in the registry (HKLM\Software\RdcUsb,
InstallDir) so that an update and the uninstall find it.

An earlier test build put the tools in C:\WINDOWS\XHCI98 (your Windows
folder). An update offers that folder as the default; choose another and
Setup moves them: it closes RDC USB Tree, copies it to the new folder,
points its start at login there, then deletes the old copy and, if it is
empty, the old folder. If RDC USB Tree does not close, nothing is moved
and Setup says to close it and run INSTALL again. On Windows 2000 to 7 the
package copies the drivers are installed from are kept in
C:\WINDOWS\XHCI98, because Windows remembers that place.

Thunderbolt and USB4 devices
----------------------------

  INSTALL /console /devices  shows the Thunderbolt / USB4 devices
                             plugged in now, and the Windows devices behind
                             each, with their drivers; changes nothing
  INSTALL /console /eject    lists them, asks which, and removes it safely
  INSTALL /console /eject 2  the same for device 2 of the list
  INSTALL /console /eject id=<instance id> /yes
                             for scripts: the device with that instance
                             id, as /devices prints it, with no question

Windows 98 SE and ME: to remove a Thunderbolt or USB4 device safely, use
RDC USB Tree or INSTALL /console /eject; these systems have no other
way. If a program has a file open on the device, Windows declines and
nothing changes: close it and try again. When the tool says "You can now
unplug the device.", unplug it. Until then, Device Manager's Refresh can
start it again. A drive the BIOS set up at power-on (MS-DOS compatibility
mode) is not ejected: shut Windows down before you unplug it.

Windows 2000 to 7: Safely Remove Hardware works as usual; /eject also asks
Windows to stop a device it does not list. Run it as an administrator on
2000 and XP.

Exit codes for these: 0 listed, or ejected; 1 cancelled or could not
continue (or Windows answered that the device is gone or cannot be
removed), nothing changed; 2 Windows began to stop the device and could
not finish - shut Windows down before unplugging it; 4 Windows declined
because the device is in use, nothing changed.

The text can be saved to a file as well (INSTALL /console /eject >
EJECT.TXT): the questions still show on the screen, and the file gets the
same text.

Uninstall
---------

Add/Remove Programs (Control Panel) lists the package as "RDC USB 3
drivers" with its version ("RDC USB Thunderbolt 3 / USB4 connection
manager" when that is all it installed); Remove there runs Setup's
uninstall (INSTALL /uninstall does the same, and INSTALL /console
/uninstall in the console). Windows 95 and NT 3.1 to 4.0 have no entry
there: run SETUP.EXE /uninstall from the unzipped package. Setup first warns that if xHCI is your only USB
controller, USB keyboards and mice will stop working until another driver
is installed, and continues only when you tick that you have another
keyboard/mouse or accept it (the console: when you type REMOVE). It
removes, in this order and stopping at the first step that fails or waits
for a restart: on Windows 2000 to 7 this package's filter from a
Thunderbolt port, every device entry of the package, its INFs, its
services and its files; on Windows 98 SE and ME every device entry through
the helper, then the package copy and its search path, the INF copies
Windows kept and the driver files. Then the RDC USB tools and Setup, the
settings it saved, its records in the registry, the Add/Remove Programs
entry and the install folder if nothing else is in it.

On 32-bit Windows 2000 and XP, run the uninstall once.
If Setup asks you to restart to finish the removal automatically, restart
Windows. Removal continues before logon. A later step can need a further
restart. The Add/Remove Programs entry stays while the removal is
pending, and its Comments value tells you to restart. If automatic
removal could not finish, restart Windows if needed, then run
INSTALL.BAT /uninstall again and follow the steps it gives.

When Setup stops and asks you to run the uninstall again, it keeps its
records and the Add/Remove Programs entry for the retry. The entry can
read "(incomplete: run again)". Restart Windows if Setup asked, then run
the uninstall again to continue. Windows
usbd.sys and usbui.dll are kept together with other drivers, and no other
USB driver that was there before is put back: Windows will look for a
driver for the controller on next boot.

Removed from Add/Remove Programs, Setup runs from a copy of itself in a
new folder of its own under TEMP (named RDCU and a number), so the install
folder can be removed. On Windows 2000 and later the Setup you started
waits for that copy, ends with its exit code and deletes it; the install
folder goes at the restart. On 98 SE and ME it ends at once and the copy
stays (a few hundred kilobytes) for you or a disk cleanup to delete; to
get the uninstall's exit code there, run /uninstall from the package's
Setup instead.

Exit codes
----------

  0  done, nothing needed a change (or /list)
  1  cancelled or could not continue; nothing was changed
  2  something failed; the screen and the log say what was done
  3  done, something changed; restart Windows (and run SETUP.EXE again
     after it if it says so)
  4  done as far as Setup can; it said what is left for you
  5  xHCI98 is installed, or Setup could not read whether it is: the run
     upgrades it with /upgrade; without, nothing was changed

INSTALL /console, and INSTALL without it (which waits for the window),
return the code to a script. SETUP.EXE does not wait: it returns 0 once
the window is started and 1 when it could not start it; the window's
result is on its Finish page and in the log.

The log
-------

Every run except /list adds to RDCUINST.LOG at the root of the system
drive (C:\RDCUINST.LOG on most machines). On 98 SE and ME, if that file
cannot be written, the log goes to RDCUINST.LOG in the temp folder
instead. Setup shows the path it used. Attach the file to a bug report
about an install.
