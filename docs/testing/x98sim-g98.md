# Windows 98 SE emulator readings for the SuperSpeed and UAS stream recovery fixes

Reference source: xHCI98 commit 044021d0178de83f8c6b0818bc3aa1ecc10cc2f5
(the X29 recovery issues). The reading guest is Windows 98 SE under TCG on
box3. Each leg is a single emulator reading. Design
record 0190 describes the rig: the pinned release installer package binds
the QEMU xHCI controller first, then a WININIT rename on the guest overlay
replaces `rdcuxhci.sys` with the candidate, and the judge needs the release
bind, the swapped image and the live binding before it arms the fault.

## Inputs (identical in all six legs, from each queue log)

| Input | SHA-256 |
|---|---|
| Rig commit f672be1ca (rebased as 670b91295), rig inventory | `61a251578bf9ee68d5f8d28cac40459d8829d555b60f2e794b5c183b3e2ecb74` |
| QEMU bin-g1 `qemu-system-x86_64.exe` | `874e126c777224a2badd0918dae642a43450b88400756a1ce3fa876b9922afac` |
| QEMU inventory | `a6d7d61f0f92de9717ce01e3a72df9b3e07804a2a243d6e2de838c6894e45355` |
| Release package RC1b verified-final/base inventory | `f5b66c82907807c3b00f660f21a4ec78cbfd3b335beb4a8bb2c2adc95dd6e920` |
| Release RDCUINST.EXE | `57a7f6f2f829011c210664c529ef88059ce8c2844373f24ae2cc1bdaee518948` |
| Release 98-me rdcuxhci.inf / .sys | `da09cc27aedb7a69d6d8214fd54040ace96483953692e840917b954c2cbba501` / `e97107def189907d7764559c2fbb7375a2d3387d891726bb2901ef3c4c94b7c1` |
| pkg3 PACKAGE.TXT inventory (Windows bc5d50d08, core d7880a3b) | `ecf0da936fa523cc480c11a37d32ef9175e9d2638f84b092a85d314871d8e312` |
| pkg3 RDCUINST.EXE | `d34621e2037f22c7ea09e848dcf3b9fb5d39249c80b6c01cc5f243de0c6f05e2` |
| pkg3 98-me rdcuxhci.inf / .sys (the swapped image) | `da09cc27aedb7a69d6d8214fd54040ace96483953692e840917b954c2cbba501` / `da149540152e16cad5859ff9a47d96b416c9cc81888a7efb5c7c025f756c9e44` |

The release and candidate SYS differ, and every passing leg logged
`s98-release-image`, `s98-release-bind`, `s98-swap-queued`, then
`s98-test-image` and `s98-test-bind` PASS on the cold boots after the swap.

## Results

| Leg | Queue id | Verdict |
|---|---|---|
| x29hub | 98se-x29hub-r4 | PASS: 3 warm resets before the first SS.Disabled, USB 2.0 I/O |
| x29hd1 | 98se-x29hd1-r4 | PASS: 3 warm resets, 1 refused disable, 1 carried out |
| x29hd3 | 98se-x29hd3-r4 | RIG: Setup desktop never became ready (9x wizard stall before any leg boot) |
| x29hd3 | 98se-x29hd3-r5 | PASS: 3 warm resets before the first SS.Disabled, 3 refused, 0 carried out (rerun, same inputs) |
| x29ones | 98se-x29ones-r4 | PASS: 248 all-ones reads, recovery 15.4 s after the first |
| x29r1i | 98se-x29r1i-r4 | PASS: 3 warm resets of port 3, 1 host disable, 1 USB 2.0 move |
| x29r0i | 98se-x29r0i-r4 | PASS (control): 3 warm resets of port 3, 0 host disables, 0 moves |

The x29hd3 r4 stall happened in Setup, before the swap, on the same inputs
that passed in every other leg; the unchanged rerun passed. It is recorded
as a rig stall, not a product reading. Earlier g98 attempts (r, r2, r3,
e, e2) failed in the rig before the install-then-swap correction, and are
not readings.

The legs read the core hub-recovery fix of record 0100.

## Earlier legs read again

On this machine and on the first remote box the nocommand failures of gx and
g6 jobs (wrapper not staged there) are not read. The r6b and r7 reruns on this
machine: xl7keep PASS on XP and 7 x64, g2612r0 PASS on 7 x64, g266can and
g266abt RIG (no xsj DEVICE_DELETED), xl12 RIG (no interior Stop after arm).
r7 inputs: pkg3 PACKAGE.TXT `ecf0da93...d8e312`, run_x98sim.py
`bcd9d92b4a82aa21c0aead26f0e428fc26c89a4115ab93564837644cf12ffac1`, QEMU
bin-g1 `874e126c...afac` (xl7keep), bin-g4
`7068f67386e67a1af9bfbe305911dac4453122c0db2109837d4f82419869ee14`
(g2612r0, g266can, g266abt), bin-g3 `883546230d48850d...` (xl12).

## UAS stream code-10 recovery (g241r10)

Design record [0218](../design/0218-x98sim-98se-uas-streams.md). The StoreJet
is hot-added after the swapped xHCI driver is bound, binds to `rdcuas.sys`
with its `RDCUASIO.PDR` child, and is read and written through that path
before and after the model injects Invalid Stream Type (code 10) on the status
stream with a pointer on the stream's ring.

Inputs (identical in all runs unless noted; the run's `inputs.txt` has them
all): QEMU rdc-models build `qemu-system-x86_64.exe`
`a7350efd4503df9e678a560e55448913dac3839126767470a84c8ecb1e78efde`;
base `4fe54dfb...c3c9`, CD `c048c31e...f584`, E0CM `e5eb6118...efb4`;
release package RC1b `SHA256.TXT` `f5b66c82...e95e920` (installer
`57a7f6f2...8948`, xHCI SYS `e97107de...7b1`); test package pkg3
`PACKAGE.TXT` `ecf0da93...d8e312`, xHCI SYS `da149540...9e44` (the swapped
image), xHCI INF `da09cc27...a501`, `rdcuas.sys` `222286b2...71f0`,
`rdcuas.inf` `44c33c94...3ab1`, `rdcuasio.inf` `198d09c1...ffd8`,
`rdcuasio.pdr` `5c3a7955...082b`, `RDCUTR32.EXE` `b0bdc29e...38cf`. Rig commits as each run's `inputs.txt` records them (before the branch was
rebased; the x98sim files are unchanged by it): `06190bb59` (p3, p4, p5),
`f3c4cec36` (f2, f3) and `5323a39a2` (g1, g2, g3, `run_x98sim.py`
`acc2130e...86e8`).

Judge with `--expect g241r10=FIXED`: the leg's default expectation is the
old core's KNOWN-DIVERGENCE, and these runs use the test package with the fix.

| Run | Rig | Verdict |
|---|---|---|
| p3, p4, p5 | `c4e9b1d2d` | FIXED |
| f1 | `95554a8fb` | RIG: the guest did not switch off after the set-up boot; no leg boot, no reading |
| f2, f3 | `95554a8fb` | FIXED |
| g1, g2, g3 | `b2b75425b` | FIXED |

Every FIXED run records the same evidence: the Tree report lists transport
UAS (the device offers Bulk-Only and UAS; UAS chosen) with driver `rdcuas`,
a bulk endpoint with MaxStreams 5 (32 streams) and six stream opens; the model
counted one stream orphan event (`stream-orphan-events` 1); the ring note
`tol.stream.halt=0001070A` (slot 1, endpoint 7, code 0Ah) is present; no device
cycle by the core and no controller reset request; the drive served 572 to 574
data commands in all; seven guest checks passed (write and read before the
arm, two fresh files compared with the host's copy after it, write and read
afterwards). The class driver recorded one port reset after the drain and its
in-flight stream read ended by recovery, so the reading shows the core drain
without its refused-code device cycle and a drive that works afterwards, not
that the drain alone restored I/O. A run in which the StoreJet was never
attached, a fresh read failed or no data command followed the arm is a RIG or
FAIL by the judge (host suite `selftest.py`).

The same ring record and verdict were read on XP SP3 and 7 x64 (see
[G2](x98sim-g2.md)). The earlier 98 SE skip of this leg is lifted: the gap was
the rig, not the product (the release installer already places the 98 SE UAS
files, the drive binds on hot-add after the swapped xHCI driver is bound).
