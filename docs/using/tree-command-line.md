# The USB Tree's command line

The USB Tree is `RDCUTR32.EXE` (32-bit) and `RDCUTR64.EXE` (64-bit). Started with no switch it shows its window and its notification-area icon.

Started with one of the switches below it does that one thing and exits; a script reads its text from where its output is redirected and its exit code. The Tree's own readme in the package says the same (`src/tree/README.TXT`, "From a command line").

The switches:

- `RDCUTR32 /devices` lists the devices its Safely Remove takes, in its tray menu's two groups, USB devices then Thunderbolt and USB4 devices, each with its label, its Device Manager instance id as `id=<instance id>` and whether it can be stopped now or why not, and ends with the command that stops one.
- `RDCUTR32 /eject "id=<instance id>"` stops the USB device, or the device behind a Thunderbolt or USB4 port, with that id, after its confirmation; the id of a device inside a Thunderbolt or USB4 device stops the whole device. It reuses the Safely Remove the window and the icon's menu offer.
- `RDCUTR32 /report <file>` writes the report to `<file>`, as File > Save Report does: every USB host controller's Device Manager status, resources, start-failure record and driver log, `RDCUINST.LOG`, the device tree with every detail and the PCI configuration, and the snapshot's text, ending "End of the report." Setup's log is copied in full as written, up to 256 KB. For a longer log, the file includes its last 256 KB. An xHCI start-failure record can include the observed controller registers and step details, the time the driver asked to wait in that step, and the controller's USB revisions, port ranges and parser outcomes. Read the report before sharing it.
- `RDCUTR32 /snapshot [NAME] [/c N] [/nosysinfo]` writes the snapshot's files in the current directory, four for each controller; `/c N` takes controller N alone, `/nosysinfo` leaves the Windows, processor and BIOS details out. `RDCUTR32 /dump [/c N] [/o NAME] [/nosysinfo]` writes the dump alone, `RDCUTR32 /probe` checks the route to the driver and writes nothing, and `RDCUTR32 /snapshot /?` is their long help.
- `RDCUTR32 /set Name=Value [Name=Value ...] [/on <id>] [/yes]` sets the named settings, as the Settings window offers them, for all applicable devices or with `/on` for one controller, drive, adapter or class device by its Device Manager instance id, and says what it takes to apply them.

  Use `cm:RdcUsbInterruptMode` for CM's machine-wide input. Use `uas:RdcUsbUasMaxRequestKB` for a drive's hardware override on Windows 98 or ME. The unqualified UAS request-size name sets the machine fallback. NT boot controls are set in the installed boot service's Parameters key and take no `/on`.
- `RDCUTR32 /set /show [<text>]` lists the settings, or those that match `<text>`, and exits.
  - `RdcUsbForceBulkOnly` and `RdcUsbBulkOnlyOwnId` have separate USB (`rdcuxhci`) and "USB 2.0 and 1.1" (`rdcuehci`) rows.
    - A plain name sets the USB tab's, except where
      - no controller runs `rdcuxhci` and one runs `rdcuehci`, or
      - `/on` names an `rdcuehci` controller.
    - `ehci:Name=Value` (as `ehci:RdcUsbForceBulkOnly=1`) always sets the `rdcuehci` tab's.
    - The results name that tab's settings the same way.
  - A change that can stop Windows from starting is refused unless `/yes` is given.
  - `RdcUsbDisableControllers` with a value that leaves alone a type of the `rdcuehci` controllers it is set for (`1` UHCI, `2` OHCI, `4` EHCI) is refused without `/yes` too.
    - Their devices stop working from the controllers' next start, a disk Windows starts from included.
- `RDCUTR32 /setlevel rdcuxhci=<0-4> rdcucm=<0-4>` sets either driver's logging level, one or both.
- `RDCUTR32 /acpi <folder>` writes the computer's firmware (ACPI) tables in `<folder>`; `RDCUTR32 /restart id=<id>` restarts the RDC USB controller with that id, after asking.

Exit codes: 0 done, 1 refused (nothing changed), 2 failed, 3 done and Windows must restart (`/set`), 4 Windows refused or a step remains for you (`/set`: a drive to plug in again). The snapshot commands use 0 and 2 to 9 as `/snapshot /?` says.

The script installer also provides `/set`, `/set /show` and `/list` (`RDCUSCR.EXE`); `/list` shows what an install would do. The Tree provides the device list and the eject commands. The console installer (`INSTALL /console`) accepts its own `/devices`, `/eject` and `/set` switches.

On NT 3.1 to 4.0, `/set` creates the machine-wide
`HKLM\System\CurrentControlSet\Services\RdcUsb` key for applicable
xHCI and CM settings. An ordinary `ehci:` setting can use the machine
fallback after a complete host walk finds no controller bound to
`rdcuehci`. Tree refuses an ordinary edit when a live key is unresolved
or the host can replay defaults over the controller value. On legacy NT,
`/setlevel` writes the machine-wide EHCI logging value.

For class settings, `/on` names a device instance. On Windows 98, ME and
Windows 2000 and later, `MaximumTransferLength=<bytes>` with a recognized RDC UAS instance
sets the shared cap for its VID/PID. Use `MaximumTransferLength=default`
or `MaximumTransferLength=delete` to remove the override. Replug affected
drives. The printer monitor uses its fixed key. The reports show HID
polling candidates and Tree declines edits to that first-registration
setting. See [Class drivers in USB Tree](settings.md#class-drivers-in-usb-tree).
