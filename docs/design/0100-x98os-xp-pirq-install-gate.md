# 0100 - Require a completed install for XP PIRQ readings

Status: Proposed.

Scope: The XP x12pirq and x12pirqoff regression rig and saved-run
judge. These readings cover the E7250 routing behavior of roadmap
task 6.4. Task 6.4-R's Windows 10 and 98 SE readings stay with that
task. This record defines the XP PIRQ jobs' restart and retry on exit 4.
Record 0080 governs the installation profiles and still allows exit 4
only for its 9x xHCI jobs.

## Evidence

The starting rig is in the rdc-usb-windows repository at
e9b0ad520ba8095ea02e5dbe81867367a6e58d47. See
[record 0080](0080-x98os-install-profiles.md) for the XP q35 profile.

The x12pirqoff r3 emulator reading used the staged split211 regression
rig from rdc-usb-windows commit 7dd14037005eec71fa97b747b3c0fbf9733b5739
and the staged package pkg/x98-release. The package's PACKAGE.TXT SHA-256 is
272514c70ba70f90a317a1c2ad09e2a31b757c74cedb216c8bf00253e18ceb84.
Its QEMU binary was rdc-models2, reporting 11.1.2, 80 commits after
the upstream release, at 7a1ff11 with local changes. The saved
cmdline-o0.txt records the model settings and reboot action.

In the split211 regression evidence, use split211-reg-x98i-xp-x12pirqoff-r3
for the blocked reading and split211-reg-x98i-xp-x12pirq-r2 for the
successful control. In r3, logs/install.txt lines 127-150 show the pending
install timeout and exit 4 before staging or binding the xHCI INF.
The recovered WINDOWS/setupapi.log lines 2731-2768 show a completed
NULL install for the emulated VGA adapter and unresolved compatible-driver
searches for 8086:9CB1. Lines 2769-2799 show that the controller received a
NULL driver on the next boot. The r3 host.log records ordinary power-off,
so it gives no timing for the restart introduced here.

## Install and retry

The XP SP3 x12pirq and x12pirqoff readings require the package installer
to exit 0 or 3 before the rig starts the measurement boot.

On the first exit 4, retain the installer log and console output, mark
the retry on the overlay, and request a Windows restart. The rig's QEMU
reboot action ends the process. After the ordered restart request and
power-off marker, allow up to 420 seconds for a clean QEMU exit, limited
by the remaining run deadline. This gives a slow guest more time than
the ordinary 90-second power-off wait. If the wait times out, log its
bound and skip the final screenshot so a closed QMP connection cannot
mask the restart result. Log deadline exhaustion when there is no time
left to wait or to start the retry. Only a clean exit before cleanup
permits a cold start on the same overlay for the retry.

The existing wizard watcher can finish any remaining Found New
Hardware pages during the retry boot's settling period. The installer
then runs once with its log, console output and exit recorded under
separate names. A retry exit 4 fails the leg and names both sets of logs.
Other unsupported numeric exits fail the leg. Missing, ambiguous or
non-numeric exits leave the leg unread. An ordered restart request with
no retry exit leaves the leg unread and names both sets of logs.

The host gate and saved-run judge require unique exits and an ordered
restart marker for a retry. The existing controller binding,
started-devnode and functional checks apply to either successful
attempt. Other profiles and the product installer retain their behavior.

## Steps

1. Add the XP PIRQ installer restart and separate retry logs to the XP
   q35 profile from record 0080. Check the generated guest commands.
2. Gate measurement on the installer result in the host loop and the
   saved-run judge. Use the markers from step 1 to check both paths with
   host self-tests, then replay the saved readings.
3. Read the release x12pirqoff leg on the XP q35 emulator with the gate
   in place. Retain the installer logs and the measurement evidence.

## Checks in order

1. Run python -B -I tests/guests/x98os/selftest.py. The host tests cover
   the retry bound, retained logs, valid and invalid marker sequences,
   a delayed restart, QMP loss, nonzero QEMU exit and the run deadline.
2. Copy each saved reading's result.json and logs to a scratch folder.
   Run python -B -I tests/guests/x98os/run_x98os.py check --dir <copy>
   on each. Expect FAIL for PIRQ-off r3 and PASS for PIRQ-on r2.
3. Rerun the release x12pirqoff leg on an XP q35 base to time the restart
   if requested, and to observe binding, polling and functional checks.

## What is not decided

There are no open design choices. The live XP emulator reading is owed.
