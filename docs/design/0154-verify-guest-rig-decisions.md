# 0154. Verify guest rig decisions and snapshot publication

Status: agreed under the maintainers' blanket decision.
This follows design 0152 for the opt-in guest rig. Guest status: no guest
reading yet.

First validate the installer and measured liveness receipts at result
publication. Result schema 2 requires PASS publication from a closed
judged interval with at least two heartbeats and no stalls. Select one
helper transport, reconcile host and guest gaps
within the recovery window, and keep XP stalls terminal. Bound readiness
and shutdown observations. Distinguish a guest shutdown event from the
host process exit status and require both for snapshot admission and PASS.

Then verify window ownership and choices before advancing. Require a
configured search source, bound progress waits, preserve failure evidence
and record deferred restarts. Confirm dialogs close after guarded keys.
Isolate volume probe failures and report them to the caller.
Probe present RAM disks and leave remote drives outside local probing.
The XP hardware wizard defers input while New Connection Wizard is
foreground. The relrig shake2 capture supplies the active caption
fingerprint. A fresh observation of Found New Hardware is required
before the next key. Existing guest entry points retain their behavior.

Use the E0HELP artifact built from the shared source in design 0153.
The earlier setup hash is an OLD receipt for judge input. Artifact
verification and new snapshot legs require the current pin. The relay
status records are dispatched as evidence, and only heartbeat records
supply guest ticks.

Finally bind snapshots to a hash of the normalized backing path, full
library, shared dependencies and pin contents, with line endings
normalized for repository text, caller-measured builder
inputs and image tool identity. Reject
key-like text before publishing metadata. Flush and fully verify new
bases and rehash the OS image after building. Keep pruning under the
root lock. Account for published base image lengths, report unmet limits,
and document responsibility for transient builds, evidence and overlays.
A surviving entry with uncertain leg metadata remains protected while
an unaccounted leg disk could still depend on it.

Host fixtures will cover each stage, including interrupted publication,
receipt gaps and relay status, old helper receipts, XP focus changes,
shutdown errors and budget exhaustion.
Run the rig and screen suites and the repository text and list checks.
Guest readings remain follow-up work.
