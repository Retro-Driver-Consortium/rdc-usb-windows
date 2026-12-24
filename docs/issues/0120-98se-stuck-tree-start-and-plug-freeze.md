# 0120 - Windows 98 SE: a test program launch with no output, and one freeze at the first plug

**State:** both open, cause not established; for the next version. Emulator readings only. Both are from the 98 SE xHCI stress leg (`98se-xhci`); the counts are in the [0.2.2.0 release record](../testing/release-install-0.2.2.0.md).

## The stuck launch of the USB Tree test

At the second USB Tree step the test's helper, a Win32 program in the guest, starts `TREELEG.EXE quick` with `CreateProcess`. In 3 runs with 0.2.2.0 and 1 with 0.2.1.0 that program printed nothing, and the run ended at its time limit. No key press or window focus takes part in the start.

Read:

- The helper reported that it was about to start the program, and reported neither its exit nor a failed launch. Its heartbeat, sent by another thread of the same program, went on to the time limit.
- One case (0.2.2.0) was captured 392 s after the start was asked: the desktop was normal with an Explorer window of the stick open, the processor idle, the timer ticks and the virtual machine manager's time-out list moving, and the program's command line in memory.
- In the other three cases the last picture before the time limit showed the same Explorer window, and the screen at the time limit was black in text mode. The test rig sent no key and no wake-up before that picture.

Not read: whether `CreateProcess` had returned, whether a `TREELEG.EXE` process existed, what it waited for, and why the screen was black later (a display standby is a guess). The proportion of runs is higher on the slower of the two test machines, which does not show a cause.

## The freeze at the first plug

In one run with 0.2.2.0 the system stopped a few seconds after the last New Hardware Wizard that followed the first plug of a USB stick behind a USB 3 hub: the screen and the guest's clock stood still.

Read: the screen, the processor's registers and the driver's last log lines of that run. Not read: a memory image (none was taken), and where the system was waiting. It did not occur again in the later runs of the leg; the 0.2.1.0 runs are too few to say whether it is older. Runs that repeated only the first plug did not reach the reading of the stick, and do not count.
