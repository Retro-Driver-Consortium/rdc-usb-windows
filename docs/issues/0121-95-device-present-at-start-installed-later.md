# 0121 - Windows 95: a USB device there at a start may get its driver only at a later start

**State:** open, cause not established. Emulator readings only. Seen with rdc-usb-windows 0.2.2.0 on rdc-winwdm 1.8, and not again since (last section).

## What was seen

Windows 95 (OSR2 and the first release), an emulated xHCI controller with both packages installed, and a simulated Panasonic CF-F3 USB touch screen (a HID device whose interface says boot mouse) attached from power-on of a start in which Windows had not seen it before.

In some of those starts Windows read the device's descriptors up to its strings and went no further: no New Hardware box appeared, no report descriptor was read, Windows set no configuration (the one in the device's trace is the BIOS's), and the device's node stayed with Problem 1 and no `Driver` value when it was read, a minute or more after the desktop. In the other starts the New Hardware box appeared while Windows started, and after it was answered the node had no problem and the driver `HIDClass\0000`.

## How often

4 of 16 saved runs in which the state was read: 3 of 10 on the first release and 1 of 6 on OSR2. The runs were set up the same way. In the failing ones the desktop came some 15 seconds after the start of the boot, against 50 to 75 seconds with the box.

## The next start

In three of the four a New Hardware box appeared about 18 seconds into the next start. Another installation program of ours, for the same screen, had run in between, so these runs do not show what the next start does with these two packages alone. The fourth run was set up for another reading and does not show it.

## Inferred, not shown

The device is reported after Windows 95 has finished looking for new devices at that start, and Windows leaves it for the next one. It is not known whether the part that decides this is the controller driver of this repository, the host in rdc-winwdm or Windows itself. One device was tried; a mouse, a keyboard or a disk may or may not behave the same.

## What would settle it

- Windows 95 with these two packages only: attach a device before power-on, read its node, restart without touching anything, read it again. Enough runs to give a proportion, with a disk and a mouse beside the screen.
- In a failing start, the driver's log with the time at which the child device was reported, against the time of Windows' own device processing, and whether asking Windows to look again (Device Manager's Refresh) installs it.
- The same with another USB controller type (UHCI, EHCI).

## Looked for again

QEMU's USB tablet, a HID device Windows had not seen before, on the xHCI controller. "Noticed" is the driver bound in the same start.

| System | rdc-usb-windows, rdc-winwdm | Attached | Noticed |
|---|---|---|---|
| OSR2 | 0.2.2.0, 1.8 | at power-on | 3 of 3 |
| First release | 0.2.2.0, 1.8 | at power-on | 3 of 3 |
| OSR2 | 0.2.3.0, 1.9 | at power-on | 6 of 6 |
| First release | 0.2.3.0, 1.9 | at power-on | 3 of 3 |
| OSR2 | 0.2.3.0, 1.9 | 10 to 60 s after power-on | 13 of 13 |

Disks were noticed as well ([issue 0090](0090-w95-xhci-drive-attached-after-firmware.md)). These runs do not show that the failure is gone. The simulated CF-F3, whose interface says boot mouse, was not tried again, and the rig was another one: that of the runs above answered Windows' boxes from a program in the StartUp folder. Only the six runs with 0.2.2.0 and 1.8 share their versions.

Read in the code of rdc-winwdm 1.9: after it has reported a new device, the host has CONFIGMG set the node up only for a few problems, such as a failed start. A node with Problem 1 ("not configured"), as in the failing starts, is left to Windows' own search for new devices; a later look at its state only goes into the log. If Windows misses it there, nothing asks again before the next start. That is where a cure could sit, should the failure be seen again.
