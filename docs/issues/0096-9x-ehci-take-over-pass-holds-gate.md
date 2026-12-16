# 0096 - Windows 98 SE and Windows Me: the EHCI driver's take-over pass holds its gate for about 100 seconds at start

Copyright (c) 2026 Retro Driver Consortium. Contributors: yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, for after release 0.1.8.0. The behaviour is older than this release's interrupt work (below, "Before and after the interrupt change"). It is read only in the qemu flavour; whether the release flavour shows it, and how long it lasts there, is not read.

## What was observed

Emulator readings (QEMU 11.1.0, `-machine pc -cpu pentium3 -m 256`, the ICH9 EHCI with its three UHCI companions, a high-speed stick on port 3 and a full-speed device on port 1), the qemu flavour of `rdcuehci.sys`, the first start with the stick present after install (the "use" start of the rig):

- After the deferred take-over (design record 0081) proceeds, one worker pass holds the driver's gate for about 100 seconds. The timer DPC's watch line, once a second at most, reports the same owner thread and the same pass number throughout: "the worker's last wake ... ms ago, its last pass ... ms ago (pass N)" with "the gate held now".
- Inside that one pass the controller is started, port 1's full-speed device is handed to the companion, port 1 is reset, and port 3's stick is reset, enumerated and handed to Windows' USB drivers. Each port step takes tens of seconds. On Windows Me the same pass counts about 7500 timer-DPC gate misses.
- The pass ends, the gate is freed, and the system then works: the stick reads and writes, and the run passes.

| Reading | System | Driver | Longest hold (pass) |
|---|---|---|---|
| 98 SE ICH9, qemu | 98 SE | this branch (interrupt line live) | 102 s (pass 101) |
| Me ICH9, qemu | Me | this branch (polled on Me at the time) | 102 s (pass 175) |
| 98 SE ICH9, qemu | 98 SE | release 0.1.8.0's own driver (polled) | 101 s (pass 100) |
| Me ICH9, qemu | Me | release 0.1.8.0's own driver (polled) | 98 s (pass 173) |

## Before and after the interrupt change

The two readings with release 0.1.8.0's own `rdcuehci.sys` (built from the release branch before the interrupt work, the qemu flavour, put in place of the package's `98-me\rdcuehci.sys`) show the same hold, the same length and the same shape. So the interrupt change neither causes nor lengthens it. With the interrupt line live on 98 SE the hold leaves only the end of enumeration to the interrupt: 13 claims in that start, all after the gate was freed.

## Cause (not established)

The worker's waits in the pass are 10 ms `KeDelayExecutionThread` and event-wait slices. While Windows 98 SE or Me is still starting, these slices appear to be starved, so each port step that waits a number of slices takes far longer than its stated time. The qemu flavour's logging, which writes to the debug console, adds to the time; the release flavour writes no log and may be much shorter. The take-over pass also runs the whole start and the first port work under one gate hold, so nothing else of the driver runs meanwhile.

## What to do next

- Read the same start in the release flavour with a timing marker at the pass's start and end, to learn whether users see the delay.
- If it is real, end the take-over pass after the controller start and leave the port work to later passes, so the gate is released between steps.
