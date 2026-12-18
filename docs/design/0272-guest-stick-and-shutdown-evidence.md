# 0272. Correct the 98 SE stick and XP EHCI shutdown readings

Status: agreed for the directed rig corrections.

The 98 SE use traces from the 0.1.9.0 package and the start-refusal
branch both identify the stick by its xHCI device descriptor, 46F40001.
Both use snapshots have its Enum\USB instance. The keyboard also raises
the high-speed counters, so those counters alone cannot identify the
stick's speed. Require the instance and the address, port-speed and
slot-speed counters to advance after the stick descriptor. Each counter
needs a reading before the descriptor to establish its baseline. The default
stick uses the USB 2 port from rig98_plan.py. The SuperSpeed real-device
leg, the ICH9 log check and the release registry check keep their rules.

The XP branch's COM1 log has EH END and EH POWEROFF before QEMU exits
with code 0. A wizard screendump then raises because QMP is gone, which
skips the attempt's serial and shutdown checks. Handle the failed screen
walk in the EHCI runner when QEMU has exited and take the final serial
lines through the normal shutdown checks. Keep the QMP error visible
when QEMU is still running and keep nonzero exits as failed shutdowns.

First run the host regressions on the original rig. Replay trimmed
debugcon and registry evidence from both 98 SE runs and remove stick or
speed evidence in altered copies, including each counter's pre-descriptor
readings. Simulate QMP refusing a screendump
after QEMU exits with and without complete serial evidence. Run the
host regressions again after correcting the rigs.
