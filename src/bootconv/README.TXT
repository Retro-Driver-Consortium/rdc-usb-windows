Boot from USB
=============

Extract the whole base download (zip 1), including SHA256.TXT. Keep the
BOOT folders together. The external-drivers download has no BOOT folder.
Use the ordinary driver folders for a normal driver installation.

USB Setup media and installed-system conversion for Windows NT 3.1 to
4.0 are planned for a later release. USB boot conversion for Windows
98 SE and ME is planned for release 2.

Windows                          BOOT\SETUP-NT   BOOT\IMAGES
NT 3.1                           NT31            RDCUNT31.IMG
NT 3.5 and 3.51                  NT35            RDCUNT35.IMG
NT 4.0                           NT4             RDCUNT4.IMG
NT 3.1 (xHCI)                    NT31X           RDCUN31X.IMG
NT 3.5 and 3.51 (xHCI)           NT35X           RDCUN35X.IMG
NT 4.0 (xHCI)                    NT4X            RDCUNT4X.IMG
2000 (x86)                       X86             RDCU2K.IMG
XP (x86)                         X86             RDCUXP.IMG
Server 2003 (x86)                X86             RDCU2003.IMG
XP x64 and Server 2003 x64        X64             RDCUX64.IMG

The first three rows serve EHCI. Each NT Setup set carries mass storage
and USB keyboard and mouse support. Choose the disk for the system and
its USB disk controller. All ready images are 1.44 MB (1474560 bytes).
EHCI images are always supplied. BOOT\IMAGES\NTSETUP.TXT lists which xHCI
images fit and are supplied. The converter uses the full provider in
BOOT\CONVERT\NT.

Creating a Setup driver disk
----------------------------

In the installer, choose Create a Setup driver disk on Components, or
on the Boot from USB page after ticking Show advanced settings. Select
the target system. For older NT, the system name includes the controller
(EHCI or xHCI). In unattended mode, use /boot:disk with the options shown
in INSTALL.BAT. You can also use the ready images above or assemble
local media with the repository scripts below.
Keep TXTSETUP.OEM at the root of the medium Windows Setup reads. Write
the image to a physical floppy or attach it as a virtual floppy when
Windows Setup reads drive A:. A folder on a stick can carry files to
another machine or an integration tool.

NT 3.1, 3.5 and 3.51: start Custom Setup, press S at the SCSI list, and
choose Other. NT 4.0: at mass-storage detection open the SCSI list,
press S and choose Other. Supply the driver disk from the table. Keep WDMHOST first and RDCUBOOT last among the
driver lines. RDCUBOOT.CAT stays alongside TXTSETUP.OEM.

For text-mode Setup onto a USB disk, use a local NT driver disk when
your CD supplies DISK.SYS. Add it as RDCUDISK.SYS at the root of the
local driver floppy. For local assembly, run scripts\make-nt-setup-disk.ps1
with -BootFamily set to the folder name from the table and -Package pointing to the
corresponding BOOT\SETUP-NT folder. Give the CD's I386 folder with
-CdI386 and a new output folder with -Out. Include -Image to also
make a floppy image. Keep the floppy inserted until Setup finds the
USB disk. RDCUDISK.SYS serves the Setup disk class if Disk is absent.
It stays outside the OEM and catalog and is used only by Setup. The NT
USB disk needs a BIOS multi() route. Keep it connected before starting
Windows from it.

2000, XP x86 and Server 2003 x86: use the corresponding ready image for
controller-only Setup. Press F6, then S, and choose
"RDC USB 3 Controller (32-bit Windows 2000/XP)".
For a USB system install, assemble full local media with the repository's
scripts\make-f6-floppy.ps1. Use -BootFamily X86, -Package pointing to
BOOT\SETUP-NT\X86, -CdI386 pointing to the matching CD's I386 folder and
-BootTarget w2k, xp or w2003. Use -Out for an image or -LocalFolder for a
new folder. The full local media include USBD.SY_, HIDCLASS.SY_,
HIDPARSE.SY_ and USBSTOR.SY_ and a new catalog. Press F6, then S, and
choose "RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)".
Keep USBSTOR at boot start through graphical Setup and device
reconfiguration. On XP, Installing Devices can reset it to demand start.

XP x64 and Server 2003 x64: use RDCUX64.IMG or the X64 folder. Press F6,
then S, and choose "RDC USB 3 Controller (Windows XP x64)". Catalog
membership checks the files on the disk. Windows applies its own
signature policy. Windows 98 SE and ME have no F6 image.

Preparing an installed Windows
------------------------------

Installed-system conversion is available for Windows 2000, XP and
Server 2003 x86, and for XP x64 and Server 2003 x64, with an eligible
xHCI controller. On x64 the launcher hands off to the native worker.
It checks the installed amd64 boot drivers, the USBSTOR INF and
service settings in Current and Default, and the package's xHCI boot
recipe and USBSTOR retention support. NT 3.1, 3.5, 3.51 and 4.0, and
98 SE and ME are refused before a conversion plan or changes.
On older NT, release 1 checks disk identity and explains where the controller or
storage-port check stops. No WDMHOST supplied in release 1 provides
the controller inventory. The USB-system upgrade guard still applies
when the controller and storage port can be verified.

Start the installed Windows by its current path and run as administrator:

  BOOT\CONVERT\RDCUBOOT.EXE /list

Use /controller:<BDF> when you must identify the controller by PCI
bus:device.function, for example /controller:00:1d.0. The plan shows
the running Windows disk, the selected present PCI controller, sources,
file changes and registry changes. It does not validate a destination
USB disk or trace its USB connection.

When the plan is right, use /convert in place of /list. Read the
warning and confirm the plan. Windows may stop before logon if the
USB boot path fails. Keep a separate way to start Windows and copy
the whole Windows\RDCUBAK directory to separate recovery media before
moving the disk. Keep the disk connected before starting Windows from
USB. You supply the firmware settings, boot loader and disk preparation.

The converter sets rdcuxhci and USBSTOR to boot start on both
architectures. On x86 it also sets rdcuhlpr to boot start. It uses the
installed Windows hub and storage files and leaves the start settings
of external Windows hub services alone.

Recovery
--------

These steps apply to conversions that created a restore record on
Windows 2000, XP or Server 2003 x86, or XP x64 or Server 2003 x64.
Start the same Windows by a path that does not need the USB drivers.
Use BOOT\CONVERT\RDCUBOOT.EXE on x86 or BOOT\CONVERT\X64\RDCUBOOT.EXE
on x64. Run /restore /list to see the reverse plan, then /restore to
confirm it. Restore uses the saved BOOT.RST and file backups, with a registry
copy of the undo record. Keep the executable and the whole RDCUBAK
directory. The conversion source files are unnecessary for restore.
If a later conversion archives a closed record, it reports the new
directory under %windir%\RDCBnnnn.
If conversion or restore is interrupted, finish /restore before trying
conversion again.
If undo refuses a later change or cannot finish, keep the backups and
the reported recovery information. If Windows cannot start by the saved
path, use the Windows version's recovery facilities to regain that path
before running the converter.

The converter exits 0 for a successful list, completed restore or no
change, 1 for syntax, 2 for a failure with completed rollback, 3 when a
restart is required, 4 for declined consent, 5 for refusal and 6 for
incomplete recovery.
