# 0197. Recognize the populated Windows 98 SE desktop and report stage timing

Status: agreed under the maintainers' blanket decision.

The cold shakedown ended with `install readiness TIMEOUT` at 489.184
seconds. Its final 640x480 frame, dialog-nx28iqmn/screen.png (SHA-256
6fc54871d29bf31695824ff1a85dea717b2ccc458d19f1bfb2badc9d01956bb1)
shows an idle shell with the original Windows desktop shortcuts and
Quick Launch. Accept its fixed shell pixels as an additional template,
with the same clock, first icon label, cursor and active-title guards.
Keep the Run edit guard and all input and driver evidence gates.
The frame is one sample at timeout and gives no shell arrival time.

Use a 900-second diagnostic readiness limit for the initial 98 SE
installer desktop. The observed terminal screen was captured 480.65
seconds after QEMU launch. Allow about 419 more seconds to observe
the shell and the five-second quiet interval if a later run boots
more slowly. This is a safety margin. The observed defect is the
shell match, and the capture does not prove that 480 seconds is too
short.

The release relay control used the same backing OS image and another
QEMU build. Both accelerator receipts record TCG. The preflight and
relay backing image SHA-256 is
4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9.
Its install boot began at 172 seconds and its controller boot at 377.
The driver-ready Enter (hubs-w002-wizard.png) came at 473, Finish
(hubs-w003-wizard.png) at 488 and the restart response at 498.
The controller milestones were 96, 111 and 121
seconds into that boot. The cumulative 498 seconds spans three
boots and is not a per-boot requirement. Keep 480 seconds for the
controller boot, optional restart boot, snapshot boot, and desktop
settling after INSTALL.BAT or PROBE.BAT. The 480 seconds gives about
four times the measured 121-second controller sequence. Keep the
short wizard guards and the installer, binding, measurement and
shutdown budgets. Keep XP behavior and its staging.

Allow 120 queue minutes for cold and 50 for snap. The cold path's
polling budgets total at most 5070 seconds (84.5 minutes), including
an optional restart, five readiness waits and four shutdown waits
counted conservatively. The snap path's budgets sum to 1950 seconds
(32.5 minutes). The rest allows for launches, guarded commands,
cache operations and cleanup. A runner kill can interrupt host
operations. Flush each receipt to the run log and stdout before
the next operation so the last entered stage survives a forced stop.

Emit start and completion receipts at shakedown stages on host stdout
and in a run log. Put the ordered stages, elapsed seconds, local
wait limits and outcomes in result.json. Host operations without a
single local wait limit carry an explicit null and remain under the
queue cap. Also emit a terminal receipt with verdict, failing stage
and reason, and preserve a best-effort end screen before cleanup or
a labeled last observation if the guest already exited. Screen and
log evidence must stay separate from guest serial receipts.

Replay the archived frame, OCR and empty serial logs alongside the existing
corpus. Verify both deadline branches on the simulated clock, including
a shell after 480 seconds, and withhold keys for perturbed shell
frames. Verify that the stage ledger and terminal receipt retain the
failed readiness stage across cleanup. Check the 98 SE cold and snap
wrapper inputs and dry-run the queue entries without starting a guest.
