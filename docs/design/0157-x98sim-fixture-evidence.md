# 0157 - x98sim fixture and fault evidence

Status: Agreed for the directed rig corrections.

The X2.4, XL.7, X29.3, X24.3 and X26.6 legs keep the existing fault
injections and driver expectations in the x98sim rig README and leg
table. The changes apply to fixture setup and the reading of evidence.

- X2.4 runs the second I/O probe only after a successful controller
  stop and restoration. Use the native device tool when present and the
  CM tool on x86 when it is absent. Saved readings need the controller
  stop and restoration evidence even if they used the keyboard fixture.
- XL.7 requires staging, attachment and verified driver start. Clean up
  a partial USB UAS attachment before retrying it. Report a timed-out
  guest update without reading its output stream after termination.
- X29.3 pairs warm-reset requests with model reset records, in trace
  order. A missing record is a rig failure when the requests and
  SS.Disabled sequence would otherwise pass.
- X24.3 requires a complete, correctly sequenced refusal budget once the
  trace identifies the injected target. X26.6 checks the current
  StoreJet attachment before arming and treats a missing successful
  ABORT TASK as a failure once both delayed timeouts are established.
  Missing setup evidence continues to give RIG.

Add offline selftests for each failure path, exercise saved hub traces
and run the nested selftests and source checks before packaging the rig.
The rig checks use mocked QMP and saved emulator readings.
