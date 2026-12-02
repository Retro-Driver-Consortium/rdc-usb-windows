# 0073 - Windows ME standby with a Bulk-Only disk on the USB 3 (xHCI) driver

**State:** Open. Deferred to 0.1.3.0 with a documented limit (the
maintainers' cut decision). A candidate fix is parked unmerged on branch
`wt/fixres-win` (design record 0215, on that branch only). It is not proven.

Taken under the overnight rule and carried by the cut decision. Wording is a
draft for the maintainers.

## What was seen

All readings below are emulator readings on Windows ME, an inbox Bulk-Only
disk mounted as a drive, and standby then wake about 30 seconds later. The
RDC xHCI driver is the one under test. The native PIIX3 UHCI controller is the
control and woke and read the disk back cleanly in every round where it ran.

- **Default setting (Bulk-Only keep off on ME):** after wake the disk is
  found again as a new device and the open volume breaks ("Error Reading Disk
  in Drive F:"). Two of two runs on plain RC2 (round `r20c`). The full trace
  (`r28diag2` keep0-fxr-r1) shows the resume running and every root port
  dropped by the keep policy, which is the policy working as designed.
- **Keep on (`RdcUsbResumeKeepBot` = 2):** one run ended with the disk read
  back intact after wake (8 MiB hash equal to the seed hash, `r28diag2`
  keep2-bare-r2). Other runs stopped before the computer slept, or woke and
  then stalled for minutes with no bus activity (`r28diag2` keep2-fxr-r4).

## Where it stops

In 5 of 6 repeats with diagnostic markers on (round `r28dc2`, same package
as `r28diag2`: keep0 r3 and r4, keep2 r3, r5, r6; the sixth, keep2 r4, passed
the sleep request and woke) the driver finishes everything it does for the device sleep
request: controller halt, state save declined (the emulated controller has no
save support), the lower driver completes the device request, and the
driver's dispatch returns. The power manager's completion callback for the
device request, which completes the system sleep request, then never runs,
and the guest spins in the system's own code (ring 0, the same address across
runs, the processor never halted). Plain RC2 with no diagnostic markers stops
the same way (`r18w`), so the markers are not required for it. It is intermittent
and the same with the keep setting at 0 or 2. The stall after wake with keep
on (keep2 r4) may be a related stall on the wake side: the bus is idle and the
whole guest is slow, but no matching trace was captured.

The same stall with the keep setting at 0 and at 2 points away from the keep
and replay logic. In the one run that passed it kept the disk (port 6),
replayed it and read it back.

The separate Windows ME limit where the power-off after a driver install
does not reach S5 (the guest spins in ring 0 and the rig cannot switch it off)
is being checked as a possible driver-side cause of the same kind. Nothing is
claimed either way here.

## xHCI98

xHCI98 uses the same system-to-device power request (`src/hcd_power.c`,
request at the Sx-to-D3 handoff, direct worker only after an immediate
request failure). Its idle Bulk-Only standby readings on ME completed the
handoff and kept the disk. The records do not say why the stall seen here did
not occur there (design record 0215 on `wt/fixres-win` cites the lines). It makes the same system-to-device power request, and its readings did not reproduce the stall.

## The parked candidate

Record 0215 on `wt/fixres-win` (commits `3ccbfc826` and `b6099a501`) makes
Windows 9x take the existing direct worker for the system sleep request and
its paired wake instead of the power manager request. Host tests (8 routing
checks, mutation-checked) pass on both compilers. Its guest readings were not
complete by the cut-off (rig errors and incomplete runs), so it is not merged. In the fix1 repeats (package SHA-256
`63b208d250309e9e0d079a6b2eef6d862529d5cabb1eaf85ab6399c915291792`) six of
eight died in install or set-up, one keep2 run (r3) suspended normally and then hung
at wake, spinning in ring 0 after the wake (as read by the lane's judge from
its result.json), and one was incomplete; none was judged a pass. So the
candidate did not clear the wake-side hang in the one run that reached it.

## Workaround

On Windows ME, do not put the computer into standby with the USB 3 driver
loaded and a Bulk-Only disk attached. Stop and unplug the disk first.
