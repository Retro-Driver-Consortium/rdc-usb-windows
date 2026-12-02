# G1 emulator readings for xHCI command and port recovery

The reference source is xHCI98 commit 044021d0178de83f8c6b0818bc3aa1ecc10cc2f5.
The guest columns use XP SP3 x86 (XP) and Windows 7 SP1 x64 (7 x64).
Each guest and leg in a round is a single emulator reading or attempt.

## Builds and rigs

| Package | Windows / core / function drivers | PACKAGE.TXT SHA-256 | rdcuxhci.sys x86 / x64 SHA-256 |
|---|---|---|---|
| pkg-old | 92cab4b83 / a11ef73e / ed39bc44 | `4a9a5285515359684205120be4e96f4ac63852782370c0f0626a7c0c395aada4` | `e17781cceb591ddd0950fd77ccbe40560826ff43db11619f531f6d4f7a68e233` / `28b92d9cbc21acb8bf092bf1b6b366d2ff6fb126f48017b8d60574dae04b0052` |
| pkg | ca6865840 / ed16e65f / ed39bc44 | `7984a49d7c8d16c9af824ffc6889a3c90d6fdf499b32ff29a4ae8e01b6bb443c` | `f9e1fd6ac885e3fc52272d4b3e4292c8795afc92ee975332f797cf78a43d57e2` / `a928236a36491741ea8efc1f7961373d13310219765206a831cd5260912d37fc` |
| pkg3 | bc5d50d08 / d7880a3b override / ed39bc44 | `ecf0da936fa523cc480c11a37d32ef9175e9d2638f84b092a85d314871d8e312` | `da149540152e16cad5859ff9a47d96b416c9cc81888a7efb5c7c025f756c9e44` / `c16016abc58556f416ea4b8b79118a49afe18c1478de02f4cdc2e4607576154b` |

The G1 QEMU executable (bin-g1) SHA-256 was
`874e126c777224a2badd0918dae642a43450b88400756a1ce3fa876b9922afac`.
The table pairs each run with its package and rig script SHA-256.

| Queue round or leg | Package | Rig commit | run_x98sim.py SHA-256 |
|---|---|---|---|
| g1, except the three XP legs below | pkg | `05d608312` | `3c869678850325d91f9b9d42b878ed7e2d4af10cbed01e3836212df0ab123574` |
| g1 XP x2abort and s1stop | pkg | `33d627008` | `59a98f01d11677cf6ccd9699ea7b479e29ccb52eace5cfedc4c473f1297ae70e` |
| g1 XP s1stop-old | pkg-old | `33d627008` | `59a98f01d11677cf6ccd9699ea7b479e29ccb52eace5cfedc4c473f1297ae70e` |
| g1b | pkg | `075510bac` | `95fd6de5d7e1b6aad5b14ab54d15b2c7b1356194a8bcdd3b2be7a7f942e4a7ff` |
| g1d and bx G1 legs | pkg3 | `3c8ee0822` | `353c20f68560878efee7d68f18c6dc6c42dbbc4efb6520ec87e8b2b2da31b5ca` |
| gx G1 legs that started | pkg3 | `6a27bc33a8d64c6989635ca8bc46ea6e62fe7bb4` | `7b61b15f006787532954b572e0c592369e1e6615ee20bfb6df2ac2de4371c665` |

## Controller, port and retained slot

- X2.2. x2abort holds a bulk Stop Endpoint completion and answers the
  abort. x2reset also withholds the abort completion. The original age
  expectations gave RIG on both guests. A thread-waited command blocks
  the worker that runs health polling, and the ordinary watchdog wins.
  The g1b rig checks that watchdog. On XP and 7 x64 it aborted after
  59.8 and 59.6 s with one reset request after the answered abort.
  With no answer it aborted after 59.5 and 60.1 s, then requested reset
  5.2 s later and invalidated the slots. Both checks passed on both guests.
- X2.3. x2pcfrz freezes MFINDEX and holds the command. Both PASS controls
  counted zero MFINDEX reads during the hold. x2pcstep advances the
  emulated clock on reads. Both attempts were RIG because the ordinary
  watchdog won. Neither establishes command-age behavior under fast
  health polling. The stepped-clock leg was dropped from the watchdog
  rerun. The x2ageab and x2agers emulator readings belong to cmdladder.
- X2.4. x2ppcsc latches CSC as PP falls with a device attached. The
  original live stop was refused, and the bx keyboard devnode was
  non-disableable. The gx storage devnode fixture completed the stop
  and start on both guests, with one CSC latch, four acknowledgments
  and successful stick I/O.
- X2.6. x2noprc suppresses PRC for the hot-plug reset, and x2noprb covers
  boot-attached media. Both passed on both guests. In each reading two
  resets failed boundedly with PRC suppressed and zero succeeded.
  This reads the replacement HCD's reset outcome. The retired stack's
  C_PORT_RESET notification is outside the fixture.
- XL.7. xl7strct cycles and replugs, so neither original leg reached
  retained-slot readdressing. xl7keep injects a fault after UAS starts
  and I/O works. The two 7 x64 PASS runs read Reset Device then Address
  Device with BSR=0 on the same slot, zero strict refusals and working
  I/O. XP's gx run gave RIG because the UAS devnode at 4.1 failed
  to start with rdcuas before arm. The two gx 7 x64 retries and the
  first g6 XP retry failed with no command on the first remote box,
  where their wrapper was never staged, so they are not read. The
  r6b and r7 reruns on this machine read PASS on XP and on 7 x64: the
  link keep readdressed the retained slot with Reset Device then
  Address Device and nothing refused. The XP case is read.
- S1. s1stop forces Context State Error on Stop Endpoint during abort
  of a periodic pipe. The XP old-build control reproduced the wait:
  ABORT_PIPE stayed incomplete at 40 s (FAIL-BLOCKED). The first fixed
  run's debugcon text interleaved and the judge missed the result.
  The one-vCPU rerun recorded four refused Stops, ABORT_PIPE completion
  with USBD status 80000800 in 93 ms, device rebind and working stick I/O.

## Root and downstream flap recovery

On core `ed16e65f`, the downstream hub stopped after two warm resets
without sending SS.Disabled. Its synchronous reset wait could clear the
failed completion and leave the port with no follow-up inspection.
The root port exhausted its warm-reset budget and gave up before the
enabled fallback could run. The all-ones leg requires that fallback,
so its first run could not qualify. Core design record 0100, merged
at `d7880a3b`, re-owes a downstream inspection after a failed completion
and routes the persistent root error through the fallback decision.

| Row | Leg | pkg3 emulator reading |
|---|---|---|
| X29.1 | x29r1i, persistent SS.Inactive with fallback enabled | PASS on XP and 7 x64. Three warm resets, one host disable and one USB 2.0 move. |
| X29.1 | x29r0i, same failure with fallback off | PASS on XP and 7 x64. Three warm resets, zero host disables and zero moves. |
| X29.1 | x29r0f and x29r1f, flap mode with fallback off and on | Not read for the intended failure sequence. The early model delivered disconnects and the rig sampled counters at the PCI wrapper rather than the xHCI core. |
| X29.2 | x29hub, paired SS hub with repeated inactive completions | The old judge reported FAIL on XP because the third warm reset shared the disable's sample. The saved XP pkg3 x29hub result passed only after offline rejudgment with the fixed judge below. The saved 7 x64 run also passed offline. Both traces show three BH_PORT_RESET requests then an accepted SS.Disabled on failure four. USB 2.0 write and read passed. |
| X29.3 | x29hd1 and x29hd3, refuse the first or first three disable sends | Both guests passed x29hd1 offline with one refusal then acceptance and USB 2.0 I/O. Both passed x29hd3 with three refusals and no fourth send. |
| X29.4 | x29ones, all-ones PORTSC during release of the fallback hold | PASS on both guests after proven USB 2.0 migration. Each observed 239 all-ones reads. Recovery followed the first read by 14.1 s on XP and 14.7 s on 7 x64. |

The fixed-package x29hub and x29hd1 runs first reported FAIL because
the judge discarded warm resets that shared a file-sampling timestamp
with the disable. The offline rejudge used
`tests/guests/x98sim/x98sim_check.py` at `6a27bc33a`, which orders
requests by trace line within the target hub and port. Its SHA-256 is
`6dc1383886ab4d9e0ebe8f7301672ae213a555fe9065699bfcf4a1e4c372c751`.
The same saved emulator readings passed offline. On the first package
the same correction still shows two warm resets and no disable for
x29hub, x29hd1 and x29hd3 on both guests.

In the x29ones reruns the judge also required retained hold recovery
and checked for a port write during the unreadable interval.

The QEMU model iterations retained the shared-switch migration blocker
until unrealize, coalesced link-change events and fixed subtree detach
and Address Device handling during an outage. The rig read link-fault
counters on the controller core, used the persistent inactive fixture
for the root decision, required a confirmed USB 2.0 move before the
all-ones arm and checked the port and reset evidence together. The
original XP FREEZE verdicts came from one burst of register samples in
a scripted quiet interval. The guests completed the script. The rig
allowed later progress to invalidate that heuristic and handled RIP
as well as EIP. S1 corrected the expected internal HC error status and
serialized debugcon with one vCPU.

The pkg3 on-ring code 10 reruns also read FIXED on both guests after
core s1code10. See [G2](x98sim-g2.md) for their evidence and build pins.

## Queue verdicts

The table preserves the raw judge results. Not read means the attempt
ended without a verdict. Pending means the queue had yet to yield a
verdict at the evidence snapshot. Interpretations and offline
rejudgments are recorded above. Round names omit the x98sim prefix.

| Round | Job suffix | Logged verdict or queue outcome |
|---|---|---|
| bx | 764-x29hd1-r4 | FAIL |
| bx | 764-x29hd3-r4 | PASS |
| bx | 764-x29hub-r4 | FAIL |
| bx | 764-x29ones-r4 | PASS |
| bx | 764-x29r0i-r4 | PASS |
| bx | 764-x29r1i-r4 | PASS |
| bx | 764-x2ppcsc-r4 | RIG |
| bx | 764-xl7keep-r4 | PASS |
| bx | xp-x29hd3-r4 | PASS |
| bx | xp-x29hub-r4 | FAIL |
| bx | xp-x29ones-r4 | PASS |
| bx | xp-x29r0i-r4 | PASS |
| bx | xp-x29r1i-r4 | PASS |
| bx | xp-x2ppcsc-r4 | RIG |
| bx | xp-xl7keep-r4 | RIG |
| g1 | 764-x29hd1 | FAIL |
| g1 | 764-x29hd3 | FAIL |
| g1 | 764-x29hub | FAIL |
| g1 | 764-x29ones | RIG |
| g1 | 764-x29r0f | RIG |
| g1 | 764-x29r0i | RIG |
| g1 | 764-x29r1f | RIG |
| g1 | 764-x29r1i | RIG |
| g1 | 764-x2abort | RIG |
| g1 | 764-x2noprb | PASS |
| g1 | 764-x2noprc | PASS |
| g1 | 764-x2pcfrz | PASS |
| g1 | 764-x2pcstep | RIG |
| g1 | 764-x2ppcsc | RIG |
| g1 | 764-x2reset | RIG |
| g1 | 764-xl7keep | PASS |
| g1 | 764-xl7strct | RIG |
| g1 | xp-s1stop-old | FAIL-BLOCKED |
| g1 | xp-s1stop | FAIL |
| g1 | xp-x29hd1 | FAIL (FREEZE) |
| g1 | xp-x29hd3 | FAIL (FREEZE) |
| g1 | xp-x29hub | FAIL |
| g1 | xp-x29ones | FAIL (FREEZE) |
| g1 | xp-x29r0f | RIG |
| g1 | xp-x29r0i | FAIL (FREEZE) |
| g1 | xp-x29r1f | FAIL (FREEZE) |
| g1 | xp-x29r1i | FAIL (FREEZE) |
| g1 | xp-x2abort | RIG |
| g1 | xp-x2noprb | PASS |
| g1 | xp-x2noprc | PASS |
| g1 | xp-x2pcfrz | PASS |
| g1 | xp-x2pcstep | RIG |
| g1 | xp-x2ppcsc | RIG |
| g1 | xp-x2reset | RIG |
| g1 | xp-xl7keep | FAIL (FREEZE) |
| g1 | xp-xl7strct | RIG |
| g1b | 764-x2abort-r2 | PASS |
| g1b | 764-x2reset-r2 | PASS |
| g1b | xp-s1stop-r2 | PASS |
| g1b | xp-x2abort-r2 | PASS |
| g1b | xp-x2reset-r2 | PASS |
| g1d | xp-x29hd1-r4 | FAIL |
| g1d | xp-x29hub-r4 | Not read (cancelled) |
| g6 | xp-xl7keep-r6 | Not read (no command on the first remote box, wrapper not staged there) |
| gx | 764-x2ppcsc-g1e-b | PASS |
| gx | 764-xl7keep-g1e-b | Not read (no command on the first remote box, wrapper not staged there) |
| gx | 764-xl7keep-g1e-b2 | Not read (no command on the first remote box, wrapper not staged there) |
| gx | xp-x2ppcsc-g1e-b | PASS |
| gx | xp-xl7keep-g1e-b | RIG |
| g6 | xp-xl7keep-r6b | PASS |
| r7 | xp-xl7keep-r7 | PASS |
| r7 | 764-xl7keep-r7 | PASS |
