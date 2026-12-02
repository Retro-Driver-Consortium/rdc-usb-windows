# 0125. Single-processor transfer and wait progress

Status: Agreed.

The xHCI door raises to DISPATCH_LEVEL for its forwarded control
submit and one-transfer cancel, as the URB path does. Both contract
calls are deferred-safe. On one processor the DPC cannot interrupt
either call while it is counted in Submitting. Allocation, waiting
and retirement in the door stay in work context. The EHCI door makes
both calls at PASSIVE_LEVEL. Its pinned core's table in
`src/ehci/hcehci.c` dispatches them to `UsbDlXferSubmit` and
`UsbDlXferCancelOne` in `src/common/rdcudev.c`. The core files staged
by `build-ehci.ps1` have no Submitting gate, so the xHCI door's reason
for raising to DISPATCH_LEVEL does not apply.

The line and message ISRs use the core's XhciIsr claim. The
release ISR follows xhciAdaptCtlInterrupt's forced-poll check.
It records the debt after the claim and before requesting a drain.
Setting the debt before the claim returns could let an already
queued DPC on another processor consume it and finish its drain
before XhciIsr clears IMAN.IE. The drain requested by the claim
could then run without the debt. The test ISR keeps its delivery
faults and records the debt after checking them. An already queued
kick or raised wake can take the debt. The DPC exchanges it once
at entry. Drains queued by a peek skip the peek, and poll delivery
uses its own peek.

On NT with more than one processor, a DPC entering while another
owns the deferred gate hands over both its drain request and, if
eligible, its peek request. The owner picks up both under DeferLock
and drains before the mode 4 judge and the peek, keeping the gate
through both.
xHCI98 runs XhciEventDpc before its peek and skips the re-arm peek
on a drain inserted by the peek itself (src/hcd_ctl.c, hcdIsrDpc).
The Windows gate preserves that ordering when an interrupt DPC
hands off to either a kick DPC or the timer DPC. The caller that
owns the gate stays counted by its DPC's existing release fence.
The host model inserts an interrupt DPC during a kick or timer
drain and checks that the judge and peek follow the requested
repeat pass and that the gate ends idle.

Only the ISR clears IMAN.IE, so only an interrupt drain has a
re-arm window. Kick, backstop and mode 4 stray-brake drains can skip
the peek unless they take interrupt debt. Under interrupt delivery,
xHCI98 also peeked after drains queued by the backstop,
HcdDrainPending, injection and the mode 4 stray brake (hcd_ctl.c,
hcd_inj.c and hcd_msgnt.c). Its drain queued by a peek skipped the
peek.

The enumeration detach checks its completion state under the
controller lock after a cancelled or timed-out wait, as core
record 0050 describes. The Windows host publishes ThreadRunning
clear under that lock after the join. The wait decision gives
cancellation precedence for every event. A host case drives the
decision with a signalled detach notification and cancellation.

The EHCI core gate yields for 1 ms after each unsatisfied kernel
wait. A signalled answer resets the counter. A normal NT kernel
wait blocks until satisfied. The bounds count consecutive early
returns from NTKERN on Windows 98, with one yield per return.

A periodic pass skips at 100 returns and retries at a later wake.
A request that can report failure stops at 600,000 returns and
answers STATUS_IO_TIMEOUT. Ten minutes of requested yields leaves
room for the global worker pass, which can include work on sixteen
controllers. In the synchronous door each controller can spend up
to five seconds waiting for one forwarded read per pass, up to
eighty seconds of the pass. The asynchronous design below removes
that hold. Its five-second deadline spans passes, with cancellation
and EP0 unlink as work under the gate. Enumeration, the separate
synchronous hub probe and control transfers still take time under
the same gate. Dispatch into other drivers can hold it without a
driver-defined wall-clock maximum. The large request bound limits
repeated early returns without using the worker's retry interval as
a timeout for requests.

An entry that can unwind returns failure at the limit (maintainers).
USB jobs fail their IRP and URB. Door queries release their counts
and Tree queries leave incoming relations untouched. START can fail
before publishing the controller or setting a devnode busy. The
already published takeover is armed with its existing interlocked
state change after opening the door.

At the limit, a device PDO answers CANCEL_STOP and CANCEL_REMOVE
with success. The corresponding query merely answers success and
sets no stop or remove state for cancellation to undo.

A device set-power request to Dx or a system set-power request
to S1 through S5 still passes down at the limit, with the usual
PoStartNextPowerIrp ordering. It skips the core suspend or stop.
For Dx the host still records and reports the device power state.
After the lower driver's D0 or S0 completion, a gate miss skips
the core wake step and preserves the lower status. A skipped
transition leaves the core's suspend and stop bookkeeping alone.
The power work item releases its rundown in each case. Gate
exhaustion by itself does not establish device failure.

Pending a retirement design, PnP stop and removal (including
RdcuEhciDoorCtrlRemove's gate entry before draining the door),
cleanup, and the final lifetime steps after publishing PnpBusy
still need their existing wait for ownership. The worker or the
door can reach those objects until their gated updates finish.
Retiring DMA alone cannot retire those software references. A log is
emitted once per held episode and outside the spin lock.

Host cases exercise the production gate with a scripted owner
and kernel answers. Each finite class skips with ownership intact
at its limit and succeeds just below it. A success between
sequences of unsatisfied answers resets the count. Caller cases
exercise the worker skip, door and Tree queries, USB work, PnP
cancellation and both directions of set-power, checking gate
ownership, counts and IRP disposition.

The xHCI event slice, cancellable sleep and idle timer worker
yield for 1 ms after an unexpected (neither signalled nor
timed-out) kernel wait answer. They return to the same clock,
cancel or stop check. Host cases check the delay on an unexpected
answer, the ordinary timeout and successful wake without a delay,
and the normal cancellation result.

The EHCI transfer event wait yields for 1 ms after an unexpected
kernel wait answer before polling again. A signal or ordinary
slice timeout returns directly to the poll. Only PASSIVE_LEVEL
may block. A checked build asserts if a higher-IRQL caller reaches
the block boundary, and the existing stall path avoids a blocking
call there. The host case checks retry order, status precedence,
normal timeouts, and the raised-IRQL guard.

Read the xHCI contract call sites against their IRQL requirements and
check both driver pins against the core's shutdown-wait readings.
Host cases check the door's source call sites, the DPC's peek
decision, and the EHCI gate's wait with unsatisfied returns.
Use single-processor guest readings for interrupt and poll delivery,
forwarded door reads during stop or restart, and EHCI gate contention.

## Forwarded EHCI hub reads across work passes

WorkerThread holds the core gate through WorkAll and the door's
service. UsbCtlWork services Clear TT Buffer before hub work,
which can report a new hold on a split endpoint. The old door
submits a client EP0 transfer and waits in that pass. The deferred
polls in its wait cannot clear the hold. The next WorkAll cannot
run until the five-second wait ends. The separate DoorReadHubDesc
probe uses the core's synchronous EP0 request and keeps its path.

Keep one forwarded descriptor read outstanding per started
controller across worker passes (maintainers). Each job uses the
existing door list, cancel routine and door counts. A separate
nonpaged transfer record owns its DMA. Only the core gate owner
reads or writes the host's active pointer and retired list. Core
callbacks run under that same gate, including nested calls while
submitting, and only record a result and wake the worker. They
take neither door nor cancel lock and never need an outer IRP.

### Ownership and transitions

- Queued. The builder links the door context under the cancel
  spin lock and door list locks. The cancel routine owns the outer
  IRP until one taker claims it under that lock. The context owns
  the receiver and controller door counts and the bounce buffer.
  It has one job reference still to be processed. It records an
  index and generation, with no reference keeping the slot live.
  DoorWalk can claim an unstarted job and drop that reference.
- Submitting. The worker takes the job under the door list lock,
  with a pass reference while on the submission stack. It checks
  the cancel routine still owns the outer request and checks the
  device index, live bit, generation and controller under the core
  gate. A missing device fails, and a suspended or stopped
  controller refuses without submitting. A close or cancel that
  follows the check may take the IRP while the worker is in submit.
  The transfer record carries the EP0 request and DMA. It is
  attached to the host's active pointer before submit and carries
  the job reference if admitted. The five-second deadline begins
  immediately before submit, using the contract's wrapping clock.
  A refusal gives the transfer record and DMA back and the worker
  claims the IRP if still available. An inline completion records
  its clock and result under the gate. The worker finishes it only
  after the submit entry returns.
- Outstanding. On accepted submit the core can use the transfer
  and DMA. The host owns its active pointer and the read keeps the
  job reference and thus both door counts. The slot can be retired
  or reused by the next WorkAll. Any later use of its pipe checks
  the live bit, generation, current host and EP0 identity under
  the gate again. The worker ends its pass after submission and
  lets the next eligible WorkAll clear the TT. Each pass checks
  the active read before admitting another hub job.
- Publishing. The worker checks completion and the five-second
  deadline on each eligible pass, or after an inline completion.
  Completion recorded by the deadline wins over that deadline.
  An absent or replaced device is reported as disconnected.
  The worker claims the outer IRP under the cancel spin lock and
  copies a successful result through the bounce buffer if it wins.
  Cancellation or a close that claims it first publishes its own
  status. Cleanup walks only that handle's contexts. A user cancel
  or DoorWalk can end the outer request while the transfer is
  still active. They wake the worker and never cancel the core
  transfer from the cancel routine or with a spin lock held.
- Retiring. On deadline, lost outer ownership or an explicit
  stop, the gate owner detaches the active pointer, requests
  cancellation for a live pipe whose identity can still be
  proved, and retains the transfer and DMA. Controller removal,
  stop and suspend leave pipe retirement to the core's transition,
  so a gone or unpowered controller gets no new unlink. A refused
  cancel or stale slot leaves retirement to the old pipe or
  controller.
  The job reference is dropped when the active pointer is cleared.
  A retired transfer has no IRP, door counts or device-slot
  reference. A late callback still uses its transfer record.
  The worker frees completed DMA only after the callback returns
  and subject to the existing rule for cancelled EHCI transfers:
  a callback can follow an unproven unlink, so keep that DMA until
  controller release. A read starts only when there is room for
  one more record on the four-entry retirement list. The release
  handles retired records after the core ends, honoring the
  allocator's halt-proven rule and leaving an explicitly kept
  transfer and its DMA intact.

### Close and rundown

Gate closure forbids a new job, while active service runs before the
door-admission check. DoorWalk uses its existing temporary reference and
never drops the active job's reference. Controller removal closes the
door, walks it and then ends the active read under the core gate before
draining the door count. Hub removal matches the receiver against every
active read under the core gate before draining its count. The receiver
can be orphaned before removal, so its current topology is insufficient
to find the old controller. A closed receiver cannot start a queued hub
read. These paths never wait for a transfer callback. Controller stop,
surprise removal and system stop end the active read under the core gate
before closing the core. Suspend fails a pending read before suspending
the controller. HcRelease ends any active read before releasing the
core, even if a prior stop did not retire the read. It leaves unlink to
the core and ends the job's door counts. After the core release,
RdcuEhciDoorRelease frees or retains retired records. Release never
waits on a service pass. A transfer or DMA buffer that the hardware may
still reach is retained even when the outer IRP and door counts end.

Exercise a TT hold injected after Clear TT Buffer, completion after the
next eligible WorkAll clears it, refusal and inline callback, completion
racing deadline and outer cancellation, cleanup, removal and host
release while a callback is pending, unproven unlink, and slot reuse.
Check that the outer IRP and door counts end once and DMA remains until
retirement. A guest reading needs a full-speed hub behind a high-speed
hub with a split error on the forwarded read.
