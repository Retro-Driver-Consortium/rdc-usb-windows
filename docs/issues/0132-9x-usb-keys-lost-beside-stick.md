# 0132 - Windows 98 SE and Me: keys of a USB keyboard are lost while a USB stick is written to or plugged in

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open, planned for 0.3.0.0. Emulator readings only. Releases up to 0.2.3.0 have it too. The cause is not known.

## What was observed

`rdcuehci.sys` on QEMU's EHCI, a high speed hub, and behind it a USB keyboard, a mouse and a stick. The host typed 600 keys in about 48 seconds, pressed and released at 30 ms each, and a full screen program in the guest counted them and their order.

| Guest | Meanwhile | Driver | Keys counted of 600, one number a start |
|---|---|---|---|
| 98 SE | 20 files of 1 MB copied to the stick | 0.2.3.0 | 594, 595, 597, 599 |
| 98 SE | the same | for 0.2.4.0 | 597, 600, 596 |
| 98 SE | the same, and sound both ways | for 0.2.4.0 | 598, 599, 600, 600 |
| 98 SE | the same, typed on the PS/2 keyboard | 0.2.3.0 | 600 |
| 98 SE | the stick pulled and plugged twice | 0.2.3.0 | 600, 600 |
| 98 SE | the same | for 0.2.4.0 | 600, 600 |
| Me | the stick pulled and plugged twice | 0.2.3.0 | 579, 581, 583, 580, 582, 581 |
| Me | the same | for 0.2.4.0 | 584, 584, 582, 581, 580, 582, 585 |
| Me | the 20 files copied to the stick | 0.2.3.0 | 600, 600, 600 |
| Me | the same | for 0.2.4.0 | 600, 600, 600 |

- **Load of the test computer is not the whole answer.** The last two numbers of each driver on 98 SE and the last three on Me with the pulled stick were read at a second time, with fewer other guests running (63 % load). Me lost the same number again; 98 SE lost fewer. In the copy row Me lost none in 12 starts side by side, six of them with sound. One earlier start with sound and the copy counted 525 and did not come back.
- On Me the keys are missing in two gaps, one for each time the stick is plugged in again, and on 98 SE in one. They are next to each other, not spread. The mouse's clicks all arrived.
- The files on the stick were right each time.
- The emulated keyboard's own queue of 16 events did not fill up (`hid_kbd_queue_full` was traced in the later runs on 98 SE and in all but the first on Me). So the controller took the missing keys from the keyboard, and they were lost after that. Whether in the driver or in Windows is open.
- On Windows XP nothing was lost in the same rows.

## Next

Count the keyboard's reports in the driver, and what it hands to Windows' HID driver, during one copy. Then repeat on `rdcuxhci.sys` and with NUSB's EHCI driver, to see whether it belongs to `rdcuehci.sys`, to the storage driver or to Windows.
