# 0213 - Live XDomain pair readings

Status: Directed rig work for G4 item rb4.

Use the X28 planner's existing command lines and fault rules to launch a
prepared XP SP3 x86 snapshot and stock Alpine Linux on local WHPX. Reuse
the CM rig's QMP and keyboard helpers. Keep the dry-run output and offline
verdict rules. Live runs require explicit selection and preserve the
debug console, both traces, Alpine dmesg and evaluator input by case.

Read a clean connection and both pings before arming a reconnect case.
Verify QOM readback before judging a fault or cable transition. Keep
cleanup counters separate from the scored capture. Missing setup or
observation evidence yields NOT READ (RIG).

Check command lines, serial framing and timeout, and live orchestration
with host-only selftests. The queue file reserves two local guest slots.
The XP and Alpine readings take place in later queue runs.
