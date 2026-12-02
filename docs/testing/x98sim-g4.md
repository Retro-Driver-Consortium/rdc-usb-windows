# G4 emulator readings for PCI placement and XDomain

Testing record 0162. The reference source is xHCI98 3.6.0.0, commit
`044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`. Each job below is a
single emulator reading or attempt. G4 covers PCI resource
placement and reopening on Windows 98 SE (X18.1, X18.2, X18.4 through
X18.7), and Thunderbolt XDomain and firmware CM on Windows XP SP3 x86
paired with Alpine Linux 3.24.2 x86_64 (kernel 6.18.52-0-lts) on
QEMU q35 (X28.1 through X28.6). The row criteria are from
`x98sim/G4-PLAN.txt:47-111`.

## X18 placement and reopening criteria

| Row | PASS | FAIL |
|---|---|---|
| X18.1, largest alignment first | Only alignment order fits in the preflight. Numbering outcome 1 and window outcome 1, one `cm.brnum.9x.window` per bridge, and BARs inside their windows in `x-x98-state`. | Window outcome 3 (NO_ROOM) with `cm.brnum.9x.win-where`. If bus order also fits, NOT READ. |
| X18.2, superseded setup | Outcome 11 (STALE), window 6 and IRQ 4, zero UndoFailed, and next attempt outcome 1 or 12 with a whole tree. | Next attempt outcome 9 or nonzero UndoFailed. ACCESS 7 in place of STALE is NOT READ. |
| X18.4, window budget | Window outcome 1 and `cm.brnum.9x.win-need` equal to the BAR subtotal rounded to 4 MiB plus the child window. | NO_ROOM or BAR/window overlap in `x-x98-state`. |
| X18.5, retained topology | Overlap gives outcome 9 (INCONSISTENT), DSP2 in `cm.brnum.9x.where`, and no bus-number write. Hidden endpoint gives outcome 12 after more than one try in `cm.brnum.9x.seen`, with the endpoint in the replug devnodes. | Overlap gives outcome 12, or hidden endpoint gives outcome 12 on the first try with the endpoint absent. |
| X18.6, bridge BAR probe | Active seeded BAR gives window outcome 4 (ACTIVE), DSP in win-where and zero BAR writes. Suppressed restore gives window outcome 5, high word of `cm.brnum.9x.undone` at least 1 and DSP MEM clear. | Any BAR write with MEM enabled for the active case, or MEM enabled again after the failed restore. |
| X18.7, identity before decode restore | Window outcome 5, UndoFailed at least 1 and zero Command writes after the identity swap. | Any Command write after the identity swap. |

## Model behaviour and sources

### M-A, x98pci

- X18.1 uses `x-x98-sib` for alignment-order placement. xHCI98
  `src/cm/tbt_brnum.c:894-915` implements the ordering and
  `docs/issues/18-p14s-gen1-tb3-nvme-hot-plug-98se.md:144-153` records
  the bench chain, where both windows were 1 MiB aligned. Stock ASM2464
  topology comes from usb4-emu `docs/captures/ORICO-ASM2464.md:283`.
  INFERRED: extra downstream ports at devices 1 and 2, configurable
  endpoint BAR sizes and inert endpoint MMIO are synthetic. The rig
  used `x-x98-sib=4M,1M` (`x-x98-sib=4M,,1M` with QEMU `-device`).
  The stock NVMe behind downstream port device 0 needs a 1 MiB window.
  The two option values size the endpoint BARs behind downstream port
  devices 1 and 2 to 4 MiB and 1 MiB respectively. The resulting 1, 4,
  1 MiB bus order lets the aperture preflight distinguish the two orders.
- X18.4 and X18.6 use `x-x98-bar` to exercise a bridge BAR beside
  a rounded child window and BAR sizing with decode stopped. Sources
  are xHCI98 `src/cm/tbt_brnum.c:491-561,619` and issue 18,
  lines 151-153. INFERRED: the inert USP or DSP BAR0 and optional
  64-bit BAR0/1 have no corresponding ASM2464 observation.
- X18.5 uses `x-cable`, `x-x98-overlap` and `x-x98-hide-ms`.
  Retained bus numbers and guest reopening of windows come from xHCI98
  `docs/contributing/runs/run-41.md:1182-1185`. Overlap rejection and
  empty-subtree retry come from `src/cm/tbt_brnum.c:1421-1454`.
  INFERRED: the exact register snapshot and its single-insertion replay,
  copying the primary DSP range to the extra DSP, hiding endpoints
  only, ignoring their writes and the virtual-time visibility interval
  are fixture choices.
- X18.6 uses `x-x98-trig` with `norestore`. The full-dword all-ones
  probe and original-value restore/readback come from xHCI98
  `src/cm/tbt_brnum.c:440-464,590-602`. INFERRED: suppressing one
  matching restore and ending the probe on an intervening overlapping
  write are model choices.
- X18.7 uses `x-x98-trig` with `idswap`. The identity check before
  decode restore comes from xHCI98 `src/cm/tbt_brnum.c:403-411,590-602`.
  INFERRED: a live device-ID bit change in config readback is synthetic.
- X18.2 can use `x-x98-trig` with `cable-cycle`. Deferred unplug and
  replug are based on usb4-emu `docs/FAULTS.md:73-74,99-107`. The
  superseded write undo paths are in xHCI98
  `src/cm/tbt_brnum.c:939,1288,1464`. INFERRED: the Nth-write
  scheduling, trigger gap, cancellation that leaves the cable where it
  is, QOM trigger persistence across unrealize with fresh runtime state,
  and the `x-x98-state` counters and register readout are test controls.

### M-B, xd mangle

- `x-reply-faults` takes masked big-endian payload dword matches
  (`dw=N:VAL[/MASK]`) and `poke`, `trunc` and `badcrc` actions.
  Ring 0 delivery and trailing CRC-32C come from usb4-emu
  `docs/XDOMAIN.md:95,106-108` and QEMU
  `hw/usb4/usb4-ctl.c:47-58,120-136`. Raw loopback is in QEMU
  `hw/usb4/usb4-host.c:1121-1122,1192-1199`.
- X28.1 changes protocol UUID or route dwords or shortens frames to
  exercise the length, route and UUID checks and drop diagnostics.
  Sources are xHCI98 `src/cm/tbt_xdp.h:73-83`,
  `src/cm/tbt_xdp.c:318-337,1482-1515,2025-2031,2049` and
  `docs/issues/28-tbnet-windows11-login-and-replug.md:67-81`.
  INFERRED: the exact bytes and truncation length, matching original
  dwords, composing original-offset pokes in rule order, shortest
  truncation with a four-byte minimum, recomputing CRC while preserving
  the input CRC error, flipping the selected CRC bit, drop precedence
  and carrying the mangled bytes into delays and duplicates are test
  controls. The rule syntax and diagnostics are also fixture choices.
- X28.2 changes the USB4NET Login Response command ID (DW 16, type in
  DW 15). The layout comes from xHCI98 `src/cm/tbt_xdp.h:79-83,112`
  and `src/cm/tbt_xdp.c:25-27,80-85,334-337,414-433`. The foreign
  ID is grounded in xHCI98 issue 28, lines 76-95, where Windows 11 used
  its own ID, and `src/cm/tbt_xdp.c:1953-1971`. INFERRED: the chosen
  injected response ID is a test operand.

### M-C, fw hold

- X28.6 sets `x-xd-fw-hold=on`. On Alpine Ridge, link loss with
  approved paths sends the usual disconnect for an announced peer.
  Replug and UUID exchange can proceed while a new connected event
  waits. Event and approval layouts come from usb4-emu
  `docs/XDOMAIN.md:293-314`. Port mailbox 0x10 or 0x11, data 1 then
  2, comes from that document at lines 312-314 and xHCI98
  `src/cm/tbt_icm.c:2877-2905`. The missed reannouncement and
  recovery after teardown are from xHCI98 issue 28, lines 100-154
  (round 7, commit `c9b30c64`), and `src/cm/tbt_icm.c:2940-2968`.
  INFERRED: physical firmware path retention and the exact event release
  point were unobserved. The model retains paths until stage 1, releases
  the announcement after stage 2 subject to ordinary readiness checks,
  supersedes the hold on successful reapproval, and clears it and the
  retained paths on a second link loss. ICM reset already clears the
  port state.

X28.3 through X28.5 use existing `xd0 plugged`, ICM event code 6 drop
and `x-xd-fw-link=off` controls. The driver paths are xHCI98
`src/cm/tbt_icm.c:2810,3194,3846-3894,3911-3978` and issue 28,
sections 5 and 6. X28.4 disables firmware UUID handling so the
guest CM can answer. This is a model choice (maintainers).
The tested routing of the UUID request is specific to that choice.
The cable and firmware UUID controls are in QEMU
`hw/usb4/usb4-xdomain-link.c:250-255` and `hw/usb4/usb4-host.c:4107-4118`.
The v1 drop rule is armed after the first login and drops the next
announcement once. The v2 rule continues dropping it on replug.

## Inputs

QEMU 11.1.2, `usb4-emu-patch` at
`65356900ca6815629a1a54078c45beb682fc03b7`. Frozen executable SHA-256
`967464DE9106AC9015155BE4442B0D72CDB891C6D4C4E5FB7F3CC9A0BC562F7B`.
Rebuilt executable SHA-256
`9463E28F32FF198ABC7A9DC27A87D697303784795E46439A03A86E13F18633F1`.
The PE timestamps differ. All 5189 trace-event lines matched. Both builds
passed 18 USB4 qtest suites with 305 subtests, including 8 x98pci
subtests. See `build-report.txt` and `bm-report.txt` in the lane evidence.

The X18 rig head before this record was `wt/x98simg4` at
`7f4d8069516691eca53b2fe6b8223fee721a7077`. The X28 rig was
`wt/x98simg4-xd` at `c880dc0a467a079772bda1a3fd6b2adfb13fea51`.

The earlier X28 readings used the x86 QEMU-flavour package from Windows
0.1.2.0 commit `f437e60aad8f97f2b9307080bb73c1dc0f649afc` with
rdc-usb-core `e552f1a9bfd5b3dcfd390f914b88d168c0dd8559`. The
build provenance and staged file SHA-256 values are in `pkg-report.txt`.

| Input | SHA-256 |
|---|---|
| rdcucm.inf | `93f0816677733a6df004357ca173d77f6e3a620420f99e1ea286056ff06fb568` |
| rdcucm.sys | `05ba82d684a4749c8f1dff7d91ab567dfdea9a4c4c11a51365c2579e571639ab` |
| rdcucmf.inf | `bd70d8294cafb41289ef4e88151372006ea0228215ae3305ca455447f2569dba` |
| rdcuhlpr.sys | `a1dbd0b6d55e28e7efb2c42337b13554e9e8139c578b21df6814031f95c04c2b` |
| rdcunet.inf | `5cb41a0ebd49f4b5f4dac5f7ea6a0360a0f4a671eea92c9b7921fc6f2bbe4909` |
| rdcunet.sys | `5bdf077f10c339748e2e6140c58184a324846915bc7ec68b58f09bf1cfd020fc` |
| rdcunet6.sys | `971cb86bb1f59e09ff57bf1e94be2a8d9d1ae8b23895a03ae8229aeb940cd4d8` |
| RDCUDEV.EXE (retained) | `ba8353908ea47cd67ebde831161d2f80e846af3d37bd322e8b3b7887798d9e76` |
| XDLEG.CMD (retained) | `cd54ab6aaede05f4a531eaa9caa66a0f221defe256b3a83c55e05f4581ecea20` |

The fixxd2 readings used rig branch `wt/x98simg4-xd` at `467cdd6bd`
and the x86 QEMU-flavour package rebuilt from Windows 0.1.2.0 commit
`8fa92d85affaaca4cdfafbbe8f95e81adc16f388` with rdc-usb-core
`b67d9ff9910302b4e921f590fb46cbee66e1b5b2`. The files below changed
from the earlier package. The other five hashes match the table above.
See `pkg2-report.txt` for build provenance and the full hash inventory.
The CM image in both packages reports file version 0.1.1.0, as set by
`src/include/rdcu_version.h` at both Windows build commits.

| Input | SHA-256 |
|---|---|
| rdcucm.sys | `78afb68ca6568b12585b778c4cb99b61872365cb344229a01d632abb546eb5ed` |
| rdcuhlpr.sys | `7cbccf57c4e67bcff7209a87df56afae5a3306f87533112097d8984a7a8e99da` |
| rdcunet.sys | `0530ba8e73820646068689a07d85ebc3da03b58b5c60868c8396a06857b485c6` |
| rdcunet6.sys | `321f8c55573ff7abaabeb33c7ca07ef25f45e7b5ae216955567f9eb5b480b11d` |

## X18 results

The Windows 98 SE guest readings of X18 are in [record 0220](x98usb4-98se-nhi-install.md) and, after the rig fix for the plug wizards, [record 0221](x98pcie-98se-pcie-tunnel-bars.md).
The earlier NOT READ line (the 98 SE and ME host-only CM limit) was
overridden by the maintainers: the NHI's Problem 0x1C of probe 2 was a
stale-devnode and copy-destination fault of the guest rig, fixed there.
X18.2 is host-only under plan C3a (maintainers). Its model cable trigger
alone does not establish that CM changed generation between two writes.

## X28 criteria and results

| Row | PASS | FAIL |
|---|---|---|
| X28.1, drop diagnostics | `cm.xdp.drop`, with route or ID detail, capped at 16 lines for the burst of 20 truncations. `cm.xdp.n.malformed` and `cm.xdp.n.strays` count the rest. | Silent drop or more than 16 drop lines. |
| X28.2, foreign Login Response ID | `cm.net.login.id`, `cm.net.n.loginid` at least 1, `cm.net.up` and ping both ways. | `cm.net.login.none` and no traffic. |
| X28.3v1, one dropped reannouncement | `cm.icm.xd.nopeer.route` and `.type`, then `.ask`, `cm.xdp.connected` and both pings. | Ask storm, or network up or approval without an announcement. |
| X28.3v2 and X28.5, persistent drop and remembered peer | At most six asks per route at least 10 s apart, `cm.xdp.adopt`, `cm.icm.xd.unannounced` and `cm.net.unannounced`, no approval and no `cm.net.up`. | Ask storm, or network up or approval without an announcement. |
| X28.4, cached and cold UUID | Cached `cm.icm.xd.nopeer.uuid` with the near UUID and matching Linux remote UUID. Cold control `cm.icm.xd.nopeer.uuids` equals 0 after a decoded request. | Reply without cache, or no reply with cache. |
| X28.6, firmware disconnect | `cm.net.teardown.gone`, mailbox 0x10 or 0x11 data 1 then 2 before XDomain connected, new login and pings, and flat `xd0` control-out while unplugged (no Logout). | No teardown, then `cm.icm.xd.nopeer` and no traffic. |

| Row | Emulator result |
|---|---|
| X28.1 | PASS |
| X28.2 | PASS in `x98simg4-x28fx` on rig `c880dc0a4` with Windows package `f437e60aa`. The later `x98simg4-x28p2` jobs used rig `467cdd6bd` for X28.3 and X28.5. |
| X28.3 | PASS in both variants with fixxd2 |
| X28.4 | Cached PASS in one emulator reading. Cold control NOT READ (RIG). |
| X28.5 | PASS with fixxd2, one remembered-peer reading within each of the three X28.3v2 jobs. |
| X28.6 | PASS with the inferred `x-xd-fw-hold=on` knob |

### Earlier package readings

Evidence paths are relative to `E:/rdc-usb-vm/x98simg4/x28/`. Prepend
`x98simg4-x28fx.x98simg4.` to the job ID for the job directory. The
table gives each `evidence.json` path within that directory. Queue
logs use the same full job name under `E:/rdc-usb-scratch/guestq/logs/`.
The planned Windows 98 SE X28 pass also has no guest reading.

| Leg | Package (Windows/core) | Job ID | Verdict | Evidence path |
|---|---|---|---|---|
| X28.3v1 | f437e60aa/e552f1a9 | xp-fx-x28.3v1 | PASS, rediscovery and both pings | `X28.3v1/rediscover-v1/evidence.json` |
| X28.1 | f437e60aa/e552f1a9 | xp-fx-x28.1-x28.2 | PASS, diagnosed route, capped logs and counted truncations | `X28.1/drops/evidence.json` |
| X28.2 | f437e60aa/e552f1a9 | xp-fx-x28.1-x28.2 | PASS, foreign ID logged and counted, both pings | `X28.2/login-id/evidence.json` |
| X28.4 cached | f437e60aa/e552f1a9 | xp-fx-x28.4 | PASS, matching UUID | `X28.4/uuid-cached/evidence.json` |
| X28.4 cold | f437e60aa/e552f1a9 | xp-fx-x28.4 | NOT READ (RIG), no decoded cold UUID Request reached the client | `X28.4/uuid-cold/evidence.json` |
| X28.6 | f437e60aa/e552f1a9 | xp-fx-x28.6 | PASS, teardown before announcement, new login and both pings with inferred M-C | `X28.6/teardown/evidence.json` |
| X28.3v2 / X28.5 | f437e60aa/e552f1a9 | xp-fx-x28.3v2 | NOT READ, product generation defect before fault arming. Raw queue verdict NOT READ (RIG) for the missing clean baseline. | `X28.3v2/rediscover-v2/evidence.json` |

The earlier X28.2 poke of 0x9 fired correctly but was inside the
driver's retry range (0x01 through 0x21). The out-of-range operand
0x7ABCDEF1 fired in the passing run. The judge at `c880dc0a4` checks
the operand against the observed near Login Request range at the fault
fire and yields NOT READ (RIG) for an in-range operand. See
`dx28f-report.txt` and `rb7-report.txt`.

### Earlier generation regression

The earlier fixed-package X28.3v2 run reproduced the backward step in
the XDomain local properties generation after a CM stop/start. Core
record 0101 at `e552f1a9` retained a floor keyed by the local UUID.
Both variants staged the earlier `rdcucm.sys` hash listed above. At route
`0x0000000000000001`, the v2 Properties Read replies (DW 7 = 4)
have the same XP source and Alpine destination UUIDs. In
`baseline-trace.log:107,152` their DW 17 generations go from
`0x5a5a009c` to `0x5a5a008c`. The corresponding requests are in
`far-trace.log:647,681`. Later the 54-dword network block arrived in
two chunks at offsets 0 and 45, both at `0x5a5a008e`, below the
initial root-only reply (`baseline-trace.log:229,239`,
`far-trace.log:731-742`). The CM lifecycle is visible in
`baseline-debugcon.log:89,324,330,416`. Whether the driver image
unloaded and cleared the table remains unverified.

Alpine requested properties and retained the XDomain device `0-1`.
The final inventory had no `0-1.0` binding or `thunderbolt0`
(`baseline-dmesg.log:598-601`, `baseline-far-net.log:3-18`,
`ping.log:1-116`). This matches the stale-cache behaviour described
by core record 0101. There is no explicit cache rejection in the log.
The v1 control increased from `0x5a5a009c` through `0x5a5a00ad`
for its own UUID pair and established login and traffic. Earlier
packages also showed intermittent decreases (`dx28d-report.txt`
and `HANDOFF.txt`). The frame decode and comparison are in
`dx28g-report.txt`. The recurrence was reported to main and fixed
by fixxd2. The six follow-up readings below confirmed the fix.

### Fixxd2 confirmation

rdc-usb-core design record 0101, *Keep XDomain local property
generations increasing* (`docs/design/0101-xdomain-local-generation-monotonic.md`
at `b67d9ff9`), documents the boot-relative clock used for the
generation seed. Windows supplies that clock to CM, so the seed
advances with boot time across a CM driver restart. Each baseline
had three `cm.start` markers and its advertised generations increased
across the restarts. The last two values are the two fragments of
the same properties block and carry the same generation.

All six jobs in `x98simg4-x28p2` passed. X28.3v1 read rediscovery
and ping in both directions after one dropped reannouncement.
X28.3v2 read bounded rediscovery and X28.5 remembered-peer adoption,
with no approval or network bring-up during the persistent drop.

The run directories are under `E:/rdc-usb-vm/x98simg4/x28/`.
Prepend `x98simg4-x28p2.x98simg4.` to the job ID for the run
directory. The case logs and `evidence.json` are under
`X28.3v1/rediscover-v1/` or `X28.3v2/rediscover-v2/` in that
directory. The baseline generations and start counts are also
collected in `p2-gens.txt`.

| Job ID | Verdict | Baseline generations (hex, in order) | `cm.start` markers |
|---|---|---|---|
| xp-p21-x28.3v1 | PASS | `5a5a1a98 5a5a1c3f 5a5a1d22 5a5a1d23 5a5a1d23` | 3 |
| xp-p21-x28.3v2 | PASS | `5a5a1aae 5a5a1c26 5a5a1d08 5a5a1d09 5a5a1d09` | 3 |
| xp-p22-x28.3v1 | PASS | `5a5a1ac8 5a5a1c1e 5a5a1d00 5a5a1d01 5a5a1d01` | 3 |
| xp-p22-x28.3v2 | PASS | `5a5a1aaa 5a5a1c38 5a5a1d23 5a5a1d24 5a5a1d24` | 3 |
| xp-p23-x28.3v1 | PASS | `5a5a1ab0 5a5a1c19 5a5a1d01 5a5a1d02 5a5a1d02` | 3 |
| xp-p23-x28.3v2 | PASS | `5a5a1aaa 5a5a1c0e 5a5a1cfa 5a5a1cfb 5a5a1cfb` | 3 |

## Rig history

Initial full rig jobs and some combined follow-ups were refused with
content flags. Narrow work items completed the host evaluators,
launch plans and provisioning changes. On `wt/x98simg4`, the rig
checks were tightened to require numbering, exact window records, BAR
containment, DSP-specific BAR evidence and fresh output per test case.
Probe diagnosis corrected the base image name and added staging,
wizard-timeout and started-controller evidence. On `wt/x98simg4-xd`,
the rig fixes covered timing and evidence harvest, skipped-case
verdicts, cable-state readback, dedicated output roots, restart
handling and IPv4 checks. The XP startup diagnoses recovered the
BIOS disk geometry, Q35 PCI/ACPI settings and the wide SetupAPI helper.
The later fault-arm change moved the peer stimulus until after XP
readiness. The far-side interface inventory helped identify the
generation defect before arming.

## What remains

- Merge the G4 work.
- Clean up the G4 worktrees and temporary rig files.
