# Forwarded descriptor lengths

Design record 0117. Host models use the Windows door routines and the
pinned core descriptor planner with transfer, DMA and kernel services
supplied by the fixture. This reading used no guest or hardware.

| Route | Lengths and result |
|---|---|
| Shared controller, OHCI/EHCI client limit | 8,192 and 65,472 bytes sent and returned in full. 65,473 refused with STATUS_INVALID_PARAMETER, zero information and no submission. A 19-byte reply to an 8,192-byte request returned 19 bytes after the request header. |
| Shared controller, UHCI client limits | 2,048 and 4,096 bytes sent and returned in full with their respective limits. One byte above each limit refused with STATUS_INVALID_PARAMETER and zero information. |
| xHCI, initial scratch route | 4,096 bytes sent and returned in full. 4,097 refused with STATUS_INVALID_PARAMETER, zero information and no submission. A 19-byte reply to a 4,096-byte request returned 19 bytes after the header. A cached configuration request above 4,096 still takes the cached route. |

In the initial host reading, a timed-out hub read marked its own
transfer for cancellation and retained its DMA until completion. The
pending transfer occupied the controller's hub request slot until then.

The descriptor suite passed 200 checks on each of MSVC 6.0 x86 and
WDK 7.1 amd64. On each compiler, restoring the xHCI clamp failed five
checks, silently shortening the shared-controller request failed 19,
and restoring the shared controller's 2,048-byte gate failed 25.

## Dispatch, removal and retirement

The updated descriptor suite passed 441 checks each on MSVC 6.0 x86
and WDK 7.1 amd64. It runs the xHCI dispatch and both cached routes,
and checks that the shared dispatch rejects over-limit requests
before marking them for forwarding. It covers a zero MaxControl,
DMA allocation failure, refused submission and cleanup of the pool
record as well as DMA. It also covers the late worker reap,
the next successful hub read, removal versus an ordinary timeout,
and release with a transfer still kept.

Removing the DMA-allocation check, removing the submit-refusal
check and treating zero MaxControl as unlimited failed 5, 9 and 3
checks respectively on each compiler. Bypassing xHCI dispatch
admission failed 3, dropping the worker reap failed 4 and freeing
cancelled EHCI DMA in the worker failed 4. Removing shared dispatch
admission failed the staging check. All altered copies were tested
on the host.

The arrival snapshot evidence check passed for 397 Windows Git
objects. The live arrival manifest check passed for 300 rows in
14 manifests. The xHCI98 token comparison in a scratch copy,
with the obsolete descriptor manifest override removed, compared
153 files and found zero differences.

## Cancellation releases the live slot

The host fixture timed out an OHCI read and an EHCI read. For each,
the next descriptor read completed while the cancelled transfer
still owned its DMA and transfer record. A third read received its
own completion after the fixture delivered the retired transfer's
callback during the live wait. That callback signalled only its own
event and left the new transfer's slot and result intact.

The closed-door worker freed the OHCI record and DMA only after its
callback. It retained the cancelled EHCI record and DMA until the
release path. The fixture also exercised release with no callback
and release when the core explicitly kept the transfer.

The descriptor suite passed 548 checks each on MSVC 6.0 x86 and
WDK 7.1 amd64. On each compiler, waiting for the callback before
clearing the slot failed 20 checks. Freeing at cancellation failed
eight. Removing the worker reap and freeing cancelled EHCI DMA
after its callback each failed two. All four altered copies compiled
and failed at runtime.

The short reply, busy EP0 or timeout recovery, and removal during
live hub reads are owed under roadmap task 24.5-R.

## xHCI client EP0

The staged Windows door and the pinned xHCI descriptor planner accepted
4,096, 4,097, 8,192 and 65,535 bytes on the simulated client pipe. The
fixture verified SETUP, the requested DMA length and boundary, the
entire reply, the returned length and the byte after the reply. A
19-byte reply to a 4,096-byte request returned only those 19 bytes
after the header. The zero-length request returned the header alone.
The cached configuration and device replies still completed at dispatch.

The fixture refused short input, insufficient output room and an invalid
port without submission. At the internal transfer boundary it refused
65,536 bytes before allocating DMA or submitting. The wire's wLength
cannot encode that value.

The fixture exercised timeout, a stopping cancel, child removal reported
by completion and controller removal during the wait. The cancelled transfer left the live slot before its
callback. A new read completed while that callback was pending, and the
callback signalled only its own event when delivered during a later
read. A successful late completion was reaped. Cancelled DMA survived
the callback through release. Release with no callback and release with
a kept transfer were also exercised.

The descriptor suite passed 1,124 checks each on MSVC 6.0 x86 and
WDK 7.1 amd64. Restoring the 4,096-byte refusal failed 54 checks on
each compiler. Dropping the limit failed four, and freeing at
cancellation failed eight. Each altered copy compiled and failed at
runtime. This was a host-model reading.


## Four retired reads per controller

On EHCI and xHCI the fixture timed out four reads. The fifth returned
STATUS_DEVICE_NOT_READY with zero information and no DMA allocation
or submission. A cancelled completion left the newest retired entry
held. A successful completion made the oldest entry eligible, and
the reap freed it while preserving the entries ahead of it. Another
read then timed out and refilled the list. Release freed all four
remaining records and DMA buffers.

The fixture delivered signalled RDCU_E_CANCELLED on EHCI and OHCI
with both clear and gone cancel words at the status check. The gone
word returned STATUS_DEVICE_NOT_CONNECTED. The worker kept the EHCI
record and DMA through the reap and release freed them. OHCI freed
both on completion. The synthetic RDCU_E_KEPT release cases exercised
the door guards with allocator keep disabled.

The descriptor suite passed 1,572 checks each on MSVC 6.0 x86 and
WDK 7.1 amd64. On each compiler and for each controller path,
removing the cap failed eight checks, capping at three failed nine,
and capping at five failed eight. Making the EHCI reap unlink from
the head while visiting a later entry failed 38 checks. Removing the
signalled EHCI hold failed ten, removing the signalled gone remap
failed two, and bypassing the shared release guard for an explicitly
kept transfer failed two. All altered copies compiled and failed
at runtime. This was a host-model reading.


## xHCI EP0 recovery and service passes

The staged HcdDoorService served one of two queued reads when the
first read stalled. The second stayed queued with its cancel routine
installed while EP0 was halted, selective cancellation was pending,
or the pipe owed a drain. Once the fixture cleared those flags, the
next pass submitted the read. A pass with serving disabled refused
the queue and still reaped a retired read after RDCU_E_CANCELLED.
Publishing the status before its callback left the slot and storage
occupied. With allocator keep clear, the reap freed both the transfer
record and its DMA. A wait that was signalled with RDCU_E_CANCELLED
freed both immediately with clear and gone cancel words. The gone word
returned STATUS_DEVICE_NOT_CONNECTED.

The xHCI fixture used page-aligned DMA addresses that crossed a
64 KiB boundary for long requests. It checked the requested bytes and
the host allocator's 2 GiB boundary. Transfer completion and the DMA
allocator were simulated. Pool and DMA allocation failures, missing
device and pipe, and refused submissions with clear and gone cancel
words returned without waiting, leaking storage, or counting a forward.
An abandoned wait counted one accepted submission and one failure.
Task 24.5-R holds the guest reading.


## xHCI queue bypass and pinned-DMA reap

The host fixture queued two reads for a device whose EP0 was halted,
then a read for a healthy device. The healthy read completed in the
first pass. The deferred reads kept their cancel routines and
completed in queue order after the fixture cleared the halt. With
EP0 still halted, disabled service and file cleanup both removed
queued reads. Frozen, suspended and gone devices received their
refusal in the same pass. The gone device had EP0 halted and returned
STATUS_DEVICE_NOT_CONNECTED. With four retired slots occupied, a
queued read whose EP0 was halted returned STATUS_DEVICE_NOT_READY
in that pass.

In the allocator keep case, a timed-out read was retired with a
callback still pending. The fixture set DmaKept before delivering
RDCU_E_CANCELLED. The worker freed the record and recovered the slot
while the simulated DMA block stayed pinned. The fixture also ran
the same sequence with keep clear and saw the allocator free the
block. These were host-model readings.

The descriptor baseline and each staged mutation gave the same counts
on MSVC 6.0 x86 and WDK 7.1 amd64. Each altered copy compiled with
warnings treated as errors and failed at runtime.

| Descriptor fixture variant | Checks | Failures |
|---|---:|---:|
| Baseline | 2,287 | 0 |
| Skip a gone device with recovery pending | 2,285 | 2 |
| Omit the EP0 halted check | 2,287 | 15 |
| Omit the cancel-pending check | 2,287 | 10 |
| Omit the drain-pending check | 2,287 | 8 |
| Serve two reads per pass | 2,303 | 13 |
| Omit the worker reap | 2,271 | 7 |
| Omit the signalled gone remap on xHCI and the hub path | 2,287 | 3 |
| Omit the signalled gone remap on xHCI alone | 2,287 | 1 |
| Omit the refused-submit gone remap on xHCI | 2,287 | 1 |
| Omit the abandoned-wait gone remap on xHCI | 2,287 | 1 |
| Restore the xHCI door allocator's 64 KiB boundary | 2,287 | 34 |
| Serve during refusal | 2,290 | 6 |
| Omit the frozen-device guard | 2,287 | 4 |
| Omit the suspend guard | 2,286 | 3 |
| Omit the retired-read cap guard in the queue walk | 2,287 | 3 |
| Block the queue at the deferred head | 2,257 | 3 |
| Omit the abandoned-wait failure count | 2,287 | 2 |

With the gone guard omitted, the read stayed pending and the queue
retained it. The 64 KiB split itself is in the pinned xHCI core's TRB
builder. Its test_xfer baseline passed 4,917 checks on each compiler.
Omitting the split in the control and normal TRB fragment builder
failed 14 of 4,917 checks on each compiler.
