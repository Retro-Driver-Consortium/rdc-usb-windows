# 0059 - Windows 98 SE single CPU: USB Tree Save Report / quick save and Safely Remove freeze the guest (DPC livelock)

**State:** Tree freeze fixed in 0.1.1.0, with emulator readings. Safely Remove freeze seen only on the previously shipped driver; confirmation on the fixed driver pending.

## Seen

On single-CPU Windows 98 SE, USB Tree Save Report and quick save could freeze the guest. The guest clock stopped and the CPU spun in ring 0. The freeze was seen with hubs. Safely Remove: every freeze seen so far was a test-rig artifact (keys sent blindly), apart from one run on the shipped driver that stopped at the known livelock address, which this release fixes. A confirmation run on the fixed driver is planned.

## Cause

The core's deferred drain re-queued `hcdIsrDpc` when the drain was empty and `Submitting` was nonzero. The deferred runs could keep the submitting thread from getting CPU time to finish. This came from the core split. Windows commit `182f1317` exposed the path during descriptor reads.

## Fix

The core fix is `a71b4f316c18123c27213dd6fd11ff0bce69580c`. Core dev includes it at `12f78c3d`, and Windows 0.1.1.0 pins `b8bbfc854c0ca4846b89f2031653e28890db01fa`. The emulator fix round passed Save Report and quick save on Windows 98 SE with and without hubs, and Save Report on Windows XP with hubs. Single final readings of Save Report on Windows 98 SE and XP with hubs also passed with `a71b4f31`.

The same pattern was present in the polled DOS `RDCUDOS.SYS` and `RDCUMSBV.VXD` hosts. `RDCUMSBV.VXD` was rebuilt from the fixed core for the 0.1.1.0 full-scope build. DOS still needs rdc-usb-dos to take the new core.

## Remaining risk

A review of the core split found three paths that could still cause the same kind of freeze on single-CPU Windows 98 SE: a descriptor request submitted or cancelled at PASSIVE level while a submission is in progress, a requested deferred run that still peeks at the event ring, and a busy spin on a cancelled wait. None has been reproduced. Fixes are planned for 0.1.2.0.
