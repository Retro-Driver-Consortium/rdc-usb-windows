# 0294 - Sound behind a USB 2.0 hub: the setting RdcUsbIsoBeforeInterrupt and two answers for isochronous pipes

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Agreed. It is the host's side of rdc-usb-core's design record 0129 and needs that core (contract 0.51, settings table version 7).

## The setting

`rdcuehci.sys` reads one more value, `RdcUsbIsoBeforeInterrupt`, as it reads its others: the controller's driver key first, then the machine-wide key. Absent or any number but 0 is on. With 0 the core refuses a microphone that has no other time on a USB 2.0 hub than just before a keyboard's or a mouse's transfer; everything else is placed as with 1. It is taken at the controller's start.

- The INFs write 1: `rdcuehci.inf`, and `rdcuehcw.inf` in both its forms.
- RDC USB Settings lists it among the advanced rows of the "USB 2.0 and 1.1" tab.
- The driver's log says when a microphone was opened that way, naming the setting, and at its close how many keyboard and mouse transfers failed meanwhile. The USB Tree's report carries the log.
- The boot storage VxD's table gives the default.

## The reset of an isochronous pipe

A client's reset of a pipe (`URB_FUNCTION_SYNC_RESET_PIPE`, and the form that clears a stall) ends its transfers, then closed the pipe in the core and opened it again. That puts the host's data toggle back to DATA0. An isochronous pipe has no toggle: each of its packets is DATA0 (USB 2.0, section 5.6.4). And the close gave up its place on the hub's transaction translator, where another pipe opened in between could take it.

Windows XP's `usbaudio.sys` resets a stream's pipes after every request. In a guest with playback running, the microphone was opened between the close and the open of the feedback endpoint, the feedback endpoint was refused, and playback went on with 6 or 7 frames a packet instead of 48.

An isochronous pipe now stays open at a reset, once its transfers are ended. Every other pipe is closed and opened again as before.

## A request whose every packet failed

`rdcuehci.sys` completed an isochronous URB with success also when each of its packets had failed, for example after a pause of the computer longer than the request. Windows' header names a status for this: `USBD_STATUS_ISOCH_REQUEST_FAILED`, returned "if all packets in an iso transfer complete with an error".

It matters to the recording side of Windows XP's `usbaudio.sys`. Its handler takes the pipe's spin lock, sees that a request it was told is good has no good packet, and calls its submit routine, which takes the same lock again. On a kernel for more than one processor the system stops there for good. A guest did: the memory image holds the request with ten packets of status C0000011h, the handler's count at ten and the lock taken. Told of the failure instead, `usbaudio.sys` goes another way: it resets the pipe and submits again.

The URB now carries that status, and its IRP `STATUS_UNSUCCESSFUL`, when each of its packets failed and nothing else ended it. The packets keep theirs. (A transfer the core fails as a whole gives the URB the same status, as before.) The guest's stop was seen without this change; it could not be brought about at will, so no guest shows the recovery. `rdcuaud.sys` already reads it as a lost time and goes on.

## Tests

`test_ehci`: the row's place in the start's table, its default when it is absent, the value when it is read. `test_trset`: the row shown, its default, 0 as off. `test_ehciiso`: the reset of an isochronous pipe closes and opens nothing, that of an interrupt pipe does both; without the change it fails. A request of 10 and of 256 packets, all failed, and with one good packet at each end or in the middle; without the change it fails. The guest rows are in [ehci-audio-behind-hub.md](../testing/ehci-audio-behind-hub.md).
