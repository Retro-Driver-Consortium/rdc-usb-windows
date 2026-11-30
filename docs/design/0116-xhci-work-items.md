# 0116. xHCI WDM work items and compiler warnings

**Status: Agreed** under the maintainers' blanket decision and instruction
to close the remaining xHCI findings.

The release 1 decision is to fix the xHCI WDM warnings before the cut.
The x86 interlocked arguments take explicit casts for the Windows 2000
kit's prototypes. The fields stay volatile and the operations and their
ordering stay the same. Compare the generated x86 instructions and
relocations with a build of the same sources before the casts.

The amd64 image uses I/O work items so queued callbacks retain their
device object. The x86 image shares one import table across Windows
98 SE, Me, 2000 and XP. Windows 98 SE's NTKERN has none of the three
I/O work-item routines (docs/gap-analysis/wdm9x.csv). The x86 image keeps
its embedded executive items. Windows Me and Windows 2000 provide the
three APIs. The amd64 import list records the new imports.

- Controller and hub FDOs reserve items at AddDevice and give them back
  after the remove wait, or on AddDevice failure. Each pending power
  IRP keeps its remove count through the last driver access. The
  controller reserves distinct system and D0 items. PnP stop keeps
  the items for restart. The existing power gate serializes hardware
  transitions with the controller's stop.
- The transfer reserves an item at its first bounce, before it can
  allocate a DMA block. A failed work-item allocation takes the existing
  NO_MEMORY end. The same item serves later pieces and deferred disposal.
  Only a dequeued item is reused. The transfer's last owner gives it
  back. The DMA drain waits through both bounce callbacks' last controller
  access. If the transfer is kept by the core or has a quarantined map,
  release gives back the idle item while leaving the DMA storage pinned.
- A WAIT_WAKE reserves its own item before publishing the cancel
  routine. Allocation failure completes the request with
  STATUS_INSUFFICIENT_RESOURCES. The sole completion owner gives the
  item back before completing the IRP. PowerPending covers the worker
  from WAIT_WAKE admission through completion, and is drained by REMOVE
  and before a stopped PDO reopens.

The worker queue dequeues an item before invoking its callback, so a
dequeued item may be freed or queued again. Each reused item has one
producer at a time. See Microsoft Learn, System Worker Threads.
The XP and Server 2003 x64 paths use Microsoft Learn's
<= DISPATCH_LEVEL limit for IoAllocateWorkItem, IoQueueWorkItem and
IoFreeWorkItem. WDK 7.1's inc/ddk/wdm.h sets that limit for allocate
and queue and leaves free unannotated.

Build release and QEMU on x86 and amd64, inspect the import tables
and run the affected host tests. The xHCI build accepts zero compiler
warnings in its DDK build log, with positive and negative log fixtures.
The release lane reads the deferred power and transfer paths in guests.

## Teardown and build output

A kept transfer whose idle item has been returned at release has no
deferred disposal path. If it unexpectedly ends with a bounce block
and no item, skip bounce disposal and leave the block pinned. The amd64
QEMU flavour reports the missing item through the driver's trace before
IRP completion or parking. Completion or parking proceeds in every
flavour. The driver source had no `#line` name, so /FC, used by both
amd64 flavours, expanded `__FILE__` to the full staged path. The previous
assert passed that path to `RtlAssert`, embedding it in the checked
image. Run the build-path check on all four images, including the
checked amd64 image.
The DMA register charges each leftover block to the boot's kept
ledger. When it leaves any common buffer allocated, keep its DMA
adapter for the boot as well. Returning the adapter with a common
buffer outstanding violates the DMA contract. The kept ledger keeps
the driver image resident until reboot. Each adapter retained because
of a leftover block has at least one charge against the 64 MiB boot
ledger cap. Release the separate event ring as usual when the core
has proved the halt.

Mark each xHCI output directory before cleaning its previous image
and symbols. Retry each deletion briefly and try both even when one
fails. Report the path if a deletion fails and continue with the
other flavours. If writing the marker fails, still attempt both stale
output deletions, invalidate the old INF and skip the flavour. If
permissions or locks prevent marking and leave the old INF and image in
place, the build reports the failures and direct packaging cannot
distinguish that output from a good build.
Keep the marker until the image, any new symbols and the INF have been
published. If clearing it fails, report the failure and continue with
the other flavours. Release and guest packaging refuse a marked flavour.

Exercise transfer end after kept-item cleanup at both IRQLs in the
amd64 host builds with tracing enabled and compiled out. Check that
the enabled trace is emitted. In both builds, check that no work is
queued and the DMA block stays pinned. Check the normal inline free at
PASSIVE_LEVEL and adapter close with and without a retained block.
Exercise both stale-output locks, retry success, marker write and
removal failures, and the packaging guards for both architectures.
