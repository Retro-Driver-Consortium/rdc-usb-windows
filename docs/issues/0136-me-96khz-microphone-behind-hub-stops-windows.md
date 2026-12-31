# 0136 - Windows Me: a 96 kHz microphone refused behind a USB 2.0 hub, Windows stops when the program closes its sound

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open, a stated limit of 0.2.4.0. Emulator readings only. The cause is not known.

## What was observed

A USB 2.0 hub on a controller `rdcuehci.sys` drives, and behind it a USB keyboard, a mouse, a stick and a full speed sound device that offers 96 kHz stereo both ways (QEMU's `usb-uac` with its default rates). `rdcuaud.sys`, as Setup installs it, serves the sound device. The hub has no room for the 96 kHz microphone beside the keyboard and the mouse, and the core refuses it ("endpoint 82: no periodic bandwidth; refused").

Windows Me starts. A program plays and asks for a recording at 48 kHz for 90 seconds, while keys are typed: the playback runs, no recording arrives. When the program then ends its sound, Windows Me stands still: 5 of 5 starts. The same program on the same guest with the sound device limited to 48 kHz ended normally each time.

With release 0.2.3.0 Windows Me did not finish its start with a sound device behind the hub (one start, 48 kHz).

On Windows 98 SE the same device starts, plays and gets no recording too; the program that ended there without a stop was a shorter one, so 98 SE is not cleared.

## What the memory image of one stopped guest shows

- The core's lock is free. No thread waits in the core or in `rdcuehci.sys`, but for the driver's own worker, which waits for work. Timers still run; the keyboard is not asked any more.
- The thread that holds Windows up was not found. So it is not shown that `rdcuaud.sys` is the cause.

## Next

`rdcuaud.sys` takes the highest rate the device has. When the hub has no room for that setting it could take the next lower one, here 48 kHz, which fits. That would also bring the recording. After it, find the thread that stops at the close.

## Until then

Connect such a sound device to a port of the computer, or the keyboard and the mouse.
