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
2. **The timer's DPC.** The timer is one-shot, armed by the image's first start (the watch's by `DriverEntry`) and then only by its own DPC's run, as its last act. The unload sets `Closing` by an interlocked exchange and waits, with no bound, for an event that the first run to see `Closing` sets instead of arming the timer. That run is the last: no other is armed, queued or dequeued, since each exists only by the one before. No cancel and no removal from the queue is used, so nothing depends on what those prove of a timer or DPC on its way.
3. **The interrupt's DPC.** `DpcClosed` is set, then the DPC is queued once more by the unload itself (or is queued already: the insert answers FALSE), and the unload waits for an event that the run that sees `DpcClosed` sets. With every source gone, it is the last.
4. **The return.** The last run sets its event at DISPATCH_LEVEL and then returns. On one processor no thread runs until the processor's IRQL is below DISPATCH_LEVEL, which is after the DPC has returned to the system; so when the unload's wait ends, the routine is not running in the image. This is WDM's rule for DISPATCH_LEVEL, the one record 0013's test driver rests on for one processor (roadmap question 303), and nothing of `ntkern.vxd`'s is assumed beside it.

A timer whose DPC the system never ran again would hold that unload; no stop read had such a timer.

**The worker's end on 98 SE and ME (issue 0023).** The unload waited for the worker by its kept handle, and that wait, made after the worker was told to end, faulted 98 SE and ME (issue 0023; that the thread had ended by then was not read). There the unload waits for an event instead, and the event is the worker's last contact with the image: on its own stack it builds the frames of `KeSetEvent` and `PsTerminateSystemThread` and jumps to the first, which returns into the second (`WorkerEnd9x`). This is `rdcuxhci.sys`'s `HcdThreadEnd9x` (`src/wdm/rdcu_hcd_ctl.c`) without its trace and its flag form; its few lines of x86 assembly are new to this driver, and this record is the one `AGENTS.md` asks for them. On 2000 and XP the wait stays on the handle. It is built already, in both flavours, for the fault it removes.

The qemu flavour's watch follows this section now: its timer is one-shot and ends by its last run, and it clears `DriverUnload` on 2000 and XP. What was read of it is `../testing/issue-0016-0020-dpc-watch.md`, "The unload": its last run on 98 SE and ME, the image loaded again after it. The kept image of 2000 and XP is argued and not read.

**Not used, and why:** `KeFlushQueuedDpcs` found at run time would need `MmGetSystemRoutineAddress`, which the image cannot import, or the helper `xhcihlpr.sys`, which is not part of this driver, and would leave 2000 and XP's first release without it; a visit to each processor by `KeSetSystemAffinityThread` is as out of reach; a count of processors read from the registry to keep the unload on one-processor NT systems rests on a key and not on a call. WINUSB 1.4-pre has no rundown (section 1.1).

## 6. The fallback (question 662)

The worker's 10 ms poll stays, unchanged: it finds port changes and what a lost interrupt left, and serves where no line is connected. But the worker is what ME holds, so where no line is connected, or the line's interrupt is not delivered in a stop, its poll alone would leave the stop as it is. Question 662 therefore takes the reading's own evidence: **a timer's DPC, its timer armed again by each run for 10 ms later, polls through the same gate when the worker has ended no pass for 100 ms.** Its cost while the worker runs is one subtraction. A timer's DPC is the one part of this design whose running in the stop has been read. The timer is armed at the first controller's start, once, and keeps running for as long as the image is loaded; its end is section 5.1's. In an ordinary run it does nothing, and section 9's counters tell its passes from the interrupt's.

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
