# 0070 - CM NHI surprise removal leaves a DMA adapter reference outstanding

**State:** Fixed on branch wt/ehcidma. Both XP Verifier guest readings,
`ehcicm-netpdo-xpv-r8` (box3, TCG) and `ehcicm-netpdo-xpv-r9` (box 2,
WHPX), passed the NHI surprise removal check. The rig marked liveness
and stall recovery FAIL in r8 and PASS in r9.
See the [DMA teardown guest readings](../testing/cm-dma-teardown-guest.md).

One Windows XP SP3 x86 emulator reading with Driver Verifier recorded
the failure below. A matched run on the 0.1.2.0 base is owed.
[Design record 0155](../design/0155-cm-nhi-teardown-dma-adapter.md)
records the final REMOVE ownership rule and residual DMA risk.

In `ehcicm-netpdo-xpv-r5`, with Driver Verifier `/standard` active on
`rdcucm.sys`, the first network child cycle passed before the Alpine
Ridge NHI surprise removal. The queue log records `force-power=False`
at line 197 and a STOP screen 12 s later. The kept screen
`runs/xpv-r5/active-1349.png` shows STOP 0xE6 (0x11, 0, 0, 0).
Parameter 0x11 means outstanding DMA adapter references. The dump
was interrupted, so the exact Verifier check site and stack are
unknown. [Microsoft's bug-check table](https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/bug-check-0xe6--driver-verifier-dma-violation).

The kept trace `runs/xpv-r5/debugcon-b.log:1285-1299` records
`cm.buffer-kept=00000001` and `cm.stop=00000017`, with the unverified
network stop and kept network memory counters both zero. The trace
identifies the ring-0 keep path. The outstanding adapter reference
is consistent with the STOP. The associated driver and package
hashes are in the [guest reading](../testing/cm-network-pdo-guest.md).

In the observed build, surprise removal revoked device access, hid
the child and called the NHI stop. The stop skipped ring stop and
mailbox unbind with access closed. The ring-0 keep branch in
`CmDmaClose` cleared the buffer and adapter pointers and returned
before `FreeCommonBuffer` and `PutDmaAdapter`.

Final REMOVE now attempts to clear and read back PCI Bus Master Enable
on the expected function after rundown. It then frees all retained
common buffers through the original adapter and puts that adapter once,
including when the function is gone or BME isolation is unconfirmed.

Before the ownership change, the NHI and pool files were byte-identical
on the then-current 0.1.2.0 base
(`bc5d50d081dd28f417eaa295a6441168819c94f1`), the staged candidate (`90c93edb9`),
and the branch at `503db7ef7`. The defect predates
[design record 0148's PDO lifetime change](../design/0148-cm-network-pdo-lifetime.md).
xHCI98 has the same gap at `src/cm/cm_pool.c:215-235`
(`044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`).

A matched base leg with the same XP Verifier settings and USB4
emulator power cut is owed to confirm reproduction on that base.
