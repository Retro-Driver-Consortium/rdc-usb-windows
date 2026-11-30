# Large isochronous URBs on rdcuehci.sys

Design record 0016, section 16, and issue 0057.

## Host reading

A rebuilt run of `tests/run-host-tests.ps1 -Rebuild` on Windows NT
10.0.26300 passed all 141 host suite runs, with 211,872 checks and no
failures or skips. `test_ehciiso` accounted for 20,877 checks. The fixture
compiled the WDM submission, bounce cache, completion and cancellation
code against a simulated core pipe with the pinned core's size limits.
It sent the Brio's 128 x 3,060-byte IN request, 256 and 1,024
high-bandwidth IN packets, and a 1,024-packet request limited by packet
count alone. It checked packet order, offsets, bytes, statuses, short
and failed packets, and the first piece's frame for each URB. It
checked multi-piece OUT payloads and byte totals, retries after a busy
submit with and without outstanding pieces, and an allocation failure
and a submitted piece failure with accepted pieces still to return.
It exercised two URBs sharing the same pipe window, including the
pipe-wide effect of cancelling one IRP. It also exercised pipe abort
and device loss with an unsent tail. Each URB completed once, with
bytes already returned preserved through cancellation, failure or
device loss.

## Images

`scripts/build-ehci.ps1` built x86 release and QEMU with the Windows
2000 DDK and MSVC 6.0. The staged core sources matched
`d8c327fc8ff03b784dd09b33924b0e78a22187e4`. The EHCI INF check and both
flavour-specific import checks passed. Both images had zero compiler
or linker warning lines.

| Product | SHA-256 |
|---|---|
| `out/ehci/x86/release/rdcuehci.sys` | `e06400fc08bcee2c64a08f75d9142273477f2f7e9233d8f05e7d584ba526b799` |
| `out/ehci/x86/qemu/rdcuehci.sys` | `2200e992521805d4ed5fd07cf81f678baeccd90fef4dc0087ed6c2f5cc33df73` |

## Reading owed

Replay the physical Brio 100 at alternate 11 in the WDMHOST guest
with the fixed driver to observe periodic scheduling and capture.
