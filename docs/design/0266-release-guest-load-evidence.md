# 0266 - Release guest load and UAS copy evidence

Status: Agreed. The maintainers directed these release gate corrections.

The fresh-install gate (roadmap task 13.15) and the release stress gate use
the required legs in their suite definitions. Each UAS copy variant needs
a cold-boot PASS receipt, a 64 MiB copy verified by SHA-256 from the disk
image and a SuperSpeed attachment in that boot. A guest PASS without this
proof fails the check. An unreadable copy image still yields a rig receipt.

A timed UAS or Bulk-Only load fails on a step deadline or an unrecovered
helper hang. Compare the guest's summed load time with the monotonic host
receipt span from the first timed pass BEGIN to the last timed pass END.
Allow 10 percent of the guest sum plus 60 seconds for clock and receipt
timing differences. Keep the existing pass sequence, I/O and compare checks.

The archived Windows 98 SE screen in
`tests/guests/stress/fixtures/dialogs/shake2-disk-write.png.b64` asks for
any key and has no buttons. Use Escape as the matrix rig does. Keep the
guard and confirmed UAS detach window. A Disk Write Error outside that window
fails the leg and requires a decision at the cut under issue 0061.

Host tests exercise the FAT32 read-back, timeout and hang grading, load
timing and guarded key choice. Dry plans check the required leg selection.
The live acknowledgement, forced replug and successful copies and loads
require guest readings.
