# 0117 - Windows XP: USB audio behind a high speed hub on rdcuehci.sys does not open for playback

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open. Emulator readings only, cause not established. Release 0.2.1.0 behaves the same, so it is not new with the pin at core `949435b3`.

## What was observed

A full speed USB audio device (QEMU's `usb-uac` model) behind a high speed hub with one transaction translator, on the EHCI controller, so that its isochronous transfers are split transactions. QEMU's EHCI was started with `x-split=on`. Windows XP listed the device, and `waveOutOpen` returned 32 (bad format) for 48 kHz 16-bit stereo, eight tries 15 seconds apart. The same device on the xHCI controller, in the same run, played and recorded. Storage on the EHCI controller passed in the same run.

## Not known

Whether the fault is in `rdcuehci.sys`, in Windows' audio class driver or in the emulator's split transactions, and whether it happens on a real machine.
