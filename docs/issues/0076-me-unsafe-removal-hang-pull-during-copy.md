# 0076 - Windows ME, pulling a USB stick out during a large copy can hang the system after the "Unsafe Removal" message, or end in a blue screen

**State:** Known issue (maintainers). The cause is Windows ME's own removal path, so no fix in this project is planned. Workaround: use Safely Remove Hardware, or wait for copies to finish, before unplugging a stick on Windows ME. Emulator readings only; not read on a physical machine.

## What was seen

Emulator readings on Windows ME with the 0.1.2.0 build, a stick mounted and a large copy running: the stick is unplugged during the copy, Windows shows "Unsafe Removal of Device", and then the system stops responding. It was seen on separate guests, so it repeats. The same pull-during-copy rig on Windows 98 SE with `rdcumsc.sys` passed in the cuts read, and the removal calls there ran in their normal order, so Windows 98 SE did not show the same hang. Only a few cuts were read.

It can also end in a blue screen. A fatal exception 0D was read once on 0.2.1.0, after the stick was unplugged during a copy in a run of the same leg that had passed before; the same screen was stored during earlier work (`tests/guests/screen-templates/nonfatal-exception-me.png`). That the blue screen has the cause below is likely and not proven.

A fatal exception 0E was read on 0.2.1.0's signed download (the release's `me-uas` install leg, one run), after the stick was unplugged during a large copy and a series of disk error messages: at `0028:C003C17E` in `IOS(01) + 186E`, called from `VFAT(01) + B166`. A removal variant recorded below ended in the same place. The stick was on this project's drivers, and the leg's steps before the pull had passed, disable, enable, remove and rescan among them. That it has the cause below is read from the symptom and not proven.

## Cause

Later readings, with a trace of this project's storage driver and a memory dump of the frozen guest, show the following.

- With a write in flight at the pull, the hold of design record 0084 drains and releases correctly. The driver answers the pending write with the device-gone status, the volume query goes to zero, and the removal calls that follow are answered.
- Windows ME's I/O Supervisor and VFAT teardown then leave a stale E: drive slot. A directory listing of `E:\*.*` (a FindFirst) blocks for ever while holding the Win16 lock, on a volume key taken from an invalid volume pointer. In the dump of the guest running this project's driver, the removal notification to the shell waits behind it. The dumps do not show what left the slot in that state.
- No object of this project is in the chain of waits that makes up the hang. The dump shows no driver-owned object or pending request whose completion the blocked thread waits for.
- The same block appears in a memory dump with Microsoft's own `USBSTOR` serving the stick, which hung 7 times in 15 pulls. With `rdcumsc.sys` and `rdcumsio.pdr` plus the hold it hung 6 times in 8. The rates are of the same order, so changing the storage driver does not remove the hang.
- The earlier reading of the paused guest (the processor in VMM at ring 0 with interrupts off) is the VMM scheduler and yield code. It is not a looped heap list, and no double free or use after free in this project's code was shown.

Three experimental variants of the removal and drain behaviour in this project's storage driver (a quieter removal, no drain of requests already in flight, and a different answer to the drain) each either failed to prevent the hang or moved the failure; the maintainers record one of them ending in a fatal exception 0E in `IOS(01) + 186E`. The remaining option in record 0084 is R3 (a persistent device node that keeps the unit alive); the maintainers do not pursue it.

## xHCI98

Read for how it handled a pull during a copy: its readings of Windows 98 SE with NUSB's `USBSTOR` record an I/O Supervisor fault on a mid-copy pull, left open as Windows' own behaviour, and a Windows ME surprise removal read there did not hang. Nothing in it changes this case.

## Workaround

Use Safely Remove Hardware, or wait for copies to finish, before unplugging a USB stick on Windows ME. The release notes' line about a controller reset several times in a row ending at the same message is a different case.

## Fix

None planned in this project (maintainers); the hang is in Windows ME's own removal path. The case was read only in the emulator, with a throttled large copy.
