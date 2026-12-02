# 0184. Capture the SweetLow Windows 98 SE desktop

Status: captured and adopted under record 0170. See the
[SweetLow desktop reading](../testing/sweetlow-desktop-capture.md).

The archived 640 by 480 setup frames from win-matrix r2/98se-sl,
win-matrix r1/98se-sl-damaged and win-next3 r2/98se-sl agree after
masking the tray clock and stationary cursor area. The r2 screenshot
is screens/setup-desktop.png, PNG SHA-256
8a5c6acb333d15a82054d17a55a1cfe7d0120507a0b7403545a7d56abea6a243.
Its normalized RGB SHA-256 is
0fab93b1e482131d632b977921202cc3e4459759be46730c69754e1897dc0f8a.
The mask blanks x 312 through 343 on rows 232 through 263, and
x 560 through 639 on rows 454 through 479. The mask retains the
desktop icons, including the file on the right, and the taskbar to
the left of the tray. Use this digest as an unverified capture
reference. The archived frames do not authorize matrix input.

The queue boots the standalone SweetLow qcow2 through a private IDE
overlay on Box 3. Use the matrix setup CPU, RAM and standard VGA and
the Windows 98 SE TCG placement from tests/guests/placement.json.
The backing file is read-only and checked by size, modification time
and SHA-256 before and after the job. Capture two fresh matching
native frames at least eight seconds apart, resetting the wait on a
missing or different frame. The capture sends no keyboard or mouse
input. Request ACPI shutdown and require a QMP SHUTDOWN event with
the guest-shutdown reason and zero process exit. Save the raw frames,
the masked candidate, the timing and shutdown evidence, the base
check and the log in the capture receipt. The candidate is UNVERIFIED
until the emulator evidence is read.

After confirmation, the existing adoption tool checks the receipt,
artifact hashes, both frames against the reference, the elapsed time,
the shutdown event and the masked PNG before publishing the desktop
and fingerprint. The screen library maps 98se-sl to desktop-98se-sl
and the shared desktop matchers require the published asset. The
matrix setup screen and its Win+R guard use that mapping without
runner changes. The post-install keyboard-poller display has a taskbar
button absent from the setup desktop. It would need a separate reading.
The 98se and ME desktop templates keep their existing fingerprints.

Replay the masked archive, two changed masked areas, a changed desktop
pixel and missing or corrupted evidence. Verify that the 98se desktop
does not authorize the SweetLow profile. A single live emulator reading
must show both settled frames, clean shutdown and unchanged backing
state before adoption.

Before boot, inspect the private overlay's qcow2 backing path and
format and recheck the pinned base hash. Record the verified path in
the base-state evidence. Start paused and attach the shutdown monitor
before resuming the guest. Bound the wait for each screendump by the
remaining desktop deadline. Preserve observed shutdown events and the
first failure in the receipt, including when temporary storage or
cleanup fails. Any failed base check fails the capture.

Use host fixtures for the backing path and hash, stalled screendump,
early shutdown, temporary-directory failure and cleanup errors. The
adopted desktop and its fingerprint retain their recorded reading.
