# 0137 - Windows XP SP1 and later: USB 1.1 devices not found when `rdcuehci.sys` is installed by hand

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open, planned for a later release. 0.2.3.0 has it. Setup does not offer `rdcuehci.sys` on these systems, which have Windows' own USB 2.0 driver, so it takes an installation by hand (Have Disk). Emulator readings.

## What was observed

Windows XP SP3 in QEMU, `rdcuehci.sys` on an ICH9 EHCI controller, Windows' own `usbuhci.sys` on its USB 1.1 companions, a USB 1.1 keyboard on a companion's port and a USB 2.0 stick on the EHCI controller.

| System and driver | First start after the installation | Later starts |
|---|---|---|
| XP SP3, 0.2.3.0 | keyboard works, 3 of 3 | keyboard missing in Device Manager, 3 of 3 |
| XP SP3, with the changed controller start (rdc-usb-core record 0040, section 5.1) | works, 4 of 4 | missing, 5 of 5 |
| XP SP3, Windows' own USB 2.0 driver | works, 1 of 1 | works, 2 of 2 |
| XP SP3, `rdcuehci.sys`, with the registry value below | works, 2 of 2 | works, 6 of 6 |
| XP's first release, `rdcuehci.sys` | works, 3 of 3 | works, 6 of 6 |
| 2000 SP4, `rdcuehci.sys` | works, 3 of 3 | works, 6 of 6 |

XP SP1 and SP2 were not read at a later start. The stick works in all of these starts. Disabling and enabling the EHCI controller does not bring the keyboard back.

## The cause

The trace of a failing start shows the driver give the keyboard's port to the companion and Windows' driver acknowledge the change on that port. Windows never resets the port, so it never asks for the device.

ReactOS's public source of its own `usbport.sys` (0.4.16, `usbport.c`, `USBPORT_SynchronizeControllersStart`) gives the reason: a USB 1.1 controller with an EHCI function on the same PCI device keeps its root hub waiting until an EHCI controller of that `usbport.sys` has started. An EHCI controller on another driver never does. The same source reads the value `DisableCcDetect` (a DWORD) under `HKLM\SYSTEM\CurrentControlSet\Services\usb`, which turns the wait off.

Shown on XP SP3 itself: with that value at 1, the keyboard works at later starts as well. Why the first start after the installation works is not known.

XP's first release has no such wait: the names are not in its `usbport.sys` (`docs/gap-analysis/facts.md`, F12). Windows 2000 does not run its companions on `usbport.sys`.

## What a change needs

- The value counts for the whole PC, not for one controller. A PC that goes back to Windows' own USB 2.0 driver should not keep it, and what it does there was not read.
- So it must be written by an installation by hand as well as by Setup, and removed only where this project wrote it. An INF line alone cannot tell that. The driver could write it at its start and take it away at its removal.
