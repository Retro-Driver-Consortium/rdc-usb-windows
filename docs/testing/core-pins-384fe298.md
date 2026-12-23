# Windows core pins at 384fe298

Both Windows core pins select rdc-usb-core commit
`384fe29857b0481a8c11cacc806fd5dfe1df81b3` (rdc-usb-core
0.2.2.0), host contract 0.47.
The Own storage VxD uses the xHCI WDM pin.

## Core task 4.18 (record 0121)

The host settings table has 12 entries at version 6. The xHCI WDM
host supplies rows 10 and 11 from the registry. The machine-wide value
takes precedence over the controller's value. A found DWORD, or a
four-byte binary value (the form the Windows 95 INF writes), is passed
to the core as found whatever its value; an absent entry is absent and
one of another type or size is invalid, both meaning the default 1.

Both settings take 0 off, 1 (the default) on the listed uPD
controllers only (PCI 1912:0014 and 1912:0015), and 2 on every xHCI
controller. The core judges the value against the controller's PCI
vendor and device at each start; a found value above 2 takes the
default 1. The core emits the start note for each disabled rule.

EHCI WDM and the Own storage VxD supply both rows as absent with their
defaults. The xHCI INFs install 1 for each setting. On Windows 95 the
INF supplies the usual four-byte binary representation. Setup and USB
Tree offer off, the listed uPD controllers and every controller for both
settings. Setup carries the draft descriptions. The Windows 9x boot
driver uses the defaults.

## The release commit and the commit that was read

This commit is rdc-usb-core's release commit, tagged `v0.2.2.0`. The
build and the readings below were made at `4d0392e6`, the head of the
fix's branch. `git diff --stat 4d0392e6 384fe298` names two test scripts
and nothing else (`scripts/test-testcache.ps1`, `tests/test-checks.ps1`,
where they look for the kits), so `src/` and every driver source are the
same and those readings hold for this pin.

## A cancelled transfer whose callback nothing asked for

The core at this commit is `0d9d07bc` with one fix (core record 0117,
section 2.3; core testing record `cancel-callback-asked.md`). A request
the controller finished during its own cancel is ended in work context,
and a deferred run in the cancel's wait could spend that request's
interrupt without seeing it. No further run was asked for, so on a host
that runs one only after an interrupt or when asked, the callback never
came and the cancel waited for ever. The shared layer now asks for the
run after a cancel and after a pipe's close or reset, and the EHCI core
after its queue refresh. The fix is in `src/common` and `src/ehci`;
contract 0.47 and `src/xhci` are as they were.

## Other core changes since the preceding pin

The preceding pin on the release branch is `adb32626` (0.2.1.0, contract
0.45). Besides task 4.18, the move takes the deep isochronous queue of
the EHCI core, bounded by a page reserve, the xHCI core's clamp of its
own deep queue's allocation (a pipe opens with fewer descriptors instead
of being refused) and, in the UHCI core, one control chain sized for
each transfer, with a client's largest control data stage 4,096 bytes at
every packet size (core record 0055, section 11). The Windows hosts
leave the EHCI deep queue off: its setting is absent there and its
default is 0.

This branch pinned `1703a411` before. That commit already had task 4.18,
contract 0.47, the EHCI deep queue and the xHCI clamp; the last move, to
`0d9d07bc`, added the UHCI control chain alone and kept contract 0.47.

`rdcuehci.sys` and the Own storage VxD read the control limit from
`RDCU_DEV_INFO.MaxControl` and take it as it is: it was already 4,096
bytes on UHCI from a packet size of 16 bytes up, and rises from 2,048 to
4,096 at 8 bytes.

## Readings

The build, import, host and guest readings at this pin are those of
[the function-driver pin](function-driver-pin-db1a4ad4.md), made with the
core pinned here or with `4d0392e6`, which differs from it in two test
scripts.

### Throughput with the rules on every controller

Windows XP SP3 on QEMU's `qemu-xhci`, where the default 1 leaves both
rules off, was read with this package at the pin `37b7f49f`, whose xHCI
transfer code is the one pinned here. Sequential 100 MiB passes, medians
in MB/s, written/read:

| PacketAlign, DoorbellReadback | Runs | UAS unbuffered | UAS buffered | Bulk-Only unbuffered |
|---|---:|---:|---:|---:|
| 0, 0 | 3 | 42.51 / 61.33 | 14.99 / 143.16 | 18.79 / 22.25 |
| 2, 2 | 3 | 5.18 / 9.90 | 1.74 / 147.41 | 18.39 / 21.76 |
| 2, 0 | 1 | 4.92 / 9.23 | 1.73 / 135.76 | 14.09 / 16.08 |
| 0, 2 | 1 | 41.03 / 59.46 | 14.81 / 140.39 | 13.00 / 15.60 |

No pass had a data error. The 0, 2 run as a whole failed: its Bulk-Only
drive was still mapped 150 seconds after the unplug, the rig recorded a
refused connection, and its freeze and shutdown checks were not read. Its
row is the throughput of the passes it completed. The other runs passed.

The packet alignment rule alone brings the UAS loss, to about an eighth.
The rule puts unchained No-Op TRBs before a transfer descriptor that
would otherwise cross a Link TRB with a partial burst before it. QEMU
gives such a No-Op on a transfer ring to the device as an empty packet. A
register-level replay against QEMU shows a UAS status lost behind one
No-Op, with no completion in the next 12 seconds of virtual time, and
delivered without it. That Windows then waits for its command time-out,
and that these waits are the measured loss, is inferred; no time-out was
read in the guest. The maintainers' decision: the core and the default 1
stay as they are, and the emulator is corrected apart from this package.

No real controller was read. The reading owed on a uPD720201 with the
Wi-Fi adapter and the UAS drive (task 4.18-R of rdc-usb-core, task 13.22
here) should include UAS throughput with the default and with 0; a
uPD720202, the other listed controller, is worth the same reading where
one is at hand.
