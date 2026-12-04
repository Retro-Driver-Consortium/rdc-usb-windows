# 0050 - Windows 7 Setup stops at the first device settle

**State:** reported on Windows 7 SP1 x64. The diagnostics and explicit
consent change is merged (task 11.40). Single emulator readings passed
on XP SP3 and Windows 98 SE (task 11.40-R). The cause is found (below) and a
core change that stops it is in 0.1.3.0 (design record 0225); the readings are
emulator readings. The report's machine itself has not read it. See the [test record](../testing/installer-first-settle.md).

## Seen

On Windows 7 SP1 x64 with Intel 400 Series LP xHCI
(PCI\VEN_8086&DEV_02ED), xHCI98 3.6.0.0 Setup listed every package device
as "Keep (same version)" and zero devices planned. All three logged runs
stopped at the first settle after about 60 seconds, with "The devices
kept changing, or could not be read, for a minute" and exit 4. The machine
had a driverless fingerprint sensor and USB2.0-CRW card reader.

## Diagnosis

The arrived settle reached its limit without a whole, unchanged tree
reading for three seconds. A node appearing or disappearing, a change in
its started or problem state, or a read racing its removal can prevent
that quiet window. A static Code 28 node does not change the signature.
The two logs cover all three attempts and identify neither a failed
read nor a moving device. The stopped runs do not establish the cause.

## Cause

A xHCI98 report from a machine of the same class (a Samsung laptop with the same
controller, Windows 7 SP1 x64) supplies it. A full-speed device on root port 10
disconnected and connected about every 0.34 seconds (727 slots enabled in 245
seconds); every cycle passed reset, slot and address, so no limit of the
controller code ran out, the controller stayed healthy, and the device tree
below it never stood still: no quiet window can occur. The device is most likely
a Bluetooth radio with no Windows 7 driver; its identity was not read. The
core's link-failure fallback covered SuperSpeed ports only.

## Change

From 0.1.3.0 the core holds a USB 2 root port after six connects within ten
seconds, each after less than a second of disconnection, for a minute; the log
carries one note, the USB Tree shows the port "on hold", and Setup's settle finds
no device on it. `RdcUsbUsb2FlapGuard` `0` restores the earlier behaviour. See
[design record 0225](../design/0225-usb2-reconnect-loop-guard-and-disable.md) and
[settings](../using/settings.md). Workaround on an earlier version: in Device
Manager uninstall the USB controller and let Windows install it again, then run
Setup again; or run Setup with `/allowunsteady`.

## Disable missing in Device Manager

The same report's controller and root hub had no Disable (status
`0180000A`). The readings (design record 0225) show Windows withholds Disable from a
USB controller and its root hub while a keyboard device is below them, with this
driver and with Windows' own EHCI driver alike; with nothing, or a drive,
attached Disable and Enable work. Not a defect of the driver.

[Design record 0002, section 8.16](../design/0002-installer-and-tree-adaptation.md#816-the-first-plug-and-play-settle)
specifies diagnostics and explicit consent at the first settle.
