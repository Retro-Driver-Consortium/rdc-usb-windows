# USB audio behind a high speed hub on rdcuehci.sys

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

What was run for issues [0117](../issues/0117-xp-ehci-audio-behind-hs-hub-open-fails.md) and [0118](../issues/0118-98se-ehci-audio-behind-hs-hub-no-playback.md): a full speed USB audio device behind a high speed hub on `rdcuehci.sys`, with the released code (0.2.3.0) and with rdc-usb-core's design records 0126 and 0128 to 0130 and this repository's record [0294](../design/0294-usb2-hub-audio-host-side.md). Every guest reading is an emulator reading. Nothing was read on a real hub or machine.

## Answer

**In the emulator a 48 kHz sound device with a stereo microphone plays and records at the same time behind one hub with a keyboard, a mouse and a stick, on Windows 98 SE, Windows Me and Windows XP.** With the released code Windows XP refused to open it, and Windows 98 SE and Me did not finish their start.

**What is still refused:** a 96 kHz stereo microphone beside a keyboard and a mouse. Playback goes on. Windows Me stops when the program then closes its sound (issue [0136](../issues/0136-me-96khz-microphone-behind-hub-stops-windows.md)).

## The emulator and what it can show

A local QEMU build with `usb-ehci` (`x-split=on`), `usb-hub` with one transaction translator (`tt=single`) and `usb-uac`, a full speed audio device with playback, a feedback endpoint (81h) and recording (82h). Stock QEMU does not run split isochronous transfers. The build checks each split's address, masks and size, and the bytes given to each microframe of the translator. It runs a split transfer whole at its frame, so it does not show the timing inside a real translator.

## The drivers

| Driver | `rdcuehci.sys`, SHA-256 |
|---|---|
| A: released code (0.2.3.0) | `d8b5ee7903a6daf8f5e64d6fc4cf16170505deed42fb3b5746d01effb23a7b26` |
| B: records 0126, 0128 to 0130, core `5658922b` and the commits it was made of | `0af0626e556ad0277edd9821826e198ce49da77581b023a82c99896ab4c15113`, `abdf169dcf89b333c14a8910c01b17a8c65df68fa786129144568b577d29bf58` |
| C: B on core `eac9e28c` | `a8941d9a312c8fb56f2879a135c5404f4a10f26a0a57f01e7353dc29ce2b1425` |
| D: core `c23e0cab`, with the change to the controller's start, and record 0294's request status | `c62b4fc8af91f0f41e040b12c8d84bc6d8ac711a4bebac1c7649b4308f805d5e` |

All are test builds that also log to the emulator's debug port.

`rdcuaud.sys` is the one of 0.2.3.0, installed by its Setup, on Windows 98 SE and Me. On Windows XP SP3 the same Setup, with its box for USB audio ticked and Windows' warning answered with Continue, left the device with Windows' `usbaudio.sys`, and the USB 2.0 controller with Windows' `usbehci.sys`; `rdcuehci.sys` was put on the controller by hand for the XP rows.

## The guests

Behind the hub: the sound device limited to 48 and 44.1 kHz, a full speed keyboard, a full speed mouse and a high speed stick. A program plays and records at 48 kHz stereo for 90 seconds in quarters of a second (360 at most) and counts 600 keys and 30 clicks typed meanwhile, and their order. "Stick" is the stick pulled and plugged twice during it; "copy" is 20 files of 1 MB copied to the stick, compared in its image file afterwards.

| Guest | Driver | Beside the sound | Keys of 600 | Played | Recorded |
|---|---|---|---|---|---|
| 98 SE, `usbaudio.sys` | B | stick | 600 | 359 | 354 |
| 98 SE, `rdcuaud.sys` | C | stick | 600 | 358 | 359 |
| 98 SE, `rdcuaud.sys` | C | stick | 600 | 358 | 358 |
| 98 SE, `rdcuaud.sys` | C | copy, files equal | 599 | 358 | 358 |
| 98 SE, `rdcuaud.sys` | C | copy, files equal | 598 | 356 | 356 |
| 98 SE, `rdcuaud.sys` | C | copy, files equal | 600 | 346 | 349 |
| 98 SE, `rdcuaud.sys` | D | stick | 600 | 350 | 353 |
| 98 SE, `rdcuaud.sys` | D | stick | 600 | 358 | 358 |
| 98 SE, `rdcuaud.sys` | D | copy, files equal | 600 | 347 | 347 |
| Me, `rdcuaud.sys` | C | stick | 581 | 341 | 344 |
| Me, `rdcuaud.sys` | C | stick | 594 | 312 | 316 |
| Me, `rdcuaud.sys` | C | stick | 585 | 354 | 354 |
| Me, `rdcuaud.sys` | C | copy, files equal | 595 | 355 | 354 |
| Me, `rdcuaud.sys` | C | copy, files equal, 3 starts | 600, 600, 600 | 354, 357, 357 | 351, 356, 357 |
| Me, `rdcuaud.sys` | D | stick | 586 | 332 | 329 |
| Me, `rdcuaud.sys` | D | stick | 589 | 300 | 306 |
| Me, `rdcuaud.sys` | D | copy, files equal | 525 | 315 | 317 |
| Me, `rdcuaud.sys` | D | copy, files equal, 3 starts | 600, 600, 600 | 356, 361, 358 | 356, 360, 357 |
| XP SP3, `usbaudio.sys` | B | stick, 2 starts | 600, 600 | 356, 357 | 360, 360 |
| XP SP3, `usbaudio.sys` | C | stick, 2 starts | 600, 600 | 357, 357 | 360, 360 |
| XP SP3, `usbaudio.sys` | D | stick, 2 starts | 600, 600 | 359, 358 | 360, 360 |
| XP SP3, `usbaudio.sys` | D | copy: 13 files, equal, then the stick was full | 600 | 362 | 361 |

- **The missing keys** are not the sound's: released 0.2.3.0 loses about as many in the same guests without sound (issue [0132](../issues/0132-9x-usb-keys-lost-beside-stick.md)).
- **The missing sound** in some rows was read while the computer ran many other guests; the row with 312 at 90 % load, and the row with 525 keys and 315 did not come back in three more starts. It is not shown that load is the reason.
- **Three plays of about three seconds** followed most rows on 98 SE and Me (48, 44.1 and 48 kHz): each ended in 3.03 to 3.2 seconds, and a recording beside a playback was complete.
- **On Windows XP the recording's peak** was the emulated microphone's 16384. On 98 SE and Me it was 0: the device starts muted there, and the bytes arrived in full.
- The emulator counted no wrong split, no translator budget exceeded and no microframe over its bytes. The driver's log counted 0 failed keyboard and mouse transfers while the microphone was sent before one.
- **One start on Windows XP with driver C stopped for good** inside `usbaudio.sys`; it is not in the table. Issue 0117 has its cause; driver D holds the cure.

### Without the sound device

The order of the interrupt pipes changed too (core record 0130), so the keyboard, mouse and stick were read alone, with the stick pulled and plugged twice.

| Guest | Released | New |
|---|---|---|
| XP SP3 | 600, 600 | 600, 600, 600 |
| 98 SE | 600, 600 | 600, 600 |
| Me | 579, 581, 583, 580, 582, 581 | 584, 584, 582, 581, 580, 582, 585 |
| Me, the copy in place of the pulled stick | 600, 600, 600 | 600, 600, 600 |

### 96 kHz

The same device with its default rates, whose best setting is 96 kHz stereo both ways.

| Guest | Result |
|---|---|
| 98 SE, `rdcuaud.sys` | 2 starts: 600 and 596 of 600 keys, 359 and 357 quarters played, nothing recorded, the program ended normally. In the second Windows did not finish its shutdown within two minutes |
| 98 SE, `usbaudio.sys` | stood at an empty desktop during its start, as with 0.2.3.0 |
| Me, `rdcuaud.sys` | 5 starts: played, nothing recorded, Windows stopped when the program closed its sound |

### Controls

- Released code, sound device alone behind the hub: XP `waveOutOpen` 32 ("device 1 endpoint 81: no periodic bandwidth; refused"); 98 SE stood at an empty desktop. Me, with keyboard, mouse and stick too, stood at an empty desktop.
- Windows' own `usbehci.sys` on XP: opens the device beside a keyboard and records; its plays took 3.1 to 17 seconds, longer while the computer was busy.

## Host tests

In rdc-usb-core, with Microsoft Visual C++ 6.0 and Open Watcom: `test_ehci_ctsched` (2,535 checks), `test_ehci_ct`, `test_sched`, `test_uhci_ct`, and the altered copies of `tests/test-ehcib-seam-mutations.py`. Here: `test_ehci`, `test_trset`, `test_ehciiso` (22,844 checks), `test_ntinst`.

## Not read

- A real hub, a real audio device or a real EHCI controller.
- Windows 2000; `rdcuaud.sys` on XP behind this driver: bound by hand there it started, and Windows offered no sound device. Not looked into.
- A hub with a translator per port.

## What a real computer has to show

On Windows 98 SE, Windows Me and Windows XP, on a port that `rdcuehci.sys` drives, with a USB 2.0 hub:

1. A full speed headset or sound adapter with a microphone, alone behind the hub: it opens, plays for some minutes without gaps, and records while it plays.
2. The same with a sound adapter that has a feedback endpoint (an asynchronous one).
3. Both again with a keyboard and a mouse behind the same hub, typing and moving while it plays and records: no key missing or stuck, no click missing.
4. The log line at the microphone's close: how many keyboard and mouse transfers failed. 0 is expected. If keys go missing, the same again with `RdcUsbIsoBeforeInterrupt` 0.
5. The driver's log has no "no periodic bandwidth; refused" for a device of 48 kHz.
6. The same adapter in the computer's own port, without the hub, still plays.
