# 0115 - Windows 95 OSR2: start-up can stop at the desktop background with a busy pointer, with a USB serial adapter plugged in

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open. Emulator readings only. One stopped guest's memory points at rdc-winwdm's `WINWDM.386`, not at a driver of this package (one reading, see below); the fix is being made in rdc-winwdm 1.7 and no guest has confirmed it. The maintainers release 0.2.1.0 with this open, with a Windows 95 note in the release message.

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

The memory of four further stopped guests, two with 0.2.0.0 and two with 0.2.1.0, all with rdc-winwdm 1.6, showed the same closed cycle. The maintainers take the path to be in rdc-winwdm 1.4 to 1.7 before its fix.

## Not known

Whether it happens on a real machine, and how often. Whether the fix ends it.
