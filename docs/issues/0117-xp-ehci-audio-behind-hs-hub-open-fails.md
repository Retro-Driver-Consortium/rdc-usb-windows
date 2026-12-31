# 0117 - Windows XP: USB audio behind a high speed hub on rdcuehci.sys does not open for playback

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Fixed for 0.2.4.0, by rdc-usb-core's design records 0126 and 0128 to 0130 and this repository's record [0294](../design/0294-usb2-hub-audio-host-side.md). Emulator readings are in [ehci-audio-behind-hub.md](../testing/ehci-audio-behind-hub.md). Not read on a real machine. The releases up to 0.2.3.0 have the fault.

## What was observed

A full speed USB audio device (QEMU's `usb-uac` model) behind a high speed hub with one transaction translator, on the EHCI controller, so that its isochronous transfers are split transactions. QEMU's EHCI was started with `x-split=on`. Windows XP listed the device, and `waveOutOpen` returned 32 (bad format) for 48 kHz 16-bit stereo, eight tries 15 seconds apart. The same device on the xHCI controller, in the same run, played and recorded. With Windows' own `usbehci.sys` in the same guest, on the same emulated controller and hub, it opened and played.

## Causes

1. Every split isochronous endpoint was given the first microframe of the frame on the hub's transaction translator. A playback stream of more than 175 bytes a frame fills it, so the device's feedback endpoint was refused (the driver's log: "device 1 endpoint 81: no periodic bandwidth; refused"), and with it the setting `usbaudio.sys` had chosen. A keyboard or mouse behind the same hub refused the stream itself in the same way.
2. With that put right the device opened, but only about 160 of 1,000 packets a second reached it. `usbaudio.sys` resets its pipes after every request of a stream with a feedback endpoint, and each reset waited two frames, on XP two timer ticks, for a pipe that had nothing on the schedule.
3. A stereo microphone beside a keyboard or mouse was still refused: the keyboard's place at the start of the frame left no room behind it.
4. A reset closed and opened the pipe, and another pipe could take its place on the hub in between.

## Found on the way: a stop of the whole system while recording

With playback, a stereo recording and a USB stick being plugged in, one start of the Windows XP guest stopped for good inside `usbaudio.sys`. `rdcuehci.sys` had completed a request with success although all ten of its packets had failed, and `usbaudio.sys` then takes one of its locks twice. The driver now gives such a request the status Windows names for it, as `rdcuxhci.sys` did before (record 0294). The memory image of the guest and a host test show it; no guest was made to show the recovery.

## What is left

A sound device that asks for 96 kHz stereo both ways is still refused its microphone when a keyboard and a mouse are behind the same hub.
