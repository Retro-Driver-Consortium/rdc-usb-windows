# Using the drivers

See [Release notes](release-notes.md#the-systems) for the supported systems.

Windows 98 first edition supports ordinary USB, EHCI and USB4 networking. USB system disk boot is unavailable on that edition. On Windows 95 and Windows NT 3.1 to 4.0, install rdc-winwdm first.

- [Download readme for 0.2.4.0](readme-0.2.4.0.txt)
- [Download readme for 0.2.3.0](readme-0.2.3.0.txt)
- [Download readme for 0.2.2.0](readme-0.2.2.0.txt)
- [Download readme for 0.2.1.0](readme-0.2.1.0.txt)
- [Download readme for 0.2.0.0](readme-0.2.0.0.txt)
- [Download readme for 0.1.9.0](readme-0.1.9.0.txt)
- [Download readme for 0.1.8.0](readme-0.1.8.0.txt)
- [Release notes for 0.2.4.0](release-notes-0.2.4.0.md) cover changes and known limits.
- [Release notes for 0.2.3.0](release-notes-0.2.3.0.md) cover changes and known limits.
- [Release notes for 0.2.2.0](release-notes-0.2.2.0.md) cover changes and known limits.
- [Release notes for 0.2.1.0](release-notes-0.2.1.0.md) cover changes and known limits.
- [Release notes for 0.2.0.0](release-notes-0.2.0.0.md) cover changes and known limits.
- [Release notes for 0.1.9.0](release-notes-0.1.9.0.md) cover changes and known limits.
- [Release notes for 0.1.8.0](release-notes-0.1.8.0.md) cover changes and known limits.
- [Release notes for 0.1.7.0](release-notes-0.1.7.0.md) cover changes and known limits.
- [Release notes for 0.1.6.0](release-notes-0.1.6.0.md) cover changes and known limits.
- [Release notes for 0.1.2.0](release-notes-0.1.2.0.md) cover xHCI storage across standby and the Bulk-Only setting on upgrades.

Setting names use the `RdcUsb` prefix, with area prefixes such as `RdcUsbCm...`, `RdcUsbNet...` and `RdcUsbUas...`.

- [Installing from Windows Setup and from integrated install media](integration.md) covers the package folders, nLite, NTLite, DISM and the 64-bit test signature. The `noboot` download carries `txtsetup.oem` in `nt-x86` and `nt-x64` for [the F6 floppy](integration.md#the-f6-floppy) for Windows 2000, XP and Server 2003. The download carries no `BOOT` folder. The text-mode Setup media under `BOOT` apply only to builds that carry it.
- [Booting Windows from a USB disk](boot-usb.md) links to the download's [F6 floppy instructions](integration.md#the-f6-floppy). The other Setup driver media, including the NT 3.1 to 4.0 driver disk, and the installed-system converter are available only in builds that carry `BOOT`. The conversion and recovery steps apply to those builds.
- [Settings of the driver disk's boot piece for Windows NT](settings-ntboot.md) covers driver-disk settings for NT 3.1 to 4.0 under rdc-winwdm, converter settings and the [undo record](settings-ntboot.md#the-converter-undo-record) for Windows 2000, XP and Server 2003, and planner recipes for systems whose installed-system conversion is refused. All apply to builds that carry `BOOT`.
- [Installing with the Setup window](install.md): the graphical installer's pages and choices, the controllers it offers, the settings and log, the checks before any change, and the differences on Windows 98 SE and ME.
- [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md): rdc-winwdm (1.7 or later on Windows 95, 1.5 or later on NT) installed first and found, never bundled, the package's `95` and `nt3-4` folders, the commands that install there, the stops, the limits inherited from rdc-winwdm, and the settings.
- [What each older system carries, and what it does not](older-systems.md): the features that work on Windows 95 and NT 3.1 to 4.0, and every feature each does not carry, each with its record.
- [UAS disk without a drive letter on Windows 98 SE or ME](release-notes.md#windows-98-se-and-me): Device Manager recovery steps.
- [Windows 9x QuickInstall](quickinstall.md): what this package does on a Windows 98 SE or ME installed with it.
- [USB storage](storage.md): the storage driver on Windows 95 and NT 3.1 to 4.0, and its `RdcUsbStorageMaxTransferKB` setting.
- [USB serial ports](serial-ports.md): the serial driver on Windows 95, 98, ME, 2000, 32-bit XP and NT 3.1 to 4.0, and its `RdcUsbSerial` settings.
- [Settings of the USB 3 controller driver](settings.md): every registry setting `rdcuxhci.sys` reads, where it is, its range and default, and what it does; and, under their names, the settings of the USB 2.0 controller driver, the connection manager, the PCI port filter, the safe-removal mark service, the UAS driver and USB4 networking.
- [Settings of the USB 2.0 controller driver for Windows 98 SE, ME, 2000 and XP](settings-ehci.md): every registry setting `rdcuehci.sys` reads, where it is, its default, and what it does.
- [Settings reference as plain text](settings.txt): the two settings pages above as one text file, `SETTINGS.TXT`, at the root of the download. It is made by `scripts/md2txt.py`; do not edit it by hand.
- [The USB 2.0 controller driver](ehci.md): what `rdcuehci.sys` is, which systems it is installed on, what it serves, Device Manager and the USB Tree, polling and the log, the companion controllers, and what it does not do.
- [The link-state channel, for authors of NVMe drivers](link-state-channel.md): what `rdcucm.sys` publishes of the connection to an NVMe drive behind a tunnel when `RdcUsbCmLinkState` is `1`, how a driver finds and reads it, and where the down statement is made.
- [Thunderbolt and USB4 devices](thunderbolt-usb4.md): which computers and controllers `rdcucm.sys` serves, the approval setting, safe removal, standby and hibernation, the parts that work beside it, USB4 networking, and NVMe drives behind a tunnel.
- [The install log](install-log.md): where each front end of the installer writes its log, with `/log` and without it, what is done when that file cannot be written, and what the log holds.
- [The unattended mode and the script installer](install-unattended.md): how the Setup window runs without its pages, the script installer `RDCUSCR.EXE` beside it, their switches and their exit codes.
- [Uninstalling, and the ways back](uninstall.md): the uninstall from Add/Remove Programs and its console switches, giving a controller back to Windows' own or another driver, what is left behind, the offer to remove an uninstalled xHCI98's leftovers, and Windows 10's own driver taking a controller back.
- [The upgrade from xHCI98](upgrade.md): what Setup does when it finds xHCI98 installed, what it keeps, and the ways back Windows itself has.
- [Controller names](controller-names.md): the names Device Manager shows for the controllers this project's drivers run, by PCI id, the Thunderbolt and USB4 host interfaces and the port filter's bridges.
- [Controllers this project's drivers take, and those they leave](controller-coexistence.md): which controllers the drivers take on each system and which they leave to another driver, the other USB stacks that stop the installer, and how to give a controller back or take one.
- [The USB Tree's command line](tree-command-line.md): the Tree's one-shot switches (list, eject, report, snapshot, settings) and their exit codes.
- [Release notes](release-notes.md): what the package carries beside xHCI98 and the known limitations carried from xHCI98 3.6.0.0 and the issues found here.
- [Troubleshooting](troubleshooting.md): known problems a user can meet, grouped by system, with the workaround or none known, and where the installer and driver logs are.
- [The USB Tree](usb-tree.md): the window, the notification-area icon and start at login, safe removal, the settings window and its search, the report, the snapshot and the quick save.
