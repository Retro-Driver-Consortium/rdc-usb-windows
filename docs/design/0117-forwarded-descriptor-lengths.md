# 0117. Forwarded descriptor request lengths

**Status: Agreed.** Maintainers: "Fix rows 6 and 7 now".

The maintainers decided to cap retired live door hub reads at four
per controller, including the xHCI client EP0 path. At the cap, a
new live read returns STATUS_DEVICE_NOT_READY with zero information
before allocating or submitting a transfer. Admission resumes when
a callback and reap free an entry, or after controller release.
The maintainers decided to reap a cancelled live door read after its
completion callback when the core has retired hardware access. The
worker frees the record and returns the slot to the cap. Software
retirement after an unproven xHCI halt follows the allocator keep
rule below.
Cached replies and function-backed reads on the shared driver are
outside this limit.

## UHCI, OHCI and EHCI

The Windows diagnostic door accepts a live GET_DESCRIPTOR up to the
smaller of 65,472 bytes and the device's RDCU_DEV_INFO.MaxControl.
The first bound is the client admission ceiling in WINUSB 1.4
(src/usbdi.c, Control, lines 715-722, source identified in
src/wdm/ehci/ARRIVAL.tsv). The latter is the client EP0 contract in
rdc-usb-core's src/include/rdcuhost.h (RdcuDevPipe0). Over-limit
requests return STATUS_INVALID_PARAMETER with zero information before
allocation or submission. Cached replies keep their existing rules.

OHCI sequences data TDs spanning up to two pages each (OHCI 1.0a,
sections 4.3.1.3.1 and 6.4.4.2). EHCI uses up to four data qTDs spanning
up to five pages each (EHCI 1.0, sections 3.5.3, 3.5.4 and 4.10.6).
Both can serve the full door ceiling. UHCI's client data stage has
up to 256 packet TDs and is also bounded by the core's 4,096-byte
MaxTransfer. At an EP0 maximum packet of eight bytes the effective
ceiling is 2,048 bytes. See rdc-usb-core src/common/rdcudev.c
(MaxControl), src/uhci/hcuhci.c, src/ohci/hcohci.c and
src/ehci/hcehci.c. The core's release 2 task 3.35-2 holds the
UHCI client limitation. Enumeration's own DMA and batching are
independent of this door.

A function-backed read retains its own request-sized nonpaged bounce
and uses usbdi.c's existing EP0 queue and its below-4-GB DMA pool.
For a hub with no function PDO, the worker sends the request on
RdcuDevPipe0 through RdcuXferSubmit, using a request-sized, page-aligned
DMA bounce from the host's below-4-GB allocator at PASSIVE_LEVEL. The
worker waits on completion with the existing five-second transfer
deadline. A timed-out or abandoned wait requests cancellation of that
transfer alone.

The maintainers decided to free the controller's live hub-read slot
at cancellation and retain the cancelled transfer and DMA until they
can be freed safely.

The decision referred to the former live slot. The shared core mutex
now serializes live reads. The worker moves the read to a retired
list when it abandons the wait in the same core-mutex entry. The
cap counts retired reads. Below the cap, the next door
read can enter the core even if a retired read still awaits its
callback. The core may still serialize transfers on the same pipe.
The callback signals only its own transfer record. The hub FDO's
internal fixed-size class descriptor probe still uses the synchronous
core scratch.

A wait cancelled because the controller is gone answers
STATUS_DEVICE_NOT_CONNECTED, as for a device that leaves the row
(record 0020, section 6.5). A busy or refused submit uses that status
when the controller's cancel word says gone. Other failures keep
their existing answers. A signalled cancellation also maps to
STATUS_DEVICE_NOT_CONNECTED if the cancel word says gone at the
status check. A stable cancellation word takes precedence over a
signalled event in the wait. The status check also covers a change
to the word after the wait, and the DMA hold is defensive for a
client EP0 cancellation reported through completion.

The callback ends the core's ownership of the transfer record.
At the Windows dev EHCI core pin
e32eb6fbbdb99f6bb0187508e87807d492afb5c5, QhUnlink proves removal
from the asynchronous schedule via AsyncWaitAdvance. The latter
accepts a stopped schedule, a halt or an async advance acknowledgement
(src/ehci/hcehci.c lines 455-509 and 537-588). EhciCancel idles
the QH after proven unlink. On failure, QhKeep sets aside the QH
and holds transfers that name client pages (lines 814-875 and
2696-2725). The door uses contiguous DMA because Check rejects page
lists for control transfers (src/common/rdcudev.c lines 1009-1021).
HwPart ends these marked requests with USB_ERR_ABORTED after the
core's cancel returns, and DlDone calls back with the mapped status
(src/common/rdcudev.c lines 618-656 and 875-925,
src/common/rdcuctl.c lines 976-981). Both unlink outcomes can
therefore produce RDCU_E_CANCELLED, including when the controller
still has access to the buffer.

QhKeep leaves the controller's DmaKept flag alone. EhciRelease
requires proof of halt before it frees the kept QHs, and sets DmaKept
on removal or an unproven halt (src/ehci/hcehci.c lines 2779-2813).
UsbCtlTell reports that flag to the host through RdcuSvcDmaKeep
(src/common/rdcuctl.c lines 480-497). The door receives the same
callback status in the proven and unproven unlink cases and has no
per-read unlink result. A clear DmaKept flag at callback time gives
no proof. The door therefore retains both cases until release.

For these contiguous reads, UhciCancel terminates the queue-head
element and waits two milliseconds before clearing the active TDs.
OhciCancel sets ED_SKIP and waits two milliseconds before taking
the TDs back. Their unlink routines also wait for retirement
(src/uhci/hcuhci.c, QhUnlink, and src/ohci/hcohci.c, EdUnlink).
The core treats the transfer as quiescent before delivering the
callback, so their cancelled DMA can be reaped after it.

The PASSIVE_LEVEL worker reaps completed retired reads under the core
mutex, including when the door is closed. Cancelled EHCI DMA stays on
the retired list until HcRelease even after a callback. HcRelease
drains the list after RdcuCtlRelease, which ends the start's callbacks.
It frees DMA only through the allocator that honors the halt result.
The shared door's contiguous transfers leave Pages NULL, so the
core's page-list retention paths cannot report RDCU_E_KEPT for
them. The release guard honors that status defensively. The host
fixture injects it with allocator keep disabled to check that the
door itself retains both the record and DMA.

## xHCI

The maintainers decided to send live xHCI door GET_DESCRIPTOR requests
on the core's client EP0 through RdcuDevPipe0 and RdcuXferSubmit,
up to 65,535 bytes (XHCI_ADAPT_MAX_CONTROL in src/xhci/xhci_adapt.h).
The device and configuration 0 still use the cached routes. The
request's wLength is 16 bits. The door checks input and output buffer
room, and refuses a data stage outside the client limit before
allocation or submission. The 64 KiB configuration DMA window in
rdc-usb-core record 0089 belongs to enumeration and identity reads.

The worker uses a request-sized, page-aligned, below-4-GB common
buffer and allows short replies. The contiguous DevAddr path splits
the buffer into page fragments (rdc-usb-core src/xhci/xhci_xferio.c,
hcdIoDirectMap). The control TD builder respects the 64 KiB boundary
for each data TRB (src/xhci/xhci_xfer.c, xHCI specification section
6.4.1). The allocator uses a 2 GiB boundary, the largest power of two
representable by RDCU_SIZE on x86. It requests exactly wLength bytes
first and retries with twice that size only if the block straddles
2 GiB. There can be at most four allocated reads per controller
because admission requires fewer than four retired reads before the
live read allocates. Their maximum requested common-buffer total is
262,140 bytes, or 524,280 bytes if every allocation needed the retry,
before allocator page rounding.

The worker serves at most one queued read per pass. While there is
room below the retired-read cap, the worker skips requests on an
otherwise serviceable device whose EP0 owes Reset Endpoint, Set TR
Dequeue or cancel/drain work. These requests retain their queue order
and cancel routines. A later request for another device can proceed
in the same pass. The next pass runs core recovery before taking
another read. Refusal and cleanup take requests even if EP0 owes
recovery.
Record 0140 gives a queued read 500 ms to be claimed for service.
An expired queued read returns STATUS_DEVICE_BUSY. A read claimed
in time has a separate transfer wait of up to five seconds. The queue check
observes recovery pending when the worker takes the IRP. Recovery that
becomes pending after the take can still delay an admitted read until
its timeout. DoorForwarded counts accepted core submissions.
DoorForwardFailed counts unsuccessful results among those submissions.
A timeout or abandoned wait requests cancellation of that transfer alone
and retires the read immediately. A timeout or stopping cancel returns
STATUS_CANCELLED, and removal returns STATUS_DEVICE_NOT_CONNECTED.
The callback has no IRP reference and signals only its own event.
The controller lock synchronizes completion and the worker's
retirement checks.

Allocation, copying and free are in PASSIVE_LEVEL work. The worker
holds the xHCI power gate, which serializes core work. At the Windows
dev xHCI core pin d8c327fc8ff03b784dd09b33924b0e78a22187e4,
hcdCfgQuiesce stops the endpoint or leaves retirement to recovery
if quiescence fails. hcdCfgCancelPipe returns without retiring
cancelled TDs when quiescence fails. On success it removes the
cancelled TDs before reporting completion (src/xhci/xhci_cfgctl.c
lines 4150-4244, 5043-5049 and 5080-5116).

After an unproven halt, XhciCtlHoldLocked software-retires a contiguous
DevAddr transfer through HcdIoRetireLocked, so RDCU_E_CANCELLED can
arrive while hardware can still reach the buffer (src/xhci/xhci_ctl.c
lines 623-629 and 801-811, src/xhci/xhci_enumctl.c lines 8260-8278 and
src/xhci/xhci_xferio.c lines 738-764 and 2682-2691). The worker can
free the record and recover the slot only because HcdSvcDmaNotStopped
calls RdcuSvcDmaKeep before software retirement
(src/xhci/xhci_staging.c lines 1804-1807). RdcuSvcDmaFree then leaves
the block pinned through HcdDmaBlockFree (src/wdm/rdcu_hcd_csvc.c
lines 470-504).

The worker reaps retired reads once the callback has signalled and
released the controller lock, including on passes that refuse door
requests. A signalled wait frees its read directly after
synchronizing with that lock.
A read awaiting its callback still occupies its slot. Stop joins
the worker before release. After RdcuCtlRelease the door drains
the remaining retired reads before the host closes its DMA adapter.
The allocator honors the core's DMA keep, and a transfer explicitly
kept by the core retains both its record and DMA.

## Verification

Host suites exercise exact-limit requests, one byte over, successful
short replies with the actual length in Information, and 8 KiB and
65,472-byte OHCI/EHCI reads. Exercise the UHCI packet limit and a
timed-out hub request's DMA lifetime. Complete a new door read while
the cancelled transfer is pending, and run the late callback during
another live read to verify isolation. Exercise the worker reap and
release cleanup, including EHCI callbacks after proven and unproven
unlink and the synthetic kept-transfer status. An EHCI callback
alone keeps the slot in either case. Release frees its record and
frees its DMA only when the allocator has no keep. Deliver signalled
cancellation with both clear and gone cancel words on EHCI, OHCI
and xHCI. On EHCI and xHCI, time out four reads and refuse a fifth
without submission while all four callbacks are pending. On xHCI
also deliver all four cancellation callbacks and reap their records
and DMA, then admit a fifth read without release. Exercise reaping an older
completed read behind held records, then release and verify the
list is empty. Keeping completed xHCI cancellations, reaping
before callback or reaping an unproven EHCI cancellation must fail.
Removing the cap or setting it to three or five must fail. Delaying
admission below the cap until a callback or freeing storage at
cancellation must fail. Exercise xHCI live reads at 4,096, 4,097,
8,192 and 65,535 bytes, short replies, invalid buffer room, and a
data stage above the client limit at the internal transfer boundary.
Exercise pool and DMA refusal, missing device and pipe, and refused
submit with clear and gone cancel words. Count accepted submissions
and failures among those submissions. Exercise the actual xHCI door
service, including reap when serving is disabled. Queue two reads
and make the first STALL. Verify the second remains queued through
the first pass and through EP0 recovery or cancel/drain work.
Put requests for that device ahead of a healthy device and verify
that the healthy one proceeds while the deferred requests stay
cancellable and keep their order. Verify that cleanup and service
refusal take deferred reads. Check that a serving pass refuses reads
for frozen or suspended devices and reads at the cap without waiting
for EP0 recovery. Reap a software-retired xHCI cancellation with
allocator keep in force and verify that the record and slot are freed
while DMA stays pinned.
Exercise timeout, stop and removal during a read, and late
completion during a subsequent read. Restoring the 4,096-byte refusal, dropping the
client limit, or freeing DMA at cancellation must fail.
Build both driver images and check their imports. Task 24.5-R holds the
guest reading of the live hub route.
