# 0203. Complete the Windows 98 SE shakedown worker

Status: Agreed under the maintainers' blanket decision.

The Windows 98 SE shakedown script calls WScript.Sleep before emitting
its completion marker. The installed scripting host rejects that
method. E0HELP continues to power off the guest, and the rig sees a
clean shutdown with the worker completion marker missing.

For Windows 98 SE, have SDRUN.VBS emit its completion marker directly
with WScript.Echo. The pinned E0HELP already measures a 225-second
settle interval before invoking the script. The Windows XP script
keeps its two-second delay. Keep the E9 transport, the existing
measurement deadline, the heartbeat and stall policy, the required
worker completion marker and poweroff sequence, and the separate
clean guest-shutdown check.

Replay the archived E9 measurement and shutdown receipt to reproduce
the incomplete verdict. Check the generated script and replay the
reading with its actual output substituted for the archived script
error. Confirm that poweroff without the completion marker and the
completion marker without clean shutdown still cannot pass. Run the
library, leg and screen host tests and preflight the two Windows 98 SE
queue jobs.
