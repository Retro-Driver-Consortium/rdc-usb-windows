# Windows 98 SE, Bulk-Only disk under the stress load, "Error Reading Disk in Drive" at a flush

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: fixed in rdc-usb-function-drivers 0.1.9.0 (its design record 0031, section 18), which release 0.1.9.0 carries. 0.1.7.0 and 0.1.8.0 have the fault. Read in an emulator only. One limit stays (below, "What the fix does not serve").

## What was observed

The release gate stress leg `98se-load` (0.1.8.0 signed download, Windows 98 SE, xHCI, emulator, TCG) passed its UAS step: the forced removal during the load, the interrupted I/O receipt, the replug and the post-replug copy comparison. Its next step loads a Bulk-Only disk (`rdcumsc`, a QEMU USB mass storage device behind the hub, drive G). The load ran for about 100 s with no error, then stopped at a flush (`UASLOAD OP buf id=266 op=flush`), and the guest showed the system's text-mode message "Error Reading Disk in Drive G: Please insert disk NO NAME With Serial Number 0800-6224 in Drive G:" with "Press ENTER for OK or ESC to Cancel". The rig does not answer a text-mode message it cannot confirm and ended the leg as incomplete. The guest was alive (heartbeats continued).

The 0.1.8.0 and the 0.1.7.0 download were then read again on the same step. Both stopped the same way, so the fault is older than 0.1.8.0.

| Build without the fix | `98se-load` stopped | `98se-load-clean` stopped |
|---|---|---|
| 0.1.8.0 download and test builds of the same code, 0.1.7.0 download, and two changes to the form of the waits, on a hosted machine and the first build machine | 4 of 8 with the message, and 1 more when the load did not end in time | 17 of 19 with the message |
| 0.1.8.0 download, as a control on the machine the fix was read on | not read to its end | 4 of 4 with the message |

## What the readings showed

In QEMU's trace the driver's idle poll (TEST UNIT READY every second) runs after the flush. The last poll's command and status both complete, and the controller driver retires the status's event. No Bulk-Only command reaches the device after that. The I/O Supervisor answers the next read with a time-out (status 1E) about 21 s after it was issued, and VFAT shows the message.

Test builds of `rdcumsc.sys` with an event ring printed at the time-out showed:

- The status of the last poll was completed, delivered to the storage core and waited for normally. No completion is lost.
- The WDM host's executor, the one thread that runs the storage core's work, entered its idle wait and did not leave it. A kernel wait with a time-out, a wait on a timer object and a plain delay all hung.
- In every hang read with thread identities, the I/O Supervisor's request for the stuck read was entered on the executor's own thread while that thread was in its idle wait. The same requests entered on other threads were served at once.

## Cause

Windows 98 runs file-system code on a kernel thread that is blocked in an NTKERN wait. When that code reads this disk and waits for the answer, and the thread is the WDM host's executor, the read waits for the only thread that could serve it. It ends by the I/O Supervisor's time-out.

## Fix

In rdc-usb-function-drivers (its design record 0031, section 18, and record 0016, section 21):

- On Windows 98 and ME the WDM host has a relief thread beside its executor. It runs the executor's turns while the executor is borrowed in its idle wait. One thread runs a turn at a time. Windows 95 and NT keep the one executor.
- A front end's call made on the thread that holds the turn is refused at once instead of waiting for itself.
- A stop closes admission and cancels the waits in one step.
- The host, the adapter and the front ends look at the status of every wait without a time-out. Windows 98 can return from such a wait before its object is signalled, and the caller then used or released memory that was still in use. That fault is in 0.1.8.0 too, by reading. It was never seen.

## What the fix does not serve

A request made on a thread that is blocked inside a turn (for example in a Bulk-Only transfer) cannot be served by another thread, because only one may be in the core. If the file system waits for that request on that thread, it still waits for the I/O Supervisor's time-out.

Such requests do happen. A measuring build (rdc-usb-function-drivers commit 8f09a29c, which counts requests and changes no decision) was read in five runs, three `98se-load-clean` and two `98se-load`. All five passed. In the Bulk-Only driver 2,757 requests entered on the thread that held the turn, 149 of them while that thread was blocked in a wait. Every one was answered, the slowest after 1.1 s, with no time-out. Where the build kept the request type they were writes. That the file system did not wait for those writes on the borrowed thread is an inference. A read that does wait there was not seen and is not excluded. 140,790 requests entered on the idle executor, the case the fix serves. In the UAS driver no request entered on the turn's thread.

With the UAS timing snapshots on (`RdcUsbUasPerf`, off by default) the executor writes the registry outside its idle wait. A borrow there is not served either.

## Readings with the fix

The drivers of rdc-usb-function-drivers commit c10eb228 were put in place of those of the 0.1.8.0 download and read on one machine, the one on which the 0.1.8.0 control stopped in four of four runs:

| Leg | Runs | Result |
|---|---|---|
| `98se-load-clean` | 4 | 4 passed |
| `98se-load` | 3 | 3 passed |
| `98se-xhci` | 1 | passed |
| `xp-load` | 1 | passed |

No load leg showed the text-mode message on the Bulk-Only disk. The load ran 992,701 operations on the UAS and the Bulk-Only disk in the seven legs with no operation refused outside the rig's forced UAS removal. The longest time between two operations was 14.3 s, shorter than the I/O Supervisor's time-out. Around the forced UAS removal of `98se-load` Windows shows its disk write error screens for the UAS disk and refuses 23 operations, as it does without the fix. The measuring build passed five more load legs (above).

On Windows XP the Bulk-Only disk runs on the system's own driver, so `xp-load` reads the UAS driver only. No real machine has been read.

## The UAS stalled-device test

`rdcuas.sys` runs on the same WDM host. In the stalled-device reading in [uas-per-command-readings.md](../testing/uas-per-command-readings.md) a UAS read times out on Windows 98 SE and the driver resets the device.

- With this issue's fixed drivers the stalled read times out, DOS asks "Abort, Retry, Fail?", and Retry finishes the copy with no replug (six readings, emulator; see the stalled-device reading). The earlier reading in which the copy did not finish was a rig fault: the question never reached the screen.
- Not known: whether a real machine behaves the same.

## xHCI98

xHCI98 does not carry this storage driver or its WDM host. On Windows 98 SE it leaves Bulk-Only disks to the system's own driver, so it does not share this fault.
