# 0086 - Windows 98 SE uninstall leaves the UAS bridge OEM INF

**State.** Fixed in this branch for 0.1.3.0.

## What was seen

On the Windows 98 SE emulator guest-gate leg `x98-98se-present`, Setup
uninstall left the SetupX OEM copy
`INF\OTHER\Retro Driver Consortiumrdcuasio.inf`.

## Cause

The uninstall sweep identifies RDC INFs by the provider and an owned
`AddService` or `NTMPDriver` entry. The UAS and Bulk-Only storage bridge
INFs identify their IOS drivers with `PortDriver` entries, so they
fell outside that check.

## What changed

The unhashed Windows 9x uninstall sweep also recognizes RDC INFs with
an HKR `PortDriver` entry for `RDCUASIO.PDR` or `RDCUMSIO.PDR`. Setup
can then remove the OEM INF and its companion `.PNF` through the existing
cleanup path. See [design record 0241](../design/0241-setup-uninstall-bridge-oem-infs.md).
