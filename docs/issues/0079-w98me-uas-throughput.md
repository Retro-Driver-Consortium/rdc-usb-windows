# 0079 - Windows 98 SE and ME, UAS throughput is about 80 MB/s

**State:** Open. Speed follow-up of the 0.1.3.0 UAS freeze fix ([0075](0075-w98me-uas-crystaldiskmark-freeze.md)); asked for 0.1.4.0 (maintainers: "Do note in the roadmap for next release to solve slow UAS on Win 98. Only got 90MB/s on Win 98"; roadmap task 5.9), then moved to the next release: 0.1.4.0 ships with it as a known limit (maintainers: "Ship with 5.9 as a known limit"). Real hardware (Windows 98 SE) and emulator.

## What was seen

With the freeze fix in place, a maintainer's real laptop under Windows 98 SE ran CrystalDiskMark on an SM2320 UAS drive (`090C:2320`) without a freeze (86,791 commands, 3.46 GB, no errors) at about 80 MB/s. Windows XP with the same drives and 0.1.2.0 reached 350 MB/s and more. xHCI98 3.6.0.0 on the same laptop and a UAS drive reached about 200 MB/s in ATTO.

The maintainers read about 90 MB/s on Windows 98 with 0.1.3.0.

## Cause

Read from the code and traces, not yet cured:

- One request is in flight at a time (queue depth 1) on Windows 98 SE and ME.
- Each request carries at most 63 KiB (64 KiB pieces).
- Each request costs about 0.8 ms in this driver's path against about 0.33 ms in xHCI98's (maintainers' reading of the traces).

Together these bound the speed near 80 MB/s. The 0.1.3.0 freeze fix kept this shape on purpose, so the speed work follows the fix and does not change its safety argument.

## xHCI98

xHCI98 runs the same drive at about 200 MB/s and more, and is the reference for the fix (maintainers: "To reference xhci98 as well as it can get 200+MB/s"). It hands one SCSI request at a time to its own mapping layer and has no storage side of its own on Windows 98, so the per-request cost differs.

## Workaround

None needed; the drive works. Bulk-Only mode (`RdcUsbForceBulkOnly` `1`) is not faster.

## Fix

Open, for the next release (maintainers: "Ship with 5.9 as a known limit"; roadmap task 5.9): larger requests where the device allows them, more than one request in flight, and a shorter per-request path. Each change needs a Windows 98 SE and ME reading and a CrystalDiskMark run with no freeze.

## Later readings and the next step

Release 0.1.8.0 reads about 147 MB/s on the same laptop and drive (CrystalDiskMark sequential, a single reading), against about 207 MB/s for xHCI98 3.6.0.0, both with one 63 KiB command in flight. The per-command profile and its ranking are in [design record 0268](../design/0268-uas-per-command-cost.md): the largest host-side cost this project controls is the UAS driver's watchdog timer, still set twice and cancelled once per command. The function drivers' record 0104 leaves the timer armed while idle and asks no wake for an action the turn is about to run; record 0268 adds a map pump for this project's own UAS client behind `RdcUsbXhciUasMapPump`, off by default. Both await a real-machine reading.
