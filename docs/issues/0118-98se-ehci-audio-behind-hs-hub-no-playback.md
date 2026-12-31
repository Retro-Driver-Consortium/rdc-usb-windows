# 0118 - Windows 98 SE: USB audio behind a high speed hub on rdcuehci.sys does not play

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Fixed for 0.2.4.0, by rdc-usb-core's design records 0126 and 0128 to 0130 and this repository's record [0294](../design/0294-usb2-hub-audio-host-side.md). Emulator readings are in [ehci-audio-behind-hub.md](../testing/ehci-audio-behind-hub.md). Not read on a real machine. The releases up to 0.2.3.0 have the fault.

## What was observed

A full speed USB audio device (QEMU's `usb-uac` model) behind a high speed hub with one transaction translator, on the EHCI controller, so that its isochronous transfers are split transactions. QEMU's EHCI was started with `x-split=on`. Windows 98 SE listed the device. The first playback buffer had not completed after 30 seconds, and QEMU captured no sound data from the guest. In a later reading with Windows' own audio driver, 98 SE stood at an empty desktop, without icons or taskbar, when it was started with the device behind the hub; without the device it started normally.

## Cause

The first fault of [issue 0117](0117-xp-ehci-audio-behind-hs-hub-open-fails.md): endpoints of the device were refused although the translator had room later in the frame. With the feedback endpoint placed and the recording endpoint still refused, 98 SE sent no sound at all; with both placed it plays.

## What is left

A sound device that asks for 96 kHz stereo both ways, behind one hub with a keyboard and a mouse, is still refused its microphone. With `rdcuaud.sys`, which Setup installs, Windows starts and the device plays. With Windows' own `usbaudio.sys` Windows 98 SE stands at the empty desktop, as with 0.2.3.0.

## An earlier reading, withdrawn

This issue was first recorded as a second sound test that never returned and left 98 SE and Me at a black screen. That was a mistake in reading the test runs: they were ended by the test rig's own time limit, which was shorter than the test program's repeated attempts.
