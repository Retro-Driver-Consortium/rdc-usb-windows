# The USB Tree's command line

The USB Tree is `RDCUTR32.EXE` (32-bit) and `RDCUTR64.EXE` (64-bit). Started with no switch it shows its window and its notification-area icon. Started with one of the switches below it does that one thing and exits; a script reads its text from where its output is redirected and its exit code (wording approved). The Tree's own readme in the package says the same (`src/tree/README.TXT`, "From a command line").

The switches:

- `RDCUTR32 /devices` lists the devices its Safely Remove takes, in its tray menu's two groups, USB devices then Thunderbolt and USB4 devices, each with its label, its Device Manager instance id as `id=<instance id>` and whether it can be stopped now or why not, and ends with the command that stops one (design record 0036).
- `RDCUTR32 /eject "id=<instance id>"` stops the USB device, or the device behind a Thunderbolt or USB4 port, with that id, after its confirmation; the id of a device inside a Thunderbolt or USB4 device stops the whole device. It reuses the Safely Remove the window and the icon's menu offer.
- `RDCUTR32 /report <file>` writes the report (the devices, the drivers' logs, the PCI configuration and the snapshot's text) to `<file>`.
- `RDCUTR32 /snapshot [NAME] [/c N] [/nosysinfo]` writes the snapshot's files in the current directory, four for each controller; `/c N` takes controller N alone, `/nosysinfo` leaves the Windows, processor and BIOS details out. `RDCUTR32 /dump [/c N] [/o NAME] [/nosysinfo]` writes the dump alone, `RDCUTR32 /probe` checks the route to the driver and writes nothing, and `RDCUTR32 /snapshot /?` is their long help.
- `RDCUTR32 /set Name=Value [Name=Value ...] [/on <id>] [/yes]` sets the named settings, as the Settings window offers them, for every controller or with `/on` for the one controller with that Device Manager instance id, and says what it takes to apply them; a change that can stop Windows from starting is refused unless `/yes` is given. `RDCUTR32 /set /show [<text>]` lists the settings, or those that match `<text>`, and exits.
- `RDCUTR32 /setlevel rdcuxhci=<0-4> rdcucm=<0-4>` sets either driver's logging level, one or both.
- `RDCUTR32 /acpi <folder>` writes the computer's firmware (ACPI) tables in `<folder>`; `RDCUTR32 /restart id=<id>` restarts the RDC USB controller with that id, after asking.

Exit codes: 0 done, 1 refused (nothing changed), 2 failed, 3 done and Windows must restart (`/set`), 4 Windows refused or a step remains for you (`/set`: a drive to plug in again). The snapshot commands use 0 and 2 to 9 as `/snapshot /?` says.

The script installer also provides `/set`, `/set /show` and `/list` (`RDCUSCR.EXE`); `/list` shows what an install would do. The Tree provides the device list and the eject commands (the roadmap, task 11.14). The console installer (`INSTALL /console`) currently accepts its own `/devices`, `/eject` and `/set` switches.
