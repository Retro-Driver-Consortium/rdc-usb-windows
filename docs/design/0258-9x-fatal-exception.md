# 0258. Stop a guest reading on a Windows 9x fatal exception

Status: agreed for the directed guest rig correction.

On Windows 98 SE and ME, recognise both text-mode messages, "A fatal
exception" and "An exception". Read the code and first segment:offset
from the blue message. A matching fixed layout is sufficient to stop the
reading. For "A fatal exception", show an unreadable field as question
marks of the same width as that field. For "An exception", show an
unreadable address as a single question mark. Preserve the original
frame, log the decoded fault, try Enter once and stop the reading
with a guest fault and a failing exit. A failed dismissal still stops
the reading. Existing disk errors and windowed dialogs
keep their current handling. Check screens read outside the shared
watchers before classifying or acting on a dialog. Log the CM fault
before moving its evidence and removing the work folder.

Use the retained b2-w048 frame from lows-fix-msi-98se-r2 and b2-w054
from lows-fix-msi-me-r3 for the two fatal layouts. The non-fatal layout
is shared by the retained 98 SE and ME frames from the msi0e rerun.
Match the title, fixed first-line phrases and keyboard prompts in that
layout. Read hexadecimal cells from the same frame so the evidence and
the decoded fault refer to a single observation. The existing QEMU
screenshot interface returns that observation. A separate physical memory dump would require a
second observation and shared access to QEMU's dump path.
The title and first line move with the message's line count; the bullets and prompt do not.

Replay all four captures, changed and unreadable fields, and unrelated
screens on the host. Check the saved frame, input count, fault propagation
and failed dismissal. Run the existing screen and runner checks and
verify the new replay fails on the fatal-only matcher. No guest run is
required.

The 98 SE and ME fatal captures have SHA-256 values
`95646b6b02d423b68f6fa288c184685c229e46ae08b17e8ad5e032d2c1f3ab60`
and `3691e4fca2dc467dffb0556d7dfabf49ca57e4de75b1451ec64ed22c1f03e3cc`.
The 98 SE and ME non-fatal captures have SHA-256 values
`2db1f36e37a52524f01031ae412d02f0c3b3a211ba2cb47bfef2f7891f90d34f`
and `f1547a0d0c7981ce16383a5459549c743286219498237a232160040e90815f65`.

The capture cells agree with the installed QEMU standard VGA ROM
`vgabios-stdvga.bin` (SHA-256
`e8fc9e55790dbe3cb31f019a3deb57206ba6c54f5e581adb2ab2677a9d391472`).
The 16-byte glyph for zero starts at file offset `0x7560`. The other
digit and letter glyphs sit at `0x7560 + 16 * (ASCII - 0x30)`.
The matcher stores fingerprints of those raster patterns.
