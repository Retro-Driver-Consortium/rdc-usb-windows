# 0051 - Windows XP Setup stops on a stale USB floppy journal selection

**State:** open. A fix is prepared. Release 1 task 11.41 tracks the fix, and
11.41-R tracks the XP repeat-install reading.

## Seen

On Windows XP SP3 x86 in QEMU with a Red Hat QEMU xHCI controller,
the release-flavour installer was run again after the initial package
install. The remote settle-flap control (`wi-settle-r-xp-c`) kept the
QEMU USB keyboard connected. In `xp/serial-measured.log`, line 201 shows
`[settled after 3000 ms]`. Lines 223-225 show:

```text
rdcuflpn: journal reuse: invalid record Selection; registry status 0
rdcuflpn: journal begin: invalid record Selection; registry status 0
rdcuflpn: failed.
```

The measured run exited 2 (line 11) and displayed "No changes were made."
The local XP base (`wi-settle-r-xp-b`, `xp/serial-measured.log`, line 150)
also logged `rdcuflpn: journal plan: invalid record Selection; registry status 0`.
That leg stopped at the pending-install gate before reaching journal reuse
or begin.

## Diagnosis

In the control's `xp/serial-prime.log`, lines 254-264, the package
has no Tree, copies `rdcuflpn.inf` to `C:\RDCUSB\CLASS`, commits its
selection and writes the Add/Remove Programs location. That path
through Setup leaves `HKLM\Software\RdcUsb\InstallDir` unwritten.
The measured run reports an empty earlier install directory at line
192. `fn_record` requires that directory to validate the CLASS path,
so the prior copy cannot pass the usual ownership check in journal
reuse or begin. The first settle had already succeeded.

## Fix

Before opening a new function-driver transaction, Setup establishes
the recorded directory. If an earlier NT copy-only CLASS selection
has no directory record, Setup checks that the version 2 record names
this run's exact destination and that the existing INF, saved hash
and incoming INF agree. It records the directory, logs the recovery
and replaces the selection through the usual transaction. Unreadable
records and mismatched copies retain the ownership checks. Recovery
still stops Setup if an earlier Intent cannot be validated without
InstallDir. Staged or paired selections, including UAS, still
require a recorded directory.

[Design record 0002, section 9.7](../design/0002-installer-and-tree-adaptation.md#97-the-function-drivers-page-in-three-groups-and-the-external-drivers-offered-per-package-roadmap-tasks-119-and-1130-change-set-30)
specifies the transaction and the recovery rule. The tracked
[settle-flap rig](../../tests/guests/settle-flap/README.md) selects the
USB floppy for 11.41-R and reads the journal after both installs. The
prime installer comes from the earlier r1/pkg release-flavour xHCI
proof package named in the rig instructions.
