# 0023 - rdcuehci.sys collects its completions in the interrupt's DPC

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Written for roadmap question 580, decided by the maintainers: (a) (maintainers: "Interrupt DPC collects"). A design only: no code on the completion path is written by this record. Its questions (section 10) are roadmap questions 660 to 665, each decided under the maintainers' standing instruction by its recommended option; not by the maintainers' own choice. An independent review agreed with 660, 661, 663 and 664, and did not agree with 662 while the rundown of the DPCs at the unload was not proven; section 5.1 and question 665 answer it, and an independent review then agreed with 665 and with 662 as a design.

**Roadmap:** Phase 24, task 24.5; issues 0016 (`../issues/0016-me-usb-ehci-stick-read-not-queued.md`) and 0020 (`../issues/0020-me-hang-at-controller-disable-stick-mounted.md`). Numbers 0019, 0021 and 0022 are held by other branches' records; 0023 is the next free. The records 0021 (the study of WINUSB 1.4) and 0022 (the known issues read against it) named below were on branches when this was written and are on `dev` since.

**What it was written from.** This repository's `src/wdm/ehci` (`rdcu_ehci_pnp.c`, `rdcu_ehci_os.c`, `usbdi.c`, `rdcu_ehci_tree.c`) at `be307d0`; `rdcuxhci.sys`'s interrupt and its DPC (`src/wdm/rdcu_hcd_ctl.c`: `hcdIsr`, `hcdIsrDpc`, `hcdConnect` and the release); rdc-usb-core at `e5884ef` (`src/wdm/ehci/core.commit`), read only: `src/include/usbnt.h`, `src/common/usbxfer.c`, `usbhub.c`, `usbenum.c`, `usbdisc.c`, `src/ehci/hcehci.c`; `docs/gap-analysis/wdm9x.csv`; design records 0015 (sections 3.3, 5.4, 5.6 and 8) and 0016 (section 7); the test records `../testing/issue-0016-0020-after-0022.md` and `../testing/issue-0016-0020-dpc-watch.md`. rdc-usb-core's record 0052 and its code, read at its `dev` `bdb6a93`. WINUSB 1.4-pre, its author's pre-release archive (`../legal-provenance.md`), read only, nothing taken as text: `src/nt/src/wdmmain.c` (SHA-256 `fc513a4dd52abf9320f6dd15d6585c5be4867defa5729747ba0126e916281c6b`) and `src/nt/src/ntirq.c` (SHA-256 `f37207646a5eec4a503e008e8f09fc99d2adbc9dcc97b836d9a50da4fb05f205`), for section 1.1.

## 1. The state today, and what the first step read

The image connects no interrupt. `WorkerThread` waits 10 ms on its event, takes `CoreMutex`, calls the core's `UsbTick` (which calls `UsbPollAll`), makes the device layer's service and releases the mutex. At each stop of issues 0016 and 0020 whose memory was read, the stick's last request was completed at the controller and the worker was held by Windows ME inside its 10 ms wait, outside `CoreMutex`, so nothing collected the completion.

Question 580's first step, the report from a timer's DPC in the qemu flavour, gates this record. Its reading is `../testing/issue-0016-0020-dpc-watch.md`: **at each stop read the DPC ran through the whole stop, about once a second, while the worker neither woke nor ended a pass.** So a timer's DPC is run by ME in the stop. What that reading does not show: that the controller's interrupt is delivered in the stop, that a DPC queued from an interrupt handler is run in it as a timer's is, and that a completion collected there ends it. Section 9's readings do. Why ME holds the worker stays unread, and this record does not depend on it.

### 1.1 What WINUSB 1.4 does, and what it does not settle

Read in its source, not run. Its WDM host polls from a timer's DPC: `wdmmain.c`, `PollDpcRoutine` (line 941) calls `UsbTick` and arms the timer again, 1 ms ahead (`ArmTimer`, 933). 1.4-pre adds an interrupt's DPC beside it: `ntirq.c`, `Isr` (51) queues one image-wide `KDPC` whose routine (`IrqDpcRoutine`, 43) calls `UsbPollAll`. So there a completion is collected with no thread run, which is the part of issues 0016 and 0020 that this record is about. Record 0022 finds it solved there in part only, and so does this reading:

- Its DPCs take no lock of the host's: it has no `CoreMutex` (record 0022, section 2). Section 3 does not follow it, for the places section 8.3 lists.
- Its worker still serves ports, hubs, cancelled requests and the watchdog (`NtIrqService`, 162); section 8.6's list is the same.
- Its `Unload` (994) cancels the timer and waits for the worker; neither file waits for a queued or running DPC, `NtIrqDisconnect` (126) included, which record 0021 (its E8) notes as well. Section 5.1 is the rundown here.
- It is not a reading on Windows ME: on 98 and ME WINUSB's stack is its VxD with a WDM bridge (record 0022).

Two of its points are followed in this project's own form: polling kept beside the interrupt, and the controller's interrupts switched on only once the handler is connected (rdc-usb-core's record 0052, section 4.1 below).

## 2. What changes, in short

1. Each started controller's line is connected, shared, as record 0015, section 5.6 says (section 4).
2. The handler asks the core whether the interrupt is this controller's (`UsbInterruptController`) and queues one DPC, the image's only one for this (section 5).
3. The DPC calls `UsbPollAll` and nothing else of the core. The completions it collects run in it: the core's callback, `usbdi.c`'s `XferDone`, the class driver's completion routine, and the next request's start.
4. The DPC does so only while it holds the core's serialisation, taken without waiting: `CoreMutex` becomes a gate that a thread waits for and a DPC only tries (section 3). When a thread holds it, the DPC leaves a mark and the thread's release queues the DPC again.
5. The worker's poll stays as it is; a timer's DPC polls through the same gate when the worker has ended no pass for 100 ms (section 6).

`usbdi.c` does not change. Nothing new is asked of rdc-usb-core: its record 0052, on its `dev`, is what section 4 uses, and the pin moves to it first (question 663).

## 3. The serialisation (question 660)

### 3.1 What CoreMutex gives today

`CoreMutex` is a synchronization event used as a mutex. Every call of `UsbPollAll` in this image is made by a thread that holds it: the worker's pass; `OsEventWait`, `UsbCancelPipe` and the hub class's waits, reached from the worker or through `WdmRunInWorker`; the lifecycle entries. So today no completion callback runs beside code that only `CoreMutex` protects. Nothing states that guarantee and several places rest on it (section 8.3). A DPC cannot wait for the mutex, so collecting without it would remove the guarantee.

### 3.2 The gate

Changed by [design record 0291](0291-core-gate-in-order.md): waiting threads stand in a queue, each with its own event, and a release keeps the gate for the first. The text below is the gate as first built.

`CoreMutex` becomes a spin lock (`CoreGate`), a flag (`CoreHeld`), a flag (`CoreMissed`) and the same synchronization event, used as a wake alone.

| Operation | Steps | IRQL |
|---|---|---|
| `CoreEnter` | under `CoreGate`: when `CoreHeld` is clear, set it, done; else let the lock go, wait on the event with no timeout, test again. Then `CoreOwner` is this thread | PASSIVE |
| `CoreLeave` | `CoreOwner` cleared; under `CoreGate`: `CoreHeld` cleared, `CoreMissed` read and cleared; then the event set and, when `CoreMissed` was set, the DPC queued | PASSIVE |
| `CoreTry` (the DPCs alone) | under `CoreGate`: when `CoreHeld` is set, `CoreMissed` set, answers FALSE; else `CoreHeld` set, answers TRUE. `CoreOwner` is left NULL | DISPATCH |
| `CoreTryLeave` (the DPCs alone) | as `CoreLeave` without `CoreOwner`: `CoreMissed` is set by another processor's DPC, and the DPC is then queued again | DISPATCH |

- **No collection is lost between a failed try and a release:** the try's mark and the release's read of it are under one lock. Either the try finds the gate free, or the release sees the mark.
- **No wake is lost:** a synchronization event stays set until one wait takes it, each release sets it after it clears `CoreHeld`, and a waiter tests `CoreHeld` again after each wake. The waiter a set releases takes the gate or finds it taken, and whoever took it sets the event at its own release. A set left over with no waiter costs the next waiter one extra test.
- **`CoreOwner` stays NULL in a DPC,** so `WdmRunInWorker`'s test for "this thread holds it already" never takes the interrupted thread for the holder. At DISPATCH `usbdi.c`'s `Job` queues a work item and does not call `WdmRunInWorker`, so nothing on the DPC's path asks.
- **The gate's spin lock is innermost:** nothing is called under it. The event is set and the DPC queued after it is let go.

### 3.3 Why not collect without it

The alternative is to let the DPC call `UsbPollAll` whenever it runs and to repair each place that rests on `CoreMutex` (section 8.3). The core allows it ("UsbPollAll and the interrupt entries may run at the same time on another processor", `usbnt.h`), and on one processor, as on 98 SE and ME, most of those places are safe even so. But each repair is its own change in `usbdi.c` or the core, no reading here reaches the races on multiprocessor 2000 and XP, and one (the hub class freeing its block while its callback may run) is the core's. With the gate, a callback still never runs beside code under the gate, on any number of processors, and section 8.3's places stay as they are today.

### 3.4 What the gate does not do

A stop in which ME holds a thread **inside** the gate is not helped: the DPC marks and leaves. Where a stop's memory was read, the worker was in its wait outside the gate; whether some other thread held the gate in any of them was not read. The waits inside the gate that could be held so are `OsEventWait`'s, 10 ms at a time, during a synchronous control transfer, and the core's sleeps. Issue 0016's second high-speed hub sighting may be one (its record names it as a candidate, not established). The watch logs whether the gate is held (section 7), so such a stop would be seen for what it is. `OsEventWait` could give the gate up while it waits; that is section 3.3's change, and is not made.

### 3.5 Record 0021's E3, covered by the same gate

Record 0021, section 3 (E3), proposes that the worker, finding a pipe marked `Abort`, looks under `OsLock` at the transfers on the pipe and cancels only where one has `CancelSeen`; it rests on every caller of `UsbPollAll` holding `CoreMutex`, so that nothing completes between the look and the cancel. A DPC that polled without it would break that: a completion could end the cancelled request and start the next one between the look and `UsbCancelPipe`, and the next one would be aborted. With section 3.2 the premise holds as it stands, `CoreMutex` read as the gate: **every caller of `UsbPollAll` holds the gate, the DPCs included**, and while the worker holds it a DPC marks and leaves. The premise becomes a rule written at the gate.

| Caller of `UsbPollAll` | Holds the gate by |
|---|---|
| `UsbTick` in the worker's pass | `CoreEnter` |
| `OsEventWait` (`rdcu_ehci_os.c`, two calls) | its caller: the worker, a job through `WdmRunInWorker`, or a lifecycle entry |
| `UsbCancelPipe` (two calls), the hub class, the stop, the resume, `UsbControllerInterrupts` | the same |
| the interrupt's DPC and the timer's DPC | `CoreTry` |

The rest of E3 does not touch the gate: a cancel after the mark is cleared sets it again, and a class driver's thread submits without the gate (`Queue`), as it does today. If question 660 were answered (b), E3's remedy would have to be designed again; so the two are agreed together, and E3's code records, as record 0021 asks, that this table is the list of callers it was checked against.

## 4. The interrupt

### 4.1 Connecting it

At `IRP_MN_START_DEVICE` the FDO's translated interrupt resource (vector, IRQL, affinity, mode) is read as `rdcuxhci.sys` reads it. The order is that of rdc-usb-core's record 0052, section 9.2:

1. `UsbAddController`, `UsbStartController`: the controller starts masked, whatever the setting, and its poll acknowledges its causes.
2. The extension's `IntHc`, the handler's own pointer to the `USB_HC`, set; the line connected (`IoConnectInterrupt`, `ShareVector` TRUE, the context the FDO extension). Until the switch on, the EHCI handler claims nothing of the controller's, so another device's interrupt on the line is not claimed.
3. `UsbControllerInterrupts`: the causes enabled under the core's lock and inside `OsInterruptSync`, which this host supplies by `KeSynchronizeExecution` on the FDO's interrupt object; then one poll, under the gate that every start holds.

A line that is absent, not connected, or whose switch on is refused leaves the controller masked and polled, as today, with one log line; it does not fail the start. **Not at the pin** (question 663): at `e5884ef` the core's start writes `USBINTR` before it sets `Running`, with at least 5 ms of sleep between, and a cause raised there would be answered FALSE by `UsbInterruptController` and left asserted on a level-triggered line, its handler run again without end on one processor. So the interrupt waits for the pin to reach record 0052's code (rdc-usb-core's merge `87209ae`); the gate and the timer's poll (sections 3 and 6) do not need it and go first.

**The watchdog** is the core's `UsbIrqWatch`, called from the worker's pass with the handler's count of claims. It moves to polling a line that storms or is not delivered. It runs only when the worker does, so it does nothing in a stop of these issues, where section 6's poll serves.

### 4.2 The setting (question 661)

`RdcUsbUseInterrupts` is in record 0015, section 8's list and is one of the two names this host does not read today. It is then read from the driver key and the machine key as the others are, default 1, written by `rdcuehci.inf`, documented in `docs/using/` and held by `check-settings.ps1`; its page says what 0 does: no line connected, the controllers polled by the worker and the timer's DPC. It decides what the core builds (`IrqBuilt`, record 0052, section 3); whether a controller is live is decided by the switch on alone.

### 4.3 What the core does once it is switched on

`EhciInterrupt` claims and acknowledges only the causes it enabled (USBINT, USBERRINT, Host System Error; EHCI 1.0, sections 2.3.2 and 2.3.3). `EhciPoll` then no longer acknowledges them and takes a fatal error from the handler's note. Bulk, control and interrupt transfers complete with IOC as today; isochronous ones gain IOC on their last descriptor. A removed controller, which reads all ones, is answered FALSE and is found by the poll. `UsbPollAll` finds a completion in the descriptors, not in `USBSTS`, so a poll with no interrupt still collects it: a lost interrupt delays a completion to the next poll. A lost Host System Error is the exception, its only reader being the handler.

### 4.4 Suspend, resume, stop and removal

`IntSync`, `IntConnect` and `IntDisconnect`, stubs today, are given their bodies where record 0015, section 5.4 already calls them: `KeSynchronizeExecution` with the interrupt object before the device state is lowered; nothing connected or disconnected across an ordinary sleep, the live mode kept (record 0052, section 4.4). A restart after a lost sleep connects and switches on again; a connection that fails then leaves the controller polled. Whether record 0015, section 5.4.4, step 6.4, which stops the controller for a reason record 0052 removes, changes is that record's, left as it is here. In `CoreRemove` the order stands as its comment says it: `UsbStopController`; `IoDisconnectInterrupt`, after which no handler of this controller runs on any processor; `IntHc` cleared; `UsbReleaseController`; `UsbRemoveController`; the window unmapped.

## 5. The handler and the DPC

**The handler** (DIRQL): `UsbInterruptController(IntHc)`; a claim counted for `UsbIrqWatch`; FALSE returned when it says no; else the DPC queued as below and TRUE returned. It takes no lock and waits for nothing.

**One DPC for the image,** a static `KDPC`, not one for each controller: `UsbPollAll` polls every running controller, the DPC reads nothing of any FDO, and its storage lives as long as the image. It reads neither `Fdos[]` nor any extension (both are under `CoreMutex`).

**Queueing** (from the handler, from `CoreLeave` and from `CoreTryLeave`): `KeInsertQueueDpc`, refused once `DpcClosed` is set. It answers FALSE when the DPC is queued already. A DPC queued and not begun will poll after this, and one that has begun is off the queue, so the insert succeeds; no event falls between. There is no count of DPCs in progress: section 5.1 says why one would prove nothing.

**The DPC** (DISPATCH): when `DpcClosed` is clear and `CoreTry` answers TRUE, `UsbPollAll`, then `CoreTryLeave`. When `DpcClosed` is set, it does nothing but section 5.1's last run. It makes no class tick (none is set in this image), no `UsbdiService` and no tree service: the completions that need the worker wake it, as today.

**One pass, not a loop.** Completions a pass's own callbacks start raise their own interrupts. `usbdi.c` runs one bulk, control or interrupt request at a time on a pipe, so a pass copies at most one piece for each pipe and the isochronous requests that are due; above that stand the class drivers' own completion routines, as under any USB stack. A controller's failure is the long case: `EhciFail` waits up to about 2 ms for the halt, in 100 us steps, once for that controller.

### 5.1 The rundown, system by system (question 665)

**What has to be proven:** that when the unload returns, no DPC of the image is queued, dequeued and not yet entered, or between its last statement and its return, on any processor. A count cannot prove it: a count made on entry misses a DPC another processor has dequeued and not entered; a count made when queued still comes back before the routine's return; and a wait added to either is a margin.

**What the systems give** (the export tables of `NTOSKRNL.EXE` and `NTKRNLMP.EXE` on the media of `../gap-analysis/facts.md`, and `wdm9x.csv`):

| System | `KeFlushQueuedDpcs` | `KeSetSystemAffinityThread` | `MmGetSystemRoutineAddress` | Processors |
|---|---|---|---|---|
| 98 SE, ME | not registered | not registered | not registered | one |
| 2000 first release, SP3, SP4 | not exported | exported | exported | one or more |
| XP first release | not exported | exported | exported | one or more |
| XP SP3 | exported | exported | exported | one or more |

`KeNumberProcessors`, `KeGetCurrentProcessorNumber` and `KeQueryActiveProcessors` are not registered by 98 SE or ME either, so the one x86 image can import none of them, nor the routine that would find them, nor learn the count of processors from the kernel's own variable.

**2000 and XP (WDM 1.10 and later): the image is not unloaded.** (The question is asked once, at `DriverEntry`, by the use of the WDM version this file already has; record 0025 replaces that use.) Before the first timer is armed or the first line connected, `DriverUnload` is cleared, once and for the run. An image with no unload routine is not unloaded by the system (the DDK's `DriverUnload`: a driver without one cannot be unloaded), so no DPC can run in memory given back, on any number of processors, whatever the system's version or service pack. `rdcuxhci.sys` keeps its image loaded the same way when it has kept DMA memory (`src/wdm/rdcu_hcd_dma.c`, `HcdDmaKeepImage`). Each controller's own teardown stays whole: the disconnect waits for the handler, the DPC reaches no controller but through the core's table under the gate (section 8.4). What it costs: a driver file replaced on the disk is taken at the next start of the system, not at the next start of the device; and what the image holds with no controller started stays (its worker, its timer, the contiguous blocks, which the next start uses again).

**98 SE and ME (below WDM 1.10): unloaded, behind a last run.** They may load a new image at a later start of a device (design record 0001, section 6.6), so an image kept at every unload would be kept once for each; and they run one processor. The order at the unload:

1. Every controller has been removed, so every line is disconnected; the worker is told to end and waited for (below). From here nothing but the timer's own DPC queues anything.
2. **The timer's DPC.** The timer is one-shot, armed by `DriverEntry` (as is the watch's) and then only by its own DPC's run, as its last act. The unload sets `Closing` by an interlocked exchange and waits, with no bound, for an event that the first run to see `Closing` sets instead of arming the timer. That run is the last: no other is armed, queued or dequeued, since each exists only by the one before. No cancel and no removal from the queue is used, so nothing depends on what those prove of a timer or DPC on its way.
3. **The interrupt's DPC.** `DpcClosed` is set, then the DPC is queued once more by the unload itself (or is queued already: the insert answers FALSE), and the unload waits for an event that the run that sees `DpcClosed` sets. With every source gone, it is the last.
4. **The return.** The last run sets its event at DISPATCH_LEVEL and then returns. On one processor no thread runs until the processor's IRQL is below DISPATCH_LEVEL, which is after the DPC has returned to the system; so when the unload's wait ends, the routine is not running in the image. This is WDM's rule for DISPATCH_LEVEL, the one record 0013's test driver rests on for one processor (roadmap question 303), and nothing of `ntkern.vxd`'s is assumed beside it.

A timer whose DPC the system never ran again would hold that unload; no stop read had such a timer.

**The worker's end on 98 SE and ME (issue 0023).** The unload waited for the worker by its kept handle, and that wait, made after the worker was told to end, faulted 98 SE and ME (issue 0023; that the thread had ended by then was not read). There the unload waits for an event instead, and the event is the worker's last contact with the image: on its own stack it builds the frames of `KeSetEvent` and `PsTerminateSystemThread` and jumps to the first, which returns into the second (`WorkerEnd9x`). This is `rdcuxhci.sys`'s `HcdThreadEnd9x` (`src/wdm/rdcu_hcd_ctl.c`) without its trace and its flag form; its few lines of x86 assembly are new to this driver, and this record is the one `AGENTS.md` asks for them. On 2000 and XP the wait stays on the handle. It is built already, in both flavours, for the fault it removes.

The qemu flavour's watch follows this section now: its timer is one-shot and ends by its last run, and it clears `DriverUnload` on 2000 and XP. What was read of it is `../testing/issue-0016-0020-dpc-watch.md`, "The unload": its last run on 98 SE and ME, the image loaded again after it. The kept image of 2000 and XP is argued and not read.

**Not used, and why:** `KeFlushQueuedDpcs` found at run time would need `MmGetSystemRoutineAddress`, which the image cannot import, or the helper `xhcihlpr.sys`, which is not part of this driver, and would leave 2000 and XP's first release without it; a visit to each processor by `KeSetSystemAffinityThread` is as out of reach; a count of processors read from the registry to keep the unload on one-processor NT systems rests on a key and not on a call. WINUSB 1.4-pre has no rundown (section 1.1).

## 6. The fallback (question 662)

On VMM, quiet deferral pauses worker passes and sets the timer interval
to one second until the worker observes KERNEL32INITED (record 0081,
section 7). After that, and on NT from load, the worker polls every 10 ms: it finds port changes and what a lost interrupt left, and serves where no line is connected. But the worker is what ME holds, so where no line is connected, or the line's interrupt is not delivered in a stop, its poll alone would leave the stop as it is. Question 662 therefore takes the reading's own evidence: **a timer's DPC, its timer armed again by each run for 10 ms later, polls through the same gate when the worker has ended no pass for 100 ms.** Its cost while the worker runs is one subtraction. A timer's DPC is the one part of this design whose running in the stop has been read. DriverEntry arms the timer through PollStart after the worker exists. The timer keeps running for as long as the image is loaded; its end is section 5.1's. In an ordinary run it does nothing, and section 9's counters tell its passes from the interrupt's.

`WatchPassMs`, today the qemu flavour's, becomes the release image's `WorkerPassMs`, one aligned `ULONG` written by the worker and read by the DPC with no lock.

A worker held inside a pass (a long synchronous transfer) also ages past 100 ms; the timer's DPC then finds the gate held, marks and leaves, and the release queues the interrupt's DPC once, which is harmless.

## 7. The watch

The qemu flavour's report stays and gains the counts of handler claims, of collecting passes by source (interrupt, release of the gate, timer), of passes that found the gate held, and, when it reports a stall, whether the gate is held and by which thread. They are section 9's evidence and are in no release image.

## 8. The audit question 580 requires

### 8.1 IRQL, by function

| Function | Runs today | Needs | In the DPC |
|---|---|---|---|
| `UsbInterruptController`, `EhciInterrupt` | not called | interrupt context; no lock; a register read and write | the handler |
| `UsbPollAll`, `DoneTake`, `DoneRun`, `RunCompletions`, `UsbTtClearTake` | under the mutex in a thread; the core's part at DISPATCH under `OsLock` | at most DISPATCH; `OsLock`; `OsWakeWorker` | yes |
| `EhciPoll`, `CheckQh`, `IsoPoll`, `EhciFail`, `FailPipe`, `UsbXferDone`, `UsbTtClearReport` | under `OsLock` | under `OsLock`; `EhciFail` stalls up to about 2 ms | yes |
| `XferDone`, `Finish`, `Pump`, `StartReq`, `BufGet`, `BufPut` | under `UdLock`, so at DISPATCH already | DISPATCH; `RtlCopyMemory`, `IoSetCancelRoutine`, `ExFreePool` of nonpaged pool | yes |
| `CompleteList` (`IoCompleteRequest`) | mostly PASSIVE in the worker; at up to DISPATCH from `CancelIrp` and `Queue` | at most DISPATCH | yes; section 8.5 |
| `UsbSubmit`, `EhciSubmit`, `IsoSubmit` | under `UdLock` from `StartReq`, in any thread | `OsLock`; descriptor writes | yes |
| `SyncDone`, `HubIntrDone` (the core's callbacks) | under the mutex | `OsEventSet` and `OsLock`; flags and `OsWakeWorker` | yes |
| `OsLock`, `OsEventSet`, `OsWakeWorker`, `OsNotifyChange`, `OsTimeMs`, `OsLogStr` | at most DISPATCH as each states | spin locks, `KeSetEvent`, `DbgPrint` | yes |
| `UsbCancelPipe`, `UsbClosePipe`, `UsbResetPipeToggle`, `UsbClearHalt`, `EhciCancel`, `EhciPipeClose`, `EhciPipeReset` | worker or a job | PASSIVE: they sleep (`OsSleepMs` stalls above PASSIVE) | never |
| `OsEventWait`, `BufRefill`, `OsDmaFree`, `OsUnmapMmio` | worker, a job or a lifecycle entry | PASSIVE | never |
| `UsbdiService`, `ReapRetired`, `AbortPipe`, `ClosePipes`, `RdcuEhciTreeService`, `NodeDelete`, the lifecycle entries | under the mutex in a thread | PASSIVE | never |

`XferDone`'s copies into the class driver's buffer are made today with `UdLock` held, so at DISPATCH; a raw `TransferBuffer` has to be nonpaged today as it will after. Nothing there changes. The functions of `usbdi.c` and the core named here state no IRQL of their own where they arrived without one; the code step adds the statements in this repository's files (task 2.10).

### 8.2 Locks

The order on the path: `CoreHeld` (the gate, tried and never waited for in a DPC), then `UdLock`, then `OsLock`, then the host's `DmaLock`, `LogLock` or `TimeLock`. No path takes `UdLock` with `OsLock` held: callbacks run after `OsLock` is let go. `IoCompleteRequest` is called with no spin lock held. The cancel spin lock is never held together with `UdLock` (`CancelIrp` lets it go first; `Finish` uses the interlocked `IoSetCancelRoutine`). `CoreGate` is held for a few instructions and nothing is taken under it.

A class driver's completion routine called in the DPC runs with the gate held. It may submit (`Queue`, `Pump`, `StartReq`: `UdLock` and `OsLock`, no gate), cancel (`CancelIrp`: the same), or send a configuration or pipe request, which at DISPATCH is queued as a work item and waits for the gate in its own thread. None waits in the DPC, so the gate held there cannot deadlock. Another processor's thread in `CoreEnter` waits at PASSIVE for the DPC to end, and the DPC needs nothing of that thread.

**A change from today:** a completion routine called in the thread that owns `CoreMutex`, at PASSIVE, has its configuration requests run inline. Called from the DPC they are queued and the caller gets `STATUS_PENDING`, as it does today when it calls at DISPATCH.

### 8.3 What rests on CoreMutex alone, and stays protected by the gate

Each of these would become a race if the DPC collected without the gate (section 3.3). With it each is as today. They are listed so that the gate is not loosened without them. They were read from the code; none was reproduced.

- **A pipe slot's reuse.** `ClosePipes` closes a pipe and clears `Used`; `OpenIface` later zeroes the slot. A late `XferDone` on it would change the new pipe's `Active` and `Wait`. `UsbCancelPipe` does not wait for a callback another processor's poll collected.
- **A submit beside a close.** `ClosePipes` drains `Wait` after `UsbClosePipe`; a completion between can start the next request on an endpoint queue head that `EhciPipeClose` is freeing without the lock. `CloseAllW` sets no flag that stops it. A form of this on one processor exists today, inside `UsbCancelPipe`'s own poll, and is not changed by this record.
- **The hub class's block,** freed in `HubDetach` after the status pipe's close while `HubIntrDone` may still run.
- **`UsbdiService`'s unlocked reads:** `Ep0[i].Active` and its `Synth`, a pipe's `Abort` and `Used`; `Detach`'s read of `Ep0[i].Active`.
- **`f->Dead` and `f->Dev`,** written with no lock by `Detach`, `FreeW` and `UsbdiService`; the pipe state written at a close (`Opened`, `HcPriv`).
- **`Hc->Running`,** written with no lock at the stop.

Not protected by the mutex today and not after: a submit from a class driver's own thread (`Queue`), which has never held it.

### 8.4 Lifetimes

| Object | Freed or reused by | Why the DPC does not outlive it |
|---|---|---|
| The IRP and `UD_REQ` | `Finish`, under `UdLock`; the IRP completed after it, or by the worker from `Cancelled` when a cancel won | one owner: the cancel handshake (`IoSetCancelRoutine`, `DriverContext[0]`) is under `UdLock` and is the same at DISPATCH |
| `UD_FUNC` and its pipes | `DestroyFunc`, from `ReapRetired` or `FreeW`, under the gate, at `Pending` 0 | `XferDone` holds `UdLock` from before `Finish`'s decrement to after `Pump`, and `DestroyFunc` takes `UdLock` to unlink; and neither runs beside the DPC, which holds the gate |
| The core's `USB_PIPE` and queue head | `UsbClosePipe`, under the gate | the gate |
| `USB_DEV` | never freed; its slot reused under the gate, `Gone` set first | the gate; `UsbSubmit` reads `Gone` under `OsLock` |
| The hub class's block | `HubDetach`, under the gate | the gate |
| A devnode (PDO, tree node) | `NodeDelete`, the worker | the DPC touches none; a request sent to it holds its own reference, as today |
| `USB_HC` and its schedules | `UsbReleaseController`, `UsbRemoveController`, under the gate | the DPC reaches controllers only through the core's table under `OsLock` and holds the gate for all of its pass, so the stop's `UsbXferDrain` finds none of its runs in progress. The handler reaches it through `IntHc` and is disconnected first |
| The register window | `OsUnmapMmio`, after the removal | as above |
| The FDO extension, `IntHc`, the interrupt object | `IoDeleteDevice`, after `CoreRemove` | `IoDisconnectInterrupt` returns after the handler has; the DPC reads none of it |
| The `KDPC`, the timer, the image | the unload, on 98 SE and ME alone | section 5.1: not unloaded on 2000 and XP; a last run on 98 SE and ME |
| A controller kept (`DmaKept`, record 0015, section 5.4's rows) | never | the interrupt is disconnected on those paths before the keep (`RDCU_EHCI_STEP_DISCONNECT`, and `CoreRemove`'s order), so no handler runs for a controller the core still holds |

### 8.5 What class drivers see

Completions arrive at DISPATCH in an arbitrary thread, where today most arrive at PASSIVE in the worker's. WDM lets a lower driver complete at DISPATCH, and a class driver has to take it; what each class driver of these systems does with it is not read here. Record 0016 made no promise of PASSIVE completion. Section 9 reads the class drivers this project has readings of.

### 8.6 What stays tied to the worker

Stated so that a later stop is not misread; each is as today. A cancel of a request on the wire (`UsbCancelPipe` sleeps); the completion of a request cancelled before the wire (the `Cancelled` list); a stalled pipe's reset and the default pipe's retry; a request that waited for a transfer buffer when none was free (`BufRefill` is PASSIVE); ports, hubs and enumeration; a class driver's configuration or pipe request, which runs in its own thread or a system worker's. In the stops read, what waits is the status block after a completed command block: the class driver's completion routine submits it, and its start is wholly in the DPC when a transfer buffer of its class is free.

Question 664: whether the DPC also completes the `Cancelled` list (it needs `UdLock` and `IoCompleteRequest` alone). Not in this record's code.

## 9. Tests

**Host tests** (`tests/host`, MSVC 6.0): the gate's four operations as pure code in `rdcu_ehci_pure.c` (held, missed; each call answers what to do: take, wait, set the event, queue the DPC), with the interleavings enumerated: a try that fails and the release that follows; a release between a waiter's test and its wait; two waiters; a DPC's release with a mark from another processor; no sequence that ends with the mark set and nothing queued, nor with a waiter and no wake owed. The same for the last run: a close before, between and after a queueing, the event set exactly by a run after which none is queued. The suites that build these files are run unchanged.

**Builds:** both flavours; the import list gains `IoConnectInterrupt`, `IoDisconnectInterrupt`, `KeSynchronizeExecution` and `KeInsertQueueDpc`, and `KeInitializeDpc`, `KeInitializeTimer` and `KeSetTimer` move from `qemu` to `all`. Each is registered by 98 first edition, Second Edition and ME in `docs/gap-analysis/wdm9x.csv`; each is read in the export table of 2000's first release when its row is written. The settings and text checks.

**Emulator readings, on Windows ME, as `../testing/issue-0016-0020-dpc-watch.md` ran its trials** (QEMU, TCG, new overlays, the stick's first plug):

1. The gate alone, no interrupt and no timer's poll: no change of behaviour; one trial of each kind.
2. With the timer's poll and no interrupt (`RdcUsbUseInterrupts` 0): at least as many trials as the watch's reading had. Read from the counters: whether the worker is still held, and whether the request completes while it is.
3. With the interrupt: the same; and on the ICH9 set, where the line may be shared with a companion. Read: handler claims and DPC passes in and out of a stop, the companion's devices still served, the interrupt trace for a line held asserted.
4. A stop that is still seen: the watch's report of whether the gate was held.
5. Suspend and resume, disable and enable, the controller's removal with the stick moving data, as record 0015's readings of them; the unload and load again on ME and 98 SE by the removal of the devnode and a rescan, repeated; on 2000 and XP the disable and enable and an uninstall and reinstall with the image kept loaded, with more than one processor on XP.

**Regression:** Windows 98 SE, 2000 and XP: the stick, the keyboard and mouse, the composite device and the audio device as `../testing/rdcuehci-dev-readings.md` and the later records read them; XP with more than one processor in QEMU for the gate.

The watch's reading gives a rate of stops; the change is called a fix only against enough starts for that rate to have shown, the number stated.

## 10. Questions

Each is decided under the maintainers' standing instruction by its recommended option, an independent review agreeing (with 662 as a design); not by the maintainers' own choice.

- **660. How a DPC collects under CoreMutex's serialisation.** (a) `CoreMutex` becomes a gate a thread waits for and a DPC only tries, with a mark that makes the holder's release queue the DPC again (section 3.2); (b) the DPC collects without it and each place that rests on it is repaired in `usbdi.c` and the core (section 8.3); (c) the event kept, the DPC trying it with `KeWaitForSingleObject` and a zero timeout. Recommended: (a): it keeps the guarantee on any number of processors with no change in `usbdi.c` or the core; (c) is the same idea, needs a missed mark all the same, and rests on 98's and ME's `ntkern.vxd` taking such a wait in a DPC, which has not been read.
- **661. The default of `RdcUsbUseInterrupts` for `rdcuehci.sys`.** (a) 1, written by `rdcuehci.inf`, a line that cannot be connected polled; (b) 0, the interrupt to be asked for; (c) 1 on 98 SE and ME, 0 on 2000 and XP. Recommended: (a): the maintainers decided that the interrupt's DPC collects, and one path on every system is the one that gets read.
- **662. Whether the fallback has a poll that does not need the worker.** (a) A timer's DPC every 10 ms that polls through the gate when the worker has ended no pass for 100 ms (section 6); (b) the worker's poll alone, as `rdcuehci.sys` polls today. Recommended: (a): where no line is connected the worker's poll is what stops, and a timer's DPC is the thing read to run in the stop.
- **663. What the interrupt waits for in rdc-usb-core** (section 4.1). (a) The pin moved to its record 0052's code, whose start is masked and whose host switches the interrupts on after the connect, the gate and the timer's poll going first on the pin as it is; (b) the interrupt on the core as pinned, the handler claiming an interrupt of a controller that is starting. Recommended: (a): (b) would claim another device's interrupt on a shared line and needs the host to read the controller's registers, which is the core's work.
- **664. Whether the DPC also completes the `Cancelled` list** (section 8.6). (a) Not now; (b) yes. Recommended: (a): it changes what the cancelled path guarantees (issue 0022 was found there) for a case no stop read has shown.
- **665. The rundown of the DPCs at the unload** (section 5.1). (a) On 2000 and XP the image is kept loaded from the first DPC that could be queued; on 98 SE and ME, one processor, a last run that the unload waits for; (b) the image kept loaded on every system; (c) a count and a wait, as `rdcuxhci.sys`'s controller DPC has for its extension; (d) `KeFlushQueuedDpcs` where it is exported, through the helper, and (a) elsewhere. Recommended: (a): (c) is not a proof; (b) keeps one image more for each load on 98 SE and ME, where the last run is a proof; (d) adds a dependency on another driver for the service packs of XP that export it, and (a) is needed beside it.

## 11. The order of work

1. This record and its reading. No code on the completion path. Record 0021's E3 may be built before or after step 2; before it, it rests on `CoreMutex` as today.
2. The gate, as a change of its own, with its host test and reading 1.
3. The timer's poll through the gate, with reading 2.
4. The core pin at record 0052's code (question 663); then the interrupt: the setting, the connect and disconnect, the handler, the DPC; readings 3 to 5.
5. The regression readings, then issues 0016 and 0020 brought to what was read.

Steps 2 and 3 alone may end the stops; step 4 is the maintainers' decision all the same and follows.

## 12. Steps 2 and 3 as built

Built in `src/wdm/ehci/rdcu_ehci_pnp.c`, with the gate's operations as pure code in `rdcu_ehci_pure.c` (`RdcuEhciCoreGateEnter`, `RdcuEhciCoreGateTry`, `RdcuEhciCoreGateLeave`, `RdcuEhciTimerPolls`) and their host test in `tests/host/test_ehci.c` (`test_gate`). Where the code differs from the sections above, or the code since the record was written changes what they say:

- **Steps 2 and 3 are one change.** The gate and the timer's poll were built and are read together, so section 9's reading 1 (the gate alone) has no image of its own; the gate's behaviour without a DPC holding it is the host test's.
- **What the DPC polls.** Since the device layer moved onto rdc-usb-core's host contract (that repository's record 0056, step 9), the poll is `RdcuEhciPollAll`, each running controller's `RdcuCtlDeferred`, in place of the seam's `UsbPollAll`. It reads `Fdos[]` and each host's state, which section 5 said the DPC would not; every writer of both holds the gate, and the DPC reads them only while it holds the gate, so section 8.4's lifetimes stand with the gate as their reason. `RdcuEhciInDeferred` answers TRUE for the thread a DPC interrupted while the DPC polls; its one caller, `usbdi.c`'s `Job`, queues its work whenever the IRQL is above PASSIVE_LEVEL, so the answer changes nothing there.
- **The timer is armed at `DriverEntry`,** once the worker exists, not at the first controller's start, and on 2000 and XP the unload routine is cleared there (section 5.1): the image loads only for a controller, and the qemu flavour's watch was already armed there.
- **The unload's close of the poll DPC and its last queueing are one step at DISPATCH_LEVEL** (a spin lock of their own, `PollLock`): a run queued earlier and run between the two would see the close, set the event and leave the unload's own queueing to run after the unload had returned. The host test's model of the rundown found that order when the two were separate steps.
- **Not done:** the IRQL and lock statements section 8.1 asks of `usbdi.c`'s functions on the completion path; `usbdi.c` is an arrival file whose differences from WINUSB 1.4 are held to its permitted regions, and its statements are task 2.10's, file by file.
- **Read:** `docs/testing/issue-0016-0020-gate-and-timer-poll.md`, emulator readings on Windows ME on `usb-ehci`: issue 0020's stop at `E0CM.EXE`'s disable in 0 of 8 trials with this image and in 4 of 4 with `dev`'s; issue 0016 seen in neither, so not compared; whether the timer's poll ran in the trials not read, the watch reporting only a worker held for 5 s.

## 13. Step 4 on the host contract: the interrupt, on every controller type and system

**What asks for it.** A field report on Windows 98 SE (issue 0095, `../issues/0095-w98se-ehci-bulk-only-throughput.md`): a USB 2.0 stick on a VIA EHCI under this driver reads and writes at about 1.5 MB/s, against 15 MB/s on the same machine's xHCI under `rdcuxhci.sys`. Every Bulk-Only command takes about 31 ms at 4 KB, three transfers, each completion found by the worker's next 10 ms poll. The maintainers decided that step 4 of section 11 goes into the release in progress, on every controller type the image drives (maintainers, as relayed: "option B, the full record 0023 interrupt connection, into 0.1.8.0"; then "Include all three controller types and the 95/NT 3.x/NT 4.0 connection paths"). The worker's poll and the timer's poll stay as the fallback.

**What changed since sections 4 and 5 were written.** The image now runs rdc-usb-core through its host contract (`rdcuhost.h`; that repository's record 0056, step 9). The seam names of sections 4 and 5 map as follows: `UsbInterruptController` is `RdcuCtlInterrupt`, `UsbControllerInterrupts` is `RdcuCtlDelivery`, `OsInterruptSync` is `RdcuSvcIrqSync`, and `UsbPollAll` is `RdcuEhciPollAll` (each running controller's `RdcuCtlDeferred`). Question 663's precondition is met at the pin `src/wdm/ehci/core.commit` names. Each of the three cores starts masked: the EHCI core writes `USBINTR` 0 before `RDCU_STEP_BEFORE_ENABLE` and enables `USBINT`, `USBERRINT` and Host System Error only in its `IrqStep` (`USB_IRQ_ON`), reached by the switch inside `RdcuCtlStart` for a line start. The UHCI and OHCI cores have the same entries (`UhciCtlInterrupt`, `UhciCtlDelivery`, `OhciCtlInterrupt`, `OhciCtlDelivery`, each with its `IrqStep`). UHCI's PCI part is `USBPIRQDEN`, bit 13 of `LEGSUP` (UHCI 1.1, section 5.2.1). Each core's descriptors raise the interrupt only where the start asked for it (`IrqBuilt`, from `RDCU_START.IrqMode`). rdc-usb-dos's DOS host already starts these three cores `RDCU_IRQ_LINE` (its `src/dos/rdcuhcc.c`). So no change to rdc-usb-core is needed.

### 13.1 The setting

`RdcUsbInterruptMode` is read as the image's other values are, with the default in section 13.11. It is written by `rdcuehci.inf` (98 SE to XP) and `rdcuehcw.inf` (95 and NT 3.1 to 4.0, under rdc-winwdm), documented in `docs/using/settings-ehci.md` and `settings.md`, and held by the settings check. With `2`, the start is `RDCU_IRQ_NONE` and nothing is connected, as today.

### 13.2 The start, the connection and the switch on

For each controller, under the gate, in `HcStart`:

1. **The grant.** The translated interrupt descriptor (vector, level, affinity, `CM_RESOURCE_INTERRUPT_LATCHED`, share disposition) is kept on the FDO as `rdcuxhci.sys` keeps it (`hcdParseResources`). `StartInterruptGrant` already finds the descriptor for the start-failure record. A message descriptor, or none, means no line.
2. **The connection.** With the setting enabled and a line granted, publish `IntCtl` and connect with the FDO's ISR gate closed. `IoConnectInterrupt(&Ext->Interrupt, Isr, Ext, NULL, vector, level, level, mode, shared, affinity, FALSE)`. `ShareVector` is TRUE when the grant is shared, as `rdcuxhci.sys` gives it, on every system. On 98 SE and ME the call is NTKERN's. On Windows 95 and NT 3.1 to 4.0 it is rdc-winwdm's: on 95, VPICD with one virtualisation per IRQ and the hosted handlers of a shared line called in turn (rdc-winwdm `src/kernel/vxd_irq.c`, its record 0120, section 3.6); on NT, the kernel's own call. An EHCI and its companions, all driven by this image on 95 and NT, each connect their own object on the shared line.
3. **The start.** Call `RdcuCtlStart` with `RDCU_IRQ_LINE` only after a successful connection. A refused connection is logged once and the start uses `RDCU_IRQ_NONE`, which builds a polled controller. The host leaves the ISR gate closed at `RDCU_STEP_BEFORE_RESET`. The masked bring-up precedes the switch on. At `RDCU_STEP_BEFORE_ENABLE`, the host arms the connected FDO's ISR. The core then switches on delivery inside `RdcuCtlStart`.
4. **The result.** `RDCU_OK` on a line start means the core has switched delivery on. If the core fails the start, the host clears the ISR gate, disconnects and waits out the ISR, then closes and releases the controller as required by the failed-start handshake.

The handler is connected before the core applies its mask at start. In the rare case that another device asserts a level-triggered shared line in that window, the kernel calls the gated ISR. The ISR declines the interrupt by design.

A lost-sleep restart uses the same `HcStart` sequence after closing and releasing the previous start.

### 13.3 The handler and the DPC

**The handler** (DIRQL, the interrupt object's lock held by the kernel, none of this driver's). With the FDO's gate closed it returns FALSE. With the gate open it reads the FDO's `IntCtl`, the controller handle published before the connection and cleared only after the disconnect. When `RdcuCtlInterrupt(IntCtl)` answers FALSE, the handler answers FALSE. Otherwise it counts a claim and queues `PollDpc` (`PollQueue`, the one image-wide DPC of section 5, already built for the gate's missed marks), then answers TRUE. At DIRQL, `RdcuSvcKick` sets no event. The claim relies on the ISR's queued DPC.

**The DPC** is `PollDpcRoutine` as built: `CoreTry`, `RdcuEhciPollAll`, `CoreRelease`. When the gate is held, the mark makes its holder's release queue the DPC again (section 3.2). The completions and the next request's start run in it, as section 12 already reads them for the release's and the timer's polls.

**`RdcuSvcIrqSync`** becomes `KeSynchronizeExecution(Ext->Interrupt, ...)` while an object is connected, and stays a direct call otherwise. **`RdcuSvcDeliveryPolled`** marks the FDO's delivery as polled if a core reports that it has switched to polling (section 13.9). The worker handles that notice under the gate as described in sections 13.10 and 13.11.

### 13.4 Suspend, resume, stop, removal, shutdown

- `IntSync` (after a suspend's `RDCU_OK`, before the device state is lowered): `KeSynchronizeExecution` with a routine that does nothing. A handler already running on another processor has then returned, and the core's suspend has masked the enables. Across an ordinary sleep the line stays connected and the live mode is kept (section 4.4).
- **History (superseded by section 13.11):** When suspend answers `RDCU_E_NOT_SUPPLIED`, the host stops and releases the controller in D0 under `CoreMutex`, whether started with LINE or NONE. The ordinary stop cancels and drains work, masks a connected line before stopping, and disconnects before close. Release follows close. A safe stop and release leave a restart owed at the completed device D0. If either cannot prove release of DMA, the memory stays kept and the FDO is reported failed at wake.
- **History (same former path):** The pending device restart is distinct from the system-only sleep stop, which suppresses the D0 request at S0. With a pending device restart, S0 still requests D0. Only a successful device D0 can start it again, after checking the PCI header. The start reconnects according to policy and the hub and devices are enumerated as after lost state.
- Before stopping a present controller with a live line, including the host stop after a suspend failure, the host calls `RdcuCtlDelivery(ctl, RDCU_IRQ_NONE)` under `CoreMutex` with the interrupt object still connected. Under core contract 0.41 this requests a verified register mask under interrupt synchronization and a verified PCI PIRQ mask for UHCI. The host keeps the handler through the stop. It requests final NONE after each present stop, including suspend failure and the internal stop on resume LOST or FAILED, even if the controller started polled. OK proves the source masks and GONE permits disconnect. Mandatory teardown retries once on any other answer, with interrupt exclusion available. If the retry still gives neither OK nor GONE, the host reports its result before disconnect and close. A stop as gone skips the delivery calls.
- `IntDisconnect` clears the ISR gate before `IoDisconnectInterrupt`. On return no handler of this controller runs on any processor. `IntCtl` is then cleared. In the stop order this is step 4, after `RdcuCtlStop` and before `RdcuCtlClose`. The failed-start handshake also disconnects before closing.
- A queued power work item keeps its IRP and rundown reference while it waits for `CoreMutex`. It serves the core under the gate, then releases the gate before forwarding or completing the request.
- `HcStart` reconnects before starting a controller again, as in section 13.2.
- The unload (section 5.1) is unchanged. Every line is disconnected before the worker ends, because every controller has been removed. The poll DPC's last run is the existing one.

### 13.5 What each system gets

| System | Image | Connection | Controller types |
|---|---|---|---|
| 98 SE, ME | `rdcuehci.sys` (`rdcuehci.inf`) | NTKERN `IoConnectInterrupt` | EHCI (the companions keep Windows' own drivers) |
| 2000, XP | `rdcuehci.sys` (`rdcuehci.inf`) | the kernel's | EHCI |
| 95 | `rdcuehci.sys` under rdc-winwdm (`rdcuehcw.inf`) | rdc-winwdm's, VPICD | UHCI, OHCI, EHCI |
| NT 3.1 to 4.0 | `rdcuehci.sys` under rdc-winwdm (`rdcuehcw.inf`) | rdc-winwdm's, the kernel's | UHCI, OHCI, EHCI |

On 2000 and XP the image is already kept loaded (section 5.1). On 98 SE and ME the unload's order is unchanged.

`RDCUMSBV.VXD` (rdc-usb-function-drivers' record 0049, section 13; this repository's record 0075) is not changed. Its polled host serves the boot disk from its `Device_Init` until this driver's take-over notice, polling inline with no timer step (`src/vxd/msbv/rdcumsbh.c`, `BH_WORK_BUDGET_MS`). After the take-over the boot disk is served through this driver, which this section speeds up.

### 13.6 Imports

`IoConnectInterrupt`, `IoDisconnectInterrupt` and `KeSynchronizeExecution` join `scripts/imports/rdcuehci.sys-x86.allow`. `rdcuxhci.sys` already imports all three on the same systems (`scripts/imports/rdcuxhci.sys-x86.allow`). `KeInsertQueueDpc` is there already.

### 13.7 Tests and readings

**Host tests** (`tests/host/test_ehci.c`, with each decision as pure code in `rdcu_ehci_pure.c`, each held by a test with an altered copy that fails):

- line eligibility from the setting and grant, and the start mode from the connection result;
- the connection's arguments from the descriptor (mode and share);
- connect before start, ISR arming only at `RDCU_STEP_BEFORE_ENABLE`, and disconnect before close on failed start;
- the packed UHCI port window and its access bounds;
- `RdcuSvcIrqSync`'s choice;
- host observation without a delivery request during silence or a storm, containment before disconnect on the core's polled notice, timed retries of explicit LINE restoration, and final NONE status handling and retry before close, with or without a connected handler.

**Builds:** both flavours, the import check and the settings and text checks.

**Emulator readings**, each on the release flavour and the qemu flavour, with QEMU's Bulk-Only trace (`../testing/`, the stress rig's `msd-trace-<boot>.log` and `msd_timing.py`):

- **Throughput before and after:** a stick copy on 98 SE, ME, 2000 SP4 and XP SP3 on `usb-ehci` and on ICH9 (EHCI with its UHCI companions, the line shared), and on 95 and NT 4.0 with a UHCI or OHCI and an EHCI.
- **Regression:** the existing EHCI stress and regression legs on each of those systems: hot plug, the hub, safe removal, disable and enable, suspend and resume where the guest offers it, the unload and reload on 98 SE and ME.
- **Polled fallback:** `RdcUsbInterruptMode` `2` on one system, which must read as before.

The qemu flavour's watch reports the claims and the DPC's passes by source.

### 13.8 Not in this step

- The EHCI core's queueing of more than one request per pipe (`QueueOk`; the roadmap's "Queued transfers and no copy").
- VIA's VT6212 configuration quirk.
- The cancelled list in the DPC (question 664).

### 13.9 As built

- The FDO keeps its interrupt setting from PnP start through sleep restarts. `HcStart` connects before starting and chooses `RDCU_IRQ_NONE` when connection fails. The interlocked ISR gate opens at `RDCU_STEP_BEFORE_ENABLE`. The line start switches delivery on in the core, so the host omits a second delivery call. The synchronization service uses the host's existing FDO back-pointer, including when a core calls it from deferred context.
- `HcClose` makes disconnect and close one ordered step after stop, including on suspend and resume failure. Shutdown, sleep stop and removal reach it through `HcStop`. Power plans and restart omit their former later disconnect steps.
- The UHCI, OHCI and EHCI cores decide runtime fallback in `RdcuCtlWork` (rdc-usb-core record 0109). The host observes line activity and disconnects on `RdcuSvcDeliveryPolled` after work. The worker and timer continue polling.
- UHCI's DIRQL port services read one aligned, packed base and length per owned I/O row without taking the owned-table lock or logging. A row that cannot fit is unpublished. The row stays published through interrupt disconnect and is cleared at the sweep before PnP relinquishes the ports.
- A kick from above DISPATCH_LEVEL relies on the ISR's DPC queueing for the same claim. Work and deferred callers can still wake the worker directly because their IRQL allows `KeSetEvent`.
- The qemu watch reports successful ISR queue insertions separately from DPC passes. A poll DPC that takes the gate with a pending ISR request counts as an interrupt pass, including after a release retries a missed try.

### 13.10 When the line cannot serve, case by case

USBWIN 1.3 (`temp/USBWIN-1.3/src` in a maintainer's checkout, read only, nothing taken as text) also takes the interrupt first on UHCI, OHCI and EHCI and keeps polling beside it:

- **The fallback to polling** (`core/usb.c`, `usb_irq_setup`, lines 208-233): for its `/POLL` switch, for no IRQ assigned, for an edge-triggered ISA IRQ, and for an attach that is refused.
- **The handler**: acknowledges, and the poll reaps.
- **On NT** (`nt/src/ntirq.c`): a watchdog moves a controller to polling when interrupts never arrive (line 193) or storm (line 185).
- **A backstop poll**: a 1 ms `KeSetTimer` DPC always runs (`wdmmain.c`, 938-950). On its 9x VxD it is `VPICD_Virtualize_IRQ` with a 16 ms poll beside it.

rdc-usb-core should quiesce interrupt delivery in the stop itself for a present controller, even when a halt cannot be proved. The register half needs interrupt synchronization while the handler is still connected, and UHCI needs its PCI PIRQ disabled outside the controller lock. A stop as gone must leave the registers alone.

The same cases here:

| Case | Here |
|---|---|
| `RdcUsbInterruptMode` `2` (its `/POLL`) | Started `RDCU_IRQ_NONE`; nothing connected (section 13.1). |
| No line granted, or a message grant | Started `RDCU_IRQ_NONE` (section 13.2, step 3). |
| The connection refused | Started `RDCU_IRQ_NONE` and polled. One log line (step 3). |
| The switch on refused inside `RdcuCtlStart` | The start fails. The host disarms and disconnects before closing (step 4). |
| An edge-triggered (latched) grant | Connected as granted, as `rdcuxhci.sys` connects one. The worker polls for completions if an edge is lost (section 4.3), subject to the live OHCI hold below. This differs from USBWIN 1.3, which polls an edge ISA line. PCI INTx is level-triggered (PCI Local Bus 2.2, section 2.2.6), so a latched grant is the system's report of the line, not the controller's. |
| Interrupts never arrive | The worker still polls on its 10 ms cadence, with the timer's DPC as a backstop (section 6). On a silent live OHCI line the core can hold a pending WritebackDoneHead for up to 36 ms from the first poll that sees it. Collection then waits for a poll at or after that age (rdc-usb-core, `src/ohci/hcohci.c`, `DoneHeld`). While live, the EHCI core's poll leaves `USBINT` and `USBERRINT` to the handler (`hcehci.c`, `EhciPoll`). So a line connected at the wrong vector leaves the controller's level INTx asserted on the IRQ it really drives, and another driver's handler there runs without end. The core's work watchdog can move such a controller to polling. |
| A storm | The core's work watchdog can move the controller to polling. |

**The watchdog.** The core's watchdog in `RdcuCtlWork` decides runtime
fallback for UHCI, OHCI and EHCI (rdc-usb-core record 0109). It counts
claims, checks pending causes and verifies the register mask before
calling `RdcuSvcDeliveryPolled`. UHCI can give that notice while both
PIRQ and PCI Interrupt Disable are still unproven. A fresh claim at
excluded register OFF vetoes
a silent-line move. A storm move commits from the over-threshold
sample. The host handles the polled notice before any pending LINE
restore and retries containment as described in section 13.11.

The host can log sustained completion progress without claims using
`RdcuCtlSnapshot`. Sampling starts with a fresh baseline on line
start or resume and also runs during passive polls. The observation
makes no delivery request. The pre-work pass can retry an explicit
power LINE restoration at 100 ms intervals. A successful retry
starts a fresh baseline, GONE disconnects, and other answers keep
the restoration owed.

**Device power with a connected line.** When suspend is unsupported,
the host requests NONE and retries once after a non-OK answer. For
UHCI, OHCI and EHCI the host gives the core ownership of Interrupt Disable
in PCI Command (PCI Local Bus 2.3, section 6.2.2, bit 10) with
`RDCU_CAP_INTX_OWNED` at every start. The core
sets the bit on each line quiesce and reads it back as an additional
mask. RDCU_OK means all applicable source masks were verified.
RDCU_E_FAILED means a source mask is still owed, even when the bit
reads back set. RDCU_E_GONE identifies a removed or
retired controller, and NONE after close on a present controller
answers RDCU_E_BUSY.

The host logs a non-OK final answer once, then takes the same path as
for RDCU_OK. It fences and closes its ISR gate under interrupt
exclusion, keeping the interrupt object through Dx. A present source
whose mask is still owed can assert with no claimer. The closed gate
protects the old register window when decode is unavailable. The device power request is
forwarded once in every case.

EHCI retained resume and a restart skip header validation if the start
snapshot is missing or invalid. Retained UHCI and OHCI resume and a
return to LINE need a valid start snapshot of the PCI function
identity, BAR and Command. Short or invalid wake reads get one retry
without a write. The host repairs only a readable header for the saved
vendor and device. The repair
writes only the Command low byte and verifies the BAR and Command
apart from Interrupt Disable, including Bus Master Enable. The host
DMA fence also writes only the Command low byte and reads back Bus
Master Enable. A core high-byte write can complete after the host
reads Command, including on the 9x PCI PDO path. After validation the host arms the gate and requests LINE.
Under the ownership rule the core clears Interrupt Disable and reads
it back on that switch. If header validation fails the host stops the
controller and reports it failed: as gone when the function no longer
answers, else as present, after an attempt to mask its interrupt
(record 0015, section 5.4.4.1). The host tests exercise lower power forwarding,
shared ISR entry with decode unavailable, the retry and residual log,
and D0 repair and reopening with bit 10 owned by the core.

On 98 and ME the VMM hold postpones CoreAdd itself. TakeOverStarts calls the ordinary CoreAdd when the hold clears. CoreAdd links the host to its FDO before RdcuCtlCreate and publishes the host on the FDO before HcStart. The core's BEFORE_ENABLE step therefore opens the same FDO's gate on this path. The qemu readings of zero claims and zero declines describe no entry to the handler. Line observation requires a running controller in D0 with a connected line and an armed ISR gate, outside power entries, suspend and cancellation.

A worker pass calls the deferred entry once per controller, observes
the line or retries an explicit power restore, then runs core work.
Port enumeration in core work can sleep or wait for transfers while
holding the host gate. The sleep and event waits call the deferred
entries between slices. The ME qemu log with the held gate reports the
same last completed pass while the timer misses the gate, which
distinguishes an unfinished pass from repeated completed passes. The
log gives no stack for that pass. The post-work pass handles any polled
notice before releasing the gate.

A deferred run can request another pass through RdcuSvcKick, or ask for work through RdcuSvcWakeWork. The device layer can also signal the worker when a completion or another request queues service. These set the same synchronization event, so the worker's next wait can return at once even if the signal came from its own pass. WorkOwed determines which work entries run and does not itself repeat the worker loop. EHCI's live poll leaves the interrupt status for the handler but does not kick for that status. With any connected, awake line still in use the worker gives up its processor for a 10 ms slice after releasing the gate, even if the event is set. The event and work word still record requests made in that slice. A timed wait that returns unsatisfied on NTKERN also gets a delay. The interrupt and timer DPCs continue to collect completions through the gate.

The host tests cover observation and restore timing, the worker
passes, and containment and disconnect after the core's notice. The guest reading still
owed is a forced line on ME with transfer activity, with a working
line on XP as the comparison.

On one processor, a misrouted level interrupt or a storm can starve
the worker and the poll DPC. In that case the core watchdog cannot
run. Each eligible quiet observation also takes a snapshot that
walks device and pipe state and reads registers.

**The backstop poll.** The worker's 10 ms poll and the timer's DPC
(section 6) continue serving completions. With the line live, its DPC
normally collects the interrupt's completions.

### 13.11 The default by controller type, and the power gate

The maintainers direct this driver to use the same registry name as
`rdcuxhci.sys`, `RdcUsbInterruptMode`. The installation writes `0`
(automatic), which selects the default for the controller type. `1` selects the interrupt line when available, and `2` selects
polling. Only these three modes are offered. A value outside this
range, including xHCI's `3` and `4`, is read as `0`, as is a lookup
that supplies no usable DWORD or four-byte binary value. The driver
still reads its own driver key first, then the machine-wide key where
the driver key supplies no usable number. The installed driver-key
value takes precedence over the machine-wide value. Tree's default
writes `0`; the existing /set routing selects the EHCI row by controller
or by its explicit `ehci:` prefix.

The shipped `rdcuehci.inf` binds EHCI alone on Windows 98 SE, ME, 2000
and XP. On Windows 95 and NT 3.1 to 4.0, `rdcuehcw.inf` binds UHCI,
OHCI and EHCI. `RdcuEhciIrqDefault` selects LINE in automatic mode for
each of those controller types. A line needs
a translated line grant and a successful connection before core start.
Without one the controller starts `RDCU_IRQ_NONE` and polls.
If the core fails a LINE start, the host disconnects, closes and
releases the failed attempt. When it can retry, it logs
`%02x:%02x.%u: start failed with the interrupt line (status %d); retrying polled\n`
and starts again with `RDCU_IRQ_NONE` and no interrupt object. Polling
stays selected through a power restart or return from Dx. A new PnP
start may try the line again. The host returns the polling attempt's
status if that attempt fails. It skips the retry if the core reports
`RDCU_E_GONE` or the cancel word is `RDCU_CANCEL_GONE`, because the
controller can no longer be reached. It also skips the retry if the
first attempt keeps DMA, because that attempt has not proved DMA safe
to reuse. The Windows host fixture checks the fallback for each core
type, the failed retry's unwind, each retry exclusion, and the polling
policy on restart and return from Dx.
The same default applies on each system, so the driver drops the
Get_VMM_Version call that distinguished ME.

ME returns to the line default with the amended take-over boundary in
record 0081. The KERNEL32INITED threshold and quiet wait are mitigations
for issue 0021 in both delivery modes. Confirming readings on the package
are pending. The no-driver baseline on rig98 me-ich9 (winme-stock-base.qcow2)
observed zero faults in ten emulator runs, ehcislow-d7e0a through
ehcislow-d7e0j. The package's rdcuehci.inf hardware ID was changed so
that nothing binds to the EHCI controller.

The instrumented emulator readings are rounds ehcislow-d7e1a through
ehcislow-d7e1e, ehcislow-d7e2ba through ehcislow-d7e2be,
ehcislow-d7e3a through ehcislow-d7e3e, ehcislow-d7e4a through
ehcislow-d7e4e, ehcislow-d7e5aa through ehcislow-d7e5ao,
ehcislow-d7e5ba through ehcislow-d7e5be, ehcislow-d7e6aa through
ehcislow-d7e6ae, and ehcislow-d7e6ba through ehcislow-d7e6be.

PnP START can succeed while take-over waits. The controller FDO exists,
and the root hub and its devices appear only after CoreAdd. If sleep
cancels a pending take-over, wake leaves it cancelled and the controller
needs a fresh PnP START.

The existing PASSIVE_LEVEL power work items wait for the lifecycle gate
before suspending or stopping a controller, then release it before
forwarding power. They keep the request and its existing rundown
reference during the wait. D0 and the system-only wake take the same
gate before serving the matching resume or restart. No gate owner waits
for these power requests. Request ownership and PoStartNextPowerIrp
remain as in record 0015, section 5.4.

For UHCI and OHCI, a successful core suspend masks delivery and
keeps devices (issue 0097, core request R8). The host retains the
interrupt object, records that its delivery policy needs to be
reapplied, and closes the ISR gate under interrupt exclusion. The
watchdog leaves delivery alone until D0. If a core answers
`RDCU_E_NOT_SUPPLIED` or `RDCU_E_BUSY`, it keeps running. The host
requests NONE before closing the gate as described in section 13.10
because a refused suspend may leave delivery enabled. D0 validates
the PCI header and restores delivery without a core resume. The host
plan fixture checks that the BUSY path drops the line before forwarding
the lower-power request. EHCI keeps its
existing successful suspend and resume sequence, with the core
restoring its own delivery.

On a watchdog polled-delivery notice the passive worker requests
delivery NONE under CoreMutex with the handler still armed and
connected. The notice requires a committed register mask. OK or GONE
lets the host fence the handler, close its gate and disconnect. With
FAILED or BUSY, the controller continues polling and the armed handler
can still claim residual causes. The first
worker attempt is immediate. After an unsuccessful attempt, both
worker checks wait until 100 ms have elapsed for that controller.
An eligible retained handler keeps the worker on its 10 ms delay
because delivery NONE can signal the worker event even on failure.
The notice takes precedence over a pending LINE restoration. Mandatory
teardown disconnects after the final NONE sequence in section 13.4.

The host watchdog fixture signals the worker event on every NONE with
persistent FAILED. It checks that the worker delays with the gate free,
and that the next NONE is due only after the full retry interval.

After lower D0 succeeds, the host requires the saved PCI identity, BAR,
decode and Bus Master Enable checks in section 13.10 before it keeps a
retained UHCI or OHCI in service, including one started in polling mode or whose
handler the watchdog disconnected. Their successful core resume leaves
delivery masked. The host arms a retained handler before the resume
(record 0015, section 5.4.4.1) and after it requests LINE if it was live
or its restoration was owed before Dx. It takes a new watchdog baseline
only after LINE succeeds and retries a failed restore at the existing
100 ms interval. Passive polls keep serving completions without
observing the line while a restore is owed. A controller running polled
after a watchdog notice stays polled. If its handler was retained
through Dx, the host arms it in D0 so the worker can finish containment.
The host fixture drives the suspend and wake paths for live, owed and
polled delivery. It checks PCI repair and read-back with no handler,
gate ordering, restore retries, and failed resume and reconnect paths.

Shared-vector claim counts show serviced local causes. A peer can
assert the line while the controller has a pending local cause, so a
claim alone cannot establish independent routing. Read routing with
peer traffic quiesced, then exercise simultaneous traffic and remove
the controller while the peer stays active.

The driver uses its existing shutdown and system-only sleep paths, and
its normal PnP stop and removal sequence. The former host stop and
release for unsupported device suspend, its PnP admission and quiescence
protocol, and generation-bound power publications were removed.

When core resume stops a controller that is still present, the host
runs the same final NONE sequence, even for a polled controller. The
host retries once if the first answer is neither OK nor GONE. It reports
a remaining failure before closing the ISR gate, draining any connected
handler and closing the controller.

Host checks cover controller defaults and explicit overrides, held power
requests and completion order, the unsupported-suspend line drop and D0
line return, and ISR claims around synchronized register OFF. Tree
checks cover its three choices and /set routing. The INF checks require
the default value in both
templates, including the four-byte Windows 95 form. The XP poll-only
rig writes `2` to the controller's driver key and checks the log for
polling under that setting.
