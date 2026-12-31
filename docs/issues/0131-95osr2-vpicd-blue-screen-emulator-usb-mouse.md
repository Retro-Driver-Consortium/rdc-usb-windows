# 0131 - Windows 95 OSR2 in QEMU: blue screen in VPICD at the first start after Setup, with a USB mouse plugged at power-on

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Closed for the driver: the cause read is the emulator's firmware together with Windows 95's own mouse driver. No real PC has been read or reported. The guest rig now plugs the USB keyboard and mouse after the firmware has looked for them.

## What was observed

Windows 95 OSR2 in QEMU, started from its internal disk, a USB keyboard and a USB mouse on the companions of an ICH9 EHCI controller, 0.2.3.0 installed by its Setup: "fatal exception 0E at 0028:C002EEB4 in VXD VPICD(01) + 00001970" at the first start after Setup, 2 of 2.

## The cause, from the memory image and the firmware's source

- SeaBIOS serves a USB mouse it found itself through the PS/2 mouse interface of INT 15h. Its answer to "get device type" (C204h) is AAh there, not 00h.
- Windows 95's `VMOUSE` keeps that answer as the type of mouse (AAh was read in its data) and takes the next packet, `08 00 00`, for a wrong one.
- On that path it calls `VPICD_Phys_EOI` with a value that is not an interrupt handle, and `VPICD` faults.

None of this project's code is on the path. Windows reaches it only when mouse packets come while the firmware's mouse is the USB one.

## The control

The same guest with the keyboard and the mouse plugged when the firmware starts the boot sector, so that the firmware finds neither: 9 of 9 starts with 0.2.3.0 without the blue screen, the USB keyboard and mouse working in each, two of the starts after a power cut.

## Not known

Whether a real PC's firmware gives such an answer for a USB mouse.
