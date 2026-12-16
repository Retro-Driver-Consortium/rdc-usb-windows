# 0098 - rdcuehci.sys: power and PnP ordering limits in the driver's sleep and removal paths

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, for after release 0.1.8.0. The behaviour is the same as in release 0.1.8.0 and earlier releases; it was found by code review, not seen on a system.

## Known limits

Three orderings in `rdcuehci.sys`'s power and Plug and Play paths are known to be weaker than the driver's design asks. None depends on the interrupt line; each applies to the polled driver as well.

1. **System sleep without a device power request.** When Windows sleeps the system without first lowering the controller's device power, the driver stops the controller itself and notes that it did. At wake it treats that note as a safe stop even when the stop found the controller gone, could not prove the controller halted, or could not release it. The wake then reads and may rewrite the controller's PCI header and can try a new start without a completed device D0.
2. **A power-down still on its way down the stack.** The driver finishes its own work for a lower device power state under its lock and then passes the request down after the lock is released. A Plug and Play STOP followed by a new START in that interval can bring a new controller up before the old power-down reaches the lower drivers, which then lower the power under the new start.
3. **Ordinary removal and the firmware hand-back.** On an ordinary Plug and Play REMOVE of a present controller, the driver can hand the controller back to the firmware. The core's contract reserves that hand-back for other cases; removal should stop, disconnect, close and release only.

## What is needed

- Record, at a system-only sleep, whether the stop was made in D0 and both stop and release succeeded, and allow header access and a restart at wake only in that case.
- Serialize the next hardware start with any power-down still being passed down or pending below, outside the driver's lock.
- Keep ordinary REMOVE on stop, disconnect, close and release, and keep the hand-back for the contract's cases.
