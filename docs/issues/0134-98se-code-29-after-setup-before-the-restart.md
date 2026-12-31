# 0134 - Windows 98 SE: Code 29 on the controllers after an update, until the restart

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Seen in guests. No change: Setup asks for the restart, and the restart cures it.

## What was seen

On the altered emulator model of issue [0129](0129-98se-ms-dos-mode-and-win-code-29.md), where a controller loses its registers between D3 and D0, an update from 0.1.9.0 left all three controllers with Code 29 while Setup's last page was open: addresses and interrupt line 0, power state D0. After the restart that Setup asks for, no problem code.

## Why

When a driver is taken off a PCI function, Windows puts the function in D3 and clears its addresses. It does so with Microsoft's UHCI driver too (read: disabled in a guest, D3 and address 0). After a disable and an enable Windows gives the function new addresses, and both that driver and `rdcuehci.sys` start (each read once). After Setup's exchange of the driver it does not, and the device waits for the restart. Whether Windows does the same when Microsoft's driver is exchanged was not read.

So this is not the fault of issue 0129, and the change made there does not touch it. USB devices do not work between Setup's end and the restart on such a PC.
