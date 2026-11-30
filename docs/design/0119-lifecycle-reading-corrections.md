# 0119 - Windows Me lifecycle reading corrections

[Record 0122](0122-me-cut-report.md) replaces the Me cut transport
described below.

Cut diagnostics are best effort. The helper attempts COM1 checkpoints
independently and reopens the port after suspending Setup to report the
verified Intent cut. A reporting failure leaves the cut in place. The host
still requires the log and Summary prefix and the marker, followed by the
durable Intent check on reboot. A silent cut timeout, including a cut
whose report could not be sent, retries once on a fresh Me overlay.
Recognize the earlier helper's COM1 access-denied (5) and
sharing-violation (32) entry failures in a complete cut-error block as
serial failures eligible for the same one retry.
Other cut errors remain terminal. Windows 2000 still requires measured
PnP quiet before seeding, regardless of COM1 availability.

Require the Me untick removal decision before confirmation and the
separate removal result after confirmation. An identical Me update
repeat must report reuse before confirmation. Keep the exit, inventory,
ownership and live device checks for both legs and the existing
decision checks for the other systems. The Me checks require Setup's
Windows 9x UAS withdrawal and reuse preview changes from 3db10371. The
pinned combo build 34187462 carries both changes.

Use scripts/check-fdsnap.ps1 to exercise port open, timeout setup and
write failures, short writes, a cut-summary read failure after a
complete cut-log report, and PnP quiet with stubbed Win32 calls. Replay
the lifecycle decisions and the earlier entry failure. Check that real
cut errors, misordered decisions and reinstall actions still fail the
reading.
