# 0225 - The USB 2 reconnect-loop guard, and Disable in Device Manager

Status: Directed by the maintainers for 0.1.3.0. The readings are in
[usb2-reconnect-guard](../testing/usb2-reconnect-guard.md). The shared-core
half is rdc-usb-core's design record 0102.

## Why

[Issue 0050](../issues/0050-win7-first-settle-unsteady.md): on a Windows 7
SP1 x64 laptop (Intel 400 Series LP xHCI, 8086:02ED) Setup stopped at its first
settle, three times, with "The devices kept changing, or could not be read, for
a minute". A xHCI98 report from the same machine class supplied the cause: a
full-speed device on root port 10 disconnected and connected about every third of
a second (727 slots enabled in 245 seconds), each cycle succeeding at reset, slot
and address, so no budget of the core ever ran out and the tree below the
controller never stood still. The device is most likely a Bluetooth radio
without a Windows 7 driver. The core's link-failure fallback is for SuperSpeed
links only, and the debounce before a connect is a fixed 100 ms.

The same report showed the controller and root hub without Disable in Device
Manager (status `0180000A`, no `DN_DISABLEABLE`).

## What changes

1. **A reconnect-loop guard in the shared core** (rdc-usb-core record 0102). On a
   root port that is not USB 3, the sixth connect within ten seconds, each after
   less than a second of disconnection, starts a hold of a minute: the port is
   not reset, no slot is enabled, a departing device is torn down as before, and
   the driver logs the hold once. A connect after a disconnection of a second or
   more (a real unplug and plug) ends the hold at once; the end of the minute ends
   it too, and a device still connected at that moment is set up then. A
   controller start, reset, root hub removal or resume clears the guard. Hub
   ports are not covered. USB 3 ports keep the link-failure fallback.
2. **Four settings**, read as `RdcUsbSsFlapFallback` is (machine-wide or per
   controller, at each start) and written by every INF that writes it:
   `RdcUsbUsb2FlapGuard` (default `1`; `0` is the earlier behaviour),
   `RdcUsbUsb2FlapCount` (6, 3 to 50), `RdcUsbUsb2FlapWindowMs` (10000, 1000 to
   120000), `RdcUsbUsb2FlapBackoffMs` (60000, 5000 to 3600000). They are in
   [settings](../using/settings.md), the Setup settings table and the Tree's
   settings page.
3. **The Tree** shows a held root port as " (on hold)" with a note: the device
   kept disconnecting and connecting, the port is left alone for a while,
   unplugging and plugging it again or the end of the pause ends it. The hold
   reaches the Tree as hold byte 5 of the existing holds answer.
4. **Setup's first settle is unchanged.** It hashes the device tree below the
   controller. A held port feeds no connect, so it has no device node, and the
   tree stands still after the first few cycles; the settle ignores the port
   because there is nothing there. The reading shows it (the guard leg of the
   settle rig, "leg d": a connect about every 0.3 s through the whole settle).
5. **Documents**: issue 0050, a Windows 7 troubleshooting line (uninstall the
   controller in Device Manager and let Windows install it again, or run Setup with
   `/allowunsteady`), the 0.1.3.0 release notes.

## Defaults

The loop of the report is about one connect every 0.34 s; the guard engages after
six connects, about 1.7 s. A real replug leaves the port empty for a second or
more, and a person plugging a device in twice within ten seconds makes two
connects, not six. A firmware-update device that re-enumerates three or four
times stays below the count. The window and the pause are settings for a
machine where they do not fit.

## Disable in Device Manager

The maintainers asked for the controller to be disableable except where a system,
paging, hibernation or crash-dump disk is on it. The driver never sets
`PNP_DEVICE_NOT_DISABLEABLE`; it only forces `SurpriseRemovalOK` FALSE.
Readings on Windows 7 x64, Windows XP SP3 and Windows 10 x64 (the readings'
record) found:

- With nothing attached, and with a USB drive attached, the controller
  (`0180600A`) and the root hub (`0180200A`) have `DN_DISABLEABLE`. Disable then
  Enable resets the controller; the drive's letter returns and a file written
  before and after reads back. The change needs no code.
- With a USB keyboard attached the controller (`0180400A`) and the root hub
  (`0180000A`) lose it and Disable fails with ERROR_NOT_DISABLEABLE
  (0xE0000231). The HID keyboard device itself is not disableable, and Windows'
  PnP manager withholds Disable from every ancestor of a device that is not
  disableable. A control with Windows' own EHCI driver and its root hub on
  Windows 7 shows the same (`0180400A`, `0180000A`, the same error), so this is
  Windows' rule, not the driver's, and the driver has no way to change it: the
  flag is set by the keyboard's own stack, above the device this driver
  creates.
- The Galaxy Book's `0180000A` on both the controller and the root hub is that
  signature: a device below the controller that Windows does not let be
  disabled, most likely the keyboard interface of the composite mouse on port 3.

No driver change is made for Disable. The way to Disable such a controller is to
unplug the USB keyboard first. This record does not claim a system, paging,
hibernation or crash-dump disk was read: no reading put one on the controller.

## What stays

No setting of the earlier releases changes. The SuperSpeed fallback, the
tolerance holds and the debounce are as they were. With `RdcUsbUsb2FlapGuard`
`0` the enumeration path is the earlier one.

## Tests

- Host: the guard's state machine and the root port path in rdc-usb-core
  (record 0102); the Tree's hold 5 note and settings rows, the settings audit.
- Guests, emulator readings: the settle rig's leg d on Windows XP and 98 SE (a
  connect about every 0.3 s through Setup's first settle); the reconnect-loop
  reading on Windows 7 x64, Windows 10 x64 and XP (the tree stands still, the
  Tree shows the port on hold, the log stays small, a normal replug on the same
  port works afterwards); the guard-off control on XP; the Disable readings above.
  All are emulator readings (`AGENTS.md`).
