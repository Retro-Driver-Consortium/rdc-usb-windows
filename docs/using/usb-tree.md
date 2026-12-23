# The USB Tree

The RDC USB Tree shows every USB controller in the computer, with its hubs, ports and devices, and every Thunderbolt 3 or USB4 controller driven by the RDC USB Thunderbolt driver, with the devices connected through it.

It stops a USB stick or disk, or a device connected through a Thunderbolt or USB4 port, safely, so that you can unplug it. It sits in the notification area beside the clock and shows and changes the drivers' settings and logging levels.

It approves no Thunderbolt device and updates no firmware. It needs no administrator rights to start.

The program is `RDCUTR32.EXE` on Windows 98 SE, ME, 2000, XP, Server 2003 x86 and 32-bit Vista to 10, and `RDCUTR64.EXE` on Windows XP x64, Server 2003 x64 and 64-bit Vista to 10. `RDCUTR32.EXE` started on 64-bit Windows starts `RDCUTR64.EXE` from its own folder in its place. On NT 3.1 the full package supplies `RDCUTR31.EXE`, whose early-system Settings window also runs on NT 3.5. On Windows NT 3.5 to 4.0 and Windows 95 it is `RDCUTR32.EXE` too, with what "On Windows NT 3.1 to 4.0 and Windows 95" below says.

## The window

The window has two panes and a status bar. The left pane is the tree; the right pane shows the details of what you select there; the status bar counts the devices. The tree is one column, a line for each controller, hub, port or device; the right pane holds the selected item's fields. Drag the divider between the panes to move it. The window remembers its size, the divider's place and the View settings.

A right click on the tree opens the Action menu.

### The tree

The tree begins at "My Computer". Under it are "Thunderbolt and USB4", "USB" and, as its last item, "PCI and bridge diagnostics". Where some device entries could not be read whole, a note "(some device entries could not be read whole)" follows them.

"USB" holds every USB controller, each with its root hub, ports, hubs and devices.

Each line of the tree shows:

1. A controller's Device Manager name, then in brackets the driver that runs it. `(rdcuxhci)` is the RDC USB driver; for another driver it is that driver's own name, as `(usbehci)`. The name ends with its PCI ID; where the Tree knows the vendor, it is named, as " - Intel 8086:02ED". The USB controller inside a Thunderbolt chip reads " - Thunderbolt 3 controller's USB (8086:15C1)".
2. A root hub's ports and their kinds: "Root hub - 18 ports (14 USB 2.0, 4 USB 3)". Without a report from the hub it reads "Root hub - 18 ports"; with no ports, "Root hub".
3. A port's number and kind: "[Port 15, USB 3]". A USB 3 connector has one port of each kind. An empty port reads "(empty)".
4. A device's name and speed: "Low Speed", "Full Speed", "High Speed", "SuperSpeed" or "SuperSpeedPlus". A storage device is named by its disks and their drive letters, for example "USB Flash Disk (F:)".

A port that the driver put on hold ends " (on hold)".

A device that can be stopped is marked "[can be stopped]". One that Windows holds stopped until you unplug it is marked "[stopped - unplug it]".

Under an xHCI controller the RDC USB driver runs, there are a "Driver log (rdcuxhci)" item and a "PCI configuration" item. Under a USB 2.0 controller the RDC USB 2.0 driver runs, whatever its type, there is a "Driver log (rdcuehci)" item: that driver's log is one for all its controllers, so its lines are shown under the first of them, and each item shows its own controller's type, PCI ID and state. Under a Thunderbolt or USB4 controller, there are a "Driver log (rdcucm)" item, a "PCI configuration" item and a "Thunderbolt networking" item.

A controller that the RDC USB driver or the RDC USB 2.0 driver has not started, as one Device Manager shows at Code 10, is listed too, as `not started (Code 10)` after its name and driver, with no root hub. Its "Driver log" item, its details and the report show why the last start failed: the step, the status, the register window and the interrupt Windows gave it, and the driver's version, which the driver keeps in the controller's driver key (`RdcUsbStartFailure`, [Settings](settings.md), "What the driver writes itself").

On Windows 98 SE and ME, where Windows keeps the driver on the controller after the failed start, the item also shows the driver's log. On Windows 2000 and later, Windows removes the driver from a controller whose start failed, and the item shows the record. On Windows 98 SE and ME, a controller whose start the USB 2.0 driver put off until later in the boot, and then could not finish, stays started in Windows, and the item shows the driver's log. A controller that is disabled is listed the same way, with its own code.

"Thunderbolt and USB4" holds each controller driven by `rdcucm`. Its line gives the controller's Device Manager name, the connection manager's state in brackets and its stage, with "(not confirmed: eject unavailable)" or "(not current)" where one of these applies. A controller whose driver has not published its device list says so. With no such controller, the item reads "(no Thunderbolt or USB4 controller driven by rdcucm)".

Under a Thunderbolt or USB4 controller:

1. "Port N (bridge xx:xx.x): active" or "not active"; a port with nothing behind it ends ", no device".
2. A router: its name, its generation in brackets, and its approval state.
3. Three tunnels: "PCIe tunnel", "USB3 tunnel" and "DisplayPort tunnel", each with its state. The PCIe tunnel's line names the device that stops with it where the tool finds it.
4. The Windows devices behind each tunnel, when "Devices behind each tunnel" is ticked in the View menu (it is by default).

### The details pane

For a controller, the details begin "USB host controller (rdcuxhci)", or with the other driver's name in the brackets as its row shows it. Below are the door it was opened through, its root ports, its root hub, for an xHCI controller its "Specification:" line, and a "Device Manager entry" block: Description, Instance ID, Hardware ID, Driver, Driver key, Version, INF file, Matching ID, Provider, Status, Problem code and, where the system records them, Removable and PCI location. The entry ends with the memory and I/O ranges, the IRQ and, on Windows 2000 and later, the bus numbers Windows gave it. A device with a problem code also shows what it asked for.

"Specification:" gives the version of the xHCI specification the controller says it follows, as `xHCI 0.96`, `xHCI 1.00`, `xHCI 1.10` or `xHCI 1.20`, as `rdcuxhci` read it when it started the controller.

Where the test build's `RdcUsbQemuHciVersion` made the driver take another version, the line gives both: `xHCI 0.96 (set by RdcUsbQemuHciVersion; the controller reports xHCI 1.00)`.

A controller that answers FFFFh is not decoding, and the line says so. The driver gives the version at logging levels 1 and 2; at Off the line says it is not known. For an xHCI controller another driver runs, the line says the version is not known and, when the Tree can read its name, names that driver: the Tree cannot read the controller's registers itself. Save Report carries the same line.

For a USB port, the details give its connection state, its speed, what the port supports, the address, VID:PID, class, manufacturer, product, serial number, configuration, maximum power, open pipes and driver key. A storage device under `rdcuxhci` also shows "Transport:", the transport the controller chose for it, and a note where Windows bound the drive to another driver and what to do. A device's details end with its "Device Manager entry" block as for a controller. The device's "Safely Remove:" line says whether it can be stopped here, and "Devices that stop with it:" lists what stops with it.

With "Descriptors" ticked in the View menu, a selected USB device's device, configuration and BOS descriptors, its string descriptors and its open pipes are read and shown in full.

### The status bar

The status bar reads "N USB devices, N Thunderbolt/USB4 devices". It adds " - changed, press F5" when a device change was seen, and " - restart Windows to finish the driver update" while a running driver differs from its installed file.

For a USB controller the RDC USB driver runs, and for a Thunderbolt or USB4 controller, the Device Manager entry in the details says when the entry was installed from an older version's files than the driver that is running.

### The View menu

View shows or hides each part of the tree. "Thunderbolt and USB4", "USB controllers", "Other drivers' USB controllers", "Empty ports", "Devices behind each tunnel" and "Auto Refresh" are ticked by default. "Descriptors" is off by default.

View also holds "Start at login", "Warn when a device is removed unexpectedly", "Warn when a device can run faster", "Watch Windows' own USB ports too", "Logging level..." and "Settings...".

## A controller another driver runs

A controller this project's driver does not run is shown as that driver's own. The name in brackets is the driver read from the controller's device node: `rdcuxhci` for this project's; on Windows 2000 and later the node's service; on 98 SE and ME the driver from the node's driver key; either as `uhcd`, `usbuhci` or `usbehci`, or a manufacturer's driver by its own name. Where no driver was read, the name is "driver not read". The details' "Driver:" line carries the same name where one was read; the first line of the details carries the bracket's name either way.

View > "Other drivers' USB controllers" shows or hides every controller this project's driver does not run, whoever's driver that is. It is ticked by default. Under such a controller there is no Driver log item and no PCI configuration item, and an xHCI one's "Specification:" line says its version is not known.

## The notification-area icon

The tool's icon sits in the notification area, beside the clock.

- Click it for the devices you can stop, in two groups: "USB devices", then "Thunderbolt and USB4 devices". Each entry reads "Safely remove <name>", and is greyed with the reason where the device cannot be stopped now. With nothing to stop, the list reads "No device to stop". While the icon is red, a first item names what turned it red and opens the window on it.
- Double-click it to open the window. While the icon is red, the window opens on the device that turned it red.
- Right-click it for "Open", "Settings...", "About", "Quick save (report + snapshot)" and "Exit".

The icon says when a Thunderbolt or USB4 device is connected, is waiting to be approved, could not be approved or was disconnected, and when a controller stops answering. These are balloons on Windows ME, 2000 and later, and in the icon's tooltip on Windows 98 SE.

Sleep, hibernation and a stop of a controller are not reported as the controller not answering; a controller that does not start again after a sleep is.

Windows 98 SE has no balloons, so the tool shows a pop-up of its own beside the icon in their place, for each event a balloon reports elsewhere and for the outcome of a removal started from the icon. The pop-up takes no focus; it closes after 10 seconds, or by its close box or a right click; a click on it does what a click on a balloon does; several wait their turn.

The icon turns red while one of these holds: a controller that stopped answering, a Thunderbolt or USB4 device awaiting approval, a USB 3 device below USB 3 speed, or a High Speed device behind a Full Speed hub. The tooltip names the first.

"Warn when a device can run faster" is on by default on every Windows: Windows' own "can perform faster" notices do not appear under `rdcuxhci.sys`.

The following devices are named in a balloon (the tooltip on Windows 98 SE).

- A USB 3 device that runs slower than it can on a controller `rdcuxhci.sys` drives
  - on a USB 2.0 port
  - behind a USB 2.0 hub
  - fallen back to USB 2.0 in a USB 3 port
  - or a 10 Gbit/s device at 5 Gbit/s
- A High Speed device at Full Speed behind a Full Speed hub (one not itself behind a High Speed hub).

The icon turns red until every such device is reconnected at its speed or removed, except a 10 Gbit/s device at 5 Gbit/s, which is counted without turning it red.

A hub is never listed itself.

A click on the balloon gives each device's port and hub, the speed it runs at and the speed it can, and what to try; a click opens nothing on Windows 2000, whose balloon says to click the icon instead. View and the Settings window turn this notice on and off for you; the installer's box for the same notice sets it for the computer, and your own choice overrides that.

By default only the ports `rdcuxhci.sys` runs are watched. "Watch Windows' own USB ports too" in View and the Settings window turns the watch on for Windows' own USB ports; it is off by default. The tool then asks such a device for its BOS descriptor through Windows' hub driver, once per plug, and only when it says USB 2.10 or later; a device that declares SuperSpeed there is listed with "Connect it to a USB 3 port of this computer." Where Windows' hub driver does not give the descriptor, nothing is said. On Windows 98 SE the tool reads no port of Windows' own USB controllers, so the option does nothing there.

"USB drive notices" is off unless you tick it. Then the icon says when a USB drive on a controller `rdcuxhci.sys` drives is connected or removed, naming it with its drive letter where Windows gave it one ("SanDisk Ultra (F:) is connected."), or by its product name where there is no storage driver. A drive connected or removed while the computer sleeps is not reported.

When a device keeps failing, the driver stops trying its port for a while: the port is on hold. The port's line ends " (on hold)" and its details say what to do: unplug the device and plug it in again. A port switched off by the driver comes back only when the controller restarts: restart Windows, or disable and enable the controller in Device Manager. A held port of a hub is named at its controller. With "Warn when a USB port is put on hold" ticked on the Settings window's RDC USB Tree tab, the icon also says so in a balloon once for each hold. It is off unless you tick it; off, the icon does not watch the ports at all.

## Start at login

The tool starts at login by default. It is your own setting and needs no administrator rights. Untick "Start at login" in the View menu or the Settings window to stop the icon starting; tick it again to bring it back.

The machine's value is named "RDC USB Tree", under `HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Run`. Its data is the full path of the Tree's program (`RDCUTR32.EXE`, or `RDCUTR64.EXE` on 64-bit Windows), quoted, followed by /tray.

If the item is grey ("Start at login (off for this computer)"), the program was installed with `INSTALL /notray`, so it starts for nobody; run `INSTALL` again without `/notray` to turn it back on.

## Stopping a USB stick or disk

A USB device with a disk on it - a stick, a card reader, a USB or UAS disk - can be stopped on every Windows, 98 SE and ME included. The tree names it by its drive letter and marks it "  [can be stopped]".

1. Select the device, or anything under it, or click the icon and choose it under "USB devices".
2. Choose Action > Safely Remove... (or press Delete, or right-click the device).
3. The tool lists what will stop and asks you to confirm.
4. The tool asks Windows to stop the device and tells you when you can unplug it.

If a program has a file open on the device, Windows refuses, nothing changes, and the tool tells you which drive is in use. Close the programs and windows that use the device first, as with Windows' own Safely Remove Hardware.

A keyboard, mouse, hub, camera, Bluetooth adapter or any other USB device without a disk is shown but not stopped from here.

On Windows 98 SE and ME the device leaves Device Manager when it is stopped; until you unplug it, Device Manager's Refresh can start it again. On Windows 2000 and later Windows holds it stopped until you unplug it, and the tree shows it "  [stopped - unplug it]".

On Windows Vista and later, if Windows refuses because the device needs administrator rights to stop, the tool offers to try again as an administrator.

## Stopping a Thunderbolt or USB4 device

1. Select the device, or anything under it, and choose Action > Safely Remove...; or click the icon and choose the device under "Thunderbolt and USB4 devices".
2. The tool lists the devices that will stop and asks you to confirm.
3. It checks that nothing changed since you looked, asks Windows to stop the device, and tells you when you can unplug it.

If a program is still using the device, Windows refuses and the tool tells you which. Close the programs and windows that use the device first, as with Windows' own Safely Remove Hardware.

On Windows 2000 to 10, a Thunderbolt or USB4 device that Windows does not mark removable, as the first time it is plugged in, is missing from Windows' own Safely Remove Hardware. The tool still stops it, with administrator rights: when it runs without them it says so and offers "Stop as administrator...", which asks for them (User Account Control on Vista and later, the Run As dialog on 2000 and XP) for that one stop. If you cancel, nothing is stopped.

Under the USB4 connection manager on Windows 2000 to 10, the stop also closes the device's PCIe tunnel once the Thunderbolt driver has the stop confirmed. Run as an administrator, the tool confirms it at once.

Without administrator rights on XP and later, the RDC USB mark service confirms it in the background; the tool waits up to 30 seconds for that. If the tunnel is still up then, the tool says "The PCIe tunnel has not been seen closed yet."; the tunnel closes if the mark service confirms the eject. On Windows 2000 without administrator rights, or with the mark service stopped, nothing confirms it and the tunnel stays up until you unplug the device.

The tunnel also stays up when the Thunderbolt driver does not know which of its ports the device is on, as for a device already connected when Windows started on some computers; the tool then says so. The driver learns the port when a device is plugged in while Windows runs.

## The settings window

View > Settings... opens the settings window, whose caption is "RDC USB Settings". A right click on a USB controller driven by `rdcuxhci` or `rdcuehci`, on a Thunderbolt or USB4 controller, or on any of their Driver logs also opens it, on that controller's tab, and so does the icon's menu.

The Settings window shows the tabs that have settings for this computer. The "RDC USB Tree" tab is always there.

1. "USB": xHCI, UAS and installed NT boot settings.
2. "Thunderbolt / USB4": connection manager, VxD port filter and safe-removal mark service settings, where installed.
3. "USB 2.0 and 1.1" shows `rdcuehci` settings. See [USB 2.0 controller settings](settings-ehci.md) for the key precedence on each system.
4. "Network adapters": MTU or startup wait settings for recognized RDC adapters. Use "Applies to" to select an adapter.
5. "RDC USB Tree": the tool's own settings, for you alone, each in force at once. These are "Start at login", "Warn when a device is removed unexpectedly" (Windows 2000 and later), "Warn when a device can run faster", "Watch Windows' own USB ports too", "USB drive notices", "Warn when a USB port is put on hold", "Quick-save hotkey:" and "Sound when a quick save ends".

The driver tabs list the settings in three columns:

| Column | Shows |
|---|---|
| Setting | the setting's name |
| Now | the value in force now |
| Default | the value the install writes |

The list shows the common settings. Tick "Show advanced settings" for the rest, which you should change only if the release notes advise it.

"Find:" narrows the list as you type. A setting is shown when its name, its description or one of its choices holds the text, and while you search the advanced settings are included too; the heading then reads "Showing every setting that matches, advanced ones too." A change hidden by Find is still applied by Apply, and the heading says so.

For a controller row, "Applies to:" lists the controllers named by
manufacturer, PCI ID and location. On later systems a setting already
present in `HKLM\System\CurrentControlSet\Services\RdcUsb` takes
precedence for xHCI and CM. Other xHCI and CM settings use each controller's
key. On NT 3.1 to 4.0 see [Which key each route writes on NT 3.1 to
4.0](#which-key-each-route-writes-on-nt-31-to-40).

These settings are not written by that rule:

1. `RdcUsbPfwNhiLine` (Windows 98 SE and ME): the PCI port filter's own key, `HKLM\System\CurrentControlSet\Services\VxD\RDCUPFW`.
2. `RdcUsbMarkRestart` and `RdcUsbMarkLogBytes`: the safe-removal mark service's own key, `HKLM\System\CurrentControlSet\Services\rdcumark\Parameters`; they apply to the service, not to one controller.
3. `RdcUsbUasNoAtaPassThrough` and `RdcUsbUasFastReset`: one UAS drive's own key; "Applies to:" lists the drives instead, every one or the one you pick.
4. `RdcUsbIntelPortSwitchReady`: one Intel controller's own driver key. It is never machine-wide, and "Applies to:" names the controller, or every controller it applies to.
5. `RdcUsbUasMaxRequestKB` (Windows 98 and ME): the UAS request size, one value for every UAS drive, always in the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb`, under the heading "Advanced: every UAS drive". It offers 64, 128, 256, 512 and 1024 KiB; a drive's own value, where one is set, wins over it.

Select a setting to read what it does and pick its value. The row then shows the new value and a *. "Default" puts the value the install writes back. Apply saves every change at once; Close without Apply saves nothing. Most settings take effect when the driver next starts; after Apply the tool says which, and offers to restart Windows now. Until Windows restarts, the window lists the changes made. Where `RdcUsbDisableControllers` on the "USB 2.0 and 1.1" tab would leave alone a type of the controllers it is set for (UHCI, OHCI or EHCI), Apply first says that their devices stop working from the controllers' next start, a USB keyboard or mouse and a disk Windows starts from included, and asks whether to go on; `/set` refuses such a change without `/yes`.

On Windows 98 SE and ME, and for an administrator, Apply writes at once. On Windows 2000 to 10 without administrator rights the button reads "Apply as administrator..." and asks for them once for all the changes. Apply refuses while Setup is running.

The tool's own tab takes effect at the click; Apply is disabled there.

## Logging level

View > Logging level... shows how much each of the three drivers records in its log, side by side, and sets it: `rdcuxhci`, the USB 3 controller driver; `rdcuehci`, the USB 2.0 controller driver; and `rdcucm`, the Thunderbolt driver. A right click on a USB controller driven by `rdcuxhci` or `rdcuehci`, on a Thunderbolt or USB4 controller, or on one's Driver log also opens it.

The levels are the same for every driver: 0 (off), 1 (normal, the default: the log and the counters, and for `rdcuxhci` the port status changes and the port registers in the snapshot) and 2 (diagnostic: adds memory addresses, for a maintainer's report). A value above 2 is read as 2.

`rdcuxhci`'s and `rdcuehci`'s level is the `RdcUsbLogVerbosity` value in each of their USB controllers' driver keys; the Thunderbolt driver's is `RdcUsbCmLogVerbosity` in its controller's driver key. Each driver reads the same value first from `HKLM\System\CurrentControlSet\Services\RdcUsb`, the machine-wide key, and a value there wins for every controller. A machine-wide `RdcUsbLogVerbosity` is read by both USB controller drivers, so setting it for one sets it for the other, and the window says so. `rdcuehci` keeps one level for all its controllers: the one started last sets it. Choose a level for either driver and click Set; a value out of range is never written. Where a machine-wide value is set, Set writes that one and leaves the devices' own values as they are. On NT 3.1 to 4.0, Set always writes the machine-wide value, for each of the three drivers.

On Windows 98 SE and ME, and for an administrator, Set writes the values at once. On Windows 2000 to 10 without administrator rights the button reads "Set as administrator..." and asks for them for that one change. If you cancel, nothing is changed.

Each driver reads its level only when it starts, so the tool then offers to restart Windows. The levels are also in Save Report.

## The report

File > Save Report... (Ctrl+S) writes one text file for a problem report. The offered name is `rdcutr32-report.txt`. Nothing is changed. `RDCUTR32 /report <file>` writes the same file from a command line. The file holds, in this order:

1. The tool's version, the Windows version, the time, the minutes since Windows started, and what made the report.
2. Every USB host controller Windows lists, whatever driver it has: its Device Manager entry with its status and problem code, its resources (the register window, the I/O ports, the interrupt, and for a controller with a problem the resources it asked for), the start-failure record where its driver key holds one, and for a controller of the RDC USB drivers its driver log where it can be read. Each log is written once, here. For an xHCI port-map failure, the detail names the step and keeps its step and error numbers. For a failed xHCI initialisation, the record can show the register values read by the controller driver, the failing step's observations and the time the driver asked to wait in that step. When the record carries port-map evidence, it shows the reported USB revisions and port ranges, what the driver did with each range, and counts for entries omitted or groups skipped or trimmed.
3. Setup's log, `RDCUINST.LOG`, from the root of the drive Windows is on (and on Windows 98 SE and ME also from Windows' `TEMP` folder), each copy whole, or its last 256 KB when longer. It is copied as it is.
4. The device tree, whole: a count of the USB and Thunderbolt/USB4 devices, the drivers' logging levels and the settings, then each item of the tree with every detail, and the PCI configuration. A "Driver log" item says its log is in part 2.
5. The snapshot's text for each xHCI controller the RDC USB driver runs, and the state of each Thunderbolt or USB4 controller's connection manager.
6. "End of the report." A file without this line was not finished. Where a part could not be written whole, the line is followed by "Incomplete:" and the names of those parts.

Each part is on the disk before the next is read, so a controller that does not answer leaves the parts before it.

Under each USB device, the device tree also lists the values of its driver key and of the driver keys of the entries Windows made below it, whatever driver each has: the device's functions and interfaces, and the entries their drivers made in turn, up to four levels below the USB device. A hub's own key is listed, and the devices on its ports are listed under their own ports. Every value is listed with its name, type and size, and with its data: numbers in decimal and hex, text as text up to 512 characters, and other data in hex, the first 256 bytes.

The data of a value is left out when its name, case ignored, holds KEY, PASSWORD, PASSWD, PASSPHRASE, PWD, SECRET, CREDENTIAL, PSK, TOKEN, LICENSE, SSID, PIN, PINCODE, WPAPSK, or PIN and CODE with one or more characters that are not letters between them. The match is at the start of a word (or anywhere in a word written in capitals alone). A letter here is an ASCII letter, A to Z or a to z, and a name's words are split at each character that is not a letter and where a small letter is followed by a capital.

The match can be followed only by these optional suffixes, in this order.

1. An S.
2. Digits or other characters that are not letters.
3. One of the words HASH, HASHES, HEX, VALUE, MATERIAL or LIST, with an S or none.
4. Digits or other characters that are not letters.

A name that is, whole, HotKey or ShortcutKey, with an S or none, is shown.

The filter checks the value name alone. Data stored under any other name, or inside other data, is shown. Setup's log is copied without filtering. Read the report before you share it.

The report is made by a separate run of the tool, so the window stays usable and File > Save Report is grey until it ends. The run stops after 10 minutes, and when Setup asks the tool to close.

While a USB device that stopped answering is being reset, Save Report, Save Snapshot and the quick save do not wait for the reset to end. The driver waits up to half a second for the controller, then answers from what it holds in memory: its port registers, or its DNCTRL register and interrupt routing, are then not read. The snapshot's text says the controller was busy, names what was not read and says to save the snapshot again in a minute; Save Report carries that text with its snapshot part. Save again when the device has come back.

**When there is no keyboard or mouse.** If the affected controller serves your keyboard and mouse, use a PS/2 keyboard or a keyboard on another controller. In the Tree, use File > Save Report (Ctrl+S), or run `RDCUTR32 /report <file>` from a command line.

## The snapshot

File > Save Snapshot... writes the driver's snapshot files in a folder you pick. It takes every controller the RDC USB driver runs, with one set of files for each, where k is the controller's number (0 to 9, then A to Z):

- `NAME.Dk`: the device report.
- `NAME.Tk`: the dump, as text.
- `NAME.Bk`: the driver's raw extension state, for the maintainer, at logging level 2 only.
- `NAME.Pk`: the raw port registers.

At logging level 1 the text includes a Decoded state block: event counts by TRB type, port change event counts, the last port event ID, tolerance state, interrupt moderation state and the doorbell and event-ring pointer updates withheld after removal. Values are decimal; zero words are omitted with a count. This block needs no offset table. The text says when the raw extension image is withheld; no `NAME.Bk` is written then.

For each Thunderbolt or USB4 controller it writes that controller's connection manager state, where n is its number (0 to 9, then A to F):

- `NAME.CTn`: the state, as text.
- `NAME.CBn`: the same state, raw, for the maintainer.

`NAME` is made from the date and time, for example `3141022A` for 14 March at 10:22. An earlier set is never overwritten. The tool also writes the settings and logging levels beside the snapshot as `RDCUSET.TXT`. Both settings reports include stored internal and test-build inputs with their registry paths.

With no controller driven by `rdcuxhci.sys`, the tool says there is nothing to take a snapshot of.

## Quick save

The icon's menu has "Quick save (report + snapshot)". With no question asked, it saves:

1. The report, as Save Report writes it, as `REPORT.TXT`: the USB host controllers with their logs, Setup's log, the device tree and the snapshot's text. Nothing in it is written twice, and `README.TXT` lists the files.
2. The driver's snapshot, as Save Snapshot writes it, one set for each controller.
3. The settings, as `RDCUSET.TXT`.
4. A short `README.TXT` listing what the folder holds.

They go in a new folder named by the date and time, for example `C:\RDCUSB\Reports\YYYY-MM-DD_HHMMSS`, in the folder Setup installed the tools in. Where that folder cannot be written, the tool saves in your documents folder instead, under "RDC USB Reports".

The quick save runs in the background. When it ends, a balloon on the icon (on Windows 98 SE a small window in its place) says where the files are and whether everything was saved; click it to open the folder, except on Windows 2000, whose balloons take no clicks. "Sound when a quick save ends" in the Settings window decides whether it plays a sound.

The Settings window can give the quick save a key of its own ("Quick-save hotkey:", off until you tick it): Ctrl+Alt+F11, or one of the other keys offered (Ctrl+Shift+F11, Ctrl+Alt+F10, Ctrl+Alt+F9, Ctrl+F11, Ctrl+Alt+Shift+F11). The key works only while the RDC USB Tree is running, and only while Windows still takes keyboard input. A USB keyboard on the controller that is misbehaving may not get the key through; a PS/2 keyboard, or one on another controller, does. If another program has the key, the window says so; choose another.

## On Windows NT 3.1 to 4.0 and Windows 95

On these systems the drivers run under rdc-winwdm, which is installed first. The Tree shows the controllers, hubs and devices rdc-winwdm runs, read from rdc-winwdm's own list of them; Windows' other devices are not in its tree.

- **Windows NT 3.51, NT 4.0 and Windows 95.** The window, the report and the snapshot are as on the other systems. The icon is in the notification area on NT 4.0 and Windows 95, with the tool's own pop-ups in place of balloons, as on Windows 98 SE. NT 3.51 has no notification area: the Tree opens its window instead, also when it is started with `/tray`.
- **Windows NT 3.5.** The window needs NT 3.51 or later: started plainly, the Tree says so. `/report`, `/devices` and the snapshot run.
- **Windows NT 3.1.** Use `RDCUTR31.EXE` from the full package. It uses the early Tree interface.
- Device resources and controller restart are unavailable. On NT 3.1 to 4.0, Tree resolves hosted PCI location keys from the host tree or the matching live controller inventory. Its reports show unresolved controllers and both EHCI setting sources. Hosted USB child settings require the exact key from the host.

### Which key each route writes on NT 3.1 to 4.0

Every route writes a `DWORD` (`RdcUsbCmTunnelBridge` a string). `RdcUsb` is
`HKLM\System\CurrentControlSet\Services\RdcUsb`, the machine-wide key. rdc-winwdm's
host copies the values the installation writes over the same values in
each hosted device's key (`Services\WDMHOST\Devices\<key>`) at every start,
so such a value changed there does not last: change these settings in `RdcUsb`.

| Route | xHCI and CM settings | `rdcuehci` settings | Logging level | Other settings |
|---|---|---|---|---|
| Settings window and Tree `/set` | `RdcUsb`, created if absent, with or without a controller; settings Setup's `/set` refuses on these systems are not offered | `RdcUsb` when a complete walk finds no controller bound to `rdcuehci`; refused when one is bound or a controller's key is unresolved | not offered: use the Logging level window or `/setlevel` | NT boot controls: `Services\rdcuboot\Parameters`, where installed. Network adapter wait: each RDC adapter's `Services\<service>\Parameters`. USB device (class and UAS) settings: refused, the host gives no key for them |
| Logging level window and `/setlevel` | - | - | `RdcUsb`, for `rdcuxhci`, `rdcuehci` and `rdcucm` | - |
| Installer `/set` (`RDCUINST`, `RDCUSCR`, `INSTALL /console`) | `RdcUsb`; a setting outside its list for these systems is refused | the names it shares with xHCI go to `RdcUsb` | `RdcUsb` | not set |
| Installation (the INFs) | the installation values, copied into each hosted controller's key at every host start | the same | the same | the same, for the class drivers' keys |
| Setup's networking choice | `RdcUsbCmNet` in `RdcUsb` | - | - | - |

  On NT 3.5 to 4.0 a USB stick or disk is offered for stopping where rdc-winwdm's list says which device is a disk; an rdc-winwdm whose list does not say so leaves each listed with "no disk on it". On Windows 95 a stick or disk is offered where its disk is one of the devices rdc-winwdm runs, and listed with "no disk on it" where it is not.

## Firmware tables

File > Save Firmware Tables... writes this computer's firmware (ACPI) tables in a folder you pick: one file for each table (RSDP1.DAT, SSDT1.DAT, SSDT2.DAT, ...) and a `TABLES.TXT` listing them. Nothing is written if the folder already has one of these files.

On Windows 98 SE and ME the RDC USB driver reads the tables from memory when you save them, the DSDT and every SSDT included; `RdcUsbAcpiTables` 0 turns this off. Where the `rdcucm` driver runs, the copies it read at its start are saved too where they differ.

The MSDM and SLIC tables hold this computer's Windows licence data. They are never saved: `TABLES.TXT` lists each by its header alone. The files are your computer's own firmware; send them only if you choose to.

The Class drivers tab lists settings for recognized class bindings, including the shared usbstor cap for a recognized RDC UAS drive on Windows 98, ME and Windows 2000 and later. Settings and the saved reports identify the cap by VID/PID.
See [Class drivers in USB Tree](settings.md#class-drivers-in-usb-tree)
for their registry paths.

Both saved reports include the optional UAC1 test driver's stored
`RdcUsbAudioRealtime`, `RdcUsbAudioVolAboveZero` and
`RdcUsbAudioFailOnTimeout` values when applicable. Its diagnostic
records include `RdcUsbAudioFailed`, `RdcUsbAudioM0Stage`,
`RdcUsbAudioM0Status`, `RdcUsbAudioM0Config`, `RdcUsbAudioM0Parse`,
`RdcUsbAudioBuild`, `RdcUsbAudioUsbStats`, `RdcUsbAudioUsbStatsIn`,
`RdcUsbAudioStreams`, `RdcUsbAudioWaits`, `RdcUsbAudioVolMap`,
`RdcUsbAudioVolMapC` and its pair suffixes, `RdcUsbAudioName`,
`RdcUsbAudioNameStatus` and `RdcUsbAudioNameDevnode`.
