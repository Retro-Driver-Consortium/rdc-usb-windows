# Task 2.11 xHCI guest readings

The runs below used the unattended xHCI rigs in
[`tests/guests/split211`](../../tests/guests/split211/README.md).
Each result listed is a single emulator reading in QEMU.

Only the ME fault reading has passed in QEMU. The Windows 95 and NT
hosted readings depend on the class driver's storage support. Windows
95 currently stops at IOS_Register and produces no ST DRIVE line.
The Windows 98 SE and ME tablet readings are unread.

| Guest and case | Evidence | Observation |
|---|---|---|
| Windows ME, controller fault recovery | `rig-smoke-me-fault-v2/me/result.json` | Passed all six checks, including one halted-controller injection, reset self-test and slot invalidation before the post-fault compare, and a matching host readback. |
| Windows 95 OSR2, storage unplug | `rig-smoke-95-unplug-v3/result.json` | Failed; neither the two guest compares nor the removal and replug were observed. |
| Windows 95 OSR2, class storage | `split211-reg-95-osr2-msc-stick.log` | Reported `IOS_Register results []` and `no ST DRIVE line`. |
| Windows NT 4.0, controller fault recovery | `rig-smoke-nt40-fault/result.json` | Failed; neither the injection nor the post-fault compare and readback were observed. |

Commit `42814b51` added the rigs and host checks. The table records the
observed guest outcomes. There is no QEMU reading of either tablet case.
