# tests/guests/linkstate

Test scaffolding, not part of anything this repository ships: a test-only receiver of the connection manager's link-state channel (design record 0028, section 9). What was read with it is in [`docs/testing/link-state-channel.md`](../../../docs/testing/link-state-channel.md). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done").

## Files

| File | What it does |
|---|---|
| `driver/lsrx.c` | The test driver `lsrx.sys`, a legacy kernel driver, one x86 image for Windows 2000 and XP. In a thread of its own it opens `\Callback\Stor98LinkState` without creating it, once a second until it is there, asks it for the table (`STOR98LS_QUERY`), and, while the table's signature, version and count are the header's, reads the eight entries every 100 ms by the header's sequence-lock rule. It binds to an entry's generation when it first reads it `UP`, and again at a newer generation read `UP` after the entry was read not `UP`; it writes `AckGeneration`, by an interlocked exchange (R6d), for a `DOWN_QUIESCED` of the bound generation alone. It never unloads |
| `build-lsrx.cmd` | Builds it with MSVC 6.0 and the Windows 2000 DDK's headers, `ntoskrnl.lib` and `hal.lib`, against `src/wdm/cm/rdcu_linkstate.h` |

## What it writes

To port 0xE9 (QEMU's `isa-debugcon`), one line each, `LSRX`, a count of its 100 ms polls in hex, and: `start`; `no-object`, when the callback object did not open, or `no-table`, when it opened and its callback gave no table (at its first look, then once a minute); `table`, with the table's signature, version, count and cookie; `entry` and its index, with `bus`, `slot`, `gen`, `flags` and `ack` as read, whenever one of them changed; `bind`, with the index and the generation bound; `ack`, with the index and the generation acknowledged.

## Running it

```
tests\guests\linkstate\build-lsrx.cmd <MSVC 6.0 folder> <Windows 2000 DDK folder> <output folder>
```

In the guest: `lsrx.sys` copied to `%SystemRoot%\system32\drivers`, and `sc create lsrx type= kernel start= auto binPath= system32\drivers\lsrx.sys`; it runs from the next start. The connection manager is installed on the Thunderbolt or USB4 controller and its filter on the tunnel bridges, and `RdcUsbCmLinkState` set in the controller's driver key, or in the machine-wide key the image reads (`CM_MACHINE_KEY` in `src/wdm/cm/rdcu_cm_reg.c`), before a restart. The guest images, the emulator and the work folder are the user's own and are never named here.
