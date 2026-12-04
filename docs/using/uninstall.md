# Uninstalling, and the ways back

How to remove the package, how to take a controller off it and give it back to another driver, and what stays on the machine afterwards. The uninstall removes only this package's own drivers, tools and records. The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## From Add/Remove Programs

Add/Remove Programs lists the package as `RDC USB 3 drivers <version>`, or as `RDC USB Thunderbolt 3 / USB4 connection manager <version>` when only the connection manager is installed.

1. Open Control Panel and then Add/Remove Programs, and select the package.
2. Click Remove.
3. Setup warns that if xHCI is your only USB controller, USB keyboards and mice will stop working until another driver is installed. Have a keyboard and mouse that use PS/2, a laptop's built-in one, or a USB controller that another driver runs.
4. Tick "I have a keyboard/mouse that does not use this driver, or accept that USB ones will stop working." Next is unavailable until the box is ticked, and cancelling leaves everything as it was. When only the connection manager is removed, the box instead says "I have closed all programs using devices on Thunderbolt / USB4 ports."
5. Next shows what will be removed. Nothing is changed before Remove.
6. Click Remove.

Setup then starts a copy of itself in a new folder of its own under `TEMP`, its name beginning `RDCU`, so that the install folder can be removed. On Windows 2000 to 10 the Setup you started waits for that copy, ends with its exit code and deletes it. On Windows 98 SE and ME it ends at once and the copy stays; the run says so, and you can delete it by hand or with a disk cleanup.

**Draft wording for 0.1.3.0.** On 32-bit Windows 2000 and XP, run
`INSTALL.BAT /uninstall` once. If Setup asks you to restart to finish the
removal automatically, restart Windows. Removal continues when Windows
starts, before anyone logs on. When Setup verifies that the restart is
owed only for deletion of both the UAS service and its driver file, it
goes on with the other drivers before the restart. One restart is enough
when the remaining cleanup needs no restart. The finishing service may
need a further restart if a device or another part of the removal still
needs one.
The Add/Remove Programs entry stays while the removal is pending, and its
Comments value tells you to restart. On XP, look in the entry's support
information. If Setup asks you to run the uninstall again, restart Windows
if needed, then run `INSTALL.BAT /uninstall` and follow the steps it gives.

When Setup stops and asks you to run the uninstall again, it keeps its records and the Add/Remove Programs entry for the retry. The entry can read `(incomplete: run again)`. Restart Windows if Setup asked, then run the uninstall again to continue.

On Windows 2000 to 10, a controller the uninstall could not give back does not stop the run: Setup says which controller and what it runs now, goes on and ends with exit code 2 (failed part-way), and can remove its files and the Add/Remove Programs entry with the rest. It keeps the controller's record. Restart Windows, then run the uninstall again. If the Add/Remove Programs entry has gone, run `INSTALL /uninstall` from the package you installed from: it reads the record and tries the controller again.

When a function driver such as UAS needs a manual retry on Windows 2000 to 10, it reports what it kept and continues with cleanup that can proceed independently, including RDC USB Tree, saved settings and other Setup files. It ends with exit code 2 (failed part-way). It keeps the affected driver row and the files and install paths it needs for a retry. The Add/Remove Programs entry reads `(incomplete: run again)`. Restart Windows if asked, then use that entry or run `INSTALL /console /uninstall` to retry.

**Draft wording.** Uninstall removes the Have Disk copies that Setup put in the install folder under USBDRV and withdraws its staged drivers. Where Windows still needs a staged driver, Setup reports the files and records it keeps for a retry.

## From the command line

`INSTALL /uninstall` runs the window's uninstall, as Add/Remove Programs does. `INSTALL /console /uninstall` runs the console's, which asks you to type `REMOVE`.

| Switch | What it does |
|---|---|
| `/uninstall` | Remove the driver package; the console asks you to type `REMOVE` |
| `/yes` | Ask nothing: under `/uninstall` it continues without the `REMOVE` question; not with `/list` |
| `/list` | Show what Setup would do or remove, and change nothing |
| `/notray` | Accepted on uninstall for script compatibility. Setup removes the Tree's start at login either way |
| `/nopause` | Do not wait for Enter at the end |
| `/log path` | Write the log to that file; without it, `RDCUINST.LOG` at the root of the system drive |

The exit code says how the run ended: 0 done, nothing needed a change; 1 cancelled or could not continue, nothing changed; 2 failed part-way; 3 done, restart Windows; 4 done as far as Setup can, with steps left for you; 5 an xHCI98 is installed and nothing was changed.

The script installer (`RDCUSCR.EXE`, or `RDCUSC64.EXE` on 64-bit Windows) takes the same uninstall switches, and never asks a question and never waits for Enter.

## What the uninstall removes

On Windows 2000 to 10, in this order:

1. It takes `rdcucm` off every Thunderbolt / USB4 tunnel port, and gives the port back to Windows' own driver.
2. It removes every device entry of the package, through the class installer, the controllers before their root hubs.
3. It removes the package's INFs.
4. It removes its services and driver files.
5. It removes RDC USB Tree and its start at login, the settings it saved, Setup and its own files, the Add/Remove Programs entry, its records in the registry, and the install folder when nothing else is in it.

On Windows 98 SE and ME:

1. It removes every device entry through the helper. Where the helper cannot run, it lists the devices to remove in Device Manager by hand and stops; run the uninstall again without restarting, and it removes the rest.
2. It removes the package copy and its search-path entry. Setup withdraws the `USBDRV\98-ME` entry from `DevicePath` and removes the files it recorded in the shared folder. It also handles any earlier per-kind copies and their entries, and withdraws the separately recorded Realtek offer. Setup then removes the INF copies Windows kept and the driver files. NVMENT manages its own speed layer. A restart is owed after it.
3. It removes the tools, settings, records, the Add/Remove Programs entry and the install folder, as in step 5 above.

Setup reports what was left. It may stop when a later step depends on a failed or unfinished one. On Windows 2000 to 10 it continues independent cleanup after a controller hand-back or driver row fails, as described above.

It does not run while an xHCI98 is installed: it stops before any change, with exit code 5, and asks you to uninstall xHCI98 first.

## Giving a controller back to Windows' own or another driver

On Windows 8, 8.1 and 10, the USB drivers replace Windows' own xHCI driver, `USBXHCI`, on the xHCI controllers. The uninstall gives those controllers back to Windows' driver.

A controller that another manufacturer's driver ran is left to it unless you tick "Replace another manufacturer's driver on ..." (or give `/takeover`) during the install; this is Windows 2000 to 10 only, and is refused on Windows 98 SE and ME. The uninstall gives each replaced controller back to the driver it had, while Windows still has that driver, and prints a line for each:

```
<controller>: given back to <service>.
```

Windows Update or the manufacturer's software may also put that driver back.

An Intel Thunderbolt controller that the connection manager replaced is given back to Intel's driver at the uninstall; Windows Update may also put it back.

When Windows chooses a different driver for a controller the replacement recorded, Setup puts the recorded driver back from its INF and reads the controller again. Otherwise it says what it found: the controller has no driver now (update it in Device Manager and let Windows search), Windows is still setting it up, or it was not found yet (Windows sets it up at the next restart).

A tunnel port is given back by taking `rdcucm` out of its filter list and reinstalling the port from a driver that is not this package's; the run prints "Giving the port back to Windows' own driver". Where the port is not connected and another filter is on it, plug the dock in and run the uninstall again. Where the port is gone for good, its entry is removed instead, and Windows sets the port up with its own driver when the dock is next plugged in.

The roadmap's rule (task 11.2 of `docs/roadmap.md`): a controller another manufacturer's driver runs is left to that driver unless it is ticked, and is given back to that driver at the uninstall.

## What is left behind

- For a controller the uninstall gives back, its recorded driver is put back, as above. For any other controller, Windows finds it as a new device the next time it is seen and installs a driver for it. On Windows 98 SE and ME the run says "Windows will look for a driver for the controller on next boot", and warns again that USB keyboards and mice will stop working if xHCI is the only USB controller.
- On Windows 2000 to 10 the run says that Windows' own `usbd.sys` and `usbui.dll` are kept together with other drivers: Windows supplied them, and other USB drivers use them.
- The settings key `Services\RdcUsb`, under `HKLM\System\CurrentControlSet`, goes with the uninstall once the values Setup saved are out and nothing else is in it. A value Setup does not know, or a subkey, keeps the key and its other contents.
- A controller the uninstall could not give back keeps its record under `HKLM\Software\RdcUsb\Takeover`; the next uninstall run reads it.
- On final uninstall, if Windows' driver-store uninstall routine refuses to remove an INF-only Class driver package tracked in Setup's per-driver transaction journal and Setup can clear its staging record, Setup leaves the INF in the Windows driver store and clears that record. This refusal logs a decimal error, such as "error 5". If the remaining steps succeed, Setup exits with code 4. When the run makes changes, Setup also reports "Not everything is done".
- On final uninstall, if Windows refuses to remove an INF tracked by the older Class staging mechanism, Setup leaves the INF in the Windows driver store and logs a hexadecimal error, such as "error 0x00000005". If Setup can clear the staging record and the other steps succeed, the run ends with exit code 0, or code 3 if a restart is required. If Setup cannot clear the record for a Class driver INF, it retries removal. If the retry fails, Setup exits with code 2 (failed part-way). If Setup cannot clear the record for the webcam INF (`rdcuvdu.inf`), it leaves a step and exits with code 4 if the other steps succeed. If Windows refuses removal during an update, Setup keeps the staging record and leaves a step.
- On final uninstall, if Windows refuses to remove a UAS INF tracked in the transaction journal, Setup keeps the record so the uninstall can be retried in a later run, and ends with exit code 2.
- The install folder is removed only when nothing else is in it. Where it holds other files it is kept, and the run says so.
- The log file stays where the run wrote it. Each run appends its part to it; see [the install log](install-log.md).
- On Windows 98 SE and ME the temporary copy of Setup under `TEMP` stays, as the Add/Remove Programs section says.
- The leftovers of an earlier xHCI98 are not touched. They are the next section's.

## The offer to remove what an earlier xHCI98 left

When no xHCI98 is installed, Setup looks for what an uninstalled xHCI98 left on the computer: its services and driver images, its staged INFs, settings under its own names, its tools and folders, its record and its Add/Remove Programs entry. This is an offer of an install run, not of the uninstall.

Where it finds some, it offers to remove them:

- The window shows a box on the Components page, "Remove what an earlier xHCI98 left on this computer", only when something was found, and ticked at first.
- The console asks "Remove what the earlier xHCI98 left (listed in the log)?" before the go-ahead question; Enter answers yes.
- Where no one is asked (`/yes` on the console, the window's unattended mode with `INSTALL /unattended` or `/yes`, and the script installer), the leftovers are removed only with `/leftovers`; without it they are left, and the log says so. `/leftovers` ticks the box or answers the question in every front end.
- `/list` lists what would be removed and changes nothing.

The removal runs once the checks that come before any change have passed, and before this package's first change. The screen says "Setup removes them first, never what Windows or NUSB uses."

It never removes what Windows or NUSB uses: Windows' own `usbd.sys` and `usbui.dll`, the silent install's class list `Services\USB\SilentClasses`, NUSB's files and Stor98's, the log `XHCIINST.LOG`, and every name of this package's.

An item that was asked for and not removed ends the run with steps left (exit code 4). A file Windows deletes at the next start owes a restart (exit code 3). The install goes on either way.

The uninstall does not offer any of this: it removes only this package's files, entries and settings. An xHCI98 found installed stops the uninstall, as the section above says.

## Windows 10: Windows' own driver takes the controller back

Windows 8, 8.1 and 10 carry their own xHCI driver, `USBXHCI`. When a controller's device entry is removed, on an uninstall or in Device Manager, Windows finds the controller again as a new device and installs a driver for it. Its inbox package outranks this package's, which is not signed, so Windows chooses its own driver.

On Windows 10 the controller is therefore back on `USBXHCI` after the uninstall and the restart. Windows 7 has no inbox xHCI driver, so this does not happen there.

To choose a driver for the controller:

1. Run the installer again with the USB drivers ticked (`/xhci` on the console), and it puts this package's driver back on the controller.
2. In Device Manager, remove the controller and then click "Scan for hardware changes", or restart Windows. On Windows 10 this is a way back to Windows' own driver.
