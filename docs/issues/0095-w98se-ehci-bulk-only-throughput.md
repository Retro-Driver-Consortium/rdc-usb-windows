# 0095 - Windows 98 SE, a USB 2.0 stick on the EHCI driver reads and writes at about 1.5 MB/s

Copyright (c) 2026 Retro Driver Consortium. Contributors: franskim-a11y and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: fixed on the branch. In automatic mode, `rdcuehci.sys` prefers the EHCI interrupt line when Windows grants one and the connection succeeds (design record 0023, section 13.11). In one QEMU Windows 98 SE reading of the release package, the stick read at 9.33 MB/s and wrote at 2.42 MB/s, against 1.25 MB/s read and 0.32 MB/s write in the polled comparison. The median intervals from command to first data and from last data to status were about 1-2 ms, against about 13 ms polled. The reporter's VIA controller has not been read.

## What was reported

A field report, GitHub issue 7 of this repository.

**System and hardware**

- Windows 98 SE, a fresh install of release 0.1.7.0. The ACPI and the APM installs were both tried, and NUSB is not installed.
- An IGEL M330C with a VIA EHCI (PCI `1106:3104`) and an ASMedia ASM1042 xHCI.

**CrystalDiskMark 2.2, sequential test, 100 MB**

| Stick and port | Read | Write | 4K |
|---|---|---|---|
| USB 2.0 stick, high speed, EHCI port 7 | 1.53 MB/s | 1.52 MB/s | 0.13 MB/s |
| A Samsung stick, EHCI | about 1.5 MB/s | about 1.5 MB/s | not given |
| Same stick on the xHCI, under `rdcuxhci.sys` | 15.3 MB/s | 5.7 MB/s | not given |

## Cause

The reported version of `rdcuehci.sys` connected no interrupt on any system or controller type. It started every controller with `RDCU_IRQ_NONE` (`src/wdm/ehci/rdcu_ehci_pnp.c`, `HcStart`). The core therefore left `USBINTR` at 0, and nothing called its interrupt entry. The worker thread found a finished transfer on its next pass. It waited on its event with a 10 ms timeout (`WorkerThread`). A new request woke it at once, but a completion waited for that timeout.

A Bulk-Only command is three transfers, one after the other: the command, the data and the status. With the old driver each command cost about three polls. The report's own figures fit this:

- 4 KB at 0.13 MB/s is about 31 ms a command, three times 10.5 ms.
- 64 KB pieces at 1.5 MB/s are about 43 ms each: the three polls plus the data's own time.

`POLL_PERIOD_MS` (the timer's poll of record 0023, section 6), which the report names, is a different thing. It polls only when the worker has ended no pass for 100 ms.

`rdcuxhci.sys` takes the controller's interrupt, so the same stick is ten times faster there.

## Not needed to explain the report

- The VIA controller: the old polling path was shared by every EHCI, so it explains the reported rates without anything VIA-specific. Linux's VIA quirk for the VT6212 (configuration byte 4Bh, bit 5, the controller's sleep time) concerns bus use, not completion latency. A VIA-specific contribution is not ruled out, because the reporter's controller has not been read.
- Doorbell waits: the driver makes no async-advance wait per transfer.

## Fix

In automatic mode, EHCI uses the line when granted and connected, and UHCI and OHCI prefer polling. The driver's DPC collects completions from the interrupt, and the worker's poll stays as the fallback. See [design record 0023, section 13.11](../design/0023-rdcuehci-completions-in-the-interrupt-dpc.md#1311-the-default-by-controller-type-and-the-power-gate) and the [throughput test record](../testing/rdcuehci-interrupt-throughput.md).

## Workaround

A USB 3.0 port under `rdcuxhci.sys`, where the machine has one.
