# 0118 - Windows 98 SE: USB audio behind a high speed hub on rdcuehci.sys does not play

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open. Emulator readings only, cause not established. Release 0.2.1.0 behaves the same, so it is not new with the pin at core `949435b3`.

## What was observed

A full speed USB audio device (QEMU's `usb-uac` model) behind a high speed hub with one transaction translator, on the EHCI controller, so that its isochronous transfers are split transactions. QEMU's EHCI was started with `x-split=on`. Windows 98 SE listed the device. The first playback buffer had not completed after 30 seconds, and QEMU captured no sound data from the guest. The test program reported this and ended; Windows went on running. The recording calls that followed completed, with samples that were all zero, which is also what the model gives while it is muted, as it is when it starts. In the same run, the same device on the xHCI controller, as the model starts (muted), completed its playback and recording calls.

## Not known

Whether the fault is in `rdcuehci.sys`, in Windows' audio drivers or in the emulator's split transactions, and whether it happens on a real machine. Windows Me has not been read this way. A reading with the same wiring under Windows XP with Microsoft's own EHCI driver, which would show whether sound data leaves the emulated controller for another driver, is still open.

## An earlier reading, withdrawn

This issue was first recorded as a second sound test that never returned and left 98 SE and Me at a black screen. That was a mistake in reading the test runs: they were ended by the test rig's own time limit, which was shorter than the test program's repeated attempts. No Me run was read again. Memory taken from later 98 SE runs shows Windows' time-out list still being worked off. A run with no device attached on the second start ran out of the same limit with these drivers and with Windows' own drivers alone, the test program reporting that there was no sound device.
