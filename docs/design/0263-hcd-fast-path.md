# 0263 - The xHCI HCD transfer fast path

**State.** Proposed. Ordinary `IOCTL_INTERNAL_USB_SUBMIT_URB` IRPs to the
xHCI device PDO. The [P14s testing record](../testing/hcd-performance-counters.md#p14s-uas-comparison)
holds two single Windows 98 SE UAS readings on the same machine and drive.
RDC gave about 140 MB/s (461 us per 63 KiB command, one in flight, counters
off), and xHCI98 gave about 206 MB/s. A command uses three URBs, for status,
data and the command IU. In the reported submission order the command IU
is last and starts the device. Section 8 proposes how to measure the cost
at each boundary.

## 1. What changes and what stays

1. Retire a synchronous DMA channel grant after the allocation call returns,
   allowing the same sender to map the next URB without waiting for a DPC
   (the map pump; withdrawn before release, see section 2).
2. Reuse xHCI transfer records and adapter nodes. Keep the pool fallback.
3. Use the existing client-MDL path for UAS and keep accepting the same URB
   forms from every client.
4. Move dispatch stamping off the system cancel spin lock and cache the
   device's transfer limit at selection and configuration.

Keep the existing URB and DMA contracts, FIFO map admission, split and bounce
decisions, cancel and abort ownership, parking and gate policy, completion
status and byte counts, and the PDO and controller rundown. EHCI and other
HCDs keep their existing paths. No new interface, import, setting or package
dependency is proposed. Sections 2 through 6 state the context of each
affected path. Put the IRQL and caller lock state beside each changed or new
routine when implementing it, including platform callbacks.

## 2. Map pump

**Withdrawn before release.** The same-context map pump of this section was
built and measured: about 5 percent more throughput on the P14s Windows 98 SE
UAS path (146 against about 140 MB/s). The maintainers withdrew it before
release. It changes the mapping path of every bulk transfer on every system
and class, xHCI98 does not do it (it maps one transfer at a time and starts
the next from the map-done DPC, as this driver does), and the gain is small.
The released driver keeps the one-map-at-a-time path described below. The
code remains in history at merge 2fa3e1167. The text of this section is the
design as proposed and is kept as the record of what was measured.

In `src/wdm/rdcu_hcd_dma.c:807`, `hcdMapStart` returns when `MapBusy` is
set (816). On a successful, non-quarantined grant it is cleared by
`hcdMapDoneDpc` (859, clear at 870), queued by `hcdMapExecute` (922,
queue at 1030). The allocation failure also clears it (841). Even when
the first allocation calls back inline, back-to-back submissions on the
same processor before that DPC runs queue the second and third maps.
A typical UAS turn then leaves the data and command IU waiting for one
additional map-done DPC apiece. This is conditional on the sender's IRQL,
queue state and grant timing. The estimated 15 to 40 us is for both
map-DPC waits together. At 63 KiB the reported throughput gap corresponds
to about 148 us per command. The ordering and the map-DPC cost are to
read in a guest, then on the P14s.

Three choices:

1. **Use the synchronous return.** Keep `AllocateAdapterChannel` and all
   map operations. After a positively identified inline execution routine
   returned and the allocation call itself returned successfully, retire
   the channel and claim the next FIFO entry in the same context. If the
   queue is empty, the sender's next URB can start its own map immediately.
   This is the proposed choice.
2. **Use direct addressing on a pass-through HAL.** The public DDK DMA
   contract describes logical DMA addresses, adapter resources and grants.
   A 64-bit bus-master capability by itself does not establish an identity
   mapping. The current request for a bus-master, scatter/gather PCI
   adapter declares 32-bit DMA in `HcdDmaOpen`
   (`src/wdm/rdcu_hcd_dma.c:594`, 607-611, 629-634). A 32-bit bus
   master may need translation or staging for pages
   outside its address range. The actual grant, mapping and flush behaviour
   for 32-bit and 64-bit capable PCI devices on Windows 98 SE and ME, 2000
   x86, XP x86 and XP x64 is to read in a guest. Read below-4-GB pages on
   every applicable system and test high pages where the system supports
   them, including 2000 and XP x86 PAE where available. Record the adapter
   description, register count and base, call timing, returned ranges and
   bounce behaviour. A null register base on one transfer establishes
   neither a general identity mapping nor permission to bypass the DMA
   interface. xHCI98 gates its register-free wide path on an NT version
   check, an expected grant and a startup mapping probe, and still uses
   `MapTransfer` (`src/hcd_dma.c:573`, 610, 1037). Keep the HAL in the
   path on all systems. The 98 SE and ME
   WDM headers and the XP kit's 2000 and XP target headers expose both
   address-capability flags. The public `DEVICE_DESCRIPTION`,
   `IoGetDmaAdapter` and `MapTransfer` contracts give no per-HAL identity
   mapping guarantee for these targets. Read the 64-bit capability in a
   separate DMA probe on supported systems and hardware.
3. **Retire inline in the execution routine.** Keep the channel per request
   and do the map-done work before returning. The DDK
   `AllocateAdapterChannel` and `AdapterControl` contracts release the
   channel on the callback's return for `DeallocateObjectKeepRegisters`
   or `DeallocateObject`. The DDK restricts a device object to one queued
   allocation request at a time. `AllocateAdapterChannel` and its
   `AdapterControl` callback run at DISPATCH_LEVEL. The grant can be
   deferred. Starting another channel request inside the
   callback would reuse the controller FDO's wait context too early.
   Retaining independent sets of map registers after channel release is
   permitted. It does not permit two outstanding requests using the same
   device object's wait context. This driver keeps one request outstanding
   per controller even if a given adapter can serve other device objects.

Use a controller-owned per-grant state under `MapLock`. An inline grant
must be on the allocating processor inside that grant's active call,
identified before handing off mapping results. If the target cannot
prove processor identity with its existing platform facilities, use the
DPC. A callback observed while
`MapInCall` is set is insufficient by itself to prove that it returned
before the allocator on another processor. Use the DPC for an asynchronous
or ambiguous grant. Its same-processor callback-return ordering still
applies, and its release must also observe that the allocation call has returned.
For a deferred grant, the call return and the DPC each publish their
side of that handshake under `MapLock`. The side that observes both
conditions takes the recorded result and the retirement responsibility.
For a positively inline grant the allocator's return establishes both.
A retirement owner keeps `MapBusy` across the disposition of that piece,
including the unlocked handoff to `HcdIoUxMapped`. Reentrant submissions
can append while busy. The retire owner can then take the next grant,
publish a counted DPC continuation, or go idle, all under `MapLock`.
Count the continuation before exposing any idle state to drain. Bound
consecutive grants to eight per pump turn. Allocation failure without a
grant follows the same release accounting. The existing quarantine is
available only while the HAL alone holds an asked-for grant. Neither side
touches a transfer after handing it to the continuation.

Keep `MapTransfer` run validation and the 4 GB bound, including the last
byte of a run. Keep map registers for the piece through hardware completion,
flush the mapped extent before freeing registers, and preserve bounce,
direction and map failure handling. Publish the mapped extent and result
before returning from `hcdMapExecute`.
The callback relinquishes the channel and keeps any registers that the
retire owner still needs. The owner flushes and frees unused registers
before handing off a failed or bounce mapping. A successful mapping keeps
its registers until `HcdDmaUxUnmap` (1027-1042). No spin lock spans a HAL
operation or a mapping handoff.
Keep `MapsSynchronous` and `MapsDeferred` (952-955) as the current
in-call versus later observations, and count proven inline retirements
and DPC retirements separately.

- `hcdMapStart` and `HcdDmaUxQueue` enter at <= DISPATCH_LEVEL with no
  lock held, take `MapLock` for queue/state, and call the allocator at
  DISPATCH_LEVEL with no spin lock held. `hcdMapExecute` enters at
  DISPATCH_LEVEL with no caller lock, takes `MapLock` for state, and
  maps with no spin lock held. `hcdUxVa` takes no lock and reads a live
  descriptor.
- `hcdMapDoneDpc` and `hcdMapDpc` enter at DISPATCH_LEVEL with no lock.
  Any common state transition requires DISPATCH_LEVEL and `MapLock` held
  and makes no external call. `HcdIoUxMapped` enters at
  DISPATCH_LEVEL with no caller lock. `HcdDmaMapKick` and
  `HcdDmaUxUnmap` enter at <= DISPATCH_LEVEL with no caller lock. The
  latter raises to DISPATCH_LEVEL for flush and free. `HcdDmaInitObjects` and
  `HcdDmaMapDrain` enter at PASSIVE_LEVEL with no lock. Drain samples
  state under `MapLock` and waits with no lock held.

## 3. Transfer records and adapter nodes

`src/wdm/rdcu_hcd_io.c:686` sizes a variable-sized record for the
page array, isochronous packet/status arrays and optional performance
stamp. It calls `HcdPoolAlloc` at 715 and zeroes each byte at 720.
`HcdPoolAlloc` wraps tagged nonpaged pool
(`src/wdm/rdcu_hcd_pool.c:120`). A raw `TransferBuffer` causes
`HcdPoolMdlBuild` to allocate and build an MDL (I/O file 648, pool file
289-295). xHCI98's `src/hcd_io.c:6` describes preallocated per-pipe
records. Use the same allocation principle with this driver's lifetimes
and variable record sizes.

Use a per-device free list for common-sized HCD records, under the existing
`XferLock`. Pre-fill up to four on passive-level device/pipe configuration.
Cap retained records at eight per device. Size the class for a 63 KiB bulk
request with worst-case first-page offset (17 pages at 4 KiB per page)
and the optional stamp. Calculate the complete size as today. Zero the used extent with the supported
`RtlZeroMemory` equivalent that generates no C runtime import on any
target. Clear private state, lists, flags, map ownership, cancel and
reference fields, page and packet storage in use, and the stamp. Keep cache links and capacity metadata outside that extent.
A record too large for the class or an empty cache uses current nonpaged
pool allocation. An eligible fallback record may fill a vacant slot on
return. An HCD and node cache hit with a supplied MDL needs no
transfer-storage allocation at DISPATCH_LEVEL. Buffer-only callers can
still need a built MDL. Shrink to four on pipe
close, detach the list on device removal, and free outside the lock.
Mark a closed device cache before the detach so late returns go to the
pool. Hold a separate cache-owner reference for each record whose final return
can outlast the current device reference. `hcdUxEnd` presently drops the
ordinary device reference before its last free (`rdcu_hcd_io.c:1239-1248`).
Drop the cache reference after the record is returned or freed. This
preserves the existing URB and PDO reference counts. Never dereference a
closed pipe to return a record.

The core's `src/xhci/xhci_adapt.c:595` allocates an
`XHCI_ADAPT_NODE` at 630 through `RdcuSvcMemAlloc`. The call site
initializes individual fields. The Windows implementation of
`RdcuSvcMemAlloc` supplies a zeroed block by a byte loop
(`src/wdm/rdcu_hcd_csvc.c:111-128`). The core owns a per-device node list
under its existing adapter lock (the core controller lock,
`xhciAdaptLock`), four preallocated at passive configuration and
eight retained at most, with pool fallback and growth on eligible
returns. Zero the complete node with a core-compatible memory operation
before initialization. Detach surplus on pipe close and all free nodes
on remove, then free outside the lock. Keep the cache owner live for a
late node return and send late returns from a closed cache to the pool.
Return nodes only after they leave all outstanding, gated, done and cancel paths, including after
the client's completion returns (`xhciAdaptDone`, 2757-2773). Cover the
other node release paths at 668 and 1135. Keep the pool fallback where
there is no passive prefill opportunity.
`src/wdm/core.commit` pins rdc-usb-core and `scripts/build-wdm.ps1`
stages `src/xhci` and the matching headers from the sibling checkout
or the checkout selected for that pin. The adapter followed the move of
controller logic to rdc-usb-core (roadmap task 2.11, `src/wdm/README.md`,
"Controller logic moved to rdc-usb-core"). Make the node change in
rdc-usb-core, with its own design agreement and coverage, then update
the Windows pin. The Windows build consumes that revision. The Windows transfer cache stays in the HCD.

- `hcdUxAlloc`, `hcdUxFree` and any cache take/return helpers enter at
  <= DISPATCH_LEVEL without a caller lock. Briefly take `XferLock` for
  list/owner state and release it before zeroing or pool operations.
  `hcdUxDrop` retains its final reference decision under `XferLock`.
  `HcdIoSubmit` enters at <= DISPATCH_LEVEL with a device reference and
  no caller lock; use the controller lock for pipe admission and
  `XferLock` for transfer state without holding either across allocation,
  DMA, the core submit or completion. Completion paths keep their
  <= DISPATCH_LEVEL and no-caller-lock contract.
- HCD prefill and trim enter at PASSIVE_LEVEL with no caller lock. Core
  prefill/trim run in the passive configuration/removal context without
  a caller lock. The core's submit, refusal, cancel and done paths can
  run through DISPATCH_LEVEL on Windows. Cache list edits require the
  adapter lock and perform no callbacks, pool calls or waits while held.
  Cache return in those paths starts with no lock, after terminal unlink,
  and takes the adapter lock only for the cache operation.

## 4. Client MDLs

`HcdUrbIoRequest` copies `TransferBufferMDL` into `req->Mdl` today
(`src/wdm/rdcu_hcd_urb.c:733`, 763). `hcdUxOfRequest` uses it for a
nonzero request after a byte-count check, even if a raw buffer is present
(`src/wdm/rdcu_hcd_io.c:633-655`). The MDL is borrowed, with
`OwnMdl = 0`. The UAS adapter can pass the existing field without a
new HCD interface. The pool-backed raw-buffer path stays available. The
current bulk helper in rdc-usb-function-drivers, `src/adapt/rdcuclaw.c:2414`,
fills `TransferBuffer`. Prepare any new MDL for the exact URB range under
that repository's design. Before creating a partial MDL, check the offset
against the parent byte count and the length against the remaining range.
The parent retains its backing through completion of the partial MDL.

The client must provide resident nonpaged or locked pages and keep the
MDL and its backing live through completion, including cancel and
flush. The requested length must fit `MmGetMdlByteCount`; zero-length
URBs retain the existing early return. Normal prepared forms include a
nonpaged-pool MDL, a probe-and-lock MDL, and a partial MDL of valid resident
backing. DDK flags `MDL_SOURCE_IS_NONPAGED_POOL`, `MDL_PAGES_LOCKED`
and `MDL_PARTIAL` describe these forms. A mapped-system-VA flag is
not itself proof of page residency. Where both fields are present, preserve
the MDL for DMA. A partial MDL's virtual start and byte offset already
name its first byte. Add only the piece offset, never the parent's byte
offset a second time. Test unaligned partial starts and cross-page
pieces. Use the existing system mapping for CPU access and retain map
failure handling. The HCD never frees, unlocks, or rebuilds a borrowed MDL.

Do not add an unconditional flag rejection or require a particular NT
mapping flag on 98 SE/ME. Both WDM headers expose the byte-count,
byte-offset and partial-MDL fields. The ME header also exposes
`MmGetSystemAddressForMdlSafe`, while the 98 SE header has the older
mapping form. The existing staging mapper selects plain
`MmMapLockedPages` on 98 SE/ME,
`MmMapLockedPages` with `MDL_MAPPING_CAN_FAIL` on NT x86, and
`MmMapLockedPagesSpecifyCache` with failure permitted on amd64
(`src/wdm/rdcu_hcd_stage.c:184-201`). Its direct address path uses the
MDL's mapped address and adds `PieceStart` (90-99), so a client pointer
is never a substitute for a valid system VA on the MDL path. The actual
accepted partial-MDL flags and mapping behaviour for UAS-supplied
MDLs on 98 SE/ME are to read in a guest on both direct and bounce paths.
A stricter check requires evidence that the system's USB stack
rejects the same form. The URB transfer flags and pipe direction keep
their existing interpretation. `HcdUrbIoRequest`, `hcdUxOfRequest`
and `HcdPoolMdlBuild` enter at <= DISPATCH_LEVEL with no caller lock and
take no HCD lock. A new range or flag check has the same entry contract.
`hcdUxVa` and DMA use the MDL only while the request owns its lifetime.
The UAS adapter prepares pageable backing and partial descriptors at
PASSIVE_LEVEL with no spin lock held, before the unlocked send.

## 5. Cancel stamping and transfer limits

`HcdIoStamp` takes the global cancel spin lock at each dispatch
(`src/wdm/rdcu_hcd_urb.c:1336`,
`src/wdm/rdcu_hcd_io.c:1954-1965`). The transfer's cancel installation
at 897 and `hcdUxCancelOn` at 483-497 use `IoSetCancelRoutine` and a
cancel recheck. `hcdUxCancelOff` (502-510) takes and drops the global
lock if the exchange returns NULL so the cancel routine has taken its
reference or declined it.

Protect the PDO's `SubmitSeq` with the controller's existing `XferLock`.
Keep the existing stamp width. Stamp at the current dispatch boundary, preserve
the 64-bit count and reserved zero low word, and move every live access
to the count to the same lock. For park/abort, take a coherent snapshot
of the count inside the existing cancel-locked operation. Keep the
parked list and horizon publication under the cancel lock. Where both
locks are needed, order cancel lock before `XferLock`, as the active
cancel callback already does. Test wrap and both sides of the abort
horizon, including aborts targeting a stream's parent pipe.

The public DDK `IoSetCancelRoutine` contract provides an atomic exchange.
The Windows 2000 `wdm.h` shipped in the XP DDK spells it as an interlocked
pointer exchange on `IRP.CancelRoutine`. A driver using the system device
queue holds the cancel spin lock across the operation. A driver using a
private queue synchronizes that queue itself and can use the exchange
without taking the global lock. A cancel routine enters with that lock
held and releases it with the saved IRQL. The 98 SE and ME WDM headers use
an interlocked exchange on the routine field. The XP kit's 2000 and XP
target headers use the pointer form. Neither macro takes the cancel
spin lock internally. Keep the cancel recheck and the completion-versus-cancel
handshake. Keep installation for each transfer that can pend, even if
the map is inline and the expected completion is quick. A provably
synchronous path that never publishes a pending IRP may omit a cancel
routine. This proposal introduces no such path.

`hcdUxLimit` calls `RdcuDevInfo` (667-677) on each valid submit (846).
The pinned core reports fixed `MaxTransfer` and `SgMax` in
`src/xhci/xhci_adapt_dev.c:410`. Cache the result of the same `RdcuWsvcPieceRoom` calculation per device,
including the adapter's map-register grant, the core's `SgMax` and
`MaxTransfer`. Leave the cache invalid if `RdcuDevInfo` fails, and use
the existing unknown-info fallback for that request. Populate at
initial admission and successful configuration/alternate-setting
selection. Publish for the corresponding device/configuration and
adapter generation under the controller lock. Invalidate before
reconfiguration, device departure, or a DMA adapter/limit change on
stop, restart or resume. Keep the existing query on a miss or while a
snapshot cannot be validated. Snapshot the cached limit with the pipe
fields during admission, and use that same limit for allocation and
splitting. Retain the core's independent admission checks.

- `HcdIoStamp` enters at <= DISPATCH_LEVEL with no caller lock and
  takes `XferLock` only. Any count snapshot helper called with the
  cancel lock held runs at DISPATCH_LEVEL and briefly takes `XferLock`.
  `hcdAbortedLocked` enters at DISPATCH_LEVEL with the cancel lock
  held. `HcdIoPark`, `HcdIoAbortMark`, `HcdIoParkedRelease`,
  `HcdIoGoneClaim` and `HcdIoQemuHorizon` enter at <= DISPATCH_LEVEL
  with no caller lock and acquire the cancel lock. Release `XferLock`
  before acquiring the cancel lock in any path that starts under
  `XferLock`.
  `HcdIoRefusedInit` initializes the count before publication at
  PASSIVE_LEVEL with no caller lock.
- `hcdUxCancelOn` and `hcdUxCancelOff` enter at <= DISPATCH_LEVEL
  without a caller lock. `hcdUxCancel` enters at DISPATCH_LEVEL with
  the cancel lock held, may acquire `XferLock`, and drops both before
  a core cancel or a final drop.
- Device-limit refresh enters at PASSIVE_LEVEL with no caller lock
  and a live device reference. Read `RdcuDevInfo` outside the controller
  lock; publish only after validating the current generation under
  that lock. Invalidation runs at <= DISPATCH_LEVEL under the controller
  lock. The submit-side snapshot is under that lock. `hcdUxLimit`
  retains its no-caller-lock, <= DISPATCH_LEVEL miss path. A transfer
  admitted against an old configuration still goes through the existing
  pipe and gate checks before core submit.

## 6. Smaller costs and safety

Leave BOT filtering and transfer lock consolidation for separate work.
`hcdUxSubmitPiece` sets `RDCU_XFER_XHCI_BOT` at 1544 and the
`HcdBotXferEnd` call in `hcdUxDone` at 1633 is unconditional. Narrowing
the hooks to eligible BOT pipes requires preserving admission outside
a pipe and BOT/composite topology and fencing. The normal piece submit
has three `XferLock` acquisitions (1502, 1541, 1567), in addition to
the initial IRP publication (893). Those holds separate the
cancel/lifetime decision, the transition to core ownership and the result
of the unlocked core submit. Leave these routines' locking as is
except for the record lifecycle and limit snapshot described above.

Preserve every `Life` reference, `Seq` assignment and cancel identity,
including pointer-plus-sequence checks on recycled addresses. An abort,
cancel, pipe close or gate transition can race between any two stages.
A record is reusable only after cancel disarm/rendezvous, terminal
unlink, DMA cleanup and the last independent reference. Refusal,
early completion and resource exhaustion must retire exactly once and
balance the pending counts. PDO REMOVE still waits for `UrbsPending`
and the existing parked/refused work; caching adds no completion after
rundown. Surprise removal closes admission, aborts and drains as today.
If mastering or a callback cannot be proven stopped, retain the
existing quarantined resources and FDO wait context. Do not put a
quarantined record or registers back into circulation.

D3 closes the existing gate and drains or retains transfers under the
current rules before resources change. Invalidate the limit on adapter
changes and refresh on D0 before opening for the new generation, with
the miss path available. Cached free memory contains no live DMA,
so ordinary D3 can retain it. Existing park, bounce, split, isochronous
scheduling and error handling remain authoritative. The passive
stop/remove paths enter with no spin lock held and take the existing
locks only for state changes. All waits run lock-free at PASSIVE_LEVEL.

## 7. Drivers, systems and version skew

BOT storage, HID interrupt traffic, audio isochronous traffic, hub
control and status traffic, UAS bulk traffic, and composite functions
all share the xHCI PDO path. BOT tracking and fencing, HID short and
zero-length semantics, audio packet results and scheduling, hub resets
and status handling, the UAS command order and composite function
ownership and abort isolation stay as today. Bulk UAS should see the
largest reduction in command-start delay. Control and isochronous
requests keep the same allocation fallback and completion semantics.

The common xHCI code touches only supported builds on Windows 98 SE and
ME (x86), 2000 (x86), XP and Server 2003 (supported x86/x64), and Vista
and later (supported x86/x64). Use the same DMA contract everywhere,
including where registers are real, the callback is deferred, or the OS
can use high memory. The 95 and NT 3.x/4.0 packages under rdc-winwdm
also use the common x86 image where offered. Include their import and
smoke coverage and keep the DPC path where the inline proof is unavailable.
Confirm kit builds and import lists by target.
EHCI, the other HCDs and their core pins stay as they are. No version
skew is expected between the HCD and function drivers. Old function
drivers can still supply `TransferBuffer`; the UAS MDL form is already
understood by the current HCD. Build the node-cache revision with its
matching core source pin.

## 8. How it is tested

Extend `tests/run-host-tests.ps1` and the suites in `tests/host`.
Use `test_wsvc.c` for DMA/split bounds, zero and partial MDL lengths,
cache sizing, limit fallback and generation, and `test_hcddrain.c`
for the callback/DPC, cancel and removal permutations. Use `test_urbx.c`
for URB shape/status coverage and `test_hcdperf.c` for measurement gates
and counters. Exercise the live routines against stubs where
possible, including immediate completion/reentry, allocation failure,
cache hit/miss/full, wrap, stale return, high-address failure, release
order, and both orderings of call return versus deferred DPC. Add
core-side node lifetime and cache coverage in `test_xhci_adapt.c` and
`test_xadapt_pipes.c` with the core change. Exercise stream identity with
`test_streams_map.c`. Follow the pattern in
`tests/test-wsvc-wait-mutations.ps1` and `scripts/test-msbq.ps1`. Stage
mutable copies,
alter one condition at a time and require a test assertion to fail.
Mutants should retire a grant before callback return, lose a DPC wake,
reverse flush and free, free a borrowed MDL, double-add its offset,
return a still-referenced record, accept a stale limit, and miss a
cancel or cross a PDO abort horizon.

Use `tests/guests/stress` for Windows 98 SE and XP. Extend the applicable
ME and 2000 legs of `tests/guests/x98os`, `tests/guests/rdcu-9x` and
`tests/guests/rdcu-nt` where rigs exist. Include an EHCI control and record
unavailable fixtures as unread. Run BOT read/write/compare, HID input,
audio playback and applicable capture, a hub with a device behind it, UAS read/write/compare and a
composite case with one function aborting while another runs. Exercise
cancel, alternate settings and repeats, unplug during I/O, PDO REMOVE,
and D3/D0 where supported. Cover both DMA grant timings with host
stubs even if a guest shows only one. Record each OS, architecture,
DMA capabilities, coverage and observed outcome in `docs/testing/`.
Use XP x64 and a later x86/x64 guest where available to check the
shared path and high-memory DMA. The platform-specific observations
in sections 2 and 4 are to read in a guest.

On one P14s real machine, use the same Windows 98 SE installation,
xHCI port, drive, data, direction and 63 KiB one-command-in-flight
workload, with repeated warm runs and the same measurement policy:

| Build | HCD | Function driver |
|---|---|---|
| O | As in 0.1.8.0 | As in 0.1.8.0 |
| A | As in O | Variant A, tick clock default |
| New HCD + A | Proposed changes | Variant A, tick clock default |
| New HCD + B | Same new HCD | Variant B, inline retire |

Compare O to A for the clock change, A to new HCD + A for the HCD
change, and new HCD + A to new HCD + B for inline retirement. Keep the
MDL policy fixed across both A runs and B, and record which URBs carry an
MDL. Run any separate MDL comparison outside the four-build series. Hold
interrupt delivery, moderation, and DMA and staging modes fixed. Use
`RdcUsbUasPerf` for matched diagnostic runs. Report wall-clock throughput, median per-command latency, and
the 95th-percentile latency.
Measure engine issue to command IU hardware submission, issue to data
and status completion, and status completion to engine retire. Record
status, data and command IU enqueue/grant/handoff times separately to
identify any command-start gain. Take before/after deltas for
`MapsSynchronous`, `MapsDeferred`, `MapRefusals`,
`MapsQuarantinedLate`, `UxAllocFailed`, `UrbsMdlShort` and
`UrbsMalformed`. Read `PerfActivity`, `Perf.InLo/InHi`, `Perf.OutLo/OutHi`,
`Perf.Refused` and `Perf.Service` (bulk piece submit to completion
callback). Proposed test counters are `MapsRetiredInline`,
`MapsRetiredDpc`, `MapQueueWait`, `UxCacheHits`, `UxCacheMisses`,
`UxPoolFallbacks`, `NodeCacheHits`, `NodeCacheMisses`, `NodePoolFallbacks`,
`MdlsBorrowed`, `MdlsBuilt` and `UxLimitMisses`. Use the same definitions
and instrumentation wherever a counter is compared across builds, and
identify counters absent from a build.
Run paired timed and instrumented passes if tracing affects throughput.
Record the observations and any single-run or emulator limits with
the test results.

## 9. What the first real reading ranks

One real-machine reading with the counters of record 0264 on (single reading;
the test record `docs/testing/hcd-performance-counters.md` has the numbers):
Windows 98 SE on a laptop with one SuperSpeed UAS drive, one command in
flight, CrystalDiskMark 2.2, 500 MB, 3 passes, All. Counters off 139.2 MB/s
read and 138.9 write at Seq; counters on 136.4 and 135.2, so the stamps cost
about 2 percent. At 1,000,000 bytes per MB, 140 MB/s is about 460 us per
64 KiB command and the other stack's 207 MB/s about 310 us. The clock is
2,302,745,356 Hz, taken from the UAS key, because the Tree could not convert
the stage lines (issue 0093). The averages mix the Seq, 512K and 4K tests:
about a third of the commands moved 4 KiB or less and about 62 percent moved
64 KiB; the HCD stage counters are not kept by size, so a Seq-only counters-on
run is needed for exact 64 KiB figures. The sums below are per command: one
command URB, one status URB and one data URB.

| Interval (mean, us) | Command URB | Status URB | Data URB |
|---|---|---|---|
| Dispatch to map | 34.8 | 3.8 | 32.7 to 34.7 |
| Map to core submit | 0.7 | 0.8 | 1.1 |
| Core submit to callback | 93.6 | 252.1 | 195 to 224 |
| Callback to IoCompleteRequest | 1.0 | 0.7 | 0.8 to 0.9 |

All 828,848 grants were inline and none deferred. Per command the UAS side
reads: submit to engine completion (x) 265, completion to next submit 184,
made of the adapter's IRP-to-DPC hop and retire about 17, the unit core's
done-to-callback step (d) 52, the file system's and I/O supervisor's turn 84
and the request-to-submit step (in) 30. There are 1.76 interrupt DPCs, 1.71
events per interrupt DPC and 3.00 MapDoneDpc runs per command; interrupt to
DPC is 10.2 us; the stamp costs 0.27 us (bus driver) and 0.02 us (UAS driver).

What it shows, item by item:

1. **Map pump (section 2): confirmed, about 31 us, and it is on the critical
   path; later built, measured at about 5 percent, and withdrawn.** The
   status URB, posted first, takes 3.8 us from dispatch to map.
   The command and data URBs take about 35 us each because both wait for the
   end of the posting context: the data URB maps in the status grant's
   MapDoneDpc and the command in the data grant's, which is queued from inside
   that DPC and runs right after it, about 2 us later. The two waits overlap
   and are not added: the cost is the command's 34.8 - 3.8, about 31 us. The
   command IU starts the device, so those 31 us are added to every command. The
   grant counter cannot see this (it counts the HAL's deferral only). Expected
   gain on the 64 KiB path was up to 31 us of 460, about 7 percent (140 towards
   150 MB/s). The built pump measured about 5 percent and was withdrawn.
2. **Transfer records, nodes, MDL, cancel lock, limit (sections 3, 4, 5):
   refuted as a cost.** The dispatch stamp is taken at URB entry, so the status
   URB's 3.8 us covers its allocation, MDL, limit, cancel stamp and the inline
   map. Map to core submit is under 1.2 us and callback to IoCompleteRequest
   about 1 us per URB. All three URBs together spend about 11 us dispatching,
   3 us submitting and 3 us completing: at most 2 to 3 percent. Do not code
   sections 3 and 5. Section 4 (accept a client MDL) stays a separate small
   change and is not a ranked gain.
3. **Interrupt moderation: not the difference, and the command's completion
   is not on the critical path.** The other stack's INF programs the same 40
   us. The command URB's 94 us (a 32-byte transfer) is the device fetching it,
   the moderation hold and the interrupt; nothing waits for it, because the
   status and data URBs are posted before it and the engine retires the command
   with the status. Moderation can hold the status event up to 40 us when it
   follows the data event's interrupt within 40 us; it applies equally to the
   other stack. A registry-only test with a short interval (16, 4 us) against
   a 160 control tells how much of the 252 us status interval it is.
4. **The 184 us inter-command gap: a closed sum, mostly not the bus driver.**
   The gap runs from the status IRP's completion to the next command's first
   URB send. In the UAS driver's phases (mean per command, us): the status
   URB's hop to retire and the engine's hop (dpc-engine 2.0) together about 6
   (the 14.6 us of irp-dpc is summed over the command, data and status hops
   and only the last lies in the gap), h 1.2, d 51.6, s 2.6, delivery 0.9, the
   operating system's turn (ios-turn) 83.9, in 29.5, p 4.1 and submit-send
   2.3: about 182 against 183.6 measured.
   - d runs from the engine's completion to the start of the DONE action in
     the calldown turn and stops before the payload copy. Its 52 us (longest
     167) is the turn's preamble before the first asynchronous request is
     taken: registering the side, the watchdog scan and the per-turn relative
     timer re-arm, which on Windows 98 can read the 8254-backed interrupt time.
     That is a hypothesis to stamp, not a reading.
   - in (acceptance to the turn's first take) holds the relay DPC's latency
     and the same preamble, so the preamble may be one cost that appears
     twice per command.
   - The payload copy is outside d: the read copy is the separate s step (5.5
     us on average, about 8 us at 64 KiB) and the write gather is inside p
     (4.1 us on average). Copying into the caller's buffer without it is kept
     out of this release by record 0089 sections 13 and 15, so it is not a
     ranked item here.
   - The operating system's turn (84) is not ours to split: the other stack's
     host gap is not measured.
   - Variant B removes the adapter hop that lies in the gap, about 6 us (1.3
     percent of 460), and variant C the hop in, up to about 30 (6.5 percent).
     Both are below the earlier reading's spread, and variant C could not
     act when its `direct=` count was zero, which the earlier pack did not
     collect.
5. **Size buckets.** The averages are dominated by 4 KiB commands only in
   the data URB's submit-to-callback interval (it carries the device's
   transfer time, about 100 us at 4 KiB and 250 us at 64 KiB). The
   dispatch, map and completion intervals do not depend on size, so items 1
   and 2 hold for the 64 KiB path as measured. The gap items (4) are per
   command and hold for every size.

Ranking by gain on the 64 KiB path (estimates from this reading; each needs
the Seq-only counters-on run to confirm):

| Rank | Item | Where | Estimated gain (us of 460) |
|---|---|---|---|
| 1 | Map the next queued URB in the same context after an inline grant, so the command IU maps at once (section 2, choice 1) | bus driver, every class | up to 31 |
| 2 | The turn preamble in d (side registration, watchdog scan, per-turn timer re-arm), to be stamped | UAS driver, IOS side | up to 52 |
| 3 | The request-to-submit step in (relay latency and the same preamble), variant C's target once `direct=` shows it can act | UAS driver, IOS side | up to 30; overlaps row 2 |
| 4 | The adapter hop (variant B's target) | UAS driver | about 6 |
| 5 | Interrupt moderation interval | registry | 0 to 40, to test |
| 6 | Dispatch, submit and completion work in the bus driver (sections 3 and 5) | bus driver, every class | up to 11 together; dropped |

Row 1 was built and measured (about 5 percent on the P14s Windows 98 SE UAS
path) and withdrawn before release by the maintainers, for the reasons in
section 2; it is not in the released driver and rows 2 to 6 are unchanged by
that.

Rows 2 to 4 sum to at most about 88 us (52 + 30 + 6) if the preamble is two
separate costs, and about 58 us if rows 2 and 3 share it, which would bring
460 us towards 370 to 400 us (170 to 160 MB/s). The other stack's 310 us
would then still need 60 to 90 us from the operating system's turn or the
device interval. Rows 2 to 4 are function-driver work in
rdc-usb-function-drivers; a split stamp of the preamble is the next reading
before choosing among them.
