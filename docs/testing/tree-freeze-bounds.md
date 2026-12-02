# USB Tree stop and descriptor deadline host readings

Design record [0140](../design/0140-tree-freeze-bounds.md).

## Confirmed USB stop after a device change

The x86 MSVC 6.0 host runner executed the production USB stop
transaction with simulated CONFIGMG and device-change notifications.
An unrelated departure before the fresh walk allowed the stop on NT
and 9x. One notification during the walk caused one reread and then
a stop. A missing target, changed removal relations and continued
notifications all refused the stop without calling CONFIGMG to stop
the device. Continued notifications used exactly two walks. The 9x
success ran QueryRemove and Remove. The suite passed 2559 checks with
zero failures.

The same fixture using the production transaction from 25b519e69
reported 13 failures. Both unrelated-departure stops were refused.
The single notification during a walk also prevented the stop. The
missing target, changed set and continued notifications each refused
after one walk, where the new fixture expects two.

The archived XP xHCI stress run shows S1 D: stopped and detached,
followed by the old generation-check refusal on S2 G:. In the 98 SE
xHCI run, host-evidence.jsonl lines 22-25 record S1 unplugged and then
S1, S2 and S3 plugged in just before the step 6 /eject. S1 moved from
F: to H: (serial-stress-retry.log lines 313-325 and 2480). The archive
shows the S1 H: confirmation with OK focused, Enter sent and exit 1.
Late arrival broadcasts while that dialog was open most likely tripped
the old generation guard, the same defect observed on XP. The /eject
response text and CONFIGMG return were not captured, so the cause
remains unconfirmed. These are readings of the previous Tree on
emulators. A guest reading of the changed guard is still owed.

## Queue timing and eject worker storage

The host runner built and ran test_tr with MSVC 6.0 on x86
(2407 checks) and test_door_desc with MSVC 6.0 on x86 and WDK 7.1
on amd64 (3426 checks each). All three legs passed with zero failures.

- The Tree fixture runs the production eject UI route, transaction,
  walk, relations parser and result handling against mock Windows
  calls. The successful NT stop covers both walks and a nonempty
  relations list. The 9x stop covers query then remove. Hooks count
  zero CRT malloc, calloc or free calls while either worker runs.
- Closing the main window suppresses a success and displays a rights
  failure in an unowned box. The elevation offer remains available.
  The tray filter lets session, device and power messages through
  during deferred exit. The fixture also covers synchronous WINWDM,
  quitting before handoff, a missing receiver and failed worker start.
- The Tree treats a fast ERROR_BUSY and a failed 400 ms descriptor read
  with a different error as busy and skips the next read on that port.
  A busy fast BOS read also suppresses a later string read. A failed
  399 ms read and a successful 500 ms read allow another.
  The fixture starts these readings near the tick count wrap.
- The door fixture keeps its power gate held through the timer expiry.
  The IRP completes with busy and zero bytes once at 500 ms. A late
  service take before the DPC also completes with busy. A take at
  400 ms gets the full 5000 ms transfer wait. Transfer timeout returns
  STATUS_CANCELLED and retires the transfer. The cancel, flush and
  rollover readings remain covered.
- The same new vectors using the preceding source recorded six CRT
  heap operations on a successful NT stop and four on 9x. They also
  recorded a 100 ms transfer wait after a take at 400 ms, the dropped
  main-window failure and elevation offer, a blocked session message,
  an accepted WINWDM stop while quitting and a second descriptor read
  after a slow failure. The earlier implementation already passed
  the queued timer expiry and the missing receiver and start failure
  controls.

## Initial worker and timer readings

The host runner built and ran `test_tr` with MSVC 6.0 on x86
(2203 checks) and `test_door_desc` with MSVC 6.0 on x86 and WDK 7.1
on amd64 (3369 checks each). All three legs passed with zero failures.

- The Tree fixture holds the eject worker before letting it run. A second
  stop is refused; the result and Windows 2000 stopped mark are collected
  on the UI thread. The cases cover an early completion message, a failed
  post, closing the main window, and quitting while the receiver still
  has an outstanding worker.
- The door fixture advances the interrupt-time clock without running the
  controller worker. The request is still pending at 499 ms and completes
  with busy and zero bytes at 500 ms, including across tick wrap. A cancel
  that has claimed the IRP, a flush that wins, and service that wins each
  leave one completion and release the fixture's references. Starting a
  transfer at 499 ms leaves a 1 ms transfer wait. A timely controller
  pass still returns the bytes through the original descriptor path.
- With the release base's production functions, the x86 Tree fixture
  reported 30 failures. The stop ran before the UI returned, a second
  request was admitted, no result was posted, and exit destroyed the
  receiver immediately. The x86 door fixture reported five failures:
  both the ordinary and wrapping deadline cases remained pending at
  500 ms, and the service case still passed 5000 ms to the transfer
  wait. The existing cancel and flush winner behavior also passed on
  the base. The base fixture used the base signatures and its prior
  timeout expectation for the earlier tests.

The native Windows host maps NTSTATUS 0x80000011 to Win32 error 170
(`ERROR_BUSY`). Microsoft's USBView sample checks the success and byte
count of the descriptor IOCTL and drops the failed descriptor. Source
reading: Windows-driver-samples, `usb/usbview/enum.c`, the configuration,
BOS and string readers. Legacy Windows busy-error translation and
responsiveness are guest readings still owed under task 12.9-R.


## Windows 98 SE guest readings of the stop and descriptor deadlines

Candidates and hashes are those of
[Tree guest readings](tree-guest-readings.md), section "Safely Remove on
Windows 98 SE". Each is a single reading in QEMU (TCG); the Tree sources of
both candidates are identical.

- **Responsiveness during the stop (b-stop).** Candidate A, one reading.
  The stop ran from the confirmed answer to the success dialog in 1229 ms;
  the devnode stop ran 576 ms from its start to the completion read, and the
  second probe's devnode check still saw the device started. Four `WM_NULL` probes were sent and all four were
  answered, in 114, 95, 78 and 15 ms, one of them with the devnode shown
  started afterwards. The window answered during the stop. The leg's
  verdict was FAIL because the last probe and its devnode check straddled
  the end of the pending interval, leaving one 543 ms gap between a
  qualified probe and the next sample against its 400 ms bound. The rig has
  since changed the rule so that a probe answered before the completion
  read counts when the next devnode sample sees the stop done; a replay of
  these records passes and a replayed 1000 ms freeze fails. That replay is
  host-side; no guest reading was taken under the new rule. The reading
  gives no sign of a stalled window.
- **Responsiveness in the device legs.** The Bulk-Only device leg recorded
  one answered probe in each candidate: 45 ms over 493 ms from confirmation
  to result (candidate A) and 24 ms over 479 ms (candidate B). The UAS device leg's stop completed before the first in-flight
  reply, so it proves removal and not in-flight responsiveness. The disk
  legs' answers (41 to 152 ms) were not a requirement.
- **Held stop (b-held-stop).** Not held. The test build's rendezvous (a
  cancelled take-off during the stop) was not reached in 90 s and the stop
  completed ordinarily. The ordinary stop checks were met (one answer in 9
  ms over 375 ms), but this is not a held-stop reading. A held-stop proof needs the hold taken during the stop and an E9
  receipt.
- **Descriptor read (b-descriptors).** Completed before sampling. The read
  is synchronous on 98 SE; the pane's first populated output and the
  handler's begin record share one tick (the end record follows 197 ms
  later and includes the pane capture), so no independent in-flight
  observation or held-latency proof exists. The reading records fresh descriptor output
  (4919 bytes) and one pre-handler answered probe. It cannot show the
  500 ms budget on 98 SE; that bound stays a host and emulator-door
  reading.
