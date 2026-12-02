# 0072 - Windows ME uninstall with a UAS disk attached can stall at the device removal

**State:** Open. Deferred to 0.1.3.0 with a workaround (the maintainers' cut
decision). The cause is not established. A supervisor for the removal helper
was written and is parked unmerged on branch `wt/fixdi-fix`
(design record 0209, on that branch only).

Taken under the overnight rule and carried by the cut decision.

## What was seen

On Windows ME, with the shipped own-IOS UAS storage path, a UAS disk plugged
in and mounted as a drive, `RDCUINST /uninstall` starts the Win16 helper
`RDCUDI` to remove the `RDCUUAS\IOSDISK\...` device entry. In some runs the
helper never returns a result. `RDCUINST` then does not end: it waits on the
helper, and a helper job has no time bound outside the unattended mode.
Windows stays alive,
its heartbeats keep running, and no dialog is visible. The helper's pending
marker `C:\WINDOWS\RDCUDI.PND` stays on disk and no result file is written.

Counts, all emulator runs of the same leg: 14 valid runs, 12 completed
(exit code 3, entries removed) and 2 stalled, about 1 in 7. One stall was
seen with the 0.1.2.0 candidate package (`r15a` run 2) and one with a
diagnostic package (`r29fixdi` run 6, package SHA-256
`67f1bb388f180490e3d34b678cee1c00bba9886c0c17e0e1aa5cbb289025d233`). A
mapper-mode variant of the same call stalled in earlier readings; that mode
is not shipped.

## What the diagnostic runs show

- In the stalled diagnostic run the helper process was created, and after
  that no RDC removal callback ran: none of the query-remove, AEP or function
  driver stop markers that a completed run prints about a quarter of a second
  after the launch appeared. The block is therefore before the removal
  reaches our driver, or the callbacks never ran for another reason.
- The three paused captures show the guest processor in the VMM idle window
  at `c00138c1` (`sti`, `nop`, `cli` inside the scheduler wait loop), not in
  a busy loop of our code. One sample is a thread in `Time_Slice_Sleep`
  after a critical section owned by another thread was found; the other two
  are a semaphore wait. The code was matched byte for byte against `VMM` in
  the Windows ME media's `vmm32.vxd`.
- The same VMM wait code, with the same recurring register values, appears
  in the Windows ME S5 and standby hangs and in the install power-off hang (captures in the maintainers' scratch area).
  It is a generic symptom of threads blocked in ME; which wait this stall is
  in, and whether this project's drivers are involved, is not established.
- The outer caller below VMM, `c14140f5`, is not resolved to a module, and
  the lock owner is not identified. It is not shown that this project's
  drivers are or are not in the chain.
- `RDCUINST`'s own thirty-second diagnostic lines also stopped during the
  stall, so its own worker may have been blocked on the same wait. An
  installer-side wait alone might not help.

## What was ruled out

- The Windows 98 SE `x98-98se-late` upgrade legs whose run timed out
  (`recipe timeout, begin missing`) had completed the uninstall with exit
  code 3; the timeout came on the following boot, before the next recipe
  step began. That is a different problem, not this stall. The stall itself
  has been seen on Windows ME only.
- Locking the volume first does not remove the stall: the rig's drain locked and
  unlocked the drive successfully before the uninstall in every run,
  including the stalled ones.

## xHCI98

xHCI98 removes the `Enum\SCSI` descendants and then the UAS unit through the
same `DIF_REMOVE` helper (`xhciinst/inst_eng.c`, `xhciinst/di/di_sys.c`) and
unplugs the disks first in its readings (run 47). It does not show the
attached, mounted case. Same gap; whether it can hit this stall is not known.

## Workaround

Before running the uninstall on Windows ME (and, as a precaution, on
Windows 98 SE, where the stall has not been seen), use Safely Remove
Hardware (or the USB Tree's Safely Remove) on every USB disk and unplug it.
If an uninstall has stopped for several minutes with no progress, restart
Windows by its button and run the uninstall again. In the earlier readings
with the disks detached, the uninstall ended (exit code 3).

## What to read next time

On the next stall, capture the guest memory `c1400000` to `c1430000` and the
pages around the stack's return addresses, plus the VMM data near
`c0008d1c`, so the module below `c14140f5` can be named. The diagnostic
package, its maps and the evidence are kept (in the maintainers' scratch area); the diagnostic branches are `wt/fixdi` (Windows) and
`wt/fixdi-fd` (function drivers). A direct `cfgmgr32` removal of the device
in place of the Win16 helper, and the supervisor on `wt/fixdi-fix`, are the
candidate fixes for 0.1.3.0.
