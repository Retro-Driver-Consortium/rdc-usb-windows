# Windows 8.1 x64 kept-child reading

Testing record 0228. Records [0224](../design/0224-cm-work-items-state.md) and
[0136](../design/0136-cm-work-item-warnings.md) left one reading owed: on NT
6.3 alone (Windows 8.1 and Server 2012 R2) the connection manager `rdcucm.sys`
keeps a child the bridge's `BusRelations` attached after its logical removal,
and destroys it inline or, when the last release comes above `PASSIVE_LEVEL`,
through a work item (`IoAllocateWorkItem`, `IoQueueWorkItem`, `IoFreeWorkItem`
on amd64). No leg reached that path. This record reads it on Windows 8.1 x64
with a Thunderbolt NVMe enclosure plugged and pulled several times in one
boot, with and without Driver Verifier, and with the two test-flavour switches
of [design record 0229](../design/0229-cm-kept-qemu.md) that make the queued
route and the work-item allocation refusal happen. Each run is one emulator
reading of one guest and is recorded as one.

## What was changed to read it

Driver (`src/wdm/cm`), log notes written with `CmRegKeptNote` at the existing
log level, no new allocation: `cm.kept.made` (`cmChildCreate`, after the work
item is allocated and `CmKeptInit` ran, before the attach), `cm.kept.allocfail`
(`cmChildCreate`, `IoAllocateWorkItem` returned NULL, before the device is
deleted), `cm.kept.queued` (`cmKeptLast`, before `IoQueueWorkItem`, so nothing
of the child is touched after the queue call) and `cm.kept.work` (first
statement of `cmKeptWork`). `cm.kept.final` is written by `cmKeptDestroy` on
both routes; a `cm.kept.work` right before a `cm.kept.final` (the same depth
and bus, device and function) is a queued destruction, any other is inline. The
Windows 98 SE and ME no-interrupt start also gets the record it lacked,
`cm.reenum.9x.noirq.timeout`, when a function moves from ACTIVE to FAILED at
its deadline (value: bus, device and function in bits 31 to 16, FAILED in bits
15 to 8, the reason `CM_NI_W_TIMEOUT` in bits 7 to 0; the other ACTIVE to
FAILED reasons keep `cm.reenum.9x.noirq.refused`); `tests/guests/cmrig`'s
evaluator reads it as a failure of the function like any FAILED record.

Two switches, compiled into the amd64 qemu flavour only (record 0229), read
once from `Services\RdcUsb` when the driver starts on NT 6.3:
`RdcUsbCmQemuForceQueuedRelease` (a nonzero value takes the work item route at
`PASSIVE_LEVEL` too) and `RdcUsbCmQemuFailWorkItemAlloc` (a count: that many
kept children, the first made while the log domain exists, are refused as if
`IoAllocateWorkItem` returned NULL). `cm.kept.switch` writes the flag and the
count left before each allocation. The release flavour has none of it: the
amd64 release `rdcucm.sys` (719360 bytes, the same size with and without the
switches) holds neither value name nor the `cm.kept.switch` label, and a host
test fails if either name or its code lies outside a qemu-flavour guard.

Host tests: `tests/host/test_cm_kept_work.c` compiles the real `cmKeptLast`,
`cmKeptWork`, `cmKeptDestroy`, `CmKeptInit` and `cmChildCreate` bodies from the
driver sources with the real `CmPortsKeptLast`: inline destruction at
`PASSIVE_LEVEL`; the queue with its note before the queue call, the worker
(also run before the queue call returns, the child's storage made inaccessible
after deletion) with `cm.kept.work`, one `cm.kept.final`, one work item freed
and one device deleted; both switches, the refusals leaving no work item and no
attach and the third creation proceeding (94 checks on x86, 850 on amd64).
`tests/host/test_cm_noirq.c` (566 checks) covers the one transition report per
deadline.

Rig: `tests/guests/cmkept` (its README has the rows). It subclasses
`tests/guests/rdcu-nt/run_rdcu.py`, puts usb4-emu's Alpine Ridge host and its
switch ports on the q35 guest, installs the signed qemu-flavour package from
the medium by Have Disk and Update, sets the switches in the registry before
the install, and on the guest's `R WANT cycles` plugs the enclosure
(`usb4-device`, `dialect=tb3`, the model's NVMe behind it) and pulls it over
QMP, 60 s after each plug and 40 s after each removal. `kept_eval.py` judges the
debug-console records; `test_kept_eval.py` has 30 host cases and `rejudge.py`
puts the judge to a kept run's raw captures.

## Inputs

| Input | SHA-256 |
|---|---|
| `rdcucm.sys`, image S2: the switches with the log-domain rule and `cm.kept.switch` (commit `0e9b96127`), test-signed | `85ab6088146976d0dfc581a49b46e3307826f6cb32a1f6ea5d3509efa066c1b9` |
| `rdcucm.inf` | `2b9d3c295b13c6f0398db63db9f15ca0f81cb81b43ce721bedfc4133c583989d` |
| `rdcucm.cat` | `57a7ecec0f273577e6b84fae76d483bb9ea7535c61bcf010845a53b3c39e2637` |
| `rdcucmf.inf` (the signed `rdcucmf.inx`) | `b482e5d29600d7d791d33bb90297935957312c8cc420e64a87eaf616526fc5a4` |
| `rdcucmf.cat` | `de0c7d66f9336a4147f370e69d111a286e12c8cf2c8581e727cd9d435bf5efe5` |
| `rdcutest.cer` | `29cd9ca67d64161ef3e5d8030d9a511f3a3e59da404509626df148d40c7d083c` |
| `rdcucm.sys`, image N: the notes only (commit `6ca41e966`) | `ab3fa7311cee88cb8b51b739aa16a159d3f934f975c1f4a96a71ff0232c3b808` |
| `rdcucm.sys`, image S1: the switches before the log-domain rule, the count spent by the first kept children created (commit `b22e39c07`), test-signed | `5d480ab1952a2c366db3d28e8e1223c85f1202d8e0c798ecdc7d8124820be682` |
| Windows 8.1 x64 base | `21286c1aa5a9c38c66253f0ba9cf4d88feaf5563e19f964d206ab00853175bc1` |
| QEMU 11.1.2 with the usb4-emu models, `qemu-system-x86_64.exe` | `52d83674658d334a97465bcb81f081afa5452a078528aac6a3c06f8501239fbb` |

The images are the branch's `build-wdm.ps1 -Target Cm -Arch amd64 -Flavour qemu`
builds, signed with the project's test key by `scripts/sign-test.ps1` (SHA-1,
the package layout `nt-x64\cm`). The runs were local (WHPX); box 2 is off by
design and box 3 runs this guest under TCG only. The guest runs at log level 2
and the log is mirrored to port 0xE9 (`RdcUsbCmLogDebugView` 1 and
`RdcUsbCmLogVerbosity` 2 under `Services\RdcUsb`). The rig compares the SHA-256
the guest reads of the installed `rdcucm.sys` with the package's.

## Results

| Run | Image | Switches | Verifier | Cycles | Verdict |
|---|---|---|---|---|---|
| `cm81-plain-r1` | N | none | no | 6 | FAIL, a rig fault: the snapshot rounds ran out before the sixth cycle; the platform check wanted the 32-bit selector |
| `cm81-plain-r2` | N | none | no | 6 | INCOMPLETE: `queued-route` not read |
| `cm81-verify-r2` | N | none | yes | 8 | FAIL, a rig fault: `verifier /faults` replaced the flags with `0x4` alone |
| `cm81-verify-r3` | N | none | yes, `0x609BF` | 8 | INCOMPLETE: `queued-route`, `alloc-failure-path` not read |
| `cm81-force-r1` | S1 | ForceQueuedRelease | no | 6 | PASS |
| `cm81-both-r1` | S1 | both, count 2 | yes | 8 | FAIL: the count was spent before the first plug (see below) |
| `cm81-fail-r3` | S2 | FailWorkItemAlloc 2 | no | 6 | INCOMPLETE: `queued-route` not read (the switch for it is not set) |
| `cm81-both-r3` | S2 | both, count 2 | yes, `0x609BF` | 8 | PASS, every row |

(`cm81-verify-r1`, `cm81-fail-r1`, `cm81-fail-r2` and `cm81-both-r2` were cancelled or
read with an older switch discriminator; their raw captures, where kept, are with
the others.)

Without the switches (`cm81-plain-r2`, `cm81-verify-r3`; 14 children) the kept
child is made once per plug, destroyed once (`cm.kept.cb`, `cm.kept.gone`, then
`cm.kept.final`, no `cm.kept.zero`) and every destruction is inline at
`PASSIVE_LEVEL` in the I/O manager's detach callback: no `cm.kept.queued` and no
`cm.kept.work` came, so the queued route and the refusal are not reached by
the model's own timing. Driver Verifier with the standard flags and both
low-resources simulations failed one allocation deliberately in those runs; it
was not the work item (the simulations fail pool allocations).

`cm81-both-r3` is the reading that closes record 0224's two proofs, from the
guest's own log, with Driver Verifier on `rdcucm.sys` (flags `0x609BF`):

- `queued-route`: with `RdcUsbCmQemuForceQueuedRelease` on, 7 `cm.kept.queued`
  records (at IRQL 0, the path the switch adds), the work item ran 7 times
  (`cm.kept.work`) and 7 of 7 `cm.kept.final` followed it: every destruction by
  the work item, one `cm.kept.final` per child by device object, nothing
  inline, no `cm.kept.zero`;
- `alloc-failure-path`: with `RdcUsbCmQemuFailWorkItemAlloc` 2, two
  `cm.kept.allocfail` records, both in the first plug cycle, none before it;
  no bugcheck, the driver running at all 447 snapshots, and the next cycles made
  their kept child again (7 made and 7 destroyed in the 8 cycles) and the guest
  reached its end;
- the rest of the rows: `cm.plat.facts=00000202` (answer NT, form NT; the code
  selector is read on x86 only), no `cm.failed`, the installed image's hash the
  package's, no BugCheck (1001) event, the controller at problem 0 and the NVMe
  gone from the last tree.

`cm81-fail-r3` read the refusal alone: two refusals in cycle 1, then a child
made and destroyed in each of the 5 later cycles.

The first runs with the switches (`cm81-both-r1`, `cm81-fail-r1`) showed no
refusal: the count was spent before the first plug, by kept children the initial
bridge enumeration prepares at boot, before the log domain exists (their
`cm.kept.switch` notes came through the image's port 0xE9 log). The refusal now
waits for the log domain (record 0229), which the plugged enclosure's children
are the first to have.

## What is not read

- The queued route's natural timing: in the model the last release of a kept
  child comes at `PASSIVE_LEVEL` every time. The route is read through the
  switch, which takes it at `PASSIVE_LEVEL`; whether a release above
  `PASSIVE_LEVEL` occurs on hardware is not read.
- The refusal is the switch's, not a real exhaustion: Driver Verifier's
  low-resources simulations fail pool allocation calls and did not fail
  `IoAllocateWorkItem`.
- The refusal's trigger is the log domain's availability (record 0229), which
  fits this topology (the boot-time creations come before it, the plugged
  enclosure's after) but is not a way to name one device: the judge fails closed,
  needing every refusal inside the plug cycles, and none came earlier in the
  closing runs. On another topology the count could be spent before the plug.
- A failed attach (`IoAttachDeviceToDeviceStack` returning NULL after
  `cm.kept.made`) shows as made without a final; not reached.

## Rig faults found and fixed

The first run's snapshot rounds were paced at 7 s and take about 3.5 s, so the
guest finished before the sixth cycle; the platform row demanded the x86
selector; `verifier /faults` after `/flags` cleared the flags, so the leg sets
the flags only, and the faults start late (the cycles begin 600 s after the
guest's start, `--fault-wait`). Reviews of the rig added the per-child
lifetime by device object, the installed-image hash, a confirmed removal per
cycle, an unfinished run not read as a bugcheck, a failed event query read as
not read, the passive-level queue and the refusals counted inside the plug
cycles. All are covered by host cases and every kept run was re-judged offline
with `rejudge.py`.

## Limits

Emulator readings on the maintainers' 8.1 x64 base, made on the i440FX machine
and run on q35; no Thunderbolt hardware. The enclosure is usb4-emu's. The two
switches are test-flavour inputs: the readings show what the driver does on the
queued route and in the refusal path, not that the model reaches either by
itself.
