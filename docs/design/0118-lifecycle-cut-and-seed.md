# 0118 - Windows Me cut and Windows 2000 seed readings

The Windows Me cut reports its launch and helper checkpoints over serial.
The helper reports errors over the same channel. If the cut reaches its
deadline without a cut marker or a reported failure, keep the screen and
serial evidence and retry once from a fresh overlay after setup and prime.
A second timeout leaves the reading incomplete. The durable Intent,
absent Selection and reboot recovery checks still decide the verdict.

During a Windows 2000 seed, the host cancels controller wizards through
shutdown. The guest waits for thirty continuous seconds without a
hardware wizard or SetupAPI log activity before invoking Setup. The
installed boot requires an orderly, successful seed with the pinned UAS
image and ownership staged. Retry once on the same overlay only for
Setup's explicit stale-plan refusal with exit 4 and matching complete
before and after snapshots. The new boot supplies fresh phase evidence.
Keep the refused attempt for diagnosis.

Replay the serial and snapshot records from guest reading round 10 on
the host. Check the silent cut and explicit stale-plan paths and reject
cut errors, generic exit 4 and incomplete or inconsistent seed evidence.
Preflight the eight staged legs with the pinned packages from guest
reading round 7.

Record 0119 corrects the cut reporting and reading criteria.
[Record 0122](0122-me-cut-report.md) replaces the Me cut transport.
