# 0147. Delete each EHCI tree PDO once

All four QEMU guests pass for this branch: Windows XP, Windows 98 SE,
Windows 2000 SP4 and Windows NT 4.0.

## Defect

Two of two Windows XP eject-then-unplug emulator runs stopped with
STOP 0xA (0xC, 2, 0, nt!IopInsertRemoveDevice+0x33). The C6 package's
rdcuehci.sys had SHA-256
3960fac692630250773aae0f6ee4d3d17607741e635860352b1f6cc949354002.
The stack ran from PiProcessQueryRemoveAndEject through
IopDeleteLockedDeviceNodes and IRP_MN_REMOVE_DEVICE to RdcuEhciTreePdoPnp
(+0xc75c), DevPnp (+0xcc8a), NodeDelete (+0xc572) and IoDeleteDevice.
The device object already had DOE_DELETE_PENDING and its extension's
Func was NULL.

RDCUTR32 /eject sent the first REMOVE while the PDO was still listed.
The worker saw the stick leave and used that earlier REMOVE to delete the
PDO before BusRelations omitted it. Windows XP sent a second REMOVE
after that answer. The Func == NULL path deleted the PDO again. The hub
and composite REMOVE paths could also delete a departed PDO before PnP
learned that it was missing.

## Lifetime rule

The core mutex protects the tree's state. A successful BusRelations
answer marks the reported PDOs of that parent which it omits as Missing.
Parent FDO removal marks its children Missing and preserves deletion of
children never reported or already removed, subject to PnpBusy. An
orphan that PnP still owns waits for its own REMOVE.

The worker deletes a gone PDO that PnP never saw. Windows 2000 and
later send a final REMOVE after omission. On those systems a reported
PDO waits for a REMOVE received after it was marked Missing. A REMOVE
received before omission keeps the PDO even if the worker has seen it
go.

Windows 98 SE, ME, and Windows 95 and NT 3.1 to 4.0 under rdc-winwdm
use the later-answer rule. Once an answer has omitted the PDO, a later
BusRelations query from the same parent releases deletion by the worker.
Omission or REMOVE requests that later query from a parent still in the
tree. This gives trailing QUERY_DEVICE_RELATIONS
and QUERY_ID in a CONFIGMG removal pass time to finish. An orphan waits
for any later answer on this driver's tree and can remain until another
enumeration.

The NT host in rdc-winwdm leaves the node in WH_NODE_REMOVED after
WhNodeRemove (src/host/hbus.c:1552-1612). When enumeration omits the
node, removeAll drops the reference without a second REMOVE when
WhUnloadNeedsRemove finds no active or removing member (hbus.c:1243-1259
and hunload.h:128-136). WhIoInvalidateDeviceRelations schedules the
follow-up query on the host thread (hbus.c:1530-1547).

On REMOVE, RdcuPlatIsNt gates the existing RdcuCoexNtMajor probe
(src/wdm/rdcu_coexk.c). It uses the already imported RtlQueryRegistryValues
to read the OS-owned CurrentVersion. The SOFTWARE hive may be unavailable
when a boot driver starts (record 0025, section 5). Query on REMOVE
outside the core gate, cache a successful answer and retry an unreadable
version on a later REMOVE. A known NT major of 5 or greater selects the
final-REMOVE path. With no version, a PDO uses the later-answer path.
The first REMOVE fixes that PDO's policy for its removal sequence, so
an answer discovered later cannot strand a deferred PDO. The log records
the probe result. The platform answer used elsewhere keeps its meaning.
If NT 5+ sends the first REMOVE before the hive can answer, the later
relations query can release deletion before the final REMOVE arrives.
The Deleted mark makes that final REMOVE safe while PnP holds its
reference.

NodeDelete marks Deleted before unlinking or freeing anything. The PDO
extension remains readable while PnP holds an object reference. PnP
dispatch to a deleted PDO completes REMOVE and SURPRISE_REMOVAL with
success, and other requests with their incoming status. Power preserves
the incoming status and calls PoStartNextPowerIrp. Neither dispatch uses
the function or tree in that case. UsbdiPnp handles pipes and function
state. The tree alone decides whether to delete, even if Func is NULL.

The same-instance barriers hold new functions and hubs until the old
PDO is released. The worker wakes to retry after deletion. Device, hub
and composite PDOs share the rule, including the UHCI and OHCI paths
through this image. The tree's parent
selection, dormant handling, function rundown and controller protocol
stay as before. Device, hub and composite PnP queries use the bounded
core-gate entry. They return STATUS_IO_TIMEOUT if it cannot be acquired,
with success for CANCEL_STOP and CANCEL_REMOVE. STOP, SURPRISE and
REMOVE use the rundown entry.

xHCI98: handled by marking MissingReported when BusRelations omits a PDO
and deferring its deletion to a later answer on Windows 98 SE
(src/hcd_pdo.c:470-545). A repeated REMOVE sees DeletePending or Deleted
(src/hcd_pdo.c:3447-3460). xHCI98 also queues regular PDO deletion to a
later answer on Windows 2000. This tree deletes on the post-omission
REMOVE on Windows 2000 and later, following the WDM remove sequence. See
src/wdm/rdcu_hcd_pdo.c:517 and its delete path at line 704, and
[Removing a Device in a Bus Driver](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/removing-a-device-in-a-bus-driver).

## Other PDO owners

Line references identify the code surveyed before this change.

- EHCI root hub (src/wdm/ehci/rdcu_ehci_pnp.c:1326, 1411): kept through its own REMOVE until controller removal, with a Deleted guard for a later REMOVE. The never-started case of issue 0029 is at controller removal.
- xHCI root hub (src/wdm/rdcu_hcd_rh.c:177, 376): kept while owned by the controller, dropped at controller removal, with a Deleted guard and Windows 98 deferral for its orphan REMOVE.
- CM network PDO (src/wdm/cm/rdcu_cm_net.c:1971, 2045, 2264): a policy change or NHI surprise removal can turn off Report before a successful omitting answer sets Retired. A REMOVE in that interval can delete the PDO early. This known gap is handled on a separate branch, not in this change.
- xHCI98: same gap in the network PDO (src/cm/cm_net.c:2067, 2094). The interlocked once-only claim at line 1888 still protects parent and child teardown.
- Other CM devices (src/wdm/cm/rdcu_cm_filt.c:90, src/wdm/cm/rdcu_cm_nhi.c:277, src/wdm/cm/rdcu_cm_oscnt.c:1053, src/wdm/cm/rdcu_cm_reenum.c:1106, src/wdm/cm/rdcu_cm_qryos.c:581, src/wdm/cm/rdcu_cm_entry.c:427): filters, the NHI FDO and private service objects create no BusRelations children.
- Network miniports (src/wdm/net/ndis5/rdcu_n5_main.c:1030, src/wdm/net/ndis6/rdcu_n6_main.c:437): NDIS owns the miniports' device stacks. CM supplies their PDO.
- USBD (src/wdm/usbd/rdcu_usbd_drv.c:38): library initialization creates no device objects.
- Storage notification (src/wdm/rdcu_hcd_ustor.c:750): private notification device outside the PnP tree.
- DMA ledger (src/wdm/rdcu_hcd_dma.c:289): private named owner device outside the PnP tree.
- Other creators (src/wdm/rdcu_hcd_entry.c:232, src/wdm/rdcu_hcd_hubfdo.c:134, src/wdm/pfw/rdcu_pfw_nt.c:376, src/wdm/hlpr/rdcu_hlpr_entry.c:316): host FDOs, the pre-boot filter and the helper's private device create no PDOs of their own.

## Verification

Host sequences cover eject before unplug, REMOVE after unplug but before
omission, plain unplug, never-reported PDOs, late REMOVE after deletion,
Windows 98 SE and ME with and without a second REMOVE, the NT 4.0
rdc-winwdm sequence without a second REMOVE, all three tree PDO kinds,
direct repeated deletion, bounded query entry, parent removal and
PnpBusy. An initially unreadable version is also covered. The first
PDO finishes by deferral and a later PDO uses the native NT 5+ rule
after a successful read. Both driver flavours passed the import check.

QEMU readings covered Windows XP `xp-ehci-dump` eject/unplug and
Driver Verifier, safe removal on Windows 98 SE with a bound function
driver, and removal and replug on Windows 2000 SP4 and NT 4.0. On the
later-answer path, trailing PnP IRPs finish before the follow-up
BusRelations query releases the PDO for deletion. The old devnode leaves
and the same stick can enumerate again. Package and driver hashes are
in the [test record](../testing/rdcuehci-pdo-removal.md).

On Windows ME, a configuration manager that never sends a first REMOVE
can still hold the same-instance barrier after omission.

The earlier NT 4.0 readings are retained as history.
The single NT 4.0 QEMU reading `ehcirm-nt4-r2` on rdc-winwdm release 1
counts as a pass for the rdcuehci fix (maintainers). There was no
bugcheck, the old PDO (node 8) was removed once, and the new PDO
(node 9) was created and started after replug. The rig exited 1 with
verdict FAIL because the older hosted storage driver from
rdc-usb-function-drivers commit `559f79a6` failed criterion 2. After
replug the disk rescan returned `c000000e`, `Harddisk1 has no recognized
partition` appeared in the log, and no drive letter appeared. That
rdcumsc build predates the placeholder and partition refresh changes
already in rdc-usb-function-drivers 0.1.2.0
(`de43dd55a19ea4b39a8cbdd49ade17fcf60ffa9e`). No code change was needed.
`ehcirm-nt4-r3` was inconclusive because of a rig parser fault.

The NT 4.0 reading of record is `ehcirm-nt4-r4`, a single QEMU reading
with the released rdc-winwdm release 1 host and tools (`WDMHOST.SYS`
and `HOSTCTL.EXE`) and `rdcumsc.sys` built from rdc-usb-function-drivers
0.1.2.0. It verified the first-plug baseline and passed all criteria
across three cycles (rig verdict `pass`, exit 0) without a bugcheck.
After each replug, the drive letter returned, hashed read-back passed,
and `HOSTCTL` listed exactly one stick.

The single Windows 2000 SP4 QEMU reading `ehcirm-w2k-r6` reported
`PASSED` and exited 0. All three cycles passed Safely Remove via
`CM_Request_Device_Eject` with `CR 0`, unplug, replug and read-back
`PASS`. The session reported `OK` and the guest powered off cleanly.
Attempts `ehcirm-w2k-r1` through `ehcirm-w2k-r5` yielded no driver result
because of rig faults involving startup dialogs, shutdown handling and
an eject handle veto from the rig's own tool. The test record identifies
the clean base image and gives the package and rig hashes.

## Open items

This release leaves these items open (maintainers).

- MED3. On NT 5 and later, a PDO kept after REMOVE is reaped only by `DropChildren` if the device later disappears.
- MED4. A timeout at the bounded gate can fail a hub or composite start when a PnP query returns `STATUS_IO_TIMEOUT`.
- MED6. The host fixture assumes the same nonzero success convention for `RdcuCoexNtMajor` as the caller, leaving the contract unchecked by that test.
- MED7. The CM revert removed its host tests. The CM fix lives on its own branch.
- LOW8. `DropChildren` passes `FALSE` for `FinalRemove`. The parent deletion rule ignores that argument.
- LOW13. The comment on the native NT 5 and later final REMOVE needs clearer wording about when omission occurs.

MED5 is closed by the `NtMajor = 4` deferral matrix added to
`tests/host/test_ehci_callers.h` in `84d98a37e`.
