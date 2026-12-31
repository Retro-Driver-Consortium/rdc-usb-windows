# 0115 - Windows 95 OSR2: start-up can stop at the desktop background with a busy pointer, with a USB serial adapter plugged in

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open for a confirmation, the cause known. It is in rdc-winwdm up to 1.6, not in a driver of this package, and is changed in rdc-winwdm 1.7 and later. Emulator readings only. No stop has been read with 1.7 or later, and none could be brought about again with 1.6 either (see "With 0.2.3.0"), so no run shows the stop before the change and its absence after it on one machine.

## What was observed

In the Windows 95 serial legs on the 0.2.0.0 release download, two runs on Windows 95 OSR2 did not finish starting Windows within 10 minutes. The screen showed only the desktop background and a busy pointer. In both runs the USB serial adapter was plugged in, and the last debug-port lines were at the creation of the adapter's port child `RDCUSER\PORT\...` (its devnode created, its DeviceDesc written).

- `rig95-rel020-abc-95osr2`: at the restart in step B.
- `rig95-rel020-d-95osr2`: at the first start after Setup.

Counts: 2 of 12 OSR2 runs, both in the first batch. None of the 10 OSR2 runs since then (`rig95-rel020b`, `rig95-rel020c`) and none of the 8 runs on the first release of Windows 95 stopped this way. In the runs that passed, each start took 39 to 68 seconds.

The results are in the rig's result folders, one per run, under those names.

## With 0.2.1.0

The same stop came twice more on Windows 95 OSR2 with the adapter plugged in, on the 0.2.1.0 signed download with rdc-winwdm 1.6:

- `rig95-rel021-ef-95osr2`, a serial leg of the release;
- `rig95-loop021-1b`, at the second restart of a loop that only restarts Windows.

Restart loops with the adapter plugged in, restarts at Setup's steps included (restarts that succeeded, stops): 0.2.1.0: 67 and 3; 0.2.0.0: 82 and 2. With the adapter left out: 8 and none with each. So released 0.2.0.0 stops the same way, and it is not new in 0.2.1.0.

## What was read

rdc-winwdm's design record 0021, section 3.5, has the first reading, from the memory of one stopped Windows 95 OSR2 guest. One thread held the disk volume's lock and, while it waited, ran rdc-winwdm's driver-hosting pass, which waited for the registry's mutex. The thread that owned the mutex waited for the volume lock. Neither could go on, and the desktop waited behind them. No USB driver was on any thread's stack.

The memory of four stopped guests in all, that one included, two with 0.2.0.0 and two with 0.2.1.0, all with rdc-winwdm 1.6, showed this closed cycle. The maintainers take the path to be in rdc-winwdm 1.4 to 1.7 before its fix.

## With 0.2.3.0

Restart loops on Windows 95 OSR2 with the 0.2.3.0 release files, QEMU 11.1.0, a CDC-ACM adapter plugged in and bound unless said otherwise. rdc-winwdm 1.9 is the current release; 1.6 is the last one without the change.

| Run | rdc-winwdm 1.6: starts, stops | rdc-winwdm 1.9: starts, stops |
|---|---|---|
| Side by side on one machine, 8 loops of 12 each | 96, none | 96, none |
| On a second machine | 25, none | not run |
| The first machine, a faster guest clock (`-icount shift=2`) | 10, none | not run |
| The second machine, the guest's disk held to 300 requests a second | 12, none | 12, none |
| The second machine, the adapter left out | 12, none | 12, none |

A few shutdowns stopped, with both versions; by symptom that is issue 0004 of rdc-winwdm, a deadlock of Windows' own. Their memory was not read. There was no stopped start, so no new memory image. The cause rests on the four images above and on that repository's stress readings, in which the state that closes the cycle was there in most samples before the change and in none after it.

## Not known

Whether it happens on a real machine, and how often. The stops with 1.6 above came on one of the two machines used then, the slower one; these loops ran on others.
