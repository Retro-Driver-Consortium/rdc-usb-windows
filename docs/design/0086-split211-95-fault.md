# 0086 - Split211 Windows 95 fault evidence and replug rig

Status: Proposed.

A fault reading requires exactly one inj05 firing in its trace and both
a matched successful No Op completion and slot invalidation after the
fire, in either order. Report recovery from the full trace separately.
When the guest reaches POST, also require both events in the trace prefix
observed at POST. Without POST that assertion is unread and the reading
cannot pass.

Read the hosted stick after QEMU closes, including when the guest misses
its deadline. Report an absent file, an unreadable image or file, a
mismatch, or a match. Guest completion and the ordered compares still
decide whether the reading can pass. Capture the screen at the deadline
and retain it with the raw serial and debugcon logs in the run folder.
Report missing raw logs and a missing screenshot after a deadline.

On Windows 95 OSR2, use a small Win32 probe built with the existing MSVC
6.0 Windows 95 probe toolchain. Bracket the registry arm and clear with
serial markers, and verify each change by reading back the value. Bracket
the wait and volume probes as well. Scan mounted drive letters for a
byte-for-byte match with the seeded TESTDATA.BIN and report the selected
letter. Limit retries in the probe and retain the host deadline around
guest operations. NT registry setup, the unplug sequence and the native
guest batch keep their current behavior.

After WRITE OK on OSR2, call the probe for a final 30-second Win32
Sleep. The DOS CHOICE wait in the minimized command window can stall
after the compares. Emit FINAL WAIT ENTER and FINAL WAIT RETURN around
the call. Emit FINAL WAIT OK only after verifying a fresh STEP.OK.
Completion requires ENTER, RETURN, OK and END in order, and rejects
FINAL WAIT FAILED or RIG FAIL. Report the ordered compares separately.

For the OSR2 fault leg, substitute WINWDM.386 from rdc-winwdm commit
6a880663a7f014c35c46e81c69d157d827de7608, which contains 2294644.
Its SHA-256 is
0238f4f33d34502144b0665bb0900c7a4fa1538bb8fc01e0bd7c8ade21eb949c.
Stage it privately with the existing regression base, controller binary
and storage class and PDR. Other regression packages keep their inputs.

Host checks exercise both event orders, stale or missing evidence, bad
completion and multiple fires, the POST boundary, timed-out image reads
and a completed matching run. Exercise the breadcrumb order, volume
selection, final timer acknowledgment and a timeout after WRITE OK
without booting a guest. Run the WINWDM PnP lifetime
host test against the pinned source. The OSR2 guest run is still owed.

## Roadmap tasks

Task 2.11 uses this rig to compare the split driver with the pre-move
build. The OSR2 reading contributes to the halted-controller case of
task 6.7-R.

## What it was written from

- The Windows rig in rdc-usb-windows at commit
  e9789738d8d807e08273daf812c5326d79e637eb, under tests/guests/split211.
- The premove2 and r4ctl OSR2 fault readings under split211/regress.
  Their run-debugcon.log files show one injection each and recovery.
  Their run-serial.log files end before POST.
- The rdc-winwdm commit and WINWDM.386 hash recorded above.

## Order of work

1. Replay the saved logs and exercise missing and repeated events.
   Infer hosted debug echo from the full trace: at least three paired
   controller records per unpaired controller record, excluding firing
   markers from the vote. In echo mode collapse adjacent pairs, including
   firing pairs, before counting. Use the same mode for the POST prefix.
   Test single-write and echoed traces with one and two firings, and
   exercise the NT 4.0 fault path through the hosted runner.
2. Check strict readback on malformed disk fixtures. Build the helper
   and exercise command dispatch with host file and registry fixtures.
3. Pin the tested helper image and stage the rig from the committed
   sources. Check the wrapper's inputs before the OSR2 emulator reading.
