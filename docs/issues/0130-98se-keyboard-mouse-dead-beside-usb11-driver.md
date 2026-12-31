# 0130 - Windows 98 SE: USB keyboard or mouse dead after some starts, beside Windows' own USB 1.1 driver

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Changed in rdc-usb-core (its design record 0040, section 5.1), read in guests with the change. All releases up to 0.2.3.0 have it. No report from a real PC is known.

## What was observed

Windows 98 SE in QEMU, started from its internal disk, an ICH9 EHCI controller on `rdcuehci.sys` and its USB 1.1 companions on Windows' own `uhcd.sys`, a USB keyboard and a USB mouse on the companions' ports. In some starts one or both do not work until they are unplugged and plugged again.

| Driver on the EHCI controller | Starts with a dead keyboard or mouse |
|---|---|
| none (package not installed) | 0 of 9 |
| 0.2.3.0 | 16 of 27 |
| with the change | 0 of 77 (57 as above, 12 with the keyboard and mouse on a hub, 8 more of other rows) |

## The cause

Windows' driver on the companions starts first and sets the keyboard and the mouse up. Then `rdcuehci.sys` starts: it resets the EHCI controller, and later writes `CONFIGFLAG`, which takes every port. In the emulator the reset makes a connect change on the companions' ports, and Windows' hub driver begins to reset the port 15 to 27 ms later. The driver made its memory, waited and gave the processor away between its two writes, 4 to 259 ms in nine traced starts. In the three with 7 ms or less all devices came back; in four of the six later ones the port was taken in the middle of Windows' reset, and the hub driver gave up on the device after some 20 s.

By the EHCI specification a real controller shows a change at the reset only when its firmware had used it.

## The change

The driver makes its memory first. The reset, the run and `CONFIGFLAG` are then written with no other thread running between them.

Also read with the change, all with keyboard and mouse working: Windows Me 20 starts, Windows 98 first edition 24 starts, and the controller disabled and enabled again in 4 starts each of 98 SE and Me. Windows Me had no dead device in 9 starts with 0.2.3.0 either. A start after a standby was not read: both systems refused the standby in this machine.

## What it does not change

A keyboard or mouse that Windows has set up before the EHCI driver starts still goes away once. In nine traced starts its port was back within two seconds, and Windows set it up again 2 to 8 seconds after the driver's start.
