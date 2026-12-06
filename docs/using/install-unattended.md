# The unattended mode and the script installer

The installer runs an install, an update or an uninstall two ways without its pages, both on the one install backend, both ending with the same exit codes and writing the same log ([install-log.md](install-log.md)). The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## The unattended mode

On Windows XP, the default unsigned-driver policy, Warn, can pause Setup
at Windows' **Software Installation** Logo prompt, including with `/unattended /upgrade`.
Click **Continue Anyway** for each unsigned driver Windows asks about,
or set the driver signing policy to **Ignore** before starting Setup.
Setup never changes that policy.

The Setup window (`RDCUWIZ.EXE`, `RDCUWZ64.EXE`) runs without its pages when its command line holds `/unattended`, or `/yes`, which it takes as the same. It shows no window and no message box: it runs the engine the console installer runs with `/yes` and `/nopause`, so every choice of the pages comes from the switches and from the defaults, every line goes to the log, and it ends with the run's exit code.

`INSTALL /unattended [switches]` starts the window and waits for it, passing its exit code on, so a script runs the install that way, with the console installer's switches for an install, an update or an uninstall. Refused before any change, exit 1: `/console` (`INSTALL.BAT`'s), `/list` and `/set /show` (the script installer's), `/devices` and `/eject` (the USB Tree's), and `/dir` (the console installer run directly).

## The script installer

`RDCUSCR.EXE` is a small console program on the same backend; on 64-bit Windows the 32-bit name starts `RDCUSC64.EXE` beside it and ends with its exit code. It never asks and never waits for Enter: `/yes` and `/nopause` are always on. It takes the console installer's switches for an install, an update or an uninstall, and:

- `/list` shows what Setup would do and changes nothing;
- `/set Name=Value` changes one driver setting (repeatable);
- `/set /show` shows the settings.

It refuses `/devices` and `/eject` (the USB Tree's: `RDCUTR32 /devices`, then `RDCUTR32 /eject "id=<instance id>"`) and `/console`, exit 1. It prints what the console prints, wrapped to 79 columns, and the log gets the same lines.

## Offered function drivers

**Draft wording.** The switch starts off. Pass `/allclass` to select the eligible Class and Manufacturer offers from `USBDRV\<kind>\<family>\`. For example, use `INSTALL /unattended /allclass`, `INSTALL /console /yes /allclass` or `RDCUSCR /allclass`. Setup applies the staging rules for each driver and skips ineligible drivers. The switch takes precedence over individual and group choices for the offers it covers. The Basic NT floppy and the UAC1 test choice follow their own selections.

A new unattended or script install selects UAS where offered when the USB 3 (xHCI) drivers are selected. Use `/nouas` to leave it out or `/uas` to select it explicitly. Other offers require an individual or group switch. On an update, the earlier owned selections are the starting point. An upgrade that replaces xHCI98 UAS includes its RDC replacement even with `/nouas`.

## The first device settle

Setup stops if it cannot read a stable device tree within a minute before
the first change. Use `/allowunsteady` with `/yes`, `/unattended` or
the script installer to continue after this timeout. Windows may still
be setting up a device, and Setup could install over it. Setup records
the override in the log. It still stops if Windows reports a pending
install, the pending check fails, or you cancel the wait. The switch
applies to NT install and uninstall and Windows 98 SE and ME install.

## The exit codes

`0` done, no change needed; `1` cancelled or could not continue, nothing changed; `2` failed part-way (see the log); `3` done, a restart is needed; `4` done, steps are left for you; `5` xHCI98 is installed, nothing changed.


## Boot from USB switches

**Draft wording.** Boot from USB switches are planned for release 2.
Use these forms with builds that carry BOOT.

    INSTALL /boot:disk /bootsys:<system> /bootmedia:floppy|folder /bootdst:<path> [/bootcd:<I386-path>] /yes
    INSTALL /boot:convert [/bootctl:<BDF>] /yes

Use `nt31`, `nt35`, `nt351` or `nt4` for EHCI and `nt31-xhci`,
`nt35-xhci`, `nt351-xhci` or `nt4-xhci` for xHCI. The remaining
systems are `w2k`, `xp`, `w2003`, `xpx64` and `w2003x64`.
Use `floppy` when the package carries the matching image, or `folder`
to copy the Setup files. `/bootcd` takes the matching CD's `I386`
folder for full 2000, XP or Server 2003 x86 media. If more than one
controller qualifies for unattended conversion, name one with
`/bootctl`. `/boot:none` selects ordinary driver Setup.

See the [Setup media instructions](boot-usb.md#prepare-setup-media)
for package contents and the steps in Windows Setup.

### Direct converter

**Draft wording.** The direct converter is planned for release 2.

Use the [installed-system conversion steps](boot-usb.md#prepare-the-installed-system)
on Windows 2000, XP or Server 2003 x86, or on XP x64 or Server 2003 x64.
Use these command forms with `BOOT\CONVERT\RDCUBOOT.EXE` on x86. On x64,
the launcher starts the native worker for preview and conversion. Use
`BOOT\CONVERT\X64\RDCUBOOT.EXE` directly with the same switches for any
operation, including restore. Preview and conversion are refused on
98 SE and ME. Older NT boot media are planned for a later release; Windows 95 and NT 3.1 to 4.0 run on rdc-winwdm 1.2 from 0.1.4.0 ([Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)).

    RDCUBOOT.EXE /list [/convert] [/controller:<BDF>] [/source:<absolute-zip-1-root>]
    RDCUBOOT.EXE /convert [/yes] [/controller:<BDF>] [/source:<absolute-zip-1-root>]
    RDCUBOOT.EXE /restore [/list | /yes]
    RDCUBOOT.EXE /help

Bare `/list` previews conversion. `/restore /list` previews undo.
Omit the operation for help without writes. The source is the root of
the extracted release download containing `BOOT` and `SHA256.TXT`. The
converter normally derives it from the executable's absolute path.
Use `/source` to name it explicitly, quoting a path that contains
spaces. Restore requires a saved journal and backups from a conversion
on the same Windows installation. Restore takes neither `/source`
nor `/controller`.
Unknown or contradictory switches, including `/convert /restore` and
`/list /yes`, exit 1 before writes.

USB system-disk conversion on Windows 98 SE and ME is planned for
release 2. Each operation
on that route requires `/w9x` with `BOOT\W9X\SETUP.EXE`. The switch
selects the route and grants no consent.

### Boot exits

The direct converter returns these exit codes. Read the
messages for changes, restart requirements and the backup location.

| Code | Boot result |
|---|---|
| 0 | Preview or restore succeeded, or no change is needed |
| 1 | Invalid syntax |
| 2 | System or I/O failure with rollback completed and verified |
| 3 | Changes applied. Restart when ready |
| 4 | Consent declined or required unattended consent missing |
| 5 | Preflight or ownership refusal, including a refused preview |
| 6 | Recovery incomplete. Keep the backup and resume restore from the saved non-USB path |

When rollback also fails, exit 6 takes precedence. See
[recovery and undo](boot-usb.md#recover-or-undo).
