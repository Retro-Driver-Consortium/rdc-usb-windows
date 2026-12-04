# The upgrade from xHCI98

Setup can replace an installed xHCI98 in place, so that a machine already
running xHCI98's USB drivers does not have to uninstall them first. This
document says what the upgrade does, what it keeps, and the ways back
Windows itself has.

## What the upgrade does

Where Setup finds xHCI98 installed, each front end shows the upgrade and
asks before anything is changed: the window has a page of its own, the
console prints the same plan and asks its question, and the unattended
mode and the script installer need the `/upgrade` switch to go on. Without
the switch those two stop as Setup did before, exit 5, naming nothing
changed. Where a part of xHCI98 is installed that this package has no
replacement for, Setup stops, exit 5, and names the part. The xHCI98 upgrade
proceeds without checking which controller serves the Windows disk.

On Windows 98 SE, Windows may show **Insert Disk** during the first stage and ask for `usbd.sys`; xHCI98's own install asks for the same file. See [When Windows asks for its installation files](install.md#windows-installation-files).

The upgrade runs in two stages with one restart between them.

- Before the restart, Setup copies and stages this package, keeps xHCI98's
  settings in its journal, puts this package's drivers on each USB
  controller xHCI98 serves (never removing xHCI98's first), keeps xHCI98's
  boot and automatic services from starting, closes xHCI98's USB Tree and
  takes its value at login out, and takes xHCI98's entry out of Add/Remove
  Programs. xHCI98's files, INFs and service keys are kept, so that the
  machine can go back. Setup then asks for a restart (exit 3).
- After the restart, before anyone logs on, Setup's finishing step checks
  that this package's drivers serve every controller it moved and that
  nothing of xHCI98's runs. When that passes, it removes what xHCI98
  installed, in the order of xHCI98's own uninstall. When the check fails,
  it puts xHCI98 back instead.

While a USB controller changes driver, the USB keyboard and mouse on that
controller stop for a moment and come back on the new driver.

## What the upgrade keeps

These are never changed by the upgrade:

- Windows' own `usbd.sys` and `usbui.dll`, and the `SilentClasses` list
  under `Services\USB`, which xHCI98 and NUSB share with Windows.
- Stor98, xHCI98's bundled NVMe driver, its service, files, INF, devices
  and records.
- NUSB's storage files on Windows 98 SE.
- The USB Tree's per-user settings.
- The test-signing boot option.

xHCI98's settings are not carried across. Before anything of xHCI98's is
changed, every setting of its (a value whose name begins `Xhci`, and the
Tree's `TrayFasterNotice`) is written to the log:
those in a controller's own key that differ from the default xHCI98's INF
writes there, and those in xHCI98's machine-wide, mark service, filter and
Tree notice keys (no INF writes those, so a value there was set). Each is
given with its scope and its name, its value as it was, whole, and this
project's name where one exists, so that a user who had tuned a value can
set it again in this project's USB Tree. A number (a value of exactly four
bytes of the number type) is written as its digits; a string (the plain
string type, not an expandable one) that is not empty, holds only printable
characters and no double quote, has no space at either end and ends with
exactly one terminating character, between double quotes; any other value
(an expandable string, a string that is none of those things, binary data)
as its registry type's number, a colon and its bytes in hex. A name of other
characters than letters, digits and `_` is written as `#` and its bytes in hex. A long value goes on over lines
that begin `(continued)`. If Setup cannot read every one of these settings, or cannot
write them to the log, it stops before changing anything of xHCI98's, and
says so. The result of the upgrade names the log.

## The ways back

xHCI98's files and INFs are kept until the check after the restart passes,
so Windows' own ways back work if the new drivers do not start.

- On Windows 2000 to 7, the Last Known Good Configuration takes the
  control set back to the last good start. Setup's finishing step then
  finds the controllers on xHCI98 and puts xHCI98 back.
- On Windows 98 SE, the registry's saved copies: start the registry
  checker from outside Windows and choose a saved copy to restore
  (`scanreg /restore`).
- On Windows ME and XP to 10, the restore point Setup makes before the
  upgrade.

Setup itself also puts xHCI98 back when its check after the restart fails:
each controller is given xHCI98's driver back from the INF it was bound to,
its settings restored, and this package removed. Setup keeps both packages
if it cannot verify the rollback. On Windows 98 SE and ME, a failed device
install during stage 1 can leave a controller without a driver. If Setup
reports that possibility, open **Device Manager**, select the controller and
use **Update Driver** to install xHCI98 or this package.
