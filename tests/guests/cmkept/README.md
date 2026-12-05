# tests/guests/cmkept

The Windows 8.1 x64 kept-child reading (testing record 0228). On NT 6.3 alone
(Windows 8.1 and Server 2012 R2) the connection manager `rdcucm.sys` keeps a
child the bridge's `BusRelations` attached after its logical removal, and
queues a work item (`IoAllocateWorkItem`, `IoQueueWorkItem`, `IoFreeWorkItem`
on amd64, design record 0136) when the last release of that child comes above
`PASSIVE_LEVEL`. No other leg of this repository reaches that path; this one
plugs and pulls a Thunderbolt NVMe enclosure several times in one boot and
reads the driver's own log. Each run is one emulator reading and is recorded as
one (`AGENTS.md`, "How work is done").

| File | What it does |
|---|---|
| `run_cmkept.py` | One run. It subclasses `tests/guests/rdcu-nt/run_rdcu.py`'s `Reading` (the q35 machine, the poller set up once, one phase per cold start, the guest reporting on COM1) with the Alpine Ridge host of usb4-emu and its switch ports, installs the signed qemu-flavour package from the medium, and when the guest says `R WANT cycles` plugs the enclosure and pulls it `--cycles` times over QMP |
| `guest/KLEG.CMD` | The guest's steps, copied onto the medium as `RLEG.CMD`: phase 1 the log values, the install (`RDCUDEV havedisk` on the controller, `update` on its ports) and, with `VERIFY.TXT`, Driver Verifier; phase 2 the state, the image hash, the verifier query, `R WANT cycles`, the snapshot rounds, the final tree, the query again, the System log's bugcheck evidence, `R END` |
| `kept_eval.py` | The checks and the verdict, pure; each row is True, False or None (not read) |
| `rejudge.py` | Re-judges a kept run from its raw captures (`python -I -B rejudge.py <result folder>`), so a changed judge can be put to old logs |
| `test_kept_eval.py` | Host self-test: a made-up passing run, then each required piece removed or a contrary value put in (`python -I -B test_kept_eval.py`, 26 cases) |

## What a run reads

The records are the driver's own, from the debug console (port 0xE9) of the
qemu flavour at log level 2 (`RdcUsbCmLogDebugView` 1 and `RdcUsbCmLogVerbosity`
2 under `Services\RdcUsb`, as `tests/guests/cmrig` sets them for a 64-bit leg).
`cm.kept.made`, `cm.kept.allocfail`, `cm.kept.queued` and `cm.kept.work` were
added for this reading; `cm.kept.final` is written by `cmKeptDestroy` on both
routes, so it does not tell them apart: a `cm.kept.work` right before a
`cm.kept.final` (the same depth and bus, device and function) is a destruction
the work item made, any other `cm.kept.final` was inline.

| Row | PASS |
|---|---|
| `cycles-done` | every one of the `--cycles` plugs and removals was made, each removal confirmed, and the cycle worker finished |
| `kept-made` | at least one `cm.kept.made` in every cycle |
| `kept-destroyed` | each child, by the device object the note's `cm.kept.pdo` record names, made once and destroyed once (by totals where the log has no address records), no `cm.kept.zero`; a failed attach shows as made without a final (a release that was neither inline nor queued) |
| `queued-route` | where a destruction was queued: `cm.kept.work` as many times as `cm.kept.queued`, and each work item's child destroyed once. Not read where every last release came at `PASSIVE_LEVEL` and every child was destroyed inline: the run then did not reach the queued route and says so |
| `alloc-failure-path` (`--verify`) | `cm.kept.allocfail` at least once (`IoAllocateWorkItem` returned NULL, the child was refused with `STATUS_INSUFFICIENT_RESOURCES`) and the guest went on to its end with no bugcheck. Not read where Driver Verifier failed no such call |
| `verifier-on` (`--verify`) | `verifier /query` after the cycles: the standard flags (`0x209BB`), a low resources simulation (`0x4` randomized or `0x40000` systematic) and `rdcucm.sys` among the verified drivers; the count of allocations failed deliberately is in the detail |
| `driver-running`, `no-bugcheck`, `system-log`, `final-tree` | `rdcucm` running at every snapshot; the guest reached `R END`; no BugCheck (1001) event; after the last pull the NVMe is gone from the tree and the controller is at problem 0 |
| `image-hash` | the SHA-256 the guest read of the installed `rdcucm.sys` is the package's |
| `log-read`, `driver-started`, `platform-facts`, `no-failure` | the log is there, `cm.start` came, `cm.plat.facts=00080202`, no `cm.failed` |

## Run

```
python -I -B tests/guests/cmkept/run_cmkept.py --package <folder> --tool <folder> --base <win81 x64 base> --qemu <qemu-system-x86_64.exe> --bios <pc-bios> --nvme-base <fat nvme qcow2> --work <new folder> --port <first of 12 free ports> [--cycles 6] [--verify [--fault-wait S]] [--force-queued] [--fail-alloc N]
```

`--package` holds `amd64\` (`rdcucm.sys`, `rdcucm.inf`, `rdcucm.cat`,
`rdcucmf.inf` as `rdcucmf.inx` put back under that name, `rdcucmf.cat`) and
`rdcutest.cer`: the qemu flavour of the build under test, signed with the
project's test key (`scripts/sign-test.ps1`). `--tool` holds
`amd64\RDCUDEV.EXE`. The emulator, the base and the enclosure's disk are the
user's own and are passed as arguments. The exit status is 0 for PASS, 2 for a
failed or unread row, 1 when the run did not end and 3 when an input was
missing.

`--force-queued` and `--fail-alloc N` set the qemu flavour's two switches
(`RdcUsbCmQemuForceQueuedRelease`, `RdcUsbCmQemuFailWorkItemAlloc`, design record
0229) under `Services\RdcUsb` before the install, so the queued route and the
work-item allocation refusal can be read; the package must be the qemu flavour
with the switches. With `--force-queued` the `queued-route` row needs every
release queued and at least one `cm.kept.queued` at `PASSIVE_LEVEL`; with
`--fail-alloc N` the `alloc-failure-path` row needs exactly N `cm.kept.allocfail`
records inside the plug cycles (none before the first plug), a child made after
the last one, no bugcheck and the guest at its end.

## Limits

- Under Driver Verifier the low resources simulations fail pool allocations
  and the calls Windows lists for them; whether `IoAllocateWorkItem` is one is
  read, not assumed: `alloc-failure-path` is not read where no
  `cm.kept.allocfail` came.
- The queued route needs a last release above `PASSIVE_LEVEL`; the model's
  timing decides whether any comes. A run with none is INCOMPLETE on that row,
  never a PASS.
- An emulator reading: the enclosure is usb4-emu's, not hardware.
