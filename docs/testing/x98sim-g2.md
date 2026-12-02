# G2 emulator readings for UAS streams and IUs

The reference source is xHCI98 commit 044021d0178de83f8c6b0818bc3aa1ecc10cc2f5.
The rig used a streamed StoreJet fixture on XP SP3 x86 (XP) and Windows
7 SP1 x64 (7 x64). Each guest and leg in a round is a single emulator
reading or attempt. Package commits and PACKAGE.TXT and driver SHA-256
values are in [G1](x98sim-g1.md#builds-and-rigs).

| Queue round or leg | Package | QEMU executable SHA-256 | Rig commit | run_x98sim.py SHA-256 |
|---|---|---|---|---|
| g2 XP and bx 7 x64 and XP G2 legs | pkg | `d0bcadb994f7469f014c54a7868088967a9195c6ec1eae69e4c610e4c683da49` | `3c8ee0822` | `353c20f68560878efee7d68f18c6dc6c42dbbc4efb6520ec87e8b2b2da31b5ca` |
| g1d code 10 reruns | pkg3 | `d0bcadb994f7469f014c54a7868088967a9195c6ec1eae69e4c610e4c683da49` | `3c8ee0822` | `353c20f68560878efee7d68f18c6dc6c42dbbc4efb6520ec87e8b2b2da31b5ca` |
| gx G2b runs that started | pkg3 | `7068f67386e67a1af9bfbe305911dac4453122c0db2109837d4f82419869ee14` | `6a27bc33a8d64c6989635ca8bc46ea6e62fe7bb4` | `7b61b15f006787532954b572e0c592369e1e6615ee20bfb6df2ac2de4371c665` |

## Stream recovery

| Row | Leg and injected condition | Emulator reading |
|---|---|---|
| X22.1 | g221ring, unmatched code 3 data-in halt with on-ring pointer | PASS on XP and 7 x64. Halt drained, zero device cycles and controller resets, I/O recovered. |
| X22.2 | g222hi, same halt with foreign high-address pointer | PASS on XP and 7 x64. Code 03h drained with zero cycles or resets and working I/O. |
| X24.1 | g241s10 and g241s34, zero-pointer status-stream errors 10 and 34 | Both PASS on both guests, with drains (0Ah and 22h), zero cycles or resets and working I/O. |
| X24.1 | g241r10, code 10 with an on-ring status pointer | KNOWN-DIVERGENCE on pkg, FIXED on pkg3 on both guests. |
| X24.3 | g243deq, three refusal/restart responses to the stream Set TR Dequeue | Initial FAIL was RIG. Both M5 reruns passed with three refusals for one stream, ring cfg.deq.refused, one device cycle and no controller reset. |
| X26.12 | g2612r0, CHECK CONDITION cancels data with an unplaceable sibling and repair off | Initial FAIL was RIG. Single XP M5 reading passed: code-5 verification logged the sibling, left it in place and issued no cycle. The 7 x64 M5 wrapper never started. |
| X26.12 | g2612rp, same fault with repair on | Initial FAIL was RIG. Both M5 reruns passed: code-5 give-up and one device cycle, with no reset and working I/O. |

Core `ed16e65f` refused the on-ring code 10 completion before the
unattributed halt drain could run, so the device cycled. The same
on-ring omission exists in the xHCI98 source at the commit above.
Core s1code10 at `d474d10c`, included in pkg3, admits the completion
to the drain and handles matched live TDs with endpoint recovery.
The g1d rereads reported `tol.stream.halt=0001070A`, no device cycle
and successful post-fault reads on both guests.

## UAS recovery and remaining readings

- X26.6 g266abt. Delay two data commands after rebind with per-drive
  FastReset enabled. Original hot-added StoreJet instances stayed
  detached on both guests, and neither fault armed. The 7 x64 M5 run
  passed with a FastReset record, one port reset and post-fault I/O.
  XP's M5 run logged two successful ABORT TASK responses and two
  timeouts, with other GOOD progress in between. Its raw FAIL for
  missing FastReset was rejudged RIG because the workload did not
  establish the qualifying consecutive-timeout window. The first XP
  g6 retry failed with no command on the first remote box, where its
  wrapper was never staged: not read. The g6 XP retry g266abt-r6b and
  the r7 XP rerun both gave RIG: the StoreJet replug never produced
  xsj DEVICE_DELETED.
- X26.6 g266can. Return CHECK CONDITION with data outstanding and
  hold the data Stop Endpoint beyond the FastReset cancel wait.
  Initial attempts were RIG because the replacement device stayed
  detached. The first 7 x64 gx retry failed with no command on the
  first remote box and is not read. The XP gx attempt and the second
  7 x64 gx attempt timed out with only a process-start marker in each
  queue log. The r7 7 x64 rerun gave RIG: the StoreJet replug never
  produced xsj DEVICE_DELETED. The cancel-wait behavior remains unread.
- X26.8 g268gd. Return final GOOD while holding data-in. The single
  XP emulator reading holds. The wrapped failure heading initially
  caused RIG. Offline PASS showed one timeout, one port reset, zero
  host reset requests, and successful later I/O. The 7 x64 report
  also gave RIG for the failure-record parse and has no rejudgment.
- X26.9 g269st. Hold reads again after each reset. The single XP
  emulator reading holds. The heading fix rejudged it PASS from the
  retained give-up record, four timeouts, three resets and failed
  subsequent reads. The 7 x64 check recorded no held read (RIG).
  g269wr tests whether concurrent successful writes leave the read
  streak intact. Both reports were RIG at the failure-record parser.
  That leg has no qualified verdict.
- X26.10 g2610at. Query failure prediction twice to exercise cached
  refusal of ATA PASS-THROUGH. Neither guest sent ATA PASS-THROUGH
  to the drive. Both attempts were RIG and the cache was not read.

The M2 model rounds refined the orphan-halt and stream state, including
earliest-TD rewind and SCT checks, and added a CHECK CONDITION data hold
that can cause cancellation. The R3 judge reads the wrapped Tree
heading and corroborates the injected target, retry count and actual
IU status. Offline heading rejudgment used rig `13cf99f82`, with
`x98sim_check_g2.py` SHA-256
`821b60c8c07563b1079db7035453674749785110b8c590c0e81c0b61ed8d780a`.
The rig waits for
device deletion, verifies attachment of the replacement and gates arm
on guest I/O after rebinding. The delay is armed after the mid-run probe.

M5 latched dequeue refusals to a slot, endpoint and stream and kept
post-Stop resync from consuming them. The earlier budget spanned
multiple streams, including resync. M5 moved sibling corruption to
the successful cancel-path Set TR Dequeue before completion delivery.
Previously the post-Stop resync repaired the injected address before
verification. M5 also added runtime delay arming and corrected tracing
of final IU status. A follow-up tightened fault scoping and reset
handling before the frozen bin-g4 used for the gx readings.

## Queue verdicts

The table preserves the raw judge results. Not read means the attempt
ended without a verdict. Pending means the queue had yet to yield a
verdict at the evidence snapshot. Interpretations and offline
rejudgments are recorded above. Round names omit the x98sim prefix.

| Round | Job suffix | Logged verdict or queue outcome |
|---|---|---|
| bx | 764-g221ring | PASS |
| bx | 764-g222hi | PASS |
| bx | 764-g241r10 | KNOWN-DIVERGENCE |
| bx | 764-g241s10 | PASS |
| bx | 764-g241s34 | PASS |
| bx | 764-g243deq | FAIL |
| bx | 764-g2610at | RIG |
| bx | 764-g2612r0 | FAIL |
| bx | 764-g2612rp | FAIL |
| bx | 764-g266abt | RIG |
| bx | 764-g266can | RIG |
| bx | 764-g268gd | RIG |
| bx | 764-g269st | RIG |
| bx | 764-g269wr | RIG |
| bx | xp-g2610at | RIG |
| bx | xp-g269wr | RIG |
| g1d | 764-g241r10-r4 | FIXED |
| g1d | xp-g241r10-r4 | FIXED |
| g2 | xp-g221ring | PASS |
| g2 | xp-g222hi | PASS |
| g2 | xp-g241r10 | KNOWN-DIVERGENCE |
| g2 | xp-g241s10 | PASS |
| g2 | xp-g241s34 | PASS |
| g2 | xp-g243deq | FAIL |
| g2 | xp-g2612r0 | FAIL |
| g2 | xp-g2612rp | FAIL |
| g2 | xp-g266abt | RIG |
| g2 | xp-g266can | RIG |
| g2 | xp-g268gd | RIG |
| g2 | xp-g269st | RIG |
| g6 | xp-g266abt-r6 | Not read (no command on the first remote box, wrapper not staged there) |
| gx | 764-g243deq-g2b-b | PASS |
| gx | 764-g2612r0-g2b-b | Not read (no command on the first remote box, wrapper not staged there) |
| gx | 764-g2612r0-g2b-b2 | Not read (no command on the first remote box, wrapper not staged there) |
| gx | 764-g2612rp-g2b-b | PASS |
| gx | 764-g266abt-g2b-b | PASS |
| gx | 764-g266can-g2b-b | Not read (no command on the first remote box, wrapper not staged there) |
| gx | 764-g266can-g2b-b2 | Not read (queue timeout, no verdict) |
| gx | xp-g243deq-g2b-b | PASS |
| gx | xp-g2612r0-g2b-b | PASS |
| gx | xp-g2612rp-g2b-b | PASS |
| gx | xp-g266abt-g2b-b | FAIL |
| gx | xp-g266can-g2b-b | Not read (queue timeout, no verdict) |
| g6 | xp-g266abt-r6b | RIG |
| r7 | 764-g2612r0-r7 | PASS |
| r7 | 764-g266can-r7 | RIG |
| r7 | xp-g266abt-r7 | RIG |
