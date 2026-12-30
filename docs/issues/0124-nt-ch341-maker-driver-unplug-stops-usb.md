# 0124 - Windows NT 3.51 and 4.0: after a CH341 adapter with WCH's own driver is unplugged, no USB device is seen

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Found in guests with release 0.2.2.0. Changed by [design record 0291](../design/0291-core-gate-in-order.md); read with the change on NT 3.51, NT 4.0 and Windows 95 (first edition).

## What was observed

QEMU, a UHCI controller, the adapter behind a hub, WCH's `CH341SER.SYS` on a trial rdc-winwdm that can load it. With rdc-winwdm 1.8 the driver does not load. One run on each system.

- The port worked before: 2059 bytes each way.
- Unplugged with the port closed: 14 seconds later the device was still listed as started. A program that opened the port did not come back.
- A USB printer plugged in afterwards never appeared. The adapter plugged in again gave no working port.
- Windows itself went on. USB needed a restart.

## Cause

Read in memory dumps of both systems, with the driver's symbols, and in the source.

- WCH's read thread runs at priority 18. After a failed read it asks for the port status, is told "connected", resets the pipe, queues its reads and starts again, with no wait of its own.
- Each reset holds the core gate for some milliseconds. The thread takes the gate again before the driver's worker, at priority 8, can.
- Only the worker sees a removal or a new device, so the port status stays "connected" and the loop has no end. The worker's last pass was 269 to 273 seconds old in four dumps.

## With the change

QEMU, the same adapter and driver, one run for each line.

- **NT 3.51 and 4.0, port closed.** The unplugged adapter leaves the list. A USB printer plugged in afterwards prints 4108 of 4108 bytes. The adapter plugged in again gets COM8 and passes 2059 bytes each way.
- **NT 3.51 and 4.0, a program holds the port.** Its read ends with an error and it closes the port. The printer and the adapter work afterwards.
- **Windows 95, first edition, a program holds the port and the far side sends nothing.** With release 0.2.2.0, and with the driver built from the source just before this change, the guest hangs at the unplug. With the change the program ends, the guest answers, and the adapter plugged in again passes 4096 bytes each way.
- **Windows 95 OSR2** was not read: the adapter gave no port in this test set-up, with the released driver either.

## Other systems

- **Windows 95.** WCH's `CH341S98.SYS` also runs threads at priorities 18, 17 and 16 and asks for the port status without end; an unplug with the port open hung the guest. The change to the gate ends the hang, so the cause is the same kind of waiting. No memory dump of Windows 95 was read.
- **The xHCI driver** (`rdcuxhci.sys`) has no such gate. A pipe reset is made by its own thread while the caller waits, so the caller cannot keep that thread out. By reading the code, not run.
