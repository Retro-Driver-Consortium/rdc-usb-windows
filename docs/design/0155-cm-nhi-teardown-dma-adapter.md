# 0155 - CM NHI teardown and DMA adapter ownership

Status: Agreed (maintainers).
Issue: [0070](../issues/0070-cm-nhi-removal-keeps-dma-adapter.md).

## Change

Each successful IoGetDmaAdapter owns one PutDmaAdapter. Shutdown first
closes DMA admission and drains the IRQ, DPC and network work. Before
final REMOVE, it keeps any allocation that DMA may still reach. Free every common allocation
with its original adapter, length, physical address, virtual address and
cache flag before putting the adapter. A partial allocation unwinds in the
same order. Release clears ownership so another stop has nothing to put.
The network PDO lifetime and reporting rules remain those of record 0148.

An orderly ICM and network ring stop already carries the stop evidence.
Surprise removal revokes ordinary NHI access. A physically isolated
requester cannot initiate new DMA. IRP_MN_SURPRISE_REMOVAL also covers
an unavailable function that is still attached. Neither the IRP nor
IRP_MN_REMOVE_DEVICE completion proves isolation or transaction drain.
CmCfgRead32 returns all ones on failure or gate refusal as well as when
the bus returns that value. Even a successful configuration read with an
all-ones payload can show loss of a configuration response, which cannot
by itself distinguish a disconnected link from a function that stopped
answering or establish completion of posted writes.

PCI Express Base Specification 4.0, sections 6.4 and 7.5.1.1.3,
describes clearing Bus Master Enable to block new memory and I/O
requests. Section 7.5.3.5 describes Transactions Pending for non-posted
requests. Section 6.4 describes synchronizing posted requests separately.
A device response can be ordered ahead of relaxed-order writes.
The platform also has to account for writes the host bridge has
accepted but has not delivered to memory.
xHCI98 has the same CM gap at src/cm/cm_pool.c:215-235. Its orderly
CM close releases the ring-0 common buffer and then puts the adapter.
Its failed ring allocation unwinds in the same order when a returned
allocation is unusable (src/cm/cm_pool.c:128-139). The host driver's
HcdDmaClose closes its event rings and frees scratch and common memory
before Put when no block is pinned (src/hcd_dma.c:381-405). Its pinned
case leaves the adapter outstanding. Its xhciTryClearBusMaster
(src/xhci_init.c:2545-2617) uses BME readback after a failed halt and
distinguishes failed configuration access from a clear bit in staging
mode.

See Microsoft's [PutDmaAdapter](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-pput_dma_adapter),
[FreeCommonBuffer](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-pfree_common_buffer),
[DMA Verifier bug check](https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/bug-check-0xe6--driver-verifier-dma-violation),
[surprise removal](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/handling-an-irp-mn-surprise-removal-request),
and [PCI configuration access](https://learn.microsoft.com/en-us/windows-hardware/drivers/pci/accessing-pci-device-configuration-space).

## Ownership while the NHI extension is live

Use the existing ring allocation fields and network allocation arrays to
hold the original tuples. Keep the adapter in the NHI extension while
either allocation set is still at risk. Network stop marks retained
memory unavailable for reuse. The close decision frees each safe set,
then puts the adapter only when both sets have been released. START
fails while an earlier stop still owns an adapter, before the start can
reset ring state or overwrite an allocation length.

The NHI worker closes DMA after interrupt and network rundown. The
retention window ends at final REMOVE. The NHI owns every remaining
allocation until that dispatch releases it, before forwarding REMOVE
to the lower stack and deleting the extension.

## Decision

At final REMOVE, after joining the worker and draining power and network
PDO calls, reclaim any retained DMA (maintainers). An orderly STOP that
verifies the controller ring stop (ICM or software USB4) and the network
ring stop through the responding device's acknowledgement has proof that
its DMA engines stopped. Freeing the buffers and putting the adapter at
that STOP preserves the earlier behavior (src/wdm/cm/rdcu_cm_nhi.c:4504-4514
and src/wdm/cm/rdcu_cm_pool.c:248-266). After that verified STOP released
the adapter, final REMOVE finds Dma already NULL and skips retirement.
Of these two STOP paths, only the surprise-removal keep path changes.
A surprise-removal STOP without proof retains the affected buffers and
the adapter pointer for final REMOVE to reclaim.

For this teardown, BME clear and read-back provide proof only during the
final-REMOVE reclaim of retained DMA. Before freeing a retained buffer,
try the existing CmCfgBusMasterRetire sequence on the original PDO. It
reads the vendor/device identity DW and requires it to match the healthy
start's identity. It reads the
Command word from the Command/Status DW. If BME is set, it writes only
the two-byte PCI Command word at offset 0x04 with bit 2 cleared,
preserving the other bits, and reads the word back. A clear readback
confirms Bus Master Enable is clear on a responding device. After revocation, the
driver's retirement exception permits only these reads and the existing
two-byte Command write at offset 0x04. It permits them during final
REMOVE, after rundown and before forwarding, through the existing
configuration IRP route at PASSIVE_LEVEL. On Windows XP and later,
Microsoft reserves writes to the PCI header to the system. The bus or
platform may refuse the write. If it does, the free proceeds with the
unconfirmed isolation risk described below.

If the identity read returns all ones, the identity differs, or access
is refused, proceed without attempting a write to an unconfirmed
function. If identity or Command access fails, the identity differs, or
BME still reads set, reclaim the buffers and emit the unconfirmed BME
isolation note. The note covers both a refused read and an absent device.
Free every retained allocation through its original adapter, then Put
exactly once. A direct REMOVE runs stop work for a live worker before
terminal close. That stop frees safe network memory and marks any
network memory DMA may still reach as retained for terminal close.
The worker and final REMOVE call FreeCommonBuffer at its required
PASSIVE_LEVEL, with no caller-held lock.

A physically removed function cannot issue new DMA. A wedged but
attached function that keeps writing after the free could corrupt freed
memory. That risk is theoretical for the USB4 emulator power-cut
stimulus, which is the NHI surprise removal. A verified BME clear
bounds the risk on a responding device by blocking new requests, while
writes already issued may still be in flight.

Every NHI's final REMOVE clears its DMA ownership before forwarding
REMOVE and deleting the device object. NT calls cmUnload after the
last device object has been removed. See
[Unload routine environment](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/unload-routine-environment).

## Verification

Count Get, Allocate, Free and Put calls in a host fixture at both widths.
Exercise orderly stop, partial allocation, and retained ring and network
buffers. Drive the NHI START and REMOVE dispatch with a retained adapter.
Check the matching, absent, mismatched and unknown identity cases,
configuration read and write failures, a gate refusal and BME readback
that stays set. Exercise REMOVE after a STOP that retained DMA and
after a STOP that returned the adapter while the PDO still responds.
Exercise direct REMOVE with network memory active at entry. Check the
stop's retention counter and note, and require one terminal emit per BME
note. Check each allocation tuple and require the identity read attempt
before the first retained Free. Require an identity match before any
Command access, a Command write when BME is set, and a readback after
a successful write. Require the power and network PDO drains before
terminal Free and Put, including when the identity attempt sends no IRP.
Require each Free before Put. Check repeated terminal close and removal
of the last NHI before unload. Compare against the pre-decision
implementation and introduce faults in retention, isolation and release.

Build the x86 and amd64 release and x86 QEMU CM targets and check
their imports. Both XP Verifier candidate readings,
`ehcicm-netpdo-xpv-r8` (box3, TCG) and `ehcicm-netpdo-xpv-r9` (box 2,
WHPX), cover NHI removal and re-add.
See the [DMA teardown guest readings](../testing/cm-dma-teardown-guest.md).
A matched base reading is owed. Keep the completed kernel dump if
Windows stops.
