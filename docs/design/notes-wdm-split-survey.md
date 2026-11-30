# Notes: splitting src/wdm with rdc-usb-core, a survey

**Status: a note for the maintainers. It decides nothing; every choice in it is listed as a question (section 8.5).**

## 1. What this is

The rule of this repository (`AGENTS.md`, "The rules that define this repository") is that controller logic belongs in rdc-usb-core and code that calls the Windows kernel stays here. xHCI98 was written as one driver, so some of the files that arrived in `src/wdm` from xHCI98 3.6.0.0 still mix the two (design record 0001, sections 2.4 and 4.3; its follow-up F4). The maintainers want the split made early, right after the first build, file by file. This note is its input: for every C file in `src/wdm` it classifies each function, gives the file a verdict, counts what would move, names what the moved code depends on, and checks each kernel call against the services of the host contract draft, rdc-usb-core's design record 0006.

It changes no code and moves no file.

## 2. Sources and method

### 2.1 What was read

- The files of `src/wdm` and `src/include` as they stood on branch `dev` after commit `52ae204`, with the renames then in progress applied in the working tree (`hcd_x.c` to `rdcu_hcd_x.c`, the Windows-side `xhci_x` to `rdcu_x`, `hcd.h` to `rdcu_hcd.h`). The scan was run before and after those renames; it found the same functions with the same line counts in every file. Each file is named here by its current name with its former one beside it; findings are keyed by function name, since a later rename does not change those. Their content is xHCI98 3.6.0.0's (https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`), changed only by the arrival changes of record 0001, section 7.
- The function names of rdc-usb-core's unadapted candidate, `candidate/xhci98/*.c`, read only to tell a call into the core from a call within `src/wdm`.
- `AGENTS.md`; design record 0001; rdc-usb-core's design record 0006 (the host contract, first form, a proposed draft).

### 2.2 How each function was classified

A scan, not tracked, read each C file with comments, strings and character literals removed, kept only the first branch of every `#if`/`#ifdef` (so the qemu flavour's code, which sits in `#if defined(XHCI_FLAVOUR_QEMU)` branches, is in; the `#else` branches are not; a separate pass that kept only the `#else` branches found no function defined there alone), and took as a function each top-level identifier followed by a parameter list and a body. In that text it recorded, per function:

- **Kernel calls:** identifiers followed by `(` that begin `Ke`, `Io`, `Ex`, `Mm`, `Ps`, `Zw`, `Ob`, `Hal`, `Po`, `Rtl`, `Dbg`, `Interlocked`, `Wmi`, `Se`, `Cm`, `Nt` or `Probe`, or are `READ_`/`WRITE_REGISTER_*`/`PORT_*`, that no file of `src/wdm` or of the core candidate defines; and calls through a DMA adapter's table (`->DmaOperations->`). The list-entry macros (`InitializeListHead`, `InsertTailList` and their kin) were counted apart and are not taken as kernel calls. Calls a macro hides are not seen.
- **Core calls:** calls to a function the core candidate defines. Those to `XhciControllerLock*`, `XhciLogNote*` and `XhciDbg*` were not taken as controller logic: they are the lock, the log and the trace.
- **Windows types:** a use of `PIRP`, `IRP_MJ_*`/`IRP_MN_*`, `PURB`, `_URB_*`, `URB_FUNCTION_*`, `PIO_STACK_LOCATION`, `DEVICE_OBJECT`, `UNICODE_STRING`, `MDL`, `IOCTL_*`, `USBD_*_INFORMATION`, `USBD_PIPE_HANDLE` and similar.
- **Reach:** whether the function calls a kernel function itself or calls a function of `src/wdm` that does, transitively.
- **State:** the distinct `HCD_CONTROLLER` fields it names (`hc->Field`) and the distinct `XHCI_EXTENSION` fields (`ext->Field`, `hc->Hc.Field`).

The classes of the task:

- **(a) Windows-only:** Windows types with at most one controller-logic call and one `XHCI_EXTENSION` field, or a kernel call with no controller logic (no core call but the lock, log and trace, and no `XHCI_EXTENSION` field). A function of a staying file that makes no kernel call but decides a Windows matter (an id string, an answer's layout) is also (a).
- **(b) Controller logic with no kernel call,** direct or transitive, and no Windows type: it could move as it stands, given the state it names. A pure helper that only the moving functions call is put here too, and so is a moving function that makes no kernel call itself and reaches one only through other moving functions or a service shim.
- **(c) Mixed:** controller logic and a kernel call, direct or through a function of `src/wdm`.

Each function then has a **fate**: *moves* (to `src/xhci` when it calls the core's xHCI-specific files, to `src/common` when it calls only those record 0001 places there, `xhci_enum`, `xhci_hub`, `xhci_sshub`, `xhci_topo`, `xhci_desc`, `xhci_log`, `xhci_snap`, `xhci_tol`, `xhci_retry`, `xhci_func`, `xhci_bot` and `xhci_pipe`; otherwise "with its callers"); *split inside* (a mixed function holding IRP, URB or MDL handling as well as controller logic); *host shim* (a function whose kernel calls are a contract service and nothing else, which the service replaces); *stays*. A (c) function moves when its kernel calls all have a service or are listed as a gap; the gaps are section 8.3. The moving set was then widened twice: by orchestration functions of a splitting file that make no Windows call of their own and call only moving functions or service shims, and by pure helpers whose every caller moves.

The class is the scan's; the verdicts are the scan's corrected by reading. "Lines" are the lines from a function's name to its closing brace, so the counts of what moves leave out the comments between functions; the summary gives both that count and an estimate with comments (the count scaled by the file's ratio of all lines to function lines).

### 2.3 What was read in full and what was sampled

Read in full: every file's head comment; `rdcu_hcd_strict.c` (`hcd_strict.c`); `rdcu_regsrc.c` (`xhci_regsrc.c`); the wait primitives of `rdcu_hcd_enum.c` (`hcdWaitEvent`, `hcdCommandArm`, `hcdCommandBusy`, lines 118 to 300) and its synchronous control path (`HcdThreadControl` to `hcdThreadControlAny`, lines 1960 to 2035, and the first 110 lines of `hcdThreadControlQuiet`); `hcdHubRequest` in `rdcu_hcd_hub.c`; `HcdPowerGateEnter`, `HcdPowerGateLeave`, `HcdPowerGateTry`, `HcdThreadWake`, `HcdDrainPending`, `HcdCommandDrain` and the PIRQ accessors (lines 2085 to 2200) in `rdcu_hcd_ctl.c`; `hcdSvcRequestReset` and its two callers in `rdcu_hcd_svc.c`; `HcdIoPipeResume` in `rdcu_hcd_io.c`; `hcdQuirkEhciWrite` and the comment of `HcdQuirkShutdown` in `rdcu_hcd_quirk.c`; the comments of `hcdReadIdentity`, `HcdDeviceReadSerial` and `HcdDeviceReadText` in `rdcu_hcd_enum.c` and of the SELECT_CONFIGURATION part of `rdcu_hcd_cfg.c`; every structure of `rdcu_hcd.h` for its kernel-typed fields. Every other function was classified by the scan alone, with its name, its callees and its file's head comment; the per-file notes below say where that is all there is.

## 3. Kernel calls and the contract

### 3.1 Every kernel name, and the service of record 0006 it maps to

Call sites over all 36 C files of `src/wdm` (65900 lines, 1621 functions, 51576 of those lines inside functions). The service is record 0006's label; "none" means no service of 0006 covers it.

| Kernel name | Sites | Files | Service of 0006 |
|---|---|---|---|
| `KeReleaseSpinLock` | 263 | 14 files | as above |
| `KeAcquireSpinLock` | 241 | 14 files | the controller lock is not taken this way here (section 3.2); these are the other locks |
| `InterlockedIncrement` | 129 | 20 files | none (atomic) |
| `InterlockedDecrement` | 113 | 16 files | none (atomic) |
| `KeDelayExecutionThread` | 57 | 20 files | sleep |
| `KeSetEvent` | 55 | 18 files | event_set |
| `InsertTailList` | 50 | cfg, dma, door, io, stage, susp, urb | none needed: list macros; the core keeps its own lists |
| `InterlockedExchange` | 49 | 10 files | none (atomic) |
| `IoGetCurrentIrpStackLocation` | 48 | 12 files | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoIsWdmVersionAvailable` | 47 | 14 files | none (system identity) |
| `IsListEmpty` | 43 | cfg, dev, dma, door, io, stage, susp | none needed: list macros; the core keeps its own lists |
| `IoSetCancelRoutine` | 35 | cfg, door, io, susp, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `InitializeListHead` | 34 | 9 files | none needed: list macros; the core keeps its own lists |
| `KeWaitForSingleObject` | 33 | 10 files | event_wait; with a zero timeout on a deadline timer it is a clock read |
| `KeInitializeEvent` | 31 | 13 files | event_init |
| `RemoveEntryList` | 28 | cfg, door, io, stage, susp, urb | none needed: list macros; the core keeps its own lists |
| `RemoveHeadList` | 27 | cfg, dma, door, io, stage, susp | none needed: list macros; the core keeps its own lists |
| `IoReleaseCancelSpinLock` | 26 | cfg, door, io, susp, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeCancelTimer` | 25 | 9 files | as KeSetTimer |
| `KeSetTimer` | 24 | enum, hub, io, poll, stage, susp, svc | clock_ms where the timer is a local deadline with no DPC (enum, hub, suspend); timer or deferred tick (choice 5) where it has a DPC (poll, stage, svc, io) |
| `KeInitializeTimer` | 21 | 8 files | as KeSetTimer |
| `PoStartNextPowerIrp` | 21 | entry, hubfdo, pdo, power, rh, susp | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeQuerySystemTime` | 20 | 13 files | clock_ms |
| `KeInitializeSpinLock` | 19 | 11 files | host creates the lock |
| `ZwClose` | 17 | ctl, door, inj, susp, tmr | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoCompleteRequest` | 16 | cfg, door, entry, hubfdo, io, power, susp | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `RtlInitUnicodeString` | 16 | ctl, door, entry, msi86, pdo, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoMarkIrpPending` | 15 | cfg, door, hubfdo, io, power, susp, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `ObDereferenceObject` | 14 | ctl, door, inj, msi86, pdo, susp, tmr | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoAcquireCancelSpinLock` | 13 | io, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeClearEvent` | 12 | enum, inj, quirk, svc | event_reset |
| `PoSetPowerState` | 12 | hubfdo, pdo, power, rh, susp | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeGetCurrentIrql` | 12 | hubfdo, inj, io, log, power, svc, urb | none (context query) |
| `KeInitializeDpc` | 11 | ctl, dma, io, poll, stage, svc | kick (the host DPC) |
| `IoDeleteDevice` | 11 | entry, hubfdo, pdo, pnp, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoCallDriver` | 10 | 8 files | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeRaiseIrql` | 9 | ctl, dma, io | none (raise to deferred) |
| `KeLowerIrql` | 9 | ctl, dma, io | none (raise to deferred) |
| `ObReferenceObject` | 9 | door, pdo, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeInsertQueueDpc` | 8 | ctl, dma, inj, poll, stage | kick |
| `MmGetMdlVirtualAddress` | 8 | dma, io, stage | client buffer (choice 6) |
| `IoCopyCurrentIrpStackLocationToNext` | 7 | hubfdo, pnp, power, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `PoCallDriver` | 7 | hubfdo, power, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoOpenDeviceRegistryKey` | 6 | ctl, door | config_get |
| `PsTerminateSystemThread` | 6 | ctl, inj, susp, tmr | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoSkipCurrentIrpStackLocation` | 6 | entry, hubfdo, power, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `MmGetMdlByteCount` | 5 | bot, io, stage, urb | client buffer (choice 6) |
| `IoGetDeviceProperty` | 5 | ctl, door, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `ObReferenceObjectByHandle` | 5 | ctl, susp, tmr | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `PsCreateSystemThread` | 5 | ctl, inj, susp, tmr | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoCreateDevice` | 5 | entry, hubfdo, pdo, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `InsertHeadList` | 4 | cfg, stage | none needed: list macros; the core keeps its own lists |
| `RtlQueryRegistryValues` | 4 | ctl | config_get |
| `ZwSetValueKey` | 4 | ctl, door | none (registry write) |
| `IoAllocateIrp` | 4 | ctl, msi86, svc, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoGetNextIrpStackLocation` | 4 | ctl, msi86, svc, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoFreeIrp` | 4 | ctl, msi86, svc, urb | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `ExInitializeWorkItem` | 4 | hubfdo, power, susp | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `ExQueueWorkItem` | 4 | hubfdo, power, susp | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `MmGetSystemRoutineAddress` | 4 | msi86 | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoInvalidateDeviceRelations` | 4 | pdo, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `ExAllocatePoolWithTag` | 4 | pool | mem_alloc/mem_free |
| `MmMapIoSpace` | 3 | acpi, ctl | register window, or none (a window not a BAR) |
| `MmUnmapIoSpace` | 3 | acpi, ctl | register window, or none (a window not a BAR) |
| `DmaOps.MapTransfer` | 3 | dma | client buffer (choice 6) |
| `IoAttachDeviceToDeviceStack` | 3 | entry, hubfdo, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoDetachDevice` | 3 | hubfdo, pnp, rh | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `ExFreePool` | 3 | pool | mem_alloc/mem_free |
| `IoBuildPartialMdl` | 3 | stage | client buffer (choice 6) |
| `MmUnmapLockedPages` | 3 | stage | client buffer (choice 6) |
| `READ_REGISTER_ULONG` | 2 | ctl | reg_read/reg_write |
| `HalGetBusData` | 2 | ctl | none (another function's PCI space) |
| `DmaOps.FreeCommonBuffer` | 2 | dma | dma_alloc/dma_free |
| `DmaOps.PutDmaAdapter` | 2 | dma | client buffer (choice 6) |
| `DmaOps.FlushAdapterBuffers` | 2 | dma | client buffer (choice 6) |
| `DmaOps.FreeMapRegisters` | 2 | dma | client buffer (choice 6) |
| `IoSetDeviceInterfaceState` | 2 | door | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoGetDeviceObjectPointer` | 2 | door, msi86 | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `PoRequestPowerIrp` | 2 | hubfdo, power | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `KeSynchronizeExecution` | 2 | poll | none (run beside the interrupt) |
| `IoAllocateMdl` | 2 | pool | client buffer (choice 6) |
| `KeStallExecutionProcessor` | 2 | quirk, susp | stall |
| `READ_REGISTER_USHORT` | 1 | ctl | reg_read/reg_write |
| `WRITE_REGISTER_USHORT` | 1 | ctl | reg_read/reg_write |
| `IoConnectInterrupt` | 1 | ctl | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoDisconnectInterrupt` | 1 | ctl | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `DmaOps.AllocateCommonBuffer` | 1 | dma | dma_alloc/dma_free |
| `IoGetDmaAdapter` | 1 | dma | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `DmaOps.AllocateAdapterChannel` | 1 | dma | client buffer (choice 6) |
| `IoRegisterDeviceInterface` | 1 | door | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoDeleteSymbolicLink` | 1 | door | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `IoCreateSymbolicLink` | 1 | door | none: Windows-only (IRP, PnP, power, objects, threads, registry) |
| `DbgPrint` | 1 | log | log_line |
| `MmBuildMdlForNonPagedPool` | 1 | pool | client buffer (choice 6) |
| `IoFreeMdl` | 1 | pool | client buffer (choice 6) |
| `MmMapLockedPagesSpecifyCache` | 1 | stage | client buffer (choice 6) |
| `InterlockedExchangePointer` | 1 | urb | none (atomic) |

The controller lock is taken through the core's own wrapper, `XhciControllerLockAcquire` and `XhciControllerLockRelease` (382 and 416 matches in `src/wdm`, comments included), which `ctl_lock`/`ctl_unlock` replace. Besides the kernel calls, the moving code calls these wrappers of `src/wdm`, each of which a service of 0006 replaces: `HcdThreadWake` (`wake_work`), `HcdSvcRequestResetWhy` and `HcdSvcRequestResetPlaced` (`report_failed`), `HcdTolNow` (`clock_ms`), `HcdWaitEvent` (`event_wait`), `HcdSvcWaitMs` (`sleep`), `HcdSvcConfigSpace` (`pci_read`/`pci_write`), `HcdPoolAlloc` and `HcdPoolFree` (`mem_alloc`/`mem_free`), `HcdDmaStreamAlloc` and `HcdDmaStreamFree` (`dma_alloc`/`dma_free`), `HcdSvcDmaNotStopped` (`dma_keep`), `HcdLogFlush` (`log_line`), `HcdSvcArmTimer` (choice 5).

### 3.2 The locks

`KeAcquireSpinLock` sites by lock, from the code with comments removed:

| Lock | Sites | Files | What it is, and where it would go |
|---|---|---|---|
| `hc->InjLock` | 90 | inj | The qemu flavour's fault-injection state; a leaf inside the controller lock (retry's head comment). Test aid; not in 0006. |
| `hc->PdoListLock` | 47 | door, enum, io, pdo, susp, urb | The PDO list. Windows. Taken by moving code in `hcdRkeepFlags` (enum) and in the suspend executor. |
| `hc->StageLock` | 26 | stage | Staging admission, taken inside the controller lock (stage's head comment). If the admission moves, a second core lock: no service of 0006 (8.3, G3). |
| `hc->PollLock` | 15 | poll, tmr | The poller and the finer timer; taken with the controller lock held, never the reverse (poll's head comment). 0006 names it host-internal; once the poller's decisions move under choice 5(a), a core lock (G3). |
| `hc->SuspDoneLock` | 10 | susp | The suspend executor's completion list. A second lock if the executor moves (G3). |
| `hc->TimerLock` | 10 | svc | The one-shot timer's slots: host-internal under 0006, as it says. |
| `hc->AcpiLock` | 7 | acpi | The firmware tables request. Windows. |
| `hc->MapLock` | 7 | dma | The map-register path (staging off). Host side of choice 6(a). |
| `hcdSerialLock` | 5 | pdo | Global, across controllers: serial-number holds of the PDO naming. Windows; reached from moving code in bot and cfg through `HcdSerialHold`/`HcdSerialUnhold`. |
| `HcdLedgerLock` | 4 | dma | Global DMA ledger (the boot's cap). Host-internal. |
| others (hcdNameLock, cb->Lock, hcdRetiredLock, pdo->ControllerLock, hcdSuspAbandonLock, hcdBusifLock, hcdUsbdxLock, hcdQemuUrbLock, other->PdoListLock, the root hub's ext->ControllerLock) | 20 | door, susp, pdo, rh, urb | Windows objects and interfaces; none is reached from the moving code but `cb->Lock` (suspend idle callbacks, which split inside). |

The power gate, `hc->PowerGate`, is a synchronization event used as a mutex (`HcdPowerGateEnter` waits on it with `HcdWaitEvent`), held by the in-place recovery and by every path that suspends or resumes the controller, so that the two never interleave on two processors. Its users in the moving code: `HcdRetryThreadStep` (retry), `HcdPollThreadPass` (poll), `hcdRecover`, `hcdContain` and `hcdTerminalRelease` (ctl), and through `hcdStopBody` the stop. 0006 has no such service (G4).

### 3.3 Calls made with the controller lock held

Read in program text order between `XhciControllerLockAcquire` and `XhciControllerLockRelease`, and over the functions named `...Locked`. 0006 allows, with the lock held, only `stall`, `clock_ms`, `kick`, `wake_work`, `event_set`, `log_line`, the register accessors, the shared lock and the doorbell notice.

- `KeClearEvent` (`event_reset`): in `hcdCommandArm` and `hcdThreadControlQuiet` (enum), and in the qemu flavour's hooks. Not in 0006's list (G2).
- `KeSetEvent` (`event_set`): `HcdTmrSignalLocked` (tmr), `hcdSuspDoneKickLocked` (susp), and the qemu flavour. Allowed.
- Other spin locks inside the controller lock: `StageLock` (`HcdStagePublishedLocked`, `HcdStageCancelLocked`), `PollLock` (`HcdPollPeekLocked`, `HcdPollPromoteLocked`, the finer timer), `InjLock`. Allowed by 0006 only as host-internal locks inside a service (G3).
- `KeSetTimer` with a DPC (`hcdStageHoldTakeLocked`, `hcdStageArmLocked`) and `KeCancelTimer` (`HcdPollPromoteLocked`): arming a timer under the lock; 0006's list has no timer (choice 5).
- `KeInsertQueueDpc` (`kick`) under the lock: `HcdPollPeekLocked`. Allowed.
- `KeSynchronizeExecution` under the lock: `hcdPollRetireLocked`. No service (G5).
- `IoSetCancelRoutine` and `IoMarkIrpPending` under the lock: in cfg and susp (`hcdSuspIdleTriggerLocked`, `hcdSuspSlotCloseLocked`, `HcdSuspPdoWaitWake`). Windows; a split must take these out of the hold, which reorders them against the state change they now sit beside (8.4).
- `InterlockedIncrement`: `hcdSuspNoteLocked`, `hcdSuspIdleBatchLocked`, door. No service (G1).

### 3.4 Waits

Call sites that wait (`KeDelayExecutionThread`, `KeWaitForSingleObject`, and the local wrappers `hcdWaitEvent`, `HcdWaitEvent`, `HcdSvcWaitMs`, `hcdBotSleep`, `hcdHubDelay`, `hcdSsHubDelay`, `hcdTimerFired`, `HcdPowerGateEnter`, `HcdPowerGateTry`), counted in the code with comments removed, definitions included:

| File | Sites |
|---|---|
| `rdcu_hcd_enum.c` (`hcd_enum.c`) | 31 |
| `rdcu_hcd_susp.c` (`hcd_susp.c`) | 20 |
| `rdcu_hcd_ctl.c` (`hcd_ctl.c`) | 18 |
| `rdcu_hcd_hub.c` (`hcd_hub.c`) | 14 |
| `rdcu_hcd_inj.c` (`hcd_inj.c`) | 9 |
| `rdcu_hcd_svc.c` (`hcd_svc.c`) | 8 |
| `rdcu_hcd_power.c` (`hcd_power.c`) | 6 |
| `rdcu_hcd_bot.c` (`hcd_bot.c`) | 5 |
| `rdcu_hcd_pdo.c` (`hcd_pdo.c`) | 5 |
| `rdcu_hcd_sshub.c` (`hcd_sshub.c`) | 5 |
| `rdcu_hcd_door.c` (`hcd_door.c`) | 4 |
| `rdcu_hcd_io.c` (`hcd_io.c`) | 4 |
| `rdcu_hcd_rh.c` (`hcd_rh.c`) | 4 |
| `rdcu_hcd_tmr.c` (`hcd_tmr.c`) | 4 |
| `rdcu_hcd_hubfdo.c` (`hcd_hubfdo.c`) | 3 |
| `rdcu_hcd_pnp.c` (`hcd_pnp.c`) | 3 |
| `rdcu_hcd_urb.c` (`hcd_urb.c`) | 3 |
| `rdcu_hcd_dma.c` (`hcd_dma.c`) | 2 |
| `rdcu_hcd_msi86.c` (`hcd_msi86.c`) | 2 |
| `rdcu_hcd_poll.c` (`hcd_poll.c`) | 2 |
| `rdcu_hcd_acpi.c` (`hcd_acpi.c`) | 1 |
| `rdcu_hcd_cfg.c` (`hcd_cfg.c`) | 1 |
| `rdcu_hcd_quirk.c` (`hcd_quirk.c`) | 1 |
| `rdcu_hcd_retry.c` (`hcd_retry.c`) | 1 |
| `rdcu_hcd_stage.c` (`hcd_stage.c`) | 1 |

`rdcu_hcd_cfg.c` waits only once itself, but every command and control transfer it makes waits inside `rdcu_hcd_enum.c` (`hcdCommand`, `HcdThreadCommand`, `HcdThreadControl`). Two kinds of timer appear: a local `KTIMER` with no DPC, set once and read with a zero-time `KeWaitForSingleObject` as a deadline (enum: `hcdCommandBusy`, `hcdCommandWaitDone`, `hcdCommandWaitIsolated`, `hcdEp0Quiet`, `hcdThreadControlQuiet`, `hcdRun`, `HcdEnumSettleArm`; hub: `hcdHubPortResume`, the hub's `RearmTimer`; susp: two; and `hc->LinkRecoverTimer`), which is a reading of `clock_ms` against a deadline; and a timer with a DPC (`PollTimer`, `StageTimer`, `StageHoldTimer`, `FrameTimer`, `TolTimer`, the four `Timers[]` of `HcdSvcArmTimer`, a device PDO's `RefuseTimer`), which is choice 5's matter. Under the DOS host's requirement ("Return and resume", 0006 "Decided"), each wait of the moving code becomes a resumable state; under choice 1(b), assumed by 0006, the driver of the enumeration machine written in `src/xhci` "must be written as resumable states from the start" (0006, choice 3). That is a rewrite, not a move (8.4, Q2).

## 4. File by file

Each file: its current name and its name at arrival, its lines and functions, the verdict, what would move, what the moving code depends on, and every function. Files that stay whole are given by class in lists; files that split or move have a row per function. In the tables, "Windows-side callees" are functions of `src/wdm` that reach a kernel call and do not move; a wrapper named with a service in brackets is replaced by that service.

### 4.1 `rdcu_hcd_strict.c` (was `hcd_strict.c`)

291 lines, 11 functions (231 lines inside them). Strict mode, the driver half: before each slot command the slot's and endpoint's states are read from the Output Device Context and checked against `xhci_strict.c`'s table; a violation is counted and traced. Read in full.

- **Verdict:** Moves whole, to `src/xhci` beside `xhci_strict.c`. No kernel call, direct or transitive. Its header says PASSIVE_LEVEL, the controller thread, lock not held.
- **Would move:** 11 functions, 231 function lines (about 290 with comments).
- **Depends on:** Fields `StrictSlotEnabled`, `StrictRefusalSeen`, `StrictSeen`, `StrictOn`, `Counters.Strict*` of `HCD_CONTROLLER`, the context layout (`hc->Hc.Layout`) and common buffer of `XHCI_EXTENSION`, and the `HCD_STRICT_SNAP` structure of `rdcu_hcd.h`. Its callers: `hcdCommandEx` and `hcdCommandWaitIsolated` (enum, before and after each command), `hcdDropAll` and `hcdResumeInvalidate` (enum, `HcdStrictForgetSlots`), `hcdReadValues` (ctl, `HcdStrictStart` at start). Moved first, it is called across the boundary until the command path follows.
- **State the moving functions name:** 5 fields of `HCD_CONTROLLER`.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdStrictEnabled` | 37 | 7 | b | - | - | moves (with its callers) |
| `hcdStrictMark` | 45 | 11 | b | - | - | moves (with its callers) |
| `HcdStrictStart` | 61 | 11 | b | - | - | moves (with its callers) |
| `HcdStrictForgetSlots` | 75 | 8 | b | - | - | moves (with its callers) |
| `hcdStrictPack` | 84 | 6 | b | - | - | moves (with its callers) |
| `hcdStrictFirst` | 93 | 14 | b | - | - | moves (with its callers) |
| `hcdStrictReport` | 108 | 39 | b | - | - | moves (with its callers) |
| `hcdStrictEpState` | 148 | 10 | b | - | - | moves (src/xhci) |
| `hcdStrictConfigureFlags` | 165 | 39 | b | - | - | moves (src/xhci) |
| `HcdStrictBefore` | 205 | 41 | b | - | - | moves (src/xhci) |
| `HcdStrictAfter` | 247 | 45 | b | - | - | moves (src/xhci) |

### 4.2 `rdcu_regsrc.c` (was `xhci_regsrc.c`)

54 lines, 5 functions (41 lines inside them). Where a registry value is taken from: the machine key or the device key. Five pure functions. Read in full.

- **Verdict:** Moves whole if the maintainers keep record 0001's placement (section 4.2 places it with the core, because `xhci_psw.h` includes `xhci_regsrc.h`; it is here because rdc-usb-core's candidate does not hold it, `ARRIVAL.tsv`). Its decisions are about Windows registry keys, which under 0006 are the host's (`config_get` maps names to the host's store): Q5.
- **Would move:** 5 functions, 41 function lines (about 50 with comments).
- **Depends on:** Nothing of `rdcu_hcd.h`.
- **State the moving functions name:** 0 fields of `HCD_CONTROLLER`.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `xhciRegKnown` | 10 | 7 | b | - | - | moves (with its callers) |
| `XhciRegCallSeen` | 18 | 4 | b | - | - | moves (with its callers) |
| `XhciRegState` | 23 | 7 | b | - | - | moves (with its callers) |
| `XhciRegPick` | 31 | 10 | b | - | - | moves (with its callers) |
| `XhciRegPickedState` | 42 | 13 | b | - | - | moves (with its callers) |

### 4.3 `rdcu_hcd_svc.c` (was `hcd_svc.c`)

848 lines, 30 functions (620 lines inside them). The host side of `hcd_svc.h`: waits, configuration space, the timers, the reset request and its recorders, the event ring's segment, DMA not stopped, the lock's word.

- **Verdict:** Splits. Stays: the service implementations (`HcdWaitEvent`, `HcdSvcWaitMs`, `hcdConfigIrp`, the timers and their DPCs, `HcdTimersDrain`). Moves: what 0006 makes core operations: the reason recorders (`hcdSvcWhyPlaceLocked`, `hcdSvcRecordRecLocked`, `HcdSvcRecordWhyLocked`, `HcdSvcWhyStageLocked`, `HcdSvcWhyPlaceLocked`), `HcdSvcEventRing` (0006: "Not a service"), and `hcdSvcRequestReset` with its two entries, under choice 7(a) (read: it masks the interrupts, declares the controller failed once, defers the request while a left command's debt stands, records the reason and place, and wakes the thread). `hcdArmIsOlder`, the supersession order of the one-shot timer, moves under choice 5(a) and stays under 5(b).
- **Would move:** 9 functions, 156 function lines (about 210 with comments).
- **Depends on:** `HcdControllerFromExt` (the `CONTAINING_RECORD` from `XHCI_EXTENSION` to `HCD_CONTROLLER`, 9 uses here): the moved code finds the host's structure from the core's. Under 0006 it holds the `host` handle instead. Fields `Left` (the left-command debt) and the reason records.
- **State the moving functions name:** 4 fields of `HCD_CONTROLLER`, of which 1 have a kernel type or a Windows structure: `EvtRingVa` (PVOID).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `HcdRelativeMs` | 20 | 11 | a | - | - | stays |
| `HcdWaitEvent` | 52 | 17 | a | KeDelayExecutionThread: sleep; KeWaitForSingleObject: event_wait | - | host shim |
| `HcdSvcWaitMs` | 71 | 8 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdConfigDone` | 84 | 9 | a | KeSetEvent: event_set | - | host shim |
| `hcdConfigPswTrace` | 113 | 35 | a | - | - | stays |
| `hcdConfigIrp` | 176 | 59 | a | IoAllocateIrp: Windows; IoCallDriver: Windows; IoFreeIrp: Windows; IoGetNextIrpStackLocation: Windows; KeGetCurrentIrql: none (context query); KeInitializeEvent: event_init | HcdWaitEvent (event_wait); types: IRP_MJ_PNP, IRP_MN_READ_CONFIG, IRP_MN_WRITE_CONFIG | stays |
| `HcdSvcConfigSpace` | 236 | 9 | a | - | hcdConfigIrp | stays |
| `HcdSvcConfigReadAs` | 248 | 8 | a | - | hcdConfigIrp | stays |
| `hcdTimerDpc` | 264 | 27 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetEvent: event_set | - | host shim |
| `hcdFrameDpc` | 304 | 26 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetTimer: timer or tick (choice 5) | - | stays |
| `HcdFrameTimerStart` | 332 | 13 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetTimer: timer or tick (choice 5) | - | host shim |
| `hcdTolDpc` | 360 | 22 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetTimer: timer or tick (choice 5) | - | stays |
| `HcdTolClockStart` | 385 | 13 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetTimer: timer or tick (choice 5) | - | host shim |
| `HcdTolNow` | 400 | 4 | b | - | - | stays |
| `HcdTimersInit` | 406 | 21 | a | KeInitializeDpc x3: kick (the host DPC); KeInitializeEvent: event_init; KeInitializeSpinLock: host creates the lock; KeInitializeTimer x3: timer or tick (choice 5) | - | host shim |
| `hcdArmIsOlder` | 438 | 33 | a | - | - | stays |
| `HcdSvcArmTimer` | 477 | 81 | a | KeAcquireSpinLock: a lock (see 3.2); KeCancelTimer: timer or tick (choice 5); KeClearEvent: event_reset; KeReleaseSpinLock: a lock (see 3.2); KeSetTimer: timer or tick (choice 5) | - | host shim |
| `HcdTimersDrain` | 564 | 43 | a | KeAcquireSpinLock x3: a lock (see 3.2); KeCancelTimer x3: timer or tick (choice 5); KeDelayExecutionThread: sleep; KeReleaseSpinLock x3: a lock (see 3.2); KeSetEvent: event_set | HcdWaitEvent (event_wait) | host shim |
| `HcdTimersOpen` | 609 | 8 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdSvcWhyPlaceLocked` | 629 | 19 | b | - | - | moves (with its callers) |
| `hcdSvcRecordRecLocked` | 654 | 20 | b | - | - | moves (src/common) |
| `HcdSvcRecordWhyLocked` | 679 | 8 | b | - | - | moves (with its callers) |
| `HcdSvcWhyStageLocked` | 696 | 8 | b | - | - | moves (src/common) |
| `HcdSvcWhyPlaceLocked` | 706 | 5 | b | - | - | moves (with its callers) |
| `hcdSvcRequestReset` | 722 | 62 | c | - | HcdThreadWake (wake_work) | moves (src/xhci) |
| `HcdSvcRequestResetWhy` | 786 | 5 | b | - | - | moves (with its callers) |
| `HcdSvcRequestResetPlaced` | 793 | 14 | b | - | - | moves (with its callers) |
| `HcdSvcEventRing` | 809 | 15 | b | - | - | moves (src/xhci) |
| `HcdSvcDmaNotStopped` | 826 | 13 | a | - | HcdStageCloseAdmission | stays |
| `HcdSvcControllerLock` | 845 | 4 | a | - | - | stays |

### 4.4 `rdcu_hcd_dma.c` (was `hcd_dma.c`)

1140 lines, 31 functions (879 lines inside them). The only `IoGetDmaAdapter` and DMA adapter calls: the common buffer, the event ring's block, the stream and isochronous blocks, the boot's DMA ledger, the map-register path for staging off, the kept blocks after an unproven halt.

- **Verdict:** Stays, but for one function: it is the host's `dma_alloc`, `dma_free` and `dma_keep`, and the host side of choice 6(a). `hcdDmaEventRingOpen` (57 lines) holds the choice between the 256-TRB ring in the controller block and a 1,024-TRB block of its own, which 0006 makes the core's (`XhciEventRingPick`, "Not a service"); it moves over `dma_alloc`.
- **Would move:** 1 functions, 57 function lines (about 70 with comments).
- **Depends on:** Fields `EvtBlockPa`, `EvtBlockVa`, `EvtRingVa`, `EvtPick`, `EvtWanted`.
- **State the moving functions name:** 9 fields of `HCD_CONTROLLER`, of which 3 have a kernel type or a Windows structure: `EvtBlockPa` (PHYSICAL_ADDRESS), `EvtBlockVa` (PVOID), `EvtRingVa` (PVOID).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `HcdDmaLedgerInit` | 53 | 7 | a | KeInitializeSpinLock: host creates the lock | - | host shim |
| `hcdLedgerPrint` | 64 | 11 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdLedgerCharge` | 78 | 27 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdLedgerPrint | stays |
| `hcdLedgerReturn` | 106 | 9 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | stays |
| `hcdLedgerKeep` | 116 | 23 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | stays |
| `hcdDmaAlloc` | 143 | 27 | c | DmaOps.AllocateCommonBuffer: dma_alloc/dma_free; DmaOps.FreeCommonBuffer: dma_alloc/dma_free | hcdLedgerCharge; hcdLedgerReturn | stays |
| `hcdDmaFree` | 173 | 17 | c | DmaOps.FreeCommonBuffer: dma_alloc/dma_free | hcdLedgerKeep; hcdLedgerReturn | stays |
| `hcdDmaEventRingOpen` | 199 | 57 | c | - | hcdDmaAlloc; hcdDmaFree | moves (src/xhci) |
| `hcdDmaEventRingClose` | 259 | 12 | a | - | hcdDmaFree | stays |
| `HcdDmaOpen` | 272 | 64 | a | DmaOps.PutDmaAdapter: client buffer (choice 6); IoGetDmaAdapter: Windows | hcdDmaAlloc; hcdLedgerPrint | stays |
| `hcdDmaQemuTotals` | 343 | 19 | a | - | hcdLedgerPrint | stays |
| `HcdDmaClose` | 364 | 26 | a | DmaOps.PutDmaAdapter: client buffer (choice 6) | hcdDmaEventRingClose; hcdDmaFree; hcdDmaQemuTotals | stays |
| `HcdDmaStreamAlloc` | 401 | 4 | a | - | hcdDmaAlloc | stays |
| `HcdDmaStreamFree` | 409 | 5 | a | - | hcdDmaFree | stays |
| `HcdDmaStreamKeep` | 417 | 4 | a | - | hcdLedgerKeep | stays |
| `hcdXferVa` | 445 | 4 | a | MmGetMdlVirtualAddress: client buffer (choice 6) | - | host shim |
| `hcdMapStart` | 452 | 51 | a | DmaOps.AllocateAdapterChannel: client buffer (choice 6); InterlockedDecrement: none (atomic); KeAcquireSpinLock x3: a lock (see 3.2); KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred); KeReleaseSpinLock x4: a lock (see 3.2); and 1 more | HcdDmaMapKick | stays |
| `hcdMapDoneDpc` | 510 | 17 | a | InterlockedDecrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdMapStart | stays |
| `hcdMapDpc` | 528 | 11 | a | InterlockedDecrement: none (atomic) | hcdMapStart | stays |
| `HcdDmaMapKick` | 542 | 7 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeInsertQueueDpc: kick | - | host shim |
| `hcdMapWide` | 557 | 29 | c | DmaOps.MapTransfer: client buffer (choice 6); MmGetMdlVirtualAddress: client buffer (choice 6) | - | stays |
| `hcdMapProbe` | 594 | 32 | c | DmaOps.MapTransfer: client buffer (choice 6); InterlockedDecrement: none (atomic); KeSetEvent: event_set | hcdXferVa | stays |
| `hcdMapExecute` | 642 | 145 | c | DmaOps.MapTransfer: client buffer (choice 6); InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeInsertQueueDpc: kick; KeReleaseSpinLock: a lock (see 3.2) | HcdIoDeferred; hcdMapProbe; hcdMapWide; hcdXferVa | stays |
| `HcdDmaMapQueue` | 790 | 10 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdMapStart | stays |
| `HcdDmaUnmap` | 803 | 16 | a | DmaOps.FlushAdapterBuffers: client buffer (choice 6); DmaOps.FreeMapRegisters: client buffer (choice 6); KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred) | hcdXferVa | stays |
| `HcdDmaInitObjects` | 824 | 14 | a | KeInitializeDpc x2: kick (the host DPC); KeInitializeSpinLock: host creates the lock | HcdStageInitObjects | stays |
| `HcdDmaMapDrain` | 865 | 35 | a | KeAcquireSpinLock: a lock (see 3.2); KeDelayExecutionThread: sleep; KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdWideCheck` | 918 | 88 | a | DmaOps.FlushAdapterBuffers: client buffer (choice 6); DmaOps.FreeMapRegisters: client buffer (choice 6); KeInitializeEvent: event_init; KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred); KeWaitForSingleObject: event_wait; and 1 more | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdDmaMapDrain; HcdDmaMapQueue; HcdPoolMdlBuild; and 1 more; types: PMDL | stays |
| `hcdDmaWideOpenDirect` | 1021 | 56 | a | IoIsWdmVersionAvailable: none (system identity) | HcdPoolAlloc (mem_alloc); hcdWideCheck | stays |
| `HcdDmaWideOpen` | 1078 | 19 | a | - | hcdDmaWideOpenDirect | stays |
| `HcdDmaWideClose` | 1108 | 33 | a | - | HcdPoolFree (mem_free) | host shim |

### 4.5 `rdcu_hcd_log.c` (was `hcd_log.c`)

698 lines, 7 functions (583 lines inside them). The log ring's sink: the DebugView emit from the controller thread, and the counter block published at start and refreshed from the poll.

- **Verdict:** Splits. Moves: `hcdLogTolLocked`, `hcdLogCountersLocked` (249 lines, pure: it traces the counter block), `hcdCountersTrace`, `HcdCountersPoll`, and `HcdLogFlush`'s decision (it measures the IRQL, decides and drains under the lock, emits outside). Stays: `hcdLogEmit` (`DbgPrint`, the one release-flavour import of it: `log_line`'s host side) and `HcdCountersStart` (two `InterlockedIncrement`).
- **Would move:** 5 functions, 546 function lines (about 650 with comments).
- **Depends on:** 44 `HCD_CONTROLLER` fields, most of them `hc->Counters` (the device matrix's counter block, `xhci_counters.h`), whose layout the Tree and `scripts\vm-matrix\gen-offsets.ps1` read: Q9. `KeGetCurrentIrql` in `HcdLogFlush` (G6).
- **State the moving functions name:** 44 fields of `HCD_CONTROLLER`.
- **Kernel calls in the moving functions with no service:** KeGetCurrentIrql (context query) in 1.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdLogEmit` | 48 | 11 | a | DbgPrint: log_line | - | host shim |
| `hcdLogTolLocked` | 67 | 85 | b | - | - | moves (src/common) |
| `hcdLogCountersLocked` | 158 | 249 | b | - | - | moves (src/common) |
| `HcdLogFlush` | 419 | 57 | c | KeGetCurrentIrql: none (context query) | hcdLogEmit | moves (src/common) |
| `hcdCountersTrace` | 488 | 115 | b | - | - | moves (with its callers) |
| `HcdCountersStart` | 622 | 26 | a | InterlockedIncrement x2: none (atomic) | - | stays |
| `HcdCountersPoll` | 659 | 40 | b | - | - | moves (src/xhci) |

### 4.6 `rdcu_hcd_retry.c` (was `hcd_retry.c`)

702 lines, 20 functions (565 lines inside them). A controller stopped after repeated failures, tried again: the driver half. Every decision is `xhci_retry.c`'s; this file gathers the inputs under the controller lock, sweeps the root ports and carries out what is decided (head comment). Sampled: classified by the scan with its head comment.

- **Verdict:** Splits, nearly whole: every function moves but `hcdRetrySysNow` (a `KeQuerySystemTime` shim: `clock_ms`). Record 0001 counted one kernel call; the scan finds the same one.
- **Would move:** 19 functions, 558 function lines (about 690 with comments).
- **Depends on:** The power gate (`HcdPowerGateEnter`/`Leave` in `HcdRetryThreadStep`: G4), six qemu-flavour hooks (`HcdInjResetAnswer`, `HcdInjRetryHeld`, `HcdInjRetryOnes`, `HcdInjRetryPortsc`, `HcdInjSweepBreak`; Q3), `HcdThreadWake` (`wake_work`), `HcdTolNow` (`clock_ms`). Its commit runs inside `hcdRecover`'s hold (ctl) through `HcdRetryCommitLocked`, so it moves with or before the recovery. State: the retry fields of `HCD_CONTROLLER` (`RetryPort`, `RetrySweep`, `RetryManaged`, `RetryFeed` and others), `Common` (the PnP and power state of the FDO, read to decide), `BarVa`.
- **State the moving functions name:** 28 fields of `HCD_CONTROLLER`, of which 2 have a kernel type or a Windows structure: `BarVa` (PVOID), `Common` (HCD_COMMON).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdRetrySeconds` | 41 | 7 | b | - | - | moves (with its callers) |
| `hcdRetrySysNow` | 52 | 7 | a | KeQuerySystemTime: clock_ms | - | host shim |
| `hcdRetryInputsLocked` | 67 | 42 | b | - | - | moves (src/common) |
| `hcdRetryRevalLocked` | 114 | 13 | b | - | - | moves (src/xhci) |
| `hcdRetryManaged` | 131 | 17 | b | - | - | moves (src/xhci) |
| `hcdRetryFeed` | 153 | 17 | b | - | - | moves (with its callers) |
| `hcdRetryBreakAll` | 174 | 11 | b | - | - | moves (src/common) |
| `hcdRetrySweep` | 193 | 140 | c | - | HcdInjResetAnswer; HcdInjRetryPortsc; HcdInjSweepBreak | moves (src/xhci) |
| `HcdRetryStart` | 335 | 23 | b | - | - | moves (src/common) |
| `HcdRetryThreadStep` | 365 | 103 | c | - | HcdThreadWake (wake_work); HcdTolNow (clock_ms); hcdRetrySysNow (clock_ms); HcdPowerGateEnter; HcdPowerGateLeave | moves (src/common) |
| `HcdRetryCommitLocked` | 478 | 61 | c | - | HcdTolNow (clock_ms); hcdRetrySysNow (clock_ms); HcdInjRetryHeld; HcdInjRetryOnes | moves (src/xhci) |
| `HcdRetryDefersLocked` | 543 | 4 | b | - | - | moves (src/common) |
| `HcdRetryAttemptLocked` | 550 | 4 | b | - | - | moves (src/common) |
| `HcdRetryRecoverEndLocked` | 561 | 32 | b | - | - | moves (src/common) |
| `HcdRetryStop` | 596 | 15 | b | - | - | moves (src/common) |
| `HcdRetryLeave` | 615 | 11 | b | - | - | moves (src/common) |
| `HcdRetryPowerLocked` | 630 | 7 | b | - | - | moves (src/common) |
| `HcdRetryResumeLatched` | 645 | 34 | b | - | - | moves (src/common) |
| `HcdRetryReleaseProved` | 682 | 8 | b | - | - | moves (with its callers) |
| `HcdRetryStatusLocked` | 694 | 9 | c | - | hcdRetrySysNow (clock_ms) | moves (src/common) |

### 4.7 `rdcu_hcd_quirk.c` (was `hcd_quirk.c`)

771 lines, 26 functions (542 lines inside them). Linux's xHCI controller quirks, the FDO's half: values read at each start, the identity `XhciMsiAvoid` needs, the ASMedia flow-control write after reset and resume (Q9 of record 20), the AMD bit before suspend (Q16), the two shutdown quirks (Q4, Q5) and the bounded log flush after them, the stuck-link check after resume (Q12).

- **Verdict:** Splits; most moves to `src/xhci` beside `xhci_quirk.c`. Stays: the value reads (`hcdQuirkRead` over `HcdReadValueDword`, `hcdQuirkReadIdentity`, `HcdQuirkAddDevice`: config), the configuration-space shims (`hcdQuirkConfigByte`, `hcdQuirkConfigWrite`, `hcdQuirkEhciWrite`: `pci_read`/`pci_write`), `hcdQuirkAsmStall` (`stall`), `HcdQuirkFlushAck`. `HcdQuirkShutdownFlush` waits for the thread's flush (`event_reset`, `event_wait`, `wake_work`).
- **Would move:** 17 functions, 441 function lines (about 630 with comments).
- **Depends on:** `HcdQuirkShutdown` runs "before the D3 IRP goes down" at system shutdown: 0006 has no shutdown entry (G13). `HcdQuirkMsiAvoid` calls `HcdMsiSystem` (msi86, Windows). Fields `QuirkIdentity`, `ShutFlush*`, `Common`, `BarVa`.
- **State the moving functions name:** 21 fields of `HCD_CONTROLLER`, of which 3 have a kernel type or a Windows structure: `BarVa` (PVOID), `Common` (HCD_COMMON), `ShutFlushDone` (KEVENT).
- **Kernel calls in the moving functions with no service:** InterlockedIncrement (atomic) in 1.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdQuirkRead` | 72 | 13 | a | - | HcdReadValueDword | stays |
| `hcdQuirkReadIdentity` | 89 | 14 | a | - | HcdSvcConfigSpace (pci_read/pci_write) | host shim |
| `HcdQuirkAddDevice` | 112 | 16 | a | - | HcdMsiSystem; hcdQuirkRead; hcdQuirkReadIdentity | stays |
| `HcdQuirkFilterAvoid` | 136 | 15 | b | - | - | moves (src/xhci) |
| `HcdQuirkStartBegin` | 154 | 4 | b | - | - | moves (src/xhci) |
| `HcdQuirkMsiAvoid` | 171 | 45 | c | - | HcdMsiSystem; hcdQuirkRead; hcdQuirkReadIdentity | moves (src/xhci) |
| `HcdQuirkMsiRefused` | 219 | 6 | b | - | - | moves (src/xhci) |
| `HcdQuirkPublishLocked` | 228 | 36 | b | - | - | moves (src/xhci) |
| `hcdQuirkPublish` | 266 | 8 | b | - | - | moves (with its callers) |
| `hcdQuirkNote` | 276 | 5 | b | - | - | moves (src/xhci) |
| `hcdQuirkWindow` | 284 | 6 | b | - | - | moves (with its callers) |
| `hcdQuirkConfigByte` | 293 | 11 | a | - | HcdSvcConfigSpace (pci_read/pci_write) | host shim |
| `hcdQuirkConfigWrite` | 306 | 15 | a | - | HcdSvcConfigSpace (pci_read/pci_write) | host shim |
| `hcdQuirkAsmControl` | 324 | 4 | a | - | hcdQuirkConfigByte | stays |
| `hcdQuirkAsmStall` | 331 | 5 | a | KeStallExecutionProcessor: stall | - | host shim |
| `hcdQuirkAsmWait` | 341 | 6 | b | - | - | moves (src/xhci) |
| `HcdQuirkAsmFlow` | 361 | 55 | c | - | hcdQuirkConfigWrite | moves (src/xhci) |
| `HcdQuirkStart` | 426 | 36 | c | - | HcdSvcConfigSpace (pci_read/pci_write); hcdQuirkRead | moves (src/xhci) |
| `HcdQuirkSuspend` | 474 | 40 | b | - | - | moves (src/xhci) |
| `hcdQuirkEhciWrite` | 516 | 14 | a | - | HcdSvcConfigSpace (pci_read/pci_write); hcdQuirkConfigWrite | stays |
| `HcdQuirkShutdown` | 549 | 104 | c | - | hcdQuirkEhciWrite | moves (src/xhci) |
| `HcdQuirkShutdownFlush` | 666 | 42 | c | InterlockedIncrement: none (atomic); KeClearEvent x2: event_reset; KeWaitForSingleObject: event_wait | HcdThreadWake (wake_work) | moves (with its callers) |
| `HcdQuirkFlushAck` | 715 | 9 | a | InterlockedExchange: none (atomic); KeSetEvent: event_set | - | host shim |
| `HcdQuirkResumed` | 733 | 17 | c | - | - | moves (src/xhci) |
| `HcdQuirkLinkNoOp` | 753 | 7 | b | - | - | moves (src/xhci) |
| `HcdQuirkLinkPadded` | 763 | 9 | b | - | - | moves (src/xhci) |

### 4.8 `rdcu_hcd_dev.c` (was `hcd_dev.c`)

1242 lines, 42 functions (957 lines inside them). The device layer the core calls into (`xhci_hw.h`'s `XhciSlot*` and `XhciRootHub*` call-outs): command completions handed to the thread's waiter, port changes marked for the thread, transfer events matched to their pipe. Its head comment: "KeSetEvent is the only call out of the driver".

- **Verdict:** Splits; most moves. It is the far end of the core's 20 call-outs (record 0001, 2.2): under 0006 these become internal to the core's device layer (choice 1), and the hand-offs become services: `KeSetEvent` (`event_set`) and `HcdThreadWake` (`wake_work`). Stays, or becomes the completion queue: `hcdEp0Result` and `hcdPipeResult`, which call `HcdIoRetired`, `HcdIoRefillFlush`, `HcdBotXferRetired`, `HcdHubXferRetired` (the Windows transfer path) and `XhciSlotDeferredWork` (`HcdIoDeferred`).
- **Would move:** 27 functions, 747 function lines (about 970 with comments).
- **Depends on:** `HcdControllerFromExt` (15 uses). Fields `CmdDone*`, `XferDoneEvent`, `CmdDoneEvent`, `PortChange`, `SlotDevice`, `Xstat`. `HCD_USB_DEVICE`, `HCD_PIPE` and `HCD_XFER` of `rdcu_hcd.h` (the last holds `PIRP` and `PMDL`).
- **State the moving functions name:** 28 fields of `HCD_CONTROLLER`, of which 2 have a kernel type or a Windows structure: `CmdDoneEvent` (KEVENT), `XferDoneEvent` (KEVENT).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `XhciSlotInit` | 35 | 18 | b | - | - | moves (with its callers) |
| `XhciSlotCommandEvent` | 56 | 25 | c | KeSetEvent: event_set | - | moves (with its callers) |
| `XhciSlotCommandAbortEnded` | 87 | 15 | c | KeSetEvent: event_set | - | moves (src/common) |
| `XhciSlotCommandLost` | 105 | 17 | c | KeSetEvent: event_set | - | moves (with its callers) |
| `hcdSlotFatalMark` | 131 | 18 | a | - | HcdThreadWake (wake_work) | host shim |
| `XhciSlotCommandSlotFatal` | 152 | 6 | a | - | hcdSlotFatalMark | stays |
| `hcdTolCountProgress` | 168 | 16 | a | - | - | stays |
| `hcdTolCountRetry` | 192 | 16 | c | - | HcdThreadWake (wake_work) | moves (with its callers) |
| `hcdWhyXferFatal` | 219 | 21 | b | - | - | moves (src/common) |
| `hcdEp0Result` | 248 | 40 | c | KeSetEvent: event_set | HcdThreadWake (wake_work) | moves (with its callers) |
| `hcdPipeResult` | 294 | 51 | a | - | HcdThreadWake (wake_work); HcdBotXferRetired; HcdHubXferRetired | stays |
| `hcdIsoEvent` | 361 | 79 | c | - | hcdPipeResult | moves (src/xhci) |
| `hcdSysUnitsNow` | 444 | 7 | c | KeQuerySystemTime: clock_ms | - | moves (src/xhci) |
| `HcdTraceLocked` | 457 | 13 | b | - | hcdSysUnitsNow (clock_ms) | moves (with its callers) |
| `HcdTrace` | 473 | 9 | b | - | - | moves (with its callers) |
| `HcdTraceCapture` | 486 | 19 | b | - | hcdSysUnitsNow (clock_ms) | moves (with its callers) |
| `hcdEventPipe` | 506 | 13 | b | - | - | moves (with its callers) |
| `hcdEventStream` | 524 | 10 | b | - | - | moves (src/xhci) |
| `hcdStreamHaltDrain` | 540 | 11 | b | - | HcdThreadWake (wake_work); hcdSysUnitsNow (clock_ms) | moves (with its callers) |
| `hcdDevStopUntouched` | 555 | 26 | b | - | - | moves (src/xhci) |
| `hcdTolCountEvent` | 590 | 19 | c | - | hcdSysUnitsNow (clock_ms) | moves (src/common) |
| `hcdTolSumQueue` | 612 | 9 | b | - | - | moves (with its callers) |
| `hcdTolCycleEvent` | 632 | 16 | c | - | - | moves (src/common) |
| `XhciDeviceNotificationEvent` | 657 | 15 | c | - | - | moves (src/xhci) |
| `XhciSlotTransferEvent` | 683 | 187 | c | - | hcdSysUnitsNow (clock_ms); hcdPipeResult; hcdSlotFatalMark | moves (src/xhci) |
| `HcdDevRetryReplay` | 882 | 28 | c | - | hcdPipeResult | moves (src/xhci) |
| `hcdSettlePipe` | 918 | 39 | c | - | HcdThreadWake (wake_work); hcdPipeResult | moves (src/xhci) |
| `HcdDevStopSettle` | 966 | 39 | c | - | HcdThreadWake (wake_work); hcdPipeResult | moves (src/xhci) |
| `XhciSlotDrainSettled` | 1009 | 25 | b | - | - | moves (with its callers) |
| `XhciSlotDeferredWork` | 1036 | 6 | a | - | HcdIoDeferred | stays |
| `XhciSlotDeferredWorkForced` | 1044 | 5 | a | - | - | stays |
| `hcdPipeSaveBusy` | 1055 | 15 | a | - | - | stays |
| `XhciSlotSaveBusy` | 1078 | 41 | a | - | - | stays |
| `XhciSlotSaveCommit` | 1127 | 13 | b | - | - | moves (src/common) |
| `XhciSlotSaveSpoiled` | 1146 | 12 | a | - | - | stays |
| `XhciSlotResumeSweep` | 1160 | 4 | a | - | - | stays |
| `XhciSlotInvalidateAll` | 1172 | 18 | c | - | HcdThreadWake (wake_work) | moves (with its callers) |
| `XhciRootHubInit` | 1196 | 12 | a | - | - | stays |
| `XhciRootHubPortEvent` | 1212 | 10 | a | - | - | stays |
| `XhciRootHubDeferredWork` | 1224 | 5 | a | - | - | stays |
| `XhciRootHubDeferredReport` | 1232 | 5 | a | - | - | stays |
| `XhciRootHubRetireOperations` | 1239 | 4 | a | - | - | stays |

### 4.9 `rdcu_hcd_poll.c` (was `hcd_poll.c`)

888 lines, 26 functions (718 lines inside them). Polled event delivery and the dead-line watcher, the kernel half: the decisions are `xhci_poll.c`'s; this file owns the timer, its DPC, `PollLock`, the register and configuration access. Lock order: the controller lock, then `PollLock`; `KeSynchronizeExecution` with the controller lock held or none, never with `PollLock` (head comment).

- **Verdict:** Splits. Under choice 5(a), assumed by 0006, the polling promotion after a doorbell is the xHCI core's own: `HcdSvcDoorbell`, `HcdPollPromoteLocked`, `HcdPollPeekLocked`, `hcdPollDpc` (178 lines, the deferred run of the poller), `hcdPollMove`, `HcdPollContain` move, and the poll timer becomes the host's deferred tick asked for at a stated time. Stays: `hcdPollNow` (`clock_ms`), `hcdPollArm` (`KeSetTimer` with the DPC), `HcdPollInitObjects`.
- **Would move:** 24 functions, 702 function lines (about 870 with comments).
- **Depends on:** `KeSynchronizeExecution` in `hcdPollRetireLocked` and `HcdPollContain` (G5). The finer timer's inputs, `HcdTmrActiveLocked`, `HcdTmrBoundaryLocked`, `HcdTmrGrantLocked`, `HcdTmrSignalLocked` (tmr, staying). Fields `PollLock`, `PollTimer`, `PollTimerDpc`, `IsrDpc`, `Interrupt`, `Tmr`, `Common`, and the `Poll*` state.
- **State the moving functions name:** 31 fields of `HCD_CONTROLLER`, of which 7 have a kernel type or a Windows structure: `Common` (HCD_COMMON), `Interrupt` (PKINTERRUPT), `IsrDpc` (KDPC), `PollLock` (KSPIN_LOCK), `PollTimer` (KTIMER), `PollTimerDpc` (KDPC), `Tmr` (HCD_TMR).
- **Kernel calls in the moving functions with no service:** InterlockedDecrement (atomic) in 1, InterlockedIncrement (atomic) in 1, KeSynchronizeExecution (interrupt sync) in 2.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdPollNow` | 38 | 7 | a | KeQuerySystemTime: clock_ms | - | host shim |
| `hcdPollArm` | 49 | 9 | a | KeSetTimer: timer or tick (choice 5) | - | host shim |
| `hcdPollFirstState` | 61 | 5 | b | - | - | moves (with its callers) |
| `HcdPollInitObjects` | 68 | 7 | c | KeInitializeDpc: kick (the host DPC); KeInitializeSpinLock: host creates the lock; KeInitializeTimer: timer or tick (choice 5) | - | moves (src/xhci) |
| `HcdPollOpen` | 81 | 19 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | moves (src/xhci) |
| `hcdPollAdmitted` | 103 | 7 | b | - | - | moves (with its callers) |
| `HcdPollGrant` | 118 | 34 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdPollNow (clock_ms); HcdTmrGrantLocked; hcdPollArm | moves (src/xhci) |
| `HcdPollRevoke` | 155 | 11 | c | - | HcdTmrBoundaryLocked | moves (with its callers) |
| `HcdPollClose` | 173 | 26 | c | KeAcquireSpinLock x2: a lock (see 3.2); KeCancelTimer: timer or tick (choice 5); KeDelayExecutionThread: sleep; KeReleaseSpinLock x2: a lock (see 3.2) | - | moves (src/xhci) |
| `hcdPollRegRead` | 210 | 13 | b | - | - | moves (src/xhci) |
| `hcdPollClearInte` | 226 | 7 | b | - | - | moves (src/xhci) |
| `hcdPollWriteIman` | 235 | 4 | b | - | - | moves (src/xhci) |
| `hcdPollRetireSync` | 242 | 16 | b | - | - | moves (src/xhci) |
| `hcdPollPublishSync` | 261 | 5 | b | - | - | moves (with its callers) |
| `hcdPollRetireLocked` | 272 | 29 | c | KeSynchronizeExecution: none (run beside the interrupt) | - | moves (with its callers) |
| `HcdPollContain` | 310 | 59 | c | KeSynchronizeExecution: none (run beside the interrupt) | - | moves (src/xhci) |
| `HcdPollThreadPass` | 375 | 22 | c | - | hcdPollNow (clock_ms); HcdPowerGateEnter; HcdPowerGateLeave | moves (src/xhci) |
| `HcdPollPeekLocked` | 407 | 23 | c | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeInsertQueueDpc: kick; KeReleaseSpinLock: a lock (see 3.2) | - | moves (src/xhci) |
| `HcdPollPromoteLocked` | 435 | 51 | c | KeAcquireSpinLock: a lock (see 3.2); KeCancelTimer: timer or tick (choice 5); KeReleaseSpinLock: a lock (see 3.2) | hcdPollNow (clock_ms); HcdTmrActiveLocked; hcdPollArm | moves (src/xhci) |
| `HcdSvcDoorbell` | 494 | 31 | c | - | - | moves (src/xhci) |
| `HcdPollPortsBusy` | 528 | 8 | b | - | - | moves (with its callers) |
| `hcdPollQemuLatch` | 543 | 13 | b | - | - | moves (with its callers) |
| `hcdPollBus` | 563 | 70 | b | - | - | moves (src/xhci) |
| `hcdPollLook` | 638 | 24 | b | - | - | moves (src/xhci) |
| `hcdPollMove` | 669 | 40 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdTmrSignalLocked | moves (src/xhci) |
| `hcdPollDpc` | 711 | 178 | c | KeAcquireSpinLock x5: a lock (see 3.2); KeReleaseSpinLock x5: a lock (see 3.2) | HcdThreadWake (wake_work); hcdPollNow (clock_ms); HcdTmrActiveLocked; HcdTmrBoundaryLocked; hcdPollArm | moves (src/xhci) |

### 4.10 `rdcu_hcd_ctl.c` (was `hcd_ctl.c`)

5481 lines, 117 functions (4192 lines inside them). The controller FDO's start and stop, its interrupt, its PASSIVE-level thread, the in-place recovery, the all-ones containment, the backstop, the registry values read at start, the Intel port switchover's and the PIRQ routing's host accessors, the delivery settlement.

- **Verdict:** Splits. Moves: the recovery and containment (`hcdRecover`, 236 lines; `hcdContain`, `hcdContainProof`, `hcdContainProveBme`, `hcdTerminalRelease`, `hcdRecoverSettle`, `hcdLatchCauseLocked`, `hcdRestoreBusMaster`, the admission tests), the backstop (`HcdCtlBackstopTick`, `HcdDrainPending`), the health poll's body (`hcdPoll`), `HcdControllerFail`, and the ISR's and DPC's controller part (`hcdIsr` into `ctl_interrupt`, `hcdIsrDpc` and `hcdRearmPeek` into `ctl_deferred`). `hcdStartBody` (304 lines) and `hcdStopBody` (127) are orchestration: their order becomes the body of `ctl_start`, and of `ctl_stop` and `ctl_release` (choice 8); they were left out of the count. Stays: the registry reads (`hcdReadValues`, 372 lines, which push values into `XHCI_EXTENSION` fields: choice 15 is "pushed" today), the PSW and PIRQ accessors, `HcdNoRouteAddDevice`, the delivery settlement and the interrupt connection, the thread's creation and its Windows 9x end (`HcdThreadEnd9x`, x86 inline assembly).
- **Would move:** 27 functions, 820 function lines (about 1070 with comments).
- **Depends on:** `KeRaiseIrql`/`KeLowerIrql` in `hcdRecover`, `hcdPoll`, `hcdStartBody`, `hcdStopBody` (G7). The power gate (G4). Eighteen qemu-flavour hook sites (Q3). Fields `Common`, `BarVa`, `DpcClosed`, `DpcsInFlight`, `IsrDpc`, `Interrupt`. The PSW and PIRQ accessors serve `xhci_psw.c` and `xhci_pirq.c` in the core through accessor tables (`XHCI_PIRQ_IO`), already a host interface; they need another function's configuration space and a physical window that is not a BAR (G10) and a registry write (G11).
- **State the moving functions name:** 26 fields of `HCD_CONTROLLER`, of which 3 have a kernel type or a Windows structure: `Common` (HCD_COMMON), `IsoContext` (PVOID), `IsrDpc` (KDPC).
- **Kernel calls in the moving functions with no service:** InterlockedDecrement (atomic) in 3, InterlockedIncrement (atomic) in 2, KeLowerIrql (raise) in 2, KeRaiseIrql (raise) in 2.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdTakeDword` | 274 | 25 | a | - | - | stays |
| `hcdQueryDword` | 303 | 28 | a | RtlQueryRegistryValues: config_get | - | host shim |
| `hcdReadDword` | 345 | 4 | a | - | hcdReadDwordFrom | stays |
| `hcdReadDwordFrom` | 354 | 41 | a | IoOpenDeviceRegistryKey: config_get; ZwClose: Windows | hcdQueryDword | stays |
| `HcdReadValueDword` | 399 | 4 | a | - | hcdReadDword | stays |
| `hcdReadLogSwitches` | 407 | 30 | c | - | hcdReadDword | stays |
| `hcdVersionCounters` | 445 | 15 | b | - | - | moves (src/xhci) |
| `hcdReadEventRing` | 468 | 50 | c | READ_REGISTER_ULONG: reg_read/reg_write | hcdReadDword | stays |
| `hcdReadValues` | 519 | 372 | c | InterlockedExchange: none (atomic); IoIsWdmVersionAvailable x4: none (system identity) | HcdAcpiOpen; hcdReadDword; hcdReadLogSwitches | stays |
| `hcdTakeSilent` | 905 | 14 | a | - | - | stays |
| `hcdReadSilent` | 934 | 43 | a | IoIsWdmVersionAvailable: none (system identity); RtlQueryRegistryValues: config_get | hcdReadDword | stays |
| `HcdSvcQemuPsiE460` | 981 | 4 | a | - | - | stays |
| `HcdCtlQemuReadDword` | 988 | 4 | a | - | hcdReadDword | stays |
| `HcdCtlQemuReadMachineDword` | 999 | 12 | a | - | hcdQueryDword | stays |
| `hcdTolApplies` | 1015 | 35 | b | - | - | moves (src/common) |
| `hcdStreamDeqApplies` | 1059 | 9 | c | - | HcdInjStreamStart | moves (src/xhci) |
| `hcdFirmwareNote` | 1074 | 18 | b | - | - | moves (src/xhci) |
| `HcdCtlForceBulkOnly` | 1109 | 10 | a | - | hcdReadDword | stays |
| `HcdCtlBulkOnlyOwnId` | 1132 | 10 | a | - | hcdReadDword | stays |
| `hcdPswRead` | 1153 | 5 | a | - | HcdSvcConfigSpace (pci_read/pci_write) | host shim |
| `hcdPswWrite` | 1160 | 8 | a | - | HcdSvcConfigSpace (pci_read/pci_write) | host shim |
| `hcdPswValue` | 1172 | 24 | a | - | HcdInjPswStep; hcdReadDwordFrom | stays |
| `hcdPswTake` | 1212 | 39 | a | - | - | stays |
| `hcdPswAsk` | 1254 | 27 | a | RtlQueryRegistryValues: config_get | - | host shim |
| `hcdPswQuery` | 1310 | 72 | a | IoOpenDeviceRegistryKey: config_get; ZwClose: Windows | hcdPswAsk | stays |
| `hcdPswCreate` | 1400 | 14 | a | RtlInitUnicodeString: Windows | types: OBJECT_ATTRIBUTES, UNICODE_STRING | stays |
| `hcdPswGuardOp` | 1423 | 88 | a | IoOpenDeviceRegistryKey x2: config_get; RtlInitUnicodeString x2: Windows; ZwClose x4: Windows; ZwSetValueKey x2: none (registry write) | hcdPswCreate; types: UNICODE_STRING | stays |
| `hcdPswQemuRead` | 1527 | 17 | a | - | hcdPswRead | stays |
| `HcdPswQemuAccess` | 1555 | 11 | a | - | - | stays |
| `hcdPswQemuWrite` | 1568 | 13 | a | - | - | stays |
| `hcdPswQemuSetupValue` | 1590 | 26 | a | RtlQueryRegistryValues: config_get | - | host shim |
| `hcdPswQemuStart` | 1619 | 47 | a | - | hcdPswQemuSetupValue; hcdPswRead; hcdReadDword | stays |
| `hcdPswIo` | 1669 | 19 | a | IoIsWdmVersionAvailable x2: none (system identity) | - | stays |
| `hcdPswRouted` | 1692 | 18 | a | - | - | stays |
| `hcdPswReleased` | 1713 | 14 | a | - | - | stays |
| `HcdPswRoute` | 1735 | 12 | c | - | hcdPswIo | stays |
| `HcdPswRelease` | 1755 | 16 | c | - | hcdPswIo | stays |
| `hcdPswEnd` | 1778 | 15 | c | - | hcdPswIo | stays |
| `hcdPswRecord` | 1812 | 41 | c | IoOpenDeviceRegistryKey: config_get; KeQuerySystemTime: clock_ms; RtlInitUnicodeString: Windows; ZwClose: Windows; ZwSetValueKey: none (registry write) | types: UNICODE_STRING | split inside |
| `hcdPswQemuObs` | 1856 | 10 | a | - | - | stays |
| `hcdPswQemuReadings` | 1875 | 47 | a | - | - | stays |
| `hcdPswStepNotes` | 1926 | 76 | a | - | - | stays |
| `hcdPswStart` | 2006 | 64 | c | - | hcdPswIo; hcdPswQemuStart; hcdPswRecord | stays |
| `hcdPirqSlot` | 2102 | 10 | a | HalGetBusData: none (another function's PCI space) | - | host shim |
| `hcdPirqMap` | 2115 | 11 | a | MmMapIoSpace: register window, or none (a window not a BAR) | - | host shim |
| `hcdPirqUnmap` | 2128 | 10 | a | MmUnmapIoSpace: register window, or none (a window not a BAR) | - | host shim |
| `hcdPirqRead32` | 2140 | 11 | a | READ_REGISTER_ULONG: reg_read/reg_write | - | host shim |
| `hcdPirqRead16` | 2154 | 11 | a | READ_REGISTER_USHORT: reg_read/reg_write | - | host shim |
| `hcdPirqWrite16` | 2167 | 11 | a | WRITE_REGISTER_USHORT: reg_read/reg_write | - | host shim |
| `hcdPirqIo` | 2181 | 14 | a | IoIsWdmVersionAvailable: none (system identity) | - | stays |
| `hcdPirqRun` | 2201 | 32 | c | - | hcdPirqIo; hcdPirqUnmap | stays |
| `hcdPirqLe32` | 2236 | 5 | a | - | - | stays |
| `hcdPirqQemuProbe` | 2251 | 45 | a | - | hcdPirqSlot; hcdPswRead | stays |
| `hcdPirqStart` | 2306 | 24 | c | - | hcdNoRouteStart; hcdPirqQemuProbe; hcdPirqRun; hcdReadDword | stays |
| `HcdPirqResume` | 2336 | 4 | a | - | hcdPirqRun | stays |
| `HcdPirqStartAttempt` | 2349 | 6 | c | - | HcdDoorGateEnter; HcdDoorGateLeave | stays |
| `HcdNoRouteAddDevice` | 2371 | 90 | c | IoGetDeviceProperty x2: Windows; IoIsWdmVersionAvailable x2: none (system identity) | hcdNoRouteStripDecide; hcdPirqIo; hcdPirqUnmap; hcdPswRead; hcdReadDword | split inside |
| `hcdNoRouteStripDecide` | 2471 | 26 | c | IoIsWdmVersionAvailable x2: none (system identity) | - | stays |
| `hcdNoRouteStart` | 2506 | 40 | a | IoIsWdmVersionAvailable x2: none (system identity) | - | stays |
| `hcdParseResources` | 2554 | 106 | a | IoGetCurrentIrpStackLocation: Windows | types: PCM_PARTIAL_RESOURCE_DESCRIPTOR, PCM_PARTIAL_RESOURCE_LIST, PCM_RESOURCE_LIST | stays |
| `hcdSettleDelivery` | 2672 | 188 | c | - | HcdMsiNoLineOffered; HcdMsiRoutines; HcdMsiStartLook; HcdMsiStartValues; HcdMsiSystem; and 2 more | stays |
| `hcdLogDelivery` | 2863 | 53 | a | - | - | stays |
| `hcdLogRefused` | 2925 | 14 | c | - | HcdLogFlush (log_line); hcdReadLogSwitches | stays |
| `hcdIntxEnable` | 2946 | 24 | b | - | - | stays |
| `hcdIsr` | 2977 | 31 | c | InterlockedDecrement: none (atomic); InterlockedIncrement x2: none (atomic); KeInsertQueueDpc: kick | HcdInjIsrDrop | moves (src/xhci) |
| `hcdMsgIsr` | 3018 | 8 | b | - | - | moves (with its callers) |
| `hcdMsgConnect` | 3042 | 45 | a | - | - | stays |
| `hcdMsgCapability` | 3101 | 13 | b | - | - | stays |
| `hcdHeldRead` | 3124 | 9 | a | HalGetBusData: none (another function's PCI space) | - | host shim |
| `hcdHeldConfirm` | 3142 | 17 | c | KeDelayExecutionThread: sleep | hcdHeldRead | stays |
| `hcdHeldLine` | 3169 | 87 | c | IoIsWdmVersionAvailable: none (system identity); KeQuerySystemTime x2: clock_ms | hcdHeldConfirm; hcdPswRead | stays |
| `hcdConnect` | 3272 | 75 | a | IoConnectInterrupt: Windows; IoIsWdmVersionAvailable x2: none (system identity) | HcdMsiTraceLife | stays |
| `hcdIsrDpc` | 3357 | 35 | c | InterlockedDecrement: none (atomic) | HcdThreadWake (wake_work) | moves (src/xhci) |
| `HcdControllerInitObjects` | 3399 | 42 | c | KeInitializeDpc: kick (the host DPC); KeInitializeEvent x9: event_init; KeInitializeSpinLock x3: host creates the lock; KeInitializeTimer: timer or tick (choice 5) | HcdAcpiInit; HcdDmaInitObjects; HcdTimersInit; HcdTmrInitObjects | stays |
| `HcdPowerGateEnter` | 3449 | 9 | a | - | HcdWaitEvent (event_wait) | host shim |
| `HcdPowerGateLeave` | 3462 | 5 | a | KeSetEvent: event_set | - | host shim |
| `HcdPowerGateTry` | 3474 | 10 | a | KeWaitForSingleObject: event_wait | - | host shim |
| `HcdThreadWake` | 3486 | 4 | a | KeSetEvent: event_set | - | host shim |
| `hcdContainAdmitted` | 3502 | 15 | b | - | - | moves (with its callers) |
| `hcdRestoreBusMaster` | 3526 | 26 | b | - | - | moves (src/xhci) |
| `hcdSettleRead` | 3557 | 12 | c | - | HcdInjResetAnswer | moves (src/xhci) |
| `hcdSettleSleep` | 3570 | 4 | a | - | HcdSvcWaitMs (sleep) | host shim |
| `hcdRecoverSettle` | 3584 | 31 | b | - | - | moves (src/common) |
| `hcdLatchCauseLocked` | 3620 | 8 | b | - | - | moves (src/common) |
| `hcdRecover` | 3651 | 236 | c | KeLowerIrql x2: none (raise to deferred); KeRaiseIrql x2: none (raise to deferred) | HcdTolNow (clock_ms); HcdInjRecoverEarlyTake; HcdInjRendezvous; HcdInjRetryFailNow; HcdInjRetryRunEnd; and 2 more | moves (src/xhci) |
| `hcdTerminalRelease` | 3905 | 40 | c | - | HcdPowerGateEnter; HcdPowerGateLeave | moves (src/xhci) |
| `hcdDrainAdmitted` | 3952 | 13 | b | - | - | moves (with its callers) |
| `HcdCtlDrainAdmitted` | 3968 | 4 | b | - | - | moves (with its callers) |
| `hcdQueueDrain` | 3978 | 9 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeInsertQueueDpc: kick | - | host shim |
| `hcdRearmPeek` | 4008 | 34 | c | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeInsertQueueDpc: kick | - | moves (src/xhci) |
| `HcdCtlBackstopTick` | 4063 | 32 | c | - | HcdTolNow (clock_ms); hcdQueueDrain | moves (src/xhci) |
| `HcdDrainPending` | 4102 | 13 | c | - | hcdQueueDrain | moves (src/xhci) |
| `HcdCommandDrain` | 4127 | 8 | b | - | - | moves (with its callers) |
| `hcdContainProveBme` | 4146 | 30 | c | - | HcdInjPciCommand | moves (src/xhci) |
| `hcdContainProof` | 4185 | 29 | c | - | - | moves (src/common) |
| `hcdContainProve` | 4217 | 4 | b | - | - | moves (with its callers) |
| `hcdIsoDone` | 4232 | 9 | a | KeSetEvent: event_set | - | host shim |
| `hcdIsoAcquire` | 4242 | 54 | a | IoAllocateIrp: Windows; IoCallDriver: Windows; IoFreeIrp: Windows; IoGetNextIrpStackLocation: Windows; IoIsWdmVersionAvailable: none (system identity); KeInitializeEvent: event_init | HcdWaitEvent (event_wait); types: IRP_MJ_PNP, IRP_MN_QUERY_INTERFACE, PIO_STACK_LOCATION | stays |
| `HcdCtlIsoRelease` | 4300 | 14 | a | - | - | stays |
| `HcdCtlProveDmaStopped` | 4317 | 4 | b | - | - | moves (with its callers) |
| `hcdContain` | 4346 | 67 | c | - | HcdSvcDmaNotStopped (dma_keep); HcdTolNow (clock_ms); HcdEnumContain; HcdInjUsbsts; HcdPowerGateEnter; and 1 more | moves (src/xhci) |
| `HcdControllerFail` | 4420 | 19 | c | - | HcdThreadWake (wake_work) | moves (with its callers) |
| `hcdPoll` | 4441 | 44 | c | KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred) | HcdInjExercise; HcdInjPoll | moves (src/xhci) |
| `hcdEndQemuRead` | 4502 | 11 | a | - | HcdCtlQemuReadMachineDword | stays |
| `hcdThreadEndOld` | 4520 | 20 | a | KeDelayExecutionThread: sleep; KeSetEvent: event_set; PsTerminateSystemThread: Windows | - | stays |
| `HcdThreadEnd9x` | 4565 | 93 | a | - | - | stays |
| `hcdThread` | 4661 | 56 | a | IoIsWdmVersionAvailable: none (system identity); KeCancelTimer: timer or tick (choice 5); KeSetEvent x2: event_set; KeWaitForSingleObject: event_wait; PsTerminateSystemThread: Windows | HcdLogFlush (log_line); HcdDoorQueueClose; HcdPowerGateEnter; HcdPowerGateLeave; HcdQuirkFlushAck; and 1 more | stays |
| `HcdThreadReference` | 4761 | 46 | a | KeDelayExecutionThread: sleep; ObDereferenceObject: Windows; ObReferenceObjectByHandle: Windows; ZwClose: Windows | HcdCtlQemuReadMachineDword | stays |
| `hcdThreadStart` | 4808 | 44 | a | IoIsWdmVersionAvailable: none (system identity); KeInitializeEvent: event_init; PsCreateSystemThread: Windows; ZwClose: Windows | HcdInjReaderStart; HcdThreadReference | stays |
| `hcdThreadStop` | 4854 | 26 | a | KeWaitForSingleObject: event_wait; ObDereferenceObject: Windows | HcdThreadWake (wake_work); HcdWaitEvent (event_wait); HcdInjReaderStop | stays |
| `hcdRelease` | 4886 | 63 | a | InterlockedExchange: none (atomic); IoDisconnectInterrupt: Windows; KeDelayExecutionThread: sleep; MmUnmapIoSpace: register window, or none (a window not a BAR) | HcdDmaClose; HcdDmaMapDrain; HcdDmaWideClose; HcdMsiTraceLife; HcdStageClose; and 2 more | stays |
| `hcdXstatStart` | 4958 | 25 | a | KeQuerySystemTime: clock_ms | - | host shim |
| `hcdXstatGrant` | 4986 | 19 | a | - | - | stays |
| `hcdStartBody` | 5011 | 304 | c | InterlockedExchange: none (atomic); KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred); MmMapIoSpace: register window, or none (a window not a BAR) | HcdLogFlush (log_line); HcdCountersStart; HcdCtlQemuReadMachineDword; HcdDmaOpen; HcdDmaWideOpen; and 25 more | stays |
| `hcdStopBody` | 5321 | 127 | c | KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred) | HcdSvcDmaNotStopped (dma_keep); HcdEnumDrop; HcdEnumLeaveRaise; HcdIoParkCloseAll; HcdPowerGateEnter; and 8 more | stays |
| `HcdStartController` | 5456 | 16 | a | - | HcdDoorGateEnter; HcdDoorGateLeave; HcdMsiTraceStart; hcdStartBody | stays |
| `HcdStopController` | 5475 | 7 | a | - | HcdLogFlush (log_line); HcdDoorGateEnter; HcdDoorGateLeave; hcdStopBody | stays |

### 4.11 `rdcu_hcd_power.c` (was `hcd_power.c`)

901 lines, 19 functions (694 lines inside them). Power for the controller FDO: system and device SET_POWER, the suspend before D3 and the resume after D0 (from the completion routine at PASSIVE_LEVEL or a work item).

- **Verdict:** Splits, little: `hcdResumeContained`, `hcdSuspendSettled`, `hcdResume`, `hcdShutFlush` and `hcdD0Refused` hold the controller part of a suspend and a resume (they call `XhciSuspendController`/`XhciResumeController` and the recovery's failure path) and become the bodies of `ctl_suspend`/`ctl_resume`. The IRP handling stays.
- **Would move:** 5 functions, 194 function lines (about 250 with comments).
- **Depends on:** The resume runs from a power IRP's completion or a work item, not from the controller thread: so `ctl_resume` can run while the thread's work entry runs, which xHCI98 guards with the power gate (G4). Fields `Common`, `BarVa`.
- **State the moving functions name:** 17 fields of `HCD_CONTROLLER`, of which 2 have a kernel type or a Windows structure: `BarVa` (PVOID), `Common` (HCD_COMMON).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdResumeContained` | 76 | 17 | b | - | - | moves (src/common) |
| `hcdRetryResumeBreak` | 101 | 8 | a | - | - | stays |
| `hcdSuspendSettled` | 119 | 37 | c | - | - | moves (src/xhci) |
| `hcdResume` | 160 | 70 | c | - | - | moves (src/xhci) |
| `hcdShutFlush` | 247 | 34 | c | - | HcdCfgShutFlush | moves (src/xhci) |
| `hcdShutClear` | 285 | 8 | a | - | - | stays |
| `hcdResumeKeepWait` | 308 | 17 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdD0Refused` | 342 | 36 | c | - | HcdCfgShutFlush; HcdSuspSettleLatched | moves (src/common) |
| `hcdD0Finish` | 382 | 62 | a | IoCompleteRequest x2: Windows; IoGetCurrentIrpStackLocation: Windows; PoSetPowerState: Windows; PoStartNextPowerIrp x2: Windows | HcdInjRealLeave; HcdIoLeave; HcdPirqResume; HcdPowerGateEnter; HcdPowerGateLeave; and 2 more; types: PIO_STACK_LOCATION | stays |
| `hcdDirectTransition` | 465 | 39 | a | - | HcdEnumLeaveRaise; HcdInjRealEnter; HcdInjRealLeave; HcdPowerGateEnter; HcdPowerGateLeave; and 2 more | stays |
| `hcdDirectTransitionGated` | 507 | 51 | a | - | HcdPirqResume; HcdPswRelease; HcdPswRoute; HcdTmrBar | stays |
| `hcdPowerWork` | 563 | 41 | a | InterlockedDecrement: none (atomic); IoCompleteRequest: Windows; PoStartNextPowerIrp: Windows | HcdEnumLeaveRaise; HcdInjRealEnter; HcdInjRealLeave; HcdIoLeave; HcdPowerGateEnter; and 2 more; types: PIRP | stays |
| `hcdPowerWorkD0` | 606 | 13 | a | InterlockedDecrement: none (atomic) | hcdD0Finish; types: PIRP | stays |
| `hcdPowerDefer` | 626 | 28 | a | ExInitializeWorkItem x2: Windows; ExQueueWorkItem x2: Windows; InterlockedIncrement: none (atomic) | - | stays |
| `hcdD0Done` | 656 | 20 | a | KeGetCurrentIrql: none (context query) | hcdD0Finish; hcdPowerDefer | stays |
| `hcdSystemDeviceDone` | 679 | 27 | a | IoCompleteRequest: Windows; KeGetCurrentIrql: none (context query); PoStartNextPowerIrp: Windows | HcdInjRealLeave; HcdIoLeave; hcdPowerDefer; types: PIRP | stays |
| `hcdSystemRequest` | 713 | 18 | a | PoRequestPowerIrp: Windows | hcdPowerDefer; types: IRP_MN_SET_POWER, POWER_STATE | stays |
| `hcdSystemDone` | 733 | 48 | a | IoGetCurrentIrpStackLocation: Windows; PoStartNextPowerIrp: Windows | HcdInjRealLeave; HcdIoLeave; hcdPowerDefer; hcdSystemRequest; types: PIO_STACK_LOCATION | stays |
| `HcdControllerPower` | 782 | 120 | a | IoCopyCurrentIrpStackLocationToNext x2: Windows; IoGetCurrentIrpStackLocation: Windows; IoMarkIrpPending x2: Windows; IoSkipCurrentIrpStackLocation: Windows; PoCallDriver x3: Windows; PoSetPowerState: Windows; and 1 more | HcdCompleteIrp; HcdEnumLeaveRaise; HcdInjRealEnter; HcdInjRealLeave; HcdIoEnter; and 5 more; types: IRP_MN_QUERY_POWER, IRP_MN_SET_POWER, PIO_STACK_LOCATION | stays |

### 4.12 `rdcu_hcd_sshub.c` (was `hcd_sshub.c`)

827 lines, 16 functions (646 lines inside them). The SuperSpeed half of a USB 3 hub: SET_HUB_DEPTH, GET_DESCRIPTOR(SuperSpeed hub), the Configure Endpoint marking, warm and hot port resets within the warm-reset budget, the extended port status of a SuperSpeedPlus hub, the SuperSpeed port look and recovery.

- **Verdict:** Splits; all moves but `hcdSsHubDelay` (`sleep`). USB-generic (USB 3.2 chapter 10), except the Configure Endpoint in `HcdSsHubConfigure`. Record 0001 counted one kernel call; the scan finds the same one.
- **Would move:** 15 functions, 639 function lines (about 820 with comments).
- **Depends on:** `HcdHubClassRequest`, `HcdHubPortStatus` (hub), `HcdThreadControl`/`HcdThreadControlEx` (enum), `HcdSuspSsHubSample` (susp). Moves with or after `rdcu_hcd_hub.c`.
- **State the moving functions name:** 5 fields of `HCD_CONTROLLER`, of which 1 have a kernel type or a Windows structure: `ScratchVa` (PVOID).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdSsHubDelay` | 73 | 7 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdSsHubFeature` | 81 | 12 | b | - | - | moves (with its callers, USB-generic) |
| `hcdSsHubClear` | 97 | 17 | c | - | - | moves (src/common, USB-generic) |
| `hcdSsHubInterface` | 120 | 19 | b | - | - | moves (with its callers, USB-generic) |
| `hcdSsHubDescriptor` | 148 | 55 | c | - | HcdThreadControlEx | moves (src/common, USB-generic) |
| `HcdSsHubConfigure` | 210 | 102 | c | - | HcdThreadControl | moves (src/xhci, USB-generic) |
| `hcdSsHubWarmAllowed` | 321 | 18 | b | - | - | moves (with its callers, USB-generic) |
| `hcdSsHubResetWait` | 342 | 21 | c | - | hcdSsHubDelay (sleep) | moves (src/common, USB-generic) |
| `hcdSsHubReadExt` | 368 | 33 | c | - | - | moves (src/common, USB-generic) |
| `HcdSsHubPortReset` | 407 | 76 | c | - | hcdSsHubDelay (sleep) | moves (src/common, USB-generic) |
| `HcdSsHubPortLook` | 500 | 100 | c | - | - | moves (src/xhci, USB-generic) |
| `HcdSsHubPortRecover` | 612 | 90 | c | - | HcdTolNow (clock_ms) | moves (src/xhci, USB-generic) |
| `HcdSsHubPsiv` | 710 | 25 | b | - | - | moves (src/common, USB-generic) |
| `hcdSsHubPartner` | 740 | 37 | b | - | - | moves (src/common, USB-generic) |
| `HcdSsHubCountPair` | 784 | 12 | b | - | - | moves (with its callers, USB-generic) |
| `HcdSsHubAdoptSpeed` | 806 | 22 | b | - | - | moves (src/xhci, USB-generic) |

### 4.13 `rdcu_hcd_hub.c` (was `hcd_hub.c`)

2013 lines, 46 functions (1569 lines inside them). The hub class inside the bus: bring-up in section 10.3's order (topology node, SET_CONFIGURATION, the multi-TT interface, GET_DESCRIPTOR(Hub), Configure Endpoint with the hub marking, port power, the status-change transfer), port service, TT clear, flap handling, the rearm.

- **Verdict:** Splits; nearly all moves. USB-generic: the hub class requests and their order are USB 2.0 chapter 11's, not xHCI's, except the Configure Endpoint (`HcdCfgHubOpen`, xHCI) and the topology's Route String and TT fields (`XhciTopo*`, `xhci_topo.c`, which record 0001 places in `src/common`). Read: `hcdHubRequest`.
- **Would move:** 38 functions, 1487 function lines (about 1910 with comments).
- **Depends on:** Its control transfers go through `HcdThreadControl`/`HcdThreadControlEx` (enum): a synchronous EP0 transfer from the thread into `hc->ScratchVa`, built from xHCI TRBs (`XhciXferSubmitControlEx`) and waited with a deadline: G14. Waits: 14 sites (`hcdHubDelay`, `hcdHubPortResume`'s deadline, the rearm deadline). `HcdIoPipeResume` (io), `HcdInjEpState` (inj). `HCD_HUB` holds a `KTIMER` (`RearmTimer`, a deadline).
- **State the moving functions name:** 15 fields of `HCD_CONTROLLER`, of which 2 have a kernel type or a Windows structure: `ScratchPa` (PHYSICAL_ADDRESS), `ScratchVa` (PVOID).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdHubDelay` | 90 | 7 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdHubReport` | 98 | 5 | b | - | - | moves (with its callers, USB-generic) |
| `HcdDeviceSlotParams` | 118 | 28 | b | - | - | moves (with its callers, USB-generic) |
| `HcdDevicePipeSpeed` | 158 | 13 | b | - | - | moves (src/common, USB-generic) |
| `HcdDeviceSpeedClassOf` | 181 | 10 | b | - | - | moves (src/xhci, USB-generic) |
| `HcdDeviceSpeedClass` | 193 | 4 | a | - | - | stays |
| `hcdHubSpeedNote` | 205 | 14 | b | - | - | moves (src/xhci, USB-generic) |
| `HcdHubPlace` | 236 | 92 | b | - | - | moves (src/xhci, USB-generic) |
| `hcdHubRequest` | 336 | 29 | c | - | HcdThreadControlEx | moves (src/common, USB-generic) |
| `hcdHubFeature` | 366 | 11 | b | - | - | moves (with its callers, USB-generic) |
| `HcdHubPortFeature` | 380 | 5 | b | - | - | moves (with its callers, USB-generic) |
| `HcdHubPortStatus` | 387 | 20 | b | - | - | moves (with its callers, USB-generic) |
| `HcdHubPortDebounce` | 421 | 53 | c | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | hcdHubDelay (sleep) | moves (with its callers, USB-generic) |
| `hcdHubEpState` | 476 | 17 | c | - | HcdInjEpState | moves (src/xhci, USB-generic) |
| `hcdHubBelow` | 496 | 23 | b | - | - | moves (with its callers, USB-generic) |
| `hcdHubPipeQueued` | 523 | 16 | b | - | - | moves (with its callers, USB-generic) |
| `hcdHubQuiesceBelow` | 552 | 57 | c | - | HcdSvcRequestResetWhy (report_failed) | moves (src/xhci, USB-generic) |
| `hcdHubReleaseBelow` | 617 | 52 | c | - | HcdIoPipeResume | moves (src/xhci, USB-generic) |
| `hcdHubPortResume` | 699 | 82 | c | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | hcdHubDelay (sleep) | moves (src/common, USB-generic) |
| `HcdHubPortReset` | 790 | 72 | c | - | hcdHubDelay (sleep) | moves (src/common, USB-generic) |
| `HcdHubPortLook` | 870 | 132 | c | - | hcdHubDelay (sleep) | moves (src/common, USB-generic) |
| `hcdHubSelf` | 1005 | 33 | b | - | - | moves (with its callers, USB-generic) |
| `HcdHubPathPresent` | 1063 | 33 | c | - | - | moves (src/xhci, USB-generic) |
| `hcdHubRearmStop` | 1102 | 9 | a | KeCancelTimer: clock_ms (a deadline) | - | host shim |
| `hcdHubRearmBackoff` | 1114 | 9 | a | - | - | stays |
| `hcdHubRearmTick` | 1125 | 12 | a | KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline) | - | host shim |
| `hcdHubRearmLater` | 1141 | 6 | a | - | hcdHubRearmTick | stays |
| `hcdHubRearmPorts` | 1164 | 86 | c | KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | HcdHubPortDisable; hcdHubRearmLater; hcdHubRearmTick | moves (src/common, USB-generic) |
| `HcdHubPortDisable` | 1260 | 29 | a | - | hcdHubRearmLater | stays |
| `hcdHubPortGone` | 1293 | 7 | b | - | - | moves (src/xhci, USB-generic) |
| `hcdHubFlapNote` | 1302 | 7 | b | - | - | moves (with its callers, USB-generic) |
| `hcdHubFlapOutcome` | 1312 | 42 | c | - | hcdHubRearmLater; hcdHubRearmTick | moves (src/xhci, USB-generic) |
| `HcdHubFlapSend` | 1367 | 13 | c | - | HcdHubPortDisable | moves (src/xhci, USB-generic) |
| `HcdHubClearTt` | 1396 | 58 | c | - | - | moves (src/xhci, USB-generic) |
| `HcdHubXferRetired` | 1462 | 6 | a | - | HcdThreadWake (wake_work) | host shim |
| `HcdHubRearm` | 1476 | 73 | b | - | - | moves (src/xhci, USB-generic) |
| `HcdHubSilence` | 1560 | 21 | c | - | - | moves (src/common, USB-generic) |
| `hcdHubSilenceReported` | 1583 | 11 | c | - | - | moves (src/common, USB-generic) |
| `HcdHubCollect` | 1602 | 50 | c | - | - | moves (src/common, USB-generic) |
| `hcdHubInterface` | 1658 | 19 | b | - | - | moves (with its callers, USB-generic) |
| `hcdHubDescriptor` | 1686 | 55 | c | - | HcdThreadControlEx | moves (src/common, USB-generic) |
| `hcdHubConfigure` | 1747 | 77 | c | - | HcdThreadControl | moves (src/common, USB-generic) |
| `HcdHubForget` | 1828 | 13 | c | - | hcdHubRearmStop | moves (src/common, USB-generic) |
| `HcdHubFree` | 1844 | 41 | c | - | hcdHubRearmStop | moves (src/xhci, USB-generic) |
| `HcdHubStart` | 1894 | 110 | c | - | hcdHubDelay (sleep) | moves (src/common, USB-generic) |
| `HcdHubClassRequest` | 2007 | 7 | b | - | - | moves (with its callers, USB-generic) |

### 4.14 `rdcu_hcd_bot.c` (was `hcd_bot.c`)

842 lines, 23 functions (707 lines inside them). The resume keep of a Bulk-Only drive, the bus's half: the machine of `xhci_bot.c` fed from a transfer's admission and end and the thread's slow requests; the restore's medium check (TEST UNIT READY, REQUEST SENSE, READ CAPACITY on the bus's own record) and the reopening. Inert unless the setting is on.

- **Verdict:** Splits; most moves, to `src/common` beside `xhci_bot.c` (USB-generic: a mass-storage class sequence, not xHCI). Stays: the MDL byte counts (`hcdBotMdlBytes` and its callers: client buffer, choice 6), `hcdBotSleep` (`sleep`), `HcdBotXferRetired` (`event_set`), `HcdBotRestore` (calls `HcdCfgResumeReplay`).
- **Would move:** 15 functions, 634 function lines (about 760 with comments).
- **Depends on:** `HcdSerialHold`/`HcdSerialUnhold` (pdo, Windows, the global serial lock) and `HcdIoPipeRelease` (io) from `HcdBotReopen`; `HcdDrainPending` and `HcdSvcRequestResetWhy` from `hcdBotXfer`. Fields `ScratchVa`, `ScratchPa` (the thread's one DMA scratch buffer).
- **State the moving functions name:** 11 fields of `HCD_CONTROLLER`, of which 2 have a kernel type or a Windows structure: `ScratchPa` (PHYSICAL_ADDRESS), `ScratchVa` (PVOID).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdBotBudgetStart` | 56 | 7 | a | - | HcdTolNow (clock_ms) | host shim |
| `hcdBotBudgetSpent` | 64 | 9 | a | - | HcdTolNow (clock_ms) | host shim |
| `hcdBotSleep` | 75 | 17 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdBotSleepSwitch` | 94 | 4 | b | - | - | moves (with its callers, USB-generic) |
| `hcdBotSleepOn` | 101 | 14 | b | - | - | moves (with its callers, USB-generic) |
| `hcdBotMdlBytes` | 119 | 9 | a | MmGetMdlByteCount: client buffer (choice 6) | - | host shim |
| `hcdBotReqBytes` | 129 | 7 | a | - | hcdBotMdlBytes | stays |
| `hcdBotXferBytes` | 140 | 7 | a | - | hcdBotMdlBytes | stays |
| `hcdBotXferBytesCopy` | 153 | 11 | a | - | HcdStageCopyHead; hcdBotXferBytes | stays |
| `hcdBotPipe` | 165 | 15 | b | - | - | moves (with its callers, USB-generic) |
| `hcdBotShape` | 187 | 62 | b | - | - | moves (with its callers, USB-generic) |
| `HcdBotAdmitLocked` | 250 | 16 | c | - | hcdBotReqBytes | moves (src/common, USB-generic) |
| `HcdBotXferEnd` | 267 | 87 | c | - | hcdBotXferBytes; hcdBotXferBytesCopy | moves (src/common, USB-generic) |
| `HcdBotSlowEnd` | 355 | 80 | b | - | - | moves (src/common, USB-generic) |
| `HcdBotXferRetired` | 436 | 6 | a | KeSetEvent: event_set | - | host shim |
| `hcdBotPortCycleLocked` | 446 | 13 | b | - | - | moves (with its callers, USB-generic) |
| `HcdBotFlags` | 460 | 19 | b | - | - | moves (src/common, USB-generic) |
| `HcdBotLatch` | 480 | 22 | b | - | - | moves (src/common, USB-generic) |
| `hcdBotXfer` | 513 | 87 | c | - | HcdSvcRequestResetWhy (report_failed); hcdBotSleep (sleep) | moves (src/xhci, USB-generic) |
| `hcdBotCommand` | 607 | 48 | c | - | - | moves (src/common, USB-generic) |
| `hcdBotMediumCheck` | 665 | 108 | c | - | hcdBotSleep (sleep) | moves (src/common, USB-generic) |
| `HcdBotReopen` | 783 | 48 | c | KeDelayExecutionThread: sleep | HcdIoPipeRelease; HcdSerialHold; HcdSerialUnhold | moves (src/common, USB-generic) |
| `HcdBotRestore` | 832 | 11 | b | - | - | moves (with its callers, USB-generic) |

### 4.15 `rdcu_hcd_enum.c` (was `hcd_enum.c`)

8844 lines, 191 functions (6990 lines inside them). Root ports and enumeration on the controller thread: the ports the event DPC marked are read, acknowledged and fed to `xhci_enum.c`'s machine; each action it asks for is carried out and waited for; commands and EP0 transfers; the SuperSpeed link judged by `xhci_link.c`; holds of a USB 3 device on its USB 2 companion; serial and text reads; the resume keep; the left-command settlement; tolerance; the thread's service pass (`HcdEnumService`, 278 lines) that calls every other file's thread work.

- **Verdict:** Splits; most of it moves (to `src/xhci` for the slot, port and command work, to `src/common` for the descriptor reads). What stays: the thread's attach and detach (`HcdEnumAttach`, `HcdEnumDetach`), the shims (`hcdWaitEvent`, `HcdEnumSettleClock`, `HcdEnumSettleArm`, `hcdTimerFired`), and the calls out to PDO creation and removal. Read: lines 118 to 300 and 1960 to 2200; the rest by the scan.
- **Would move:** 150 functions, 6254 function lines (about 7910 with comments).
- **Depends on:** This file is the controller thread's executor: what it calls is the dependency list of the whole cluster. The waits (31 sites; 3.4); the synchronous EP0 transfer (G14); PDO presentation (`HcdDevicePdoCreate`, `HcdDevicePdoGone`, `HcdDevicePdoRepresentFunctions`, `HcdSerialUnique`: G15); the thread's calls into every other file's service pass (`HcdCfgService`, `HcdCfgCancelService`, `HcdDoorService`, `HcdSuspService`, `HcdInjService`); the transfer path (`HcdIoDeferred`, `HcdIoDeviceDrain`, `HcdIoPipeResume`); ten qemu-flavour hook sites; `PdoListLock` in `hcdRkeepFlags`. 106 `HCD_CONTROLLER` fields, among them the events `CmdDoneEvent`, `XferDoneEvent`, `EnumDetachDone` and the timer `LinkRecoverTimer`, the scratch `ScratchVa`/`ScratchPa`, and the structures `HCD_USB_DEVICE`, `HCD_PORT`, `HCD_HOLD`, `HCD_HOLD_TO` (the last three hold no kernel type).
- **State the moving functions name:** 106 fields of `HCD_CONTROLLER`, of which 7 have a kernel type or a Windows structure: `CmdDoneEvent` (KEVENT), `EnumDetachDone` (KEVENT), `LinkRecoverTimer` (KTIMER), `PdoListLock` (KSPIN_LOCK), `ScratchPa` (PHYSICAL_ADDRESS), `ScratchVa` (PVOID), `XferDoneEvent` (KEVENT).
- **Kernel calls in the moving functions with no service:** InterlockedExchange (atomic) in 1, InterlockedIncrement (atomic) in 1.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdCopy` | 118 | 8 | a | - | - | stays |
| `hcdWaitEvent` | 131 | 9 | a | KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | - | host shim |
| `hcdHalted` | 148 | 4 | b | - | - | moves (with its callers) |
| `hcdCommandArm` | 168 | 19 | c | KeClearEvent: event_reset | - | moves (src/common) |
| `hcdCommandBusy` | 205 | 62 | c | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | hcdWaitEvent (event_wait); HcdInjStartRelease | moves (src/xhci) |
| `hcdThreadWaitDrain` | 286 | 6 | c | - | - | moves (with its callers) |
| `hcdCommandWaitDone` | 301 | 31 | c | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject x2: event_wait, or clock_ms (a deadline polled) | hcdWaitEvent (event_wait) | moves (with its callers) |
| `hcdLeftAdmit` | 350 | 39 | b | - | - | moves (src/common) |
| `hcdAdmitRefusedMark` | 405 | 29 | b | - | - | moves (src/common) |
| `HcdEnumLeftInputOk` | 436 | 13 | b | - | - | moves (src/common) |
| `hcdFrozenRefuses` | 464 | 27 | b | - | - | moves (src/common) |
| `HcdEnumLeaveRaise` | 493 | 18 | a | KeSetEvent: event_set | - | host shim |
| `HcdEnumLeaveClear` | 513 | 8 | a | - | - | stays |
| `hcdCommandWaitIsolated` | 542 | 128 | c | KeCancelTimer x2: clock_ms (a deadline); KeClearEvent: event_reset; KeInitializeTimer x2: clock_ms (a deadline); KeSetTimer x2: clock_ms (a deadline); KeWaitForSingleObject x2: event_wait, or clock_ms (a deadline polled) | HcdSvcRequestResetWhy (report_failed); hcdWaitEvent (event_wait) | moves (src/common) |
| `hcdCmdSettle` | 677 | 5 | b | - | - | moves (with its callers) |
| `hcdCommandEx` | 703 | 101 | c | KeClearEvent: event_reset | HcdSvcRequestResetWhy (report_failed); hcdCommandWaitDone (event_wait with a deadline); HcdInjCommand; HcdInjHangCommand; HcdInjHangSubmitted | moves (src/xhci) |
| `hcdCommand` | 806 | 5 | b | - | - | moves (with its callers) |
| `HcdThreadCommand` | 825 | 26 | b | - | - | moves (with its callers) |
| `HcdThreadCommandRaw` | 857 | 18 | b | - | - | moves (with its callers) |
| `hcdDeviceNew` | 880 | 38 | c | - | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free) | moves (src/xhci) |
| `hcdDeviceFree` | 922 | 41 | a | - | HcdPoolFree (mem_free); HcdCfgDeviceGone; HcdIoDeviceGone; HcdStagePipeClose | stays |
| `hcdSlotDisabled` | 981 | 13 | b | - | - | moves (src/common) |
| `hcdRecordGiveBack` | 999 | 11 | c | - | hcdDeviceFree | moves (src/xhci) |
| `hcdDisableSlotId` | 1011 | 23 | c | - | HcdSvcRequestResetWhy (report_failed) | moves (src/xhci) |
| `hcdDisableRecord` | 1045 | 26 | b | - | - | moves (with its callers) |
| `hcdEpState` | 1088 | 16 | c | - | HcdInjEpState | moves (src/xhci) |
| `hcdEp0State` | 1105 | 4 | b | - | - | moves (with its callers) |
| `hcdEp0Removed` | 1141 | 15 | b | - | HcdSvcRequestResetWhy (report_failed) | moves (with its callers) |
| `hcdResetEp0` | 1157 | 106 | c | - | HcdSvcRequestResetWhy (report_failed); HcdIoPipeResume | moves (src/xhci) |
| `hcdEp0Withdraw` | 1295 | 61 | c | - | - | moves (src/xhci) |
| `hcdEp0Retire` | 1371 | 31 | c | - | - | moves (src/xhci) |
| `hcdEp0Late` | 1428 | 68 | c | - | HcdInjHangLate | moves (src/xhci) |
| `HcdEnumFailAlone` | 1498 | 43 | c | - | HcdTolNow (clock_ms) | moves (src/common) |
| `hcdCreateLate` | 1553 | 18 | b | - | HcdSvcRequestResetWhy (report_failed) | moves (with its callers) |
| `hcdSweepAbandoned` | 1586 | 32 | b | - | - | moves (with its callers) |
| `hcdZeroCommon` | 1623 | 10 | b | - | - | moves (src/xhci) |
| `hcdBuildEp0Input` | 1636 | 50 | b | - | - | moves (src/xhci) |
| `hcdCountSpeed` | 1689 | 13 | b | - | - | moves (with its callers) |
| `hcdCountAddressed` | 1710 | 54 | b | - | - | moves (src/xhci) |
| `hcdAddress` | 1767 | 81 | c | KeDelayExecutionThread: sleep | - | moves (src/xhci) |
| `hcdEvaluate` | 1849 | 30 | c | - | - | moves (src/xhci) |
| `hcdEp0Quiet` | 1903 | 56 | c | KeCancelTimer: clock_ms (a deadline); KeDelayExecutionThread: sleep; KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | HcdIoDeferred | moves (src/common) |
| `HcdThreadControl` | 1969 | 9 | a | - | HcdThreadControlEx | stays |
| `HcdThreadControlEx` | 1982 | 12 | a | - | HcdThreadControlOutcome | stays |
| `HcdThreadControlOutcome` | 2000 | 8 | a | - | hcdThreadControlAny | stays |
| `HcdThreadControlDoor` | 2013 | 7 | a | - | hcdThreadControlAny | stays |
| `hcdThreadControlAny` | 2021 | 68 | a | - | HcdIoPipeResume | stays |
| `hcdThreadControlQuiet` | 2093 | 239 | c | KeCancelTimer x4: clock_ms (a deadline); KeClearEvent x2: event_reset; KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject x2: event_wait, or clock_ms (a deadline polled) | HcdSvcRequestResetWhy (report_failed); hcdWaitEvent (event_wait); HcdInjEp0Doorbell; HcdInjWaitLook | moves (src/xhci) |
| `hcdGetDescriptor` | 2333 | 6 | a | - | HcdThreadControl | stays |
| `hcdUsb3ResetWrite` | 2351 | 25 | b | - | - | moves (src/xhci) |
| `hcdAwaitRunningReset` | 2389 | 31 | c | KeDelayExecutionThread: sleep | - | moves (src/xhci) |
| `hcdResetPort` | 2429 | 79 | c | KeDelayExecutionThread x2: sleep | - | moves (src/xhci) |
| `hcdPortConnected` | 2509 | 13 | c | - | - | moves (src/xhci) |
| `hcdPortReset` | 2525 | 20 | c | - | - | moves (src/xhci) |
| `hcdLinkRankNow` | 2553 | 37 | b | - | - | moves (src/xhci) |
| `HcdThreadReaddress` | 2610 | 113 | c | KeDelayExecutionThread: sleep | - | moves (src/xhci) |
| `HcdEnumCycle` | 2730 | 13 | a | - | HcdThreadWake (wake_work) | host shim |
| `HcdEnumRepresent` | 2746 | 13 | a | - | HcdThreadWake (wake_work) | host shim |
| `HcdTolCycleMark` | 2763 | 20 | c | KeSetEvent: event_set | HcdThreadWake (wake_work) | moves (src/common) |
| `hcdConnectGen` | 2789 | 9 | b | - | - | moves (with its callers) |
| `hcdCycleResolve` | 2808 | 54 | c | - | - | moves (src/xhci) |
| `HcdTolCycleResolve` | 2864 | 4 | b | - | - | moves (with its callers) |
| `hcdCycleTake` | 2871 | 13 | b | - | - | moves (src/common) |
| `hcdCycleOwns` | 2888 | 5 | a | - | - | stays |
| `hcdEnumSpeedOf` | 2901 | 15 | b | - | - | moves (with its callers) |
| `hcdHoldOf` | 2923 | 12 | b | - | - | moves (with its callers) |
| `hcdHoldCompanionOf` | 2937 | 13 | b | - | - | moves (with its callers) |
| `hcdHoldQuietStamp` | 2957 | 5 | a | - | HcdTolNow (clock_ms) | host shim |
| `hcdHoldSerialForm` | 2970 | 16 | b | - | - | moves (src/xhci, USB-generic) |
| `hcdHoldToOf` | 2989 | 7 | b | - | - | moves (with its callers) |
| `hcdHoldToDepart` | 2999 | 10 | b | - | - | moves (src/xhci) |
| `hcdHoldToConnect` | 3012 | 10 | b | - | - | moves (src/xhci) |
| `HcdHoldToRefuse` | 3023 | 37 | b | - | - | moves (src/xhci) |
| `hcdHoldSeenElsewhere` | 3066 | 33 | b | - | - | moves (with its callers) |
| `hcdReadIdentity` | 3109 | 49 | a | - | HcdThreadControl | stays |
| `HcdDeviceReadSerial` | 3189 | 76 | c | KeDelayExecutionThread: sleep | HcdThreadControlOutcome | moves (src/common, USB-generic) |
| `HcdDeviceVidPid` | 3267 | 6 | a | - | - | stays |
| `HcdIdPlace` | 3275 | 22 | b | - | - | moves (src/common) |
| `hcdSerialDeferGone` | 3312 | 29 | c | - | - | moves (src/xhci, USB-generic) |
| `HcdDeviceSerialDefer` | 3364 | 81 | c | KeDelayExecutionThread: sleep | HcdTolNow (clock_ms) | moves (src/common, USB-generic) |
| `HcdDeviceReadText` | 3462 | 83 | c | - | HcdThreadControlOutcome | moves (src/common, USB-generic) |
| `hcdHoldCompanionSaw` | 3556 | 41 | c | - | hcdReadIdentity | moves (src/xhci) |
| `hcdEventInit` | 3598 | 9 | b | - | - | moves (with its callers) |
| `hcdNoteQuiet` | 3614 | 6 | b | - | - | moves (src/common) |
| `hcdNoteLook` | 3621 | 10 | b | - | - | moves (src/common) |
| `hcdNoteReset` | 3634 | 31 | b | - | - | moves (src/xhci) |
| `hcdNoteFail` | 3666 | 8 | b | - | - | moves (src/common) |
| `hcdVidPid` | 3676 | 5 | b | - | - | moves (with its callers) |
| `hcdBosHalt` | 3685 | 6 | b | - | - | moves (src/common, USB-generic) |
| `hcdPerform` | 3696 | 341 | c | KeDelayExecutionThread: sleep | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdSvcRequestResetWhy (report_failed); HcdDevicePdoCreate; HcdThreadControlDoor; and 1 more | moves (src/xhci) |
| `hcdSettleRememberHubPort` | 4054 | 24 | b | - | - | moves (with its callers, USB-generic) |
| `HcdEnumSettleDeferredAt` | 4082 | 18 | b | - | - | moves (with its callers) |
| `hcdSettleOutstanding` | 4103 | 10 | b | - | - | moves (src/common) |
| `hcdRunAbandoned` | 4138 | 5 | b | - | - | moves (with its callers) |
| `hcdRun` | 4146 | 174 | c | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline) | hcdTimerFired (clock_ms); HcdHubPortDisable | moves (src/common) |
| `hcdFeed` | 4328 | 34 | b | - | - | moves (with its callers) |
| `hcdCycleAfter` | 4376 | 34 | c | - | - | moves (src/common) |
| `hcdPortInspectAgain` | 4415 | 8 | a | - | - | stays |
| `hcdPortUnreadable` | 4433 | 8 | a | - | HcdSvcRequestResetWhy (report_failed) | host shim |
| `hcdHoldRelease` | 4457 | 12 | c | - | hcdPortUnreadable | moves (src/xhci) |
| `hcdHoldReleaseAt` | 4475 | 23 | b | - | - | moves (src/xhci) |
| `hcdTolLoc` | 4513 | 14 | b | - | - | moves (with its callers) |
| `HcdTolHeldUnanswered` | 4529 | 11 | b | - | - | moves (with its callers) |
| `hcdTolHeld` | 4544 | 13 | b | - | - | moves (with its callers) |
| `hcdTolHold` | 4559 | 9 | b | - | - | moves (src/common) |
| `hcdUnansweredHold` | 4579 | 18 | b | - | - | moves (src/xhci) |
| `hcdTolLocCharge` | 4601 | 24 | c | - | HcdTolNow (clock_ms) | moves (src/common) |
| `HcdTolLocCharge` | 4627 | 4 | b | - | - | moves (with its callers) |
| `HcdTolLocObserve` | 4644 | 24 | c | - | HcdTolNow (clock_ms) | moves (src/common) |
| `HcdTolLocRecovery` | 4672 | 9 | b | - | - | moves (src/common) |
| `hcdTolProgress` | 4685 | 18 | b | - | - | moves (src/common) |
| `hcdTolUnpower` | 4707 | 7 | b | - | - | moves (src/xhci) |
| `hcdTolOcPass` | 4723 | 44 | c | - | hcdPortUnreadable | moves (src/xhci) |
| `hcdTolPortFeed` | 4791 | 84 | c | - | HcdTolNow (clock_ms) | moves (src/xhci) |
| `hcdLinkFlap` | 4892 | 63 | c | - | HcdTolNow (clock_ms) | moves (src/xhci) |
| `hcdPortChanged` | 4976 | 244 | c | KeSetTimer: clock_ms (a deadline) | HcdSvcRequestResetWhy (report_failed); hcdTimerFired (clock_ms); HcdInjHangPortGone; hcdHoldResolve; hcdPortUnreadable | moves (src/xhci) |
| `HcdHoldRequestUsb2` | 5225 | 54 | c | InterlockedIncrement x2: none (atomic) | HcdThreadWake (wake_work) | moves (src/xhci) |
| `hcdHoldPendingOn` | 5282 | 17 | a | - | - | stays |
| `hcdHoldResolve` | 5317 | 38 | a | - | HcdDevicePdoCreate | stays |
| `hcdHoldService` | 5369 | 127 | c | - | HcdSvcRequestResetWhy (report_failed); hcdHoldResolve; hcdReadIdentity | moves (src/xhci) |
| `hcdHoldBelowSsBusy` | 5508 | 62 | b | - | - | moves (src/xhci) |
| `hcdHoldCompanionIdle` | 5579 | 18 | b | - | - | moves (src/common) |
| `hcdHoldTimeService` | 5611 | 84 | c | - | HcdTolNow (clock_ms); hcdPortUnreadable | moves (src/xhci) |
| `hcdHoldsForget` | 5701 | 19 | a | - | - | stays |
| `hcdPortQuiet` | 5739 | 22 | a | - | HcdDevicePdoExists | stays |
| `hcdSettleGone` | 5764 | 12 | c | - | hcdPortQuiet | moves (src/common) |
| `hcdHubQuiet` | 5781 | 18 | b | - | - | moves (with its callers, USB-generic) |
| `hcdMarkChanged` | 5802 | 11 | b | - | - | moves (with its callers) |
| `hcdSettleWaiting` | 5817 | 26 | b | - | - | moves (with its callers) |
| `hcdDeviceFreeze` | 5857 | 9 | b | - | - | moves (with its callers) |
| `hcdDciQueued` | 5883 | 22 | b | - | - | moves (with its callers) |
| `hcdDeviceRetainedDcis` | 5916 | 22 | b | - | - | moves (with its callers) |
| `hcdTeardownStops` | 5950 | 15 | c | - | - | moves (src/common) |
| `hcdDeviceStop` | 5966 | 41 | c | - | HcdSvcRequestResetWhy (report_failed); HcdIoDeviceDrain | moves (src/xhci) |
| `hcdDeviceGo` | 6016 | 24 | a | - | HcdDevicePdoGone; hcdDeviceFree | stays |
| `hcdReportGone` | 6059 | 4 | a | - | HcdDevicePdoGone | stays |
| `hcdPortGone` | 6069 | 18 | c | - | - | moves (src/common) |
| `hcdHubParents` | 6094 | 22 | b | - | - | moves (with its callers, USB-generic) |
| `hcdHubGo` | 6127 | 27 | a | - | hcdDeviceGo | stays |
| `hcdSubtreeGo` | 6188 | 62 | c | - | hcdDeviceGo; hcdHubGo; hcdReportGone | moves (src/common) |
| `hcdDropPort` | 6259 | 13 | c | - | - | moves (src/common) |
| `hcdDrainAll` | 6275 | 15 | a | - | HcdIoDeviceDrain | stays |
| `hcdDropAll` | 6301 | 37 | a | - | HcdDevicePdoGone; hcdDeviceFree; hcdDrainAll | stays |
| `hcdRkeepStorage` | 6359 | 37 | b | - | - | moves (with its callers) |
| `hcdRkeepFlags` | 6399 | 112 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdSerialUnique | moves (src/common) |
| `hcdLinkKeep` | 6524 | 43 | c | - | HcdTolNow (clock_ms) | moves (src/xhci) |
| `hcdRkeepClaim` | 6572 | 24 | b | - | - | moves (src/xhci) |
| `hcdRkeepDrop` | 6603 | 25 | c | - | - | moves (src/xhci) |
| `HcdThreadSameIdentity` | 6642 | 46 | a | - | hcdGetDescriptor | stays |
| `hcdRkeepRestore` | 6689 | 134 | c | KeDelayExecutionThread: sleep | HcdSvcRequestResetWhy (report_failed); HcdThreadControl; HcdThreadSameIdentity | moves (src/xhci) |
| `hcdResumeInvalidate` | 6835 | 141 | c | - | HcdCfgResumeSettle; HcdDevicePdoGone; HcdIoDeviceDrain; hcdDeviceFree | moves (src/common) |
| `hcdInvalidate` | 6977 | 17 | a | - | hcdDropAll | stays |
| `HcdEnumContain` | 7011 | 13 | a | - | hcdDrainAll; hcdDropAll | stays |
| `hcdDetachPort` | 7029 | 10 | c | - | - | moves (src/common) |
| `hcdDetach` | 7050 | 34 | c | KeSetEvent: event_set | - | moves (with its callers) |
| `hcdHubPortChanged` | 7091 | 63 | c | - | - | moves (src/common, USB-generic) |
| `hcdHubService` | 7159 | 32 | b | - | - | moves (with its callers, USB-generic) |
| `hcdTolService` | 7209 | 63 | c | - | HcdTolNow (clock_ms) | moves (src/xhci) |
| `hcdSettleCheck` | 7282 | 76 | b | - | - | moves (src/xhci) |
| `hcdSettleUndefer` | 7363 | 17 | a | - | HcdThreadWake (wake_work) | host shim |
| `hcdSlotFatalService` | 7399 | 39 | c | - | HcdEnumCycle | moves (with its callers) |
| `hcdCycleService` | 7455 | 65 | c | - | HcdEnumCycle | moves (src/common) |
| `hcdRepresentService` | 7529 | 28 | a | - | HcdDevicePdoRepresentFunctions | stays |
| `hcdPollPortsPublish` | 7574 | 17 | b | - | - | moves (with its callers) |
| `HcdEnumLeftHcrstLocked` | 7595 | 15 | b | - | - | moves (src/common) |
| `hcdDeferDropLocked` | 7614 | 4 | b | - | - | moves (src/common) |
| `hcdDeferTake` | 7621 | 9 | b | - | - | moves (src/common) |
| `hcdDeferService` | 7647 | 66 | c | - | HcdThreadWake (wake_work) | moves (src/common) |
| `hcdLeftSlotOwnedLocked` | 7717 | 14 | b | - | - | moves (with its callers) |
| `hcdLeftListedLocked` | 7734 | 4 | b | - | - | moves (src/common) |
| `hcdLeftListAddLocked` | 7743 | 7 | b | - | - | moves (src/common) |
| `hcdLeftListLocked` | 7765 | 83 | b | - | - | moves (src/xhci) |
| `hcdLeftSettleSlot` | 7855 | 23 | c | - | - | moves (src/xhci) |
| `hcdLeftSettleRecord` | 7890 | 58 | c | - | - | moves (src/xhci) |
| `hcdLeftFailLocked` | 7953 | 12 | b | - | - | moves (src/common) |
| `hcdLeftClearRelease` | 8003 | 33 | c | - | HcdSvcRequestResetPlaced (report_failed); HcdSvcRequestResetWhy (report_failed) | moves (src/common) |
| `hcdLeftService` | 8037 | 109 | c | - | - | moves (src/common) |
| `hcdMarkedService` | 8161 | 27 | c | - | - | moves (src/common) |
| `HcdEnumLeftRestored` | 8205 | 31 | c | - | HcdThreadWake (wake_work) | moves (src/common) |
| `HcdEnumService` | 8237 | 278 | c | InterlockedExchange: none (atomic) | HcdSvcDmaNotStopped (dma_keep); HcdCfgCancelService; HcdCfgService; HcdDoorService; HcdEnumContain; and 4 more | moves (src/xhci) |
| `HcdEnumDetach` | 8523 | 26 | a | KeClearEvent: event_reset | HcdThreadWake (wake_work); HcdWaitEvent (event_wait); HcdEnumLeaveRaise | stays |
| `HcdEnumAttach` | 8557 | 19 | a | - | HcdThreadWake (wake_work) | host shim |
| `HcdEnumSettleClock` | 8594 | 7 | a | KeQuerySystemTime: clock_ms | - | host shim |
| `hcdSettleAskLocked` | 8604 | 11 | a | - | - | stays |
| `HcdEnumSettleAsk` | 8618 | 13 | a | - | HcdThreadWake (wake_work) | host shim |
| `HcdEnumSettleArm` | 8636 | 12 | a | KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline) | - | host shim |
| `hcdTimerFired` | 8650 | 8 | a | KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | - | host shim |
| `HcdEnumSettleStep` | 8666 | 26 | c | - | hcdTimerFired (clock_ms) | moves (src/common) |
| `HcdEnumSettleEnd` | 8703 | 31 | c | - | HcdThreadWake (wake_work); HcdEnumSettleClock (clock_ms) | moves (src/common) |
| `HcdEnumInit` | 8741 | 83 | c | KeSetEvent: event_set | hcdPortQuiet | moves (src/xhci) |
| `HcdEnumDrop` | 8830 | 15 | a | InterlockedExchange: none (atomic) | HcdDevicePdoDormantAll; hcdDropAll | stays |

### 4.16 `rdcu_hcd_cfg.c` (was `hcd_cfg.c`)

7760 lines, 165 functions (6089 lines inside them). The URBs that need commands, served by the thread: SELECT_CONFIGURATION, SELECT_INTERFACE, ABORT_PIPE, RESET_PIPE, the composite functions' selects, the pipes and their rings, streams, isochronous pages, the cancel of a pipe after Stop Endpoint, the resume replay and the endpoint retry.

- **Verdict:** Splits; about half of its function lines move, to `src/xhci` (Configure Endpoint, Stop and Reset Endpoint, Set TR Dequeue, streams) and the pipe model of the common layer. Stays: the slow-IRP queue and its service (`HcdCfgService`, `hcdCfgComplete`, the deferral), and the Windows answer layouts. Split inside: the three selects (`hcdCfgSelectOnce`, 266 lines; `hcdCfgSelectInterface`, 212; `hcdCfgSelectFunction`, 230), which fill `USBD_INTERFACE_INFORMATION` and `USBD_PIPE_INFORMATION` between their commands.
- **Would move:** 78 functions, 3351 function lines (about 4270 with comments). Split inside: 5 functions, 922 lines, not counted as moving.
- **Depends on:** Through `rdcu_hcd_enum.c` for every command and control transfer; 87 call sites into `rdcu_hcd_io.c` (pipe pause, resume, drain, cancel, release); `HcdStagePipeClose`, `HcdStageStreamsClose` (stage); 15 qemu-flavour hook sites; `HcdSerialHold`/`Unhold`. Fields `DoneList`, `SlowIrps` (IRP lists), `ScratchVa`.
- **State the moving functions name:** 28 fields of `HCD_CONTROLLER`, of which 2 have a kernel type or a Windows structure: `DoneList` (LIST_ENTRY), `ScratchVa` (PVOID).
- **Kernel calls in the moving functions with no service:** InterlockedIncrement (atomic) in 1.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdCfgUrbOf` | 93 | 11 | a | IoGetCurrentIrpStackLocation: Windows | types: IOCTL_INTERNAL_USB_SUBMIT_URB, PIO_STACK_LOCATION, PURB | stays |
| `hcdCfgHeldHandle` | 108 | 16 | a | - | types: URB_FUNCTION_RESET_PIPE | stays |
| `hcdCfgHeldEndpoint` | 129 | 10 | a | - | - | stays |
| `HcdCfgQueue` | 142 | 85 | a | InterlockedDecrement x3: none (atomic); InterlockedIncrement: none (atomic); IoMarkIrpPending: Windows | HcdThreadWake (wake_work); HcdCompleteIrp; HcdIoAbortMark; HcdIoHoldUnreadable; HcdIoIsoRelease; and 3 more; types: PURB, URB_FUNCTION_ABORT_PIPE, URB_FUNCTION_SELECT_CONFIGURATION | stays |
| `HcdCfgDeviceQueuedLocked` | 230 | 17 | a | - | types: PIRP | stays |
| `hcdCfgComplete` | 250 | 27 | c | InterlockedDecrement x2: none (atomic); IoCompleteRequest: Windows | - | split inside |
| `hcdCfgDeferredHas` | 291 | 12 | a | - | - | stays |
| `hcdCfgDeferCancel` | 306 | 17 | a | IoReleaseCancelSpinLock: Windows | hcdCfgComplete; hcdCfgUrbOf | stays |
| `hcdCfgDefer` | 328 | 27 | a | IoSetCancelRoutine x2: Windows | hcdCfgComplete; hcdCfgUrbOf | stays |
| `hcdCfgDeferredTake` | 359 | 26 | a | IoSetCancelRoutine: Windows | types: PIRP | stays |
| `HcdCfgFlushPdoDeferred` | 394 | 29 | a | IoSetCancelRoutine: Windows | hcdCfgComplete; hcdCfgUrbOf; types: PIRP | stays |
| `HcdCfgUndefer` | 426 | 12 | a | - | HcdThreadWake (wake_work); hcdCfgDeferredTake | stays |
| `hcdCfgHoldUnreadable` | 450 | 32 | a | InterlockedDecrement x2: none (atomic) | HcdIoPark; HcdIoParkedRelease; HcdIoRefuseLater; hcdCfgComplete; types: URB_FUNCTION_ABORT_PIPE | stays |
| `hcdCfgTakeDevice` | 487 | 20 | a | - | hcdCfgDeferredTake; types: PIRP | stays |
| `HcdCfgFlushDevice` | 511 | 18 | a | - | hcdCfgComplete; hcdCfgHoldUnreadable; hcdCfgTakeDevice; hcdCfgUrbOf; types: PIRP | stays |
| `HcdCfgFailDevice` | 540 | 21 | a | - | hcdCfgComplete; hcdCfgTakeDevice; hcdCfgUrbOf; types: PIRP | stays |
| `HcdCfgShutFlush` | 573 | 32 | a | - | hcdCfgComplete; hcdCfgDeferredTake; hcdCfgUrbOf; types: PIRP | stays |
| `hcdCfgCountEndpoint` | 613 | 11 | a | - | - | stays |
| `hcdCfgCountConfigure` | 628 | 16 | a | - | - | stays |
| `hcdCfgCountAsked` | 648 | 5 | a | - | - | stays |
| `hcdCfgNoteSurplus` | 658 | 20 | a | - | - | stays |
| `hcdCfgCountEnd` | 679 | 9 | a | - | - | stays |
| `hcdCfgDeviceLeft` | 709 | 10 | b | - | - | moves (with its callers) |
| `hcdCfgSelectAnswer` | 726 | 13 | b | - | - | moves (with its callers) |
| `HcdCfgCycle` | 772 | 8 | c | - | HcdEnumCycle | moves (with its callers) |
| `HcdCfgCycleAlone` | 786 | 8 | b | - | - | moves (with its callers) |
| `hcdCfgFault` | 795 | 72 | c | - | HcdSvcRequestResetWhy (report_failed) | moves (src/common) |
| `HcdCfgFaultMarked` | 869 | 4 | b | - | - | moves (with its callers) |
| `hcdCfgZero` | 881 | 10 | b | - | - | moves (src/xhci) |
| `hcdCfgRetiredReclaim` | 909 | 19 | a | - | hcdCfgIsoPagesReclaim; hcdCfgStreamsFree | stays |
| `hcdCfgCommand` | 936 | 43 | c | - | hcdCfgRetainedReclaim; hcdCfgRetiredReclaim | moves (src/xhci) |
| `hcdCfgStreamContexts` | 990 | 21 | b | - | - | moves (src/xhci) |
| `hcdCfgBuildInput` | 1021 | 74 | b | - | - | moves (src/xhci) |
| `hcdCfgFunctionEndpoint` | 1113 | 19 | b | - | - | moves (src/common) |
| `hcdCfgTolerance` | 1139 | 33 | b | - | - | moves (src/xhci) |
| `hcdCfgQuirkCapped` | 1175 | 9 | b | - | - | moves (src/xhci) |
| `hcdCfgFastPoll` | 1194 | 14 | b | - | - | moves (src/common) |
| `hcdCfgOwedEnd` | 1221 | 11 | a | - | HcdIoPipeResume | stays |
| `hcdCfgConfigureAdd` | 1246 | 89 | c | - | hcdCfgOwedEnd | moves (src/xhci) |
| `hcdCfgRingless` | 1342 | 14 | b | - | - | moves (with its callers) |
| `hcdCfgIsoCountReturn` | 1360 | 49 | c | KeQuerySystemTime: clock_ms | - | moves (src/xhci) |
| `hcdCfgIsoPage` | 1421 | 90 | c | - | HcdDmaStreamAlloc (dma_alloc); HcdDmaStreamFree (dma_free) | moves (src/xhci) |
| `hcdCfgIsoPageRelease` | 1516 | 32 | a | - | HcdDmaStreamFree (dma_free); HcdPoolAlloc (mem_alloc); HcdDmaStreamKeep | stays |
| `hcdCfgIsoPagesReclaim` | 1551 | 17 | a | - | HcdDmaStreamFree (dma_free); HcdPoolFree (mem_free) | host shim |
| `hcdCfgPipeNew` | 1578 | 130 | c | - | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdStagePipeClose; hcdCfgIsoPageRelease | moves (src/xhci) |
| `hcdCfgStreamsFree` | 1714 | 14 | a | - | HcdDmaStreamFree (dma_free); HcdPoolFree (mem_free); HcdStageStreamsClose | stays |
| `hcdCfgPipeFreeEx` | 1750 | 47 | c | - | HcdPoolFree (mem_free); HcdStagePipeClose; hcdCfgIsoPageRelease; hcdCfgStreamsFree | moves (src/xhci) |
| `hcdCfgPipeFree` | 1799 | 5 | b | - | - | moves (with its callers) |
| `hcdCfgCloseMask` | 1808 | 36 | a | - | HcdIoWaitPipe | stays |
| `hcdCfgCloseAll` | 1846 | 4 | a | - | hcdCfgCloseMask | stays |
| `hcdCfgRetain` | 1868 | 26 | b | - | - | moves (with its callers) |
| `hcdCfgRetainedFree` | 1898 | 14 | a | - | hcdCfgStreamsFree | stays |
| `hcdCfgRetainedReclaim` | 1917 | 18 | a | - | hcdCfgRetainedFree | stays |
| `hcdCfgRetainedCount` | 1940 | 13 | a | - | - | stays |
| `HcdCfgDeviceGone` | 1956 | 24 | a | - | hcdCfgCloseAll; hcdCfgIsoPagesReclaim; hcdCfgRetainedFree; hcdCfgStreamsFree | stays |
| `hcdCfgEndpointPipe` | 1983 | 11 | a | - | - | stays |
| `HcdCfgPipe` | 1998 | 23 | a | - | - | stays |
| `hcdCfgParentConfigureOnce` | 2032 | 36 | a | - | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdThreadControl | stays |
| `HcdCfgParentConfigure` | 2072 | 10 | a | - | HcdSuspCfgExit; hcdCfgParentConfigureOnce | stays |
| `HcdCfgHubOpen` | 2093 | 72 | c | - | HcdSvcRequestResetWhy (report_failed) | moves (src/xhci, USB-generic) |
| `hcdCfgNeedLength` | 2175 | 7 | a | - | types: USBD_INTERFACE_INFORMATION, USBD_PIPE_INFORMATION | stays |
| `hcdCfgSelectOnce` | 2183 | 266 | c | - | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdThreadControl; types: PUSBD_INTERFACE_INFORMATION, USBD_CONFIGURATION_HANDLE, USBD_INTERFACE_INFORMATION | split inside |
| `hcdCfgSelect` | 2454 | 10 | a | - | HcdSuspCfgExit; hcdCfgSelectOnce | stays |
| `hcdCfgHandle` | 2472 | 6 | a | - | types: USBD_CONFIGURATION_HANDLE | stays |
| `hcdCfgSwitchInit` | 2508 | 16 | a | - | - | stays |
| `hcdCfgRecordOpened` | 2528 | 15 | a | - | - | stays |
| `hcdCfgSwitchDetach` | 2558 | 47 | a | - | HcdIoWaitPipe; hcdCfgAbortPaused | stays |
| `hcdCfgSwitchReserved` | 2609 | 12 | a | - | - | stays |
| `hcdCfgSwitchIsoBorrow` | 2625 | 13 | a | - | - | stays |
| `hcdCfgSwitchReattach` | 2642 | 18 | a | - | HcdIoPipeResume | stays |
| `hcdCfgSwitchApply` | 2667 | 59 | a | - | hcdCfgStreamsFree; hcdCfgSwitchReattach | stays |
| `hcdCfgSwitchAnswer` | 2729 | 21 | a | - | types: PUSBD_PIPE_INFORMATION, USBD_PIPE_HANDLE | stays |
| `hcdCfgSwitchClears` | 2762 | 14 | a | - | hcdCfgDeviceClearHalt | stays |
| `hcdCfgSwitchRollback` | 2788 | 47 | c | - | HcdInjSelectConfigure | moves (src/xhci) |
| `hcdCfgSwitchConfigure` | 2841 | 25 | c | - | HcdInjSelectConfigure | moves (src/common) |
| `hcdCfgSwitchNote` | 2870 | 7 | a | - | - | stays |
| `hcdCfgSwitchRun` | 2891 | 37 | c | - | hcdCfgSwitchApply; hcdCfgSwitchClears | moves (src/xhci) |
| `hcdCfgSetInterfaceOne` | 2937 | 24 | a | - | HcdThreadControlEx | stays |
| `hcdCfgSelectInterface` | 3010 | 212 | c | - | hcdCfgSwitchDetach; types: PUSBD_INTERFACE_INFORMATION, USBD_INTERFACE_INFORMATION, USBD_PIPE_INFORMATION | split inside |
| `hcdCfgCloseFunction` | 3232 | 18 | a | - | hcdCfgSwitchDetach | stays |
| `hcdCfgSetInterface` | 3269 | 26 | c | - | HcdThreadControlEx; hcdCfgDeviceClearHalt | moves (src/xhci, USB-generic) |
| `hcdCfgSetInterfaceFunc` | 3309 | 22 | b | - | - | moves (with its callers, USB-generic) |
| `hcdCfgUnconfigureFunction` | 3341 | 40 | c | - | HcdThreadControl; hcdCfgSwitchApply | moves (src/xhci) |
| `HcdCfgReleaseFunction` | 3392 | 10 | a | - | HcdThreadWake (wake_work) | host shim |
| `hcdCfgReleaseSettled` | 3412 | 10 | a | - | - | stays |
| `hcdCfgReleaseOne` | 3429 | 45 | c | - | hcdCfgCloseFunction | moves (with its callers) |
| `hcdCfgReleaseAgain` | 3477 | 12 | a | - | - | stays |
| `hcdCfgReleases` | 3493 | 25 | c | - | - | moves (with its callers) |
| `hcdCfgSelectFunction` | 3541 | 230 | c | - | hcdCfgCloseFunction; types: PUSBD_INTERFACE_INFORMATION, USBD_INTERFACE_INFORMATION, USBD_PIPE_INFORMATION | split inside |
| `hcdCfgStreamFaultClear` | 3782 | 9 | a | - | - | stays |
| `hcdCfgSetDequeueCode` | 3807 | 39 | c | - | - | moves (src/xhci) |
| `hcdCfgStreamMark` | 3858 | 10 | a | - | - | stays |
| `hcdCfgStopCmd` | 3877 | 13 | c | - | - | moves (src/xhci) |
| `hcdCfgStopState` | 3891 | 7 | b | - | - | moves (with its callers) |
| `hcdCfgStopWait` | 3901 | 9 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdCfgStopBounded` | 3923 | 51 | c | - | HcdSvcRequestResetWhy (report_failed) | moves (src/common) |
| `hcdCfgStreamCtx` | 3993 | 22 | b | - | - | moves (with its callers) |
| `hcdCfgStreamPlace` | 4025 | 35 | c | - | - | moves (src/xhci) |
| `hcdCfgDeqGiveUp` | 4076 | 8 | b | - | - | moves (with its callers) |
| `hcdCfgDeqReadBack` | 4085 | 148 | c | - | HcdInjRepairRace | moves (src/xhci) |
| `hcdCfgSetDequeueOne` | 4252 | 77 | a | - | HcdInjRestartRace | stays |
| `hcdCfgSetDequeue` | 4334 | 15 | a | - | hcdCfgSetDequeueOne | stays |
| `HcdCfgRewind` | 4352 | 4 | a | - | hcdCfgSetDequeue | stays |
| `hcdCfgEndpointOf` | 4358 | 4 | a | - | - | stays |
| `hcdCfgRingsEmpty` | 4366 | 16 | b | - | - | moves (src/xhci) |
| `hcdCfgDebtRaiseLocked` | 4393 | 12 | b | - | - | moves (src/xhci) |
| `hcdCfgDebtReplaced` | 4410 | 14 | b | - | - | moves (src/xhci) |
| `hcdCfgContract` | 4427 | 7 | a | - | - | stays |
| `hcdCfgStreamsRestart` | 4445 | 20 | b | - | - | moves (src/xhci) |
| `HcdCfgQemuStreamResync` | 4502 | 100 | c | - | HcdSvcRequestResetWhy (report_failed); HcdInjWithholds | moves (src/xhci) |
| `hcdCfgErrorExit` | 4626 | 18 | b | - | - | moves (with its callers) |
| `hcdCfgRecoverOne` | 4647 | 8 | a | - | hcdCfgSetDequeueOne | stays |
| `hcdCfgRecoverDequeue` | 4656 | 49 | a | - | HcdIoPipeWaitCancelled; hcdCfgRecoverOne; hcdCfgSetDequeueOne | stays |
| `hcdCfgResetEndpoint` | 4709 | 10 | c | - | - | moves (src/xhci) |
| `hcdCfgEpState` | 4728 | 17 | c | - | HcdInjEpState | moves (src/xhci) |
| `hcdCfgDeviceClearHalt` | 4761 | 23 | a | - | HcdThreadControlOutcome | stays |
| `hcdCfgRetrySettle` | 4797 | 18 | c | - | HcdIoDeferred | moves (src/xhci) |
| `hcdCfgRetrySettleAll` | 4820 | 14 | b | - | - | moves (with its callers) |
| `hcdCfgQuiesce` | 4846 | 114 | a | - | hcdCfgRecoverDequeue | stays |
| `hcdCfgDeconfigure` | 4978 | 55 | c | - | hcdCfgCloseAll; hcdCfgQuiesce; hcdCfgRetainedReclaim | moves (src/xhci) |
| `hcdCfgRecycleCode` | 5040 | 50 | a | - | HcdInjRecycleConfigure | stays |
| `hcdCfgRecycleFailed` | 5106 | 24 | c | - | HcdIoPipeResume | moves (src/xhci) |
| `hcdCfgStreamKick` | 5139 | 31 | c | - | - | moves (src/xhci) |
| `hcdCfgAbortPaused` | 5182 | 48 | a | - | HcdIoPipeWaitCancelled; hcdCfgQuiesce; hcdCfgSetDequeue | stays |
| `hcdCfgAbort` | 5237 | 18 | a | - | HcdIoPipeResume; hcdCfgAbortPaused | stays |
| `hcdCfgPipeBusyOne` | 5258 | 14 | a | - | - | stays |
| `hcdCfgPipeBusy` | 5273 | 14 | a | - | - | stays |
| `hcdCfgClearStall` | 5298 | 13 | a | - | hcdCfgDeviceClearHalt | stays |
| `hcdCfgResetHost` | 5345 | 44 | a | - | HcdIoPipeResume; hcdCfgOwedEnd; hcdCfgSetDequeue | stays |
| `hcdCfgResetClear` | 5406 | 43 | c | - | HcdIoPipeResume; hcdCfgDeviceClearHalt | moves (src/common) |
| `hcdCfgReset` | 5479 | 138 | c | - | HcdInjRendezvous; HcdIoPipeResume; hcdCfgAbortPaused; hcdCfgClearStall; hcdCfgOwedEnd; and 4 more | moves (src/common) |
| `hcdCfgSavedDequeue` | 5626 | 28 | b | - | - | moves (src/xhci) |
| `hcdCfgStreamsPlaced` | 5662 | 55 | b | - | - | moves (with its callers) |
| `hcdCfgCancelPipe` | 5735 | 189 | c | - | HcdInjRendezvous; HcdInjStaleArm; HcdIoDeferred; HcdIoPipeResume; hcdCfgQuiesce; and 1 more | moves (src/xhci) |
| `hcdCfgResetQuietAs` | 5944 | 43 | c | - | HcdSvcRequestResetWhy (report_failed) | moves (src/xhci) |
| `hcdCfgResetSettle` | 5994 | 12 | a | - | HcdIoPipeWaitCancelledFor | stays |
| `hcdCfgReplayConfig` | 6017 | 28 | c | - | HcdThreadControl | moves (src/common) |
| `hcdCfgReplayResume` | 6056 | 74 | c | - | HcdIoPipeRelease; HcdIoPipeResume; HcdSerialHold; HcdSerialUnhold | moves (src/xhci) |
| `hcdCfgRestore` | 6163 | 135 | c | - | HcdThreadControl; HcdThreadSameIdentity; hcdCfgResetSettle; hcdCfgRetainedReclaim; hcdCfgRetiredReclaim | moves (src/xhci) |
| `hcdCfgResetPort` | 6299 | 21 | b | - | - | moves (with its callers) |
| `HcdCfgLinkKeep` | 6324 | 8 | b | - | - | moves (with its callers) |
| `hcdCfgResumeQuietPipe` | 6353 | 10 | b | - | - | moves (with its callers) |
| `HcdCfgResumeQuiet` | 6364 | 17 | b | - | - | moves (with its callers) |
| `HcdCfgResumeSettle` | 6382 | 18 | a | - | HcdIoPipeWaitCancelled; hcdCfgRetainedReclaim; hcdCfgRetiredReclaim | stays |
| `HcdCfgResumeReplay` | 6410 | 55 | c | - | - | moves (src/xhci) |
| `hcdCfgStreamExponent` | 6473 | 27 | b | - | - | moves (src/xhci) |
| `hcdCfgBigCount` | 6503 | 12 | b | - | - | moves (with its callers) |
| `hcdCfgBigWanted` | 6518 | 12 | b | - | - | moves (with its callers) |
| `hcdCfgStreamsBuild` | 6534 | 130 | c | - | HcdDmaStreamAlloc (dma_alloc); HcdDmaStreamFree (dma_free); HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdStageStreamsClose | moves (src/xhci) |
| `hcdCfgStreamsUsed` | 6671 | 10 | b | - | - | moves (with its callers) |
| `hcdCfgStreamsSequence` | 6697 | 19 | a | - | hcdCfgDeviceClearHalt | stays |
| `hcdCfgStreamsOpen` | 6733 | 181 | c | - | HcdSvcRequestResetWhy (report_failed); HcdIoPipeResume; hcdCfgAbortPaused; hcdCfgRecycleCode; hcdCfgStreamsFree; and 1 more | moves (src/xhci) |
| `hcdCfgStreamsClose` | 6929 | 76 | c | - | HcdIoPipeResume; HcdIoWaitPipe; hcdCfgAbortPaused; hcdCfgRecycleCode; hcdCfgStreamsFree; and 1 more | moves (src/common) |
| `hcdCfgStreamsCloseHandle` | 7009 | 20 | b | - | - | moves (with its callers) |
| `hcdCfgStaticStreams` | 7041 | 86 | c | InterlockedIncrement x2: none (atomic) | - | moves (with its callers) |
| `hcdCfgStreamsRequest` | 7132 | 43 | a | InterlockedDecrement x2: none (atomic); IoCompleteRequest: Windows; IoGetCurrentIrpStackLocation: Windows | types: IOCTL_XHCI98_OPEN_STREAMS | stays |
| `hcdCfgCancelOne` | 7182 | 15 | a | - | hcdCfgAbort | stays |
| `hcdCfgFrozen` | 7200 | 10 | a | - | - | stays |
| `HcdCfgCancelService` | 7221 | 61 | a | - | hcdCfgAbort; hcdCfgCancelOne | stays |
| `hcdCfgRetryContended` | 7296 | 42 | a | IoGetCurrentIrpStackLocation: Windows | hcdCfgUrbOf; types: IOCTL_INTERNAL_USB_RESET_PORT, PIRP, PURB | stays |
| `hcdCfgRetryStreamContended` | 7348 | 19 | a | - | hcdCfgRetryContended | stays |
| `hcdCfgRetryResetEndpoint` | 7379 | 5 | b | - | - | moves (with its callers) |
| `hcdCfgRetryOne` | 7410 | 106 | c | - | HcdIoDeferred; HcdIoPipeResume; hcdCfgRetryContended; hcdCfgRetryStreamContended | moves (src/xhci) |
| `HcdCfgRetryService` | 7524 | 43 | c | - | - | moves (with its callers) |
| `HcdCfgService` | 7574 | 187 | c | IoGetCurrentIrpStackLocation: Windows | HcdCompRecordRef; HcdCompRecordRelease; hcdCfgAbort; hcdCfgComplete; hcdCfgDefer; and 5 more; types: IOCTL_XHCI98_CLOSE_STREAMS, IOCTL_XHCI98_OPEN_STREAMS, PIRP | split inside |

### 4.17 `rdcu_hcd_susp.c` (was `hcd_susp.c`)

4339 lines, 130 functions (3372 lines inside them). Selective suspend's thread executor and stage B for SuperSpeed devices: the admission gate on a device's pipes, suspend and resume at a root port and a USB 2.0 hub port, U3 at a SuperSpeed hub port, Function Suspend, the decision pass over a device's PDOs, the wake event's claim, the idle notification and wait-wake IRPs.

- **Verdict:** Splits, roughly one third moving. The suspend and resume steps (`hcdSuspU3`, `hcdSuspPoll`, `hcdSuspSignal`, `hcdSuspRun`, `hcdSuspDecideOne`, the samples) move to `src/xhci`, with the USB 2.0 hub port suspend part USB-generic; the idle-notification callbacks, wait-wake and the D-IRP admission stay. Split inside: seven functions that hold an IRP's cancel routine together with the executor's state, some under the controller lock (3.3).
- **Would move:** 51 functions, 1471 function lines (about 1890 with comments). Split inside: 7 functions, 420 lines, not counted as moving.
- **Depends on:** `SuspDoneLock` and `cb->Lock` (G3), `PdoListLock`, `IdleQueue` and `SuspDoneList` (IRP lists), 20 wait sites, `HcdCfgRewind`/`HcdCfgUndefer` (cfg), `HcdHubPortFeature`/`HcdHubPortStatus` (hub).
- **State the moving functions name:** 22 fields of `HCD_CONTROLLER`, of which 3 have a kernel type or a Windows structure: `IdleQueue` (LIST_ENTRY), `PdoListLock` (KSPIN_LOCK), `SuspDoneList` (LIST_ENTRY).
- **Kernel calls in the moving functions with no service:** InterlockedDecrement (atomic) in 2, InterlockedIncrement (atomic) in 3.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdSuspHalted` | 78 | 4 | b | - | - | moves (with its callers) |
| `hcdSuspNote` | 89 | 9 | a | InterlockedIncrement x2: none (atomic) | - | stays |
| `hcdSuspNoteLocked` | 101 | 10 | a | InterlockedIncrement x2: none (atomic) | - | stays |
| `hcdSuspHold` | 119 | 9 | a | KeStallExecutionProcessor: stall | - | host shim |
| `hcdSuspPause` | 132 | 7 | a | KeDelayExecutionThread: sleep | - | host shim |
| `hcdSuspEpState` | 140 | 16 | c | - | HcdInjEpState | moves (src/xhci) |
| `hcdSuspPipe` | 157 | 4 | b | - | - | moves (with its callers) |
| `hcdSuspPort` | 162 | 7 | b | - | - | moves (with its callers) |
| `hcdSuspPdo` | 171 | 5 | a | - | - | stays |
| `hcdSuspChainLength` | 182 | 13 | b | - | - | moves (with its callers) |
| `hcdSuspServes` | 198 | 21 | b | - | - | moves (src/xhci) |
| `hcdSuspSs` | 223 | 7 | b | - | - | moves (with its callers) |
| `hcdSuspOwn` | 235 | 7 | b | - | - | moves (src/common) |
| `hcdSuspArmedAll` | 245 | 12 | b | - | - | moves (with its callers) |
| `hcdSuspFwDrain` | 260 | 5 | b | - | - | moves (with its callers) |
| `hcdSuspFwNote` | 274 | 41 | c | - | hcdSuspNoteLocked | moves (src/common) |
| `hcdSuspRead` | 319 | 36 | b | - | - | moves (with its callers) |
| `hcdSuspCompletePower` | 379 | 27 | a | InterlockedDecrement: none (atomic); IoCompleteRequest: Windows; PoSetPowerState: Windows; PoStartNextPowerIrp: Windows | types: POWER_STATE | stays |
| `hcdSuspCompleteWake` | 408 | 8 | a | InterlockedDecrement: none (atomic); IoCompleteRequest: Windows; PoStartNextPowerIrp: Windows | - | stays |
| `hcdSuspReportEnter` | 426 | 9 | a | InterlockedExchange: none (atomic); KeDelayExecutionThread: sleep | - | host shim |
| `hcdSuspReportLeave` | 436 | 4 | a | InterlockedExchange: none (atomic) | - | stays |
| `hcdSuspReportD0` | 444 | 23 | a | PoSetPowerState: Windows | hcdSuspReportEnter; hcdSuspReportLeave; types: POWER_STATE | stays |
| `hcdSuspTake` | 483 | 10 | a | - | - | stays |
| `hcdSuspDoneNow` | 553 | 7 | a | KeQuerySystemTime: clock_ms | - | host shim |
| `hcdSuspDoneComplete` | 564 | 25 | a | InterlockedDecrement: none (atomic) | HcdCompleteIrp; hcdSuspCompletePower; hcdSuspCompleteWake | stays |
| `hcdSuspDoneKickLocked` | 592 | 20 | a | KeSetEvent: event_set | - | host shim |
| `hcdSuspDoneExit` | 616 | 10 | a | InterlockedExchange: none (atomic); IoIsWdmVersionAvailable: none (system identity); PsTerminateSystemThread: Windows | - | stays |
| `hcdSuspDoneThread` | 634 | 34 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | hcdSuspDoneComplete; hcdSuspDoneExit | stays |
| `hcdSuspDoneAlloc` | 670 | 18 | a | KeInitializeEvent: event_init | HcdPoolAlloc (mem_alloc) | host shim |
| `hcdSuspDoneCreate` | 692 | 24 | a | IoIsWdmVersionAvailable: none (system identity); ObReferenceObjectByHandle: Windows; PsCreateSystemThread: Windows; ZwClose x2: Windows | - | stays |
| `hcdSuspDoneNew` | 724 | 27 | a | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | HcdPoolFree (mem_free); hcdSuspDoneAlloc; hcdSuspDoneCreate | stays |
| `hcdSuspDoneJoin` | 760 | 29 | a | KeDelayExecutionThread x2: sleep; KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled); ObDereferenceObject: Windows; ObReferenceObjectByHandle: Windows; ZwClose: Windows | HcdPoolFree (mem_free) | stays |
| `hcdSuspDoneGrowStep` | 799 | 36 | a | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x5: a lock (see 3.2) | hcdSuspDoneNew; hcdSuspDoneNow; hcdSuspNote | stays |
| `hcdSuspGrowThread` | 843 | 25 | a | KeWaitForSingleObject x2: event_wait, or clock_ms (a deadline polled) | hcdSuspDoneExit; hcdSuspDoneGrowStep | stays |
| `hcdSuspDefer` | 877 | 15 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetEvent: event_set | hcdSuspDoneKickLocked | stays |
| `hcdSuspFinishT` | 894 | 26 | a | - | hcdSuspDefer; hcdSuspReportD0 | stays |
| `hcdSuspFinish` | 921 | 25 | a | - | hcdSuspCompletePower; hcdSuspCompleteWake; hcdSuspReportD0 | stays |
| `hcdSuspClaimWakes` | 955 | 30 | c | IoSetCancelRoutine: Windows | types: PIRP | split inside |
| `hcdSuspClaimDue` | 988 | 16 | c | - | hcdSuspClaimWakes | moves (src/xhci) |
| `hcdSuspITake` | 1028 | 10 | a | - | - | stays |
| `hcdSuspIFinish` | 1043 | 12 | a | InterlockedDecrement: none (atomic) | HcdCompleteIrp | stays |
| `hcdSuspIFinishT` | 1058 | 14 | a | InterlockedDecrement: none (atomic) | hcdSuspDefer | stays |
| `hcdSuspIdleStatus` | 1074 | 12 | a | - | - | stays |
| `hcdSuspIdleTriggerLocked` | 1095 | 27 | c | IoSetCancelRoutine: Windows | types: PIRP | split inside |
| `hcdSuspIdleEndLocked` | 1133 | 19 | a | - | hcdSuspIdleTriggerLocked | stays |
| `hcdSuspIdleOwnD0Locked` | 1156 | 8 | c | - | hcdSuspIdleEndLocked; hcdSuspIdleTriggerLocked | moves (src/xhci) |
| `hcdSuspIdleDetachLocked` | 1170 | 11 | a | - | - | stays |
| `hcdSuspIdleBatchLocked` | 1190 | 50 | c | InterlockedIncrement: none (atomic) | - | moves (src/xhci) |
| `hcdSuspCbKick` | 1272 | 6 | a | KeSetEvent: event_set | - | host shim |
| `hcdSuspGateClose` | 1283 | 21 | b | - | - | moves (with its callers) |
| `hcdSuspGateOpen` | 1309 | 44 | c | - | HcdIoPipeResume | moves (src/xhci) |
| `hcdSuspRequest` | 1360 | 25 | a | - | HcdThreadControlOutcome | stays |
| `hcdSuspControl` | 1387 | 6 | a | - | hcdSuspRequest | stays |
| `hcdSuspEp0Queued` | 1398 | 10 | a | - | - | stays |
| `hcdSuspArmDrain` | 1412 | 33 | a | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | HcdIoDeferred; hcdSuspPause | stays |
| `hcdSuspArm` | 1447 | 12 | a | - | hcdSuspArmDrain; hcdSuspControl | stays |
| `hcdSuspRewind` | 1483 | 40 | c | - | HcdCfgRewind | moves (src/xhci) |
| `hcdSuspStopWatch` | 1526 | 15 | b | - | - | moves (with its callers) |
| `hcdSuspStopUnwatch` | 1542 | 15 | b | - | - | moves (with its callers) |
| `hcdSuspFuncSuspend` | 1560 | 14 | a | - | hcdSuspNote; hcdSuspRequest | stays |
| `hcdSuspSsArm` | 1584 | 50 | c | - | hcdSuspArmDrain; hcdSuspFuncSuspend | moves (src/xhci) |
| `hcdSuspSsDisarm` | 1641 | 22 | a | - | hcdSuspFuncSuspend | stays |
| `hcdSuspStop` | 1668 | 53 | c | - | HcdIoDeferred | moves (src/xhci) |
| `hcdSuspHubFailed` | 1723 | 7 | b | - | - | moves (with its callers, USB-generic) |
| `hcdSuspFwOpenNow` | 1734 | 8 | b | - | - | moves (src/xhci) |
| `hcdSuspU3` | 1744 | 63 | c | - | - | moves (src/xhci) |
| `hcdSuspPoll` | 1810 | 103 | c | KeCancelTimer: clock_ms (a deadline); KeInitializeTimer: clock_ms (a deadline); KeSetTimer: clock_ms (a deadline); KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled) | hcdSuspNote; hcdSuspPause | moves (src/xhci) |
| `hcdSuspSignal` | 1916 | 49 | c | - | hcdSuspNote | moves (src/xhci) |
| `hcdSuspU0` | 1966 | 11 | b | - | - | moves (src/xhci) |
| `hcdSuspEndLocked` | 1986 | 46 | c | - | hcdSuspClaimWakes; hcdSuspIdleEndLocked | moves (src/xhci) |
| `hcdSuspRun` | 2039 | 168 | c | - | HcdCfgUndefer; HcdEnumCycle; hcdSuspArm; hcdSuspControl; hcdSuspFinishT; and 4 more | moves (src/xhci) |
| `hcdSuspDecideOne` | 2217 | 140 | c | - | hcdSuspCbKick; hcdSuspFinishT; hcdSuspIFinishT | moves (src/xhci) |
| `HcdSuspService` | 2359 | 24 | b | - | - | moves (with its callers) |
| `hcdSuspOwner` | 2390 | 12 | b | - | - | moves (with its callers) |
| `HcdSuspOwnsPort` | 2403 | 4 | b | - | - | moves (with its callers) |
| `hcdSuspSample` | 2410 | 29 | c | - | HcdThreadWake (wake_work); HcdEnumCycle; hcdSuspFinishT | moves (src/xhci) |
| `HcdSuspRootSample` | 2443 | 13 | c | - | - | moves (src/xhci) |
| `HcdSuspHubSample` | 2462 | 30 | c | - | HcdEnumCycle | moves (src/xhci, USB-generic) |
| `HcdSuspSsHubSample` | 2498 | 27 | c | - | HcdEnumCycle | moves (src/xhci, USB-generic) |
| `HcdSuspNotificationLocked` | 2536 | 25 | c | - | HcdThreadWake (wake_work); hcdSuspNoteLocked | moves (src/xhci) |
| `HcdSuspDeviceInit` | 2567 | 9 | b | - | - | moves (src/xhci) |
| `HcdSuspLinkActive` | 2579 | 4 | a | - | - | stays |
| `HcdSuspDoorServes` | 2586 | 4 | b | - | - | moves (src/xhci) |
| `HcdSuspDefers` | 2595 | 4 | a | - | - | stays |
| `HcdSuspDeviceGone` | 2602 | 10 | b | - | - | moves (src/xhci) |
| `hcdSuspCount` | 2618 | 11 | a | - | - | stays |
| `hcdSuspCfgServes` | 2634 | 11 | a | - | - | stays |
| `HcdSuspCfgEnter` | 2649 | 12 | a | - | - | stays |
| `HcdSuspCfgExit` | 2674 | 89 | c | IoSetCancelRoutine: Windows | HcdThreadControlOutcome; hcdSuspFinishT; hcdSuspNote; types: PIRP | split inside |
| `hcdSuspRemoteWake` | 2771 | 5 | a | - | - | stays |
| `hcdSuspPdoEligible` | 2782 | 7 | b | - | - | moves (src/xhci) |
| `hcdSuspPdoWasEligible` | 2792 | 7 | b | - | - | moves (src/xhci) |
| `hcdSuspWakeOff9x` | 2803 | 4 | a | - | - | stays |
| `hcdSuspSiblingD0` | 2811 | 11 | a | - | - | stays |
| `hcdSuspWakeCancelWork` | 2827 | 10 | a | IoGetCurrentIrpStackLocation: Windows | hcdSuspCompleteWake; types: PIRP | stays |
| `hcdSuspWakeCancel` | 2848 | 27 | a | ExInitializeWorkItem: Windows; ExQueueWorkItem: Windows; InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); IoReleaseCancelSpinLock: Windows | HcdThreadWake (wake_work) | stays |
| `HcdSuspPdoSetPower` | 2884 | 90 | a | InterlockedIncrement: none (atomic); IoGetCurrentIrpStackLocation: Windows; IoMarkIrpPending: Windows; KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); PoSetPowerState x2: Windows; and 1 more | HcdThreadWake (wake_work); HcdCompleteIrp; hcdSuspIFinish; hcdSuspIdleTriggerLocked; hcdSuspReportEnter; and 1 more; types: PIO_STACK_LOCATION | stays |
| `HcdSuspPdoWaitWake` | 2983 | 93 | c | InterlockedIncrement: none (atomic); IoGetCurrentIrpStackLocation: Windows; IoMarkIrpPending: Windows; IoSetCancelRoutine x2: Windows; KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); and 1 more | HcdThreadWake (wake_work); HcdCompleteIrp; hcdSuspCompleteWake; types: PIO_STACK_LOCATION | split inside |
| `HcdSuspPdoCaps` | 3079 | 24 | c | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic) | - | moves (src/xhci) |
| `hcdSuspSlotFinish` | 3107 | 16 | a | InterlockedDecrement x2: none (atomic) | HcdCompleteIrp; hcdSuspCompletePower; hcdSuspCompleteWake | stays |
| `hcdSuspSlotCloseLocked` | 3130 | 25 | a | IoSetCancelRoutine: Windows | hcdSuspIdleTriggerLocked; types: PIRP | stays |
| `HcdSuspPdoClose` | 3162 | 27 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic) | HcdThreadWake (wake_work); hcdSuspSlotCloseLocked; hcdSuspSlotFinish | stays |
| `HcdSuspPdoRundown` | 3193 | 9 | a | KeDelayExecutionThread: sleep | - | host shim |
| `HcdSuspPdoReopen` | 3210 | 84 | a | KeAcquireSpinLock: a lock (see 3.2); KeDelayExecutionThread: sleep; KeReleaseSpinLock x2: a lock (see 3.2); PoSetPowerState: Windows | HcdThreadWake (wake_work); HcdSuspIdleRundown; hcdSuspReportEnter; hcdSuspReportLeave; types: POWER_STATE | stays |
| `HcdSuspUnlinkLocked` | 3302 | 21 | a | - | hcdSuspSlotCloseLocked | stays |
| `HcdSuspUnlinkFinish` | 3326 | 17 | a | InterlockedDecrement: none (atomic) | hcdSuspDefer | stays |
| `HcdSuspDoneStart` | 3353 | 42 | a | KeInitializeSpinLock: host creates the lock | HcdPoolFree (mem_free); HcdSuspDoneDrain; hcdSuspDoneAlloc; hcdSuspDoneCreate; hcdSuspDoneNew | stays |
| `HcdSuspDoneDrain` | 3415 | 56 | a | InterlockedExchange: none (atomic); KeAcquireSpinLock x4: a lock (see 3.2); KeDelayExecutionThread x2: sleep; KeReleaseSpinLock x5: a lock (see 3.2); KeSetEvent: event_set | hcdSuspDoneGrowStep; hcdSuspDoneJoin; hcdSuspDoneKickLocked | stays |
| `HcdSuspControllerDownLocked` | 3480 | 5 | a | - | - | stays |
| `HcdSuspControllerUp` | 3488 | 11 | b | - | - | moves (with its callers) |
| `HcdSuspSettleStale` | 3509 | 42 | c | InterlockedDecrement x2: none (atomic); InterlockedIncrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdSuspFinishT | moves (src/xhci) |
| `HcdSuspSettleLatched` | 3561 | 36 | a | InterlockedDecrement x2: none (atomic); InterlockedIncrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdSuspFinishT | stays |
| `hcdSuspIdleCancel` | 3609 | 40 | a | InterlockedDecrement x2: none (atomic); InterlockedIncrement: none (atomic); IoReleaseCancelSpinLock: Windows; KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdCompleteIrp; hcdSuspIFinish; hcdSuspIdleEndLocked | stays |
| `HcdSuspIdleSubmit` | 3659 | 53 | c | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); IoMarkIrpPending: Windows; IoSetCancelRoutine x2: Windows | HcdThreadWake (wake_work); HcdCompleteIrp | split inside |
| `HcdSuspIdleSystem` | 3720 | 27 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdSuspIFinish; hcdSuspIdleEndLocked; hcdSuspIdleTriggerLocked | moves (src/xhci) |
| `HcdSuspIdleRundown` | 3765 | 33 | a | InterlockedDecrement: none (atomic); InterlockedIncrement x2: none (atomic); KeDelayExecutionThread: sleep | hcdSuspNote | stays |
| `hcdSuspCbMove` | 3802 | 16 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | moves (src/xhci) |
| `hcdSuspCbAbandon` | 3823 | 21 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | moves (src/xhci) |
| `hcdSuspCbPhase` | 3845 | 10 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdSuspCbClaim` | 3864 | 65 | c | IoSetCancelRoutine: Windows; KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | hcdSuspIdleEndLocked; types: PIRP | split inside |
| `hcdSuspCbReturned` | 3939 | 63 | c | IoSetCancelRoutine x2: Windows; KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdSuspIdleEndLocked; hcdSuspIdleTriggerLocked; types: PIRP | split inside |
| `hcdSuspCbThread` | 4014 | 66 | a | InterlockedDecrement x2: none (atomic); InterlockedExchange: none (atomic); IoIsWdmVersionAvailable: none (system identity); KeSetEvent: event_set; KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled); PsTerminateSystemThread: Windows | HcdCompleteIrp; hcdSuspCbClaim; hcdSuspCbReturned; hcdSuspIFinish; hcdSuspNote | stays |
| `hcdSuspCbExitWait` | 4086 | 19 | a | KeDelayExecutionThread x2: sleep; KeWaitForSingleObject: event_wait, or clock_ms (a deadline polled); ObDereferenceObject: Windows | - | stays |
| `HcdSuspDriverInit` | 4113 | 5 | a | KeInitializeSpinLock: host creates the lock | - | host shim |
| `HcdSuspDriverUnload` | 4120 | 19 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdPoolFree (mem_free); hcdSuspCbExitWait | stays |
| `hcdSuspCbJoin` | 4142 | 6 | a | KeSetEvent: event_set | HcdPoolFree (mem_free); hcdSuspCbExitWait | stays |
| `hcdSuspCbDetach` | 4155 | 33 | a | IoSetCancelRoutine: Windows | hcdSuspIFinish; types: PIRP | stays |
| `HcdSuspCbStart` | 4196 | 50 | a | IoIsWdmVersionAvailable: none (system identity); KeInitializeEvent x2: event_init; KeInitializeSpinLock: host creates the lock; PsCreateSystemThread: Windows; ZwClose: Windows | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdThreadReference | stays |
| `HcdSuspCbStop` | 4257 | 49 | c | KeAcquireSpinLock: a lock (see 3.2); KeDelayExecutionThread: sleep; KeReleaseSpinLock: a lock (see 3.2) | hcdSuspCbDetach; hcdSuspCbJoin; hcdSuspCbPhase; hcdSuspNote | moves (src/xhci) |
| `HcdSuspQemuStopNote` | 4314 | 25 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |

### 4.18 `rdcu_hcd_stage.c` (was `hcd_stage.c`)

2203 lines, 52 functions (1752 lines inside them). Every transfer's data staged through buffers the driver owns: admission of TDs to staging in arrival order, the slabs, the pipe reserves, the control slab, the copies in and out, the isochronous shares; one admission pass at a time, under the controller lock then `StageLock` (head comment).

- **Verdict:** Splits. Moves: the admission and the slab bookkeeping (`hcdStageTake`, `hcdStageOne`, `hcdStageSmalls`, `hcdStageSg`), the pipe and stream opens over `dma_alloc`, the isochronous fill. Stays or splits inside: the copies (`hcdStageCopy`, `hcdStageCopyOut`: an MDL's system address, `MmMapLockedPagesSpecifyCache`, `IoBuildPartialMdl`), the timers with DPCs (`StageTimer`, `StageHoldTimer`), `HcdStageOpen`'s window MDL (`HcdPoolWindowMdl`) and its `IoIsWdmVersionAvailable`. Only a part of the admission's 1,000-odd lines is (b) by the scan, because it takes `StageLock` directly.
- **Would move:** 9 functions, 518 function lines (about 650 with comments). Split inside: 1 functions, 52 lines, not counted as moving.
- **Depends on:** `StageLock` (G3), the copy access to client buffers (G18), `IoIsWdmVersionAvailable` (G12). 61 `HCD_CONTROLLER` fields, almost all `Stage*`. Under choice 6(c), assumed by 0006, xHCI98's core may take either form; the staged form is this file.
- **State the moving functions name:** 61 fields of `HCD_CONTROLLER`, of which 8 have a kernel type or a Windows structure: `BotWin` (PMDL), `StageCopyQueue` (LIST_ENTRY), `StageCtlPa` (PHYSICAL_ADDRESS), `StageLock` (KSPIN_LOCK), `StageProbeMdl` (PMDL), `StageProbeVa` (PVOID), `StageQueue` (LIST_ENTRY), `StageWin` (PMDL).
- **Kernel calls in the moving functions with no service:** InterlockedDecrement (atomic) in 1, InterlockedExchange (atomic) in 1, InterlockedIncrement (atomic) in 1, IoIsWdmVersionAvailable (OS identity) in 1.

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `hcdStageBytes` | 86 | 4 | a | - | - | stays |
| `hcdStageMove` | 114 | 26 | a | - | - | stays |
| `hcdStageDirect` | 146 | 12 | a | - | - | stays |
| `hcdStageQemuDirect` | 170 | 25 | a | InterlockedIncrement x3: none (atomic) | - | stays |
| `hcdStageWinTake` | 198 | 18 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdStageWinGive` | 217 | 8 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdStageMap` | 235 | 19 | a | MmMapLockedPagesSpecifyCache: client buffer (choice 6) | - | host shim |
| `hcdStageMapProbe` | 267 | 45 | a | InterlockedExchange: none (atomic); IoBuildPartialMdl: client buffer (choice 6); MmUnmapLockedPages: client buffer (choice 6) | hcdStageMap | stays |
| `hcdStageProbeOpen` | 316 | 29 | a | InterlockedExchange: none (atomic) | HcdPoolAlloc (mem_alloc); HcdPoolFree (mem_free); HcdPoolWindowMdl; types: PMDL | stays |
| `hcdStageProbeClose` | 346 | 14 | a | InterlockedExchange: none (atomic) | HcdPoolFree (mem_free); HcdPoolWindowMdlFree | stays |
| `hcdStageHoldTakeLocked` | 376 | 22 | a | InterlockedIncrement: none (atomic); KeSetTimer: timer or tick (choice 5) | HcdInjContainNoProof | stays |
| `hcdStageHoldTake` | 401 | 13 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdStageHoldTakeLocked | stays |
| `hcdStageHoldsLocked` | 418 | 11 | a | - | hcdStageHoldTakeLocked | stays |
| `hcdStageQemuDetached` | 434 | 7 | a | InterlockedIncrement: none (atomic) | - | stays |
| `hcdStageCopy` | 457 | 128 | a | IoBuildPartialMdl: client buffer (choice 6); KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2); MmGetMdlVirtualAddress: client buffer (choice 6); MmUnmapLockedPages: client buffer (choice 6) | hcdStageHoldsLocked; hcdStageMap; hcdStageMapProbe; hcdStageQemuDetached; hcdStageQemuDirect; and 2 more | stays |
| `hcdStageKick` | 592 | 7 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeInsertQueueDpc: kick | - | host shim |
| `hcdStageArmLocked` | 602 | 18 | a | InterlockedIncrement: none (atomic); KeSetTimer: timer or tick (choice 5) | - | host shim |
| `hcdStageGiveUp` | 625 | 12 | a | - | HcdTolNow (clock_ms) | host shim |
| `hcdStageMustEnd` | 649 | 23 | a | - | - | stays |
| `hcdStageSg` | 678 | 23 | b | - | - | moves (src/xhci) |
| `hcdStageOne` | 703 | 9 | b | - | - | moves (with its callers) |
| `hcdStageTake` | 721 | 117 | c | - | hcdStageHoldsLocked | moves (src/xhci) |
| `hcdStageGiveLocked` | 841 | 34 | a | - | - | stays |
| `HcdStageMulti` | 883 | 13 | a | - | - | stays |
| `hcdStagePick` | 905 | 68 | c | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | moves (with its callers) |
| `hcdStageFill` | 982 | 48 | a | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | hcdStageArmLocked; hcdStageCopy | stays |
| `hcdStagePass` | 1037 | 88 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x5: a lock (see 3.2) | hcdStageFill; hcdStageHoldTake; hcdStageKick | stays |
| `HcdStageSubmit` | 1128 | 15 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdStagePass | stays |
| `HcdStageIsoFill` | 1153 | 50 | c | InterlockedDecrement: none (atomic); InterlockedIncrement x4: none (atomic) | hcdStageCopy | moves (src/xhci) |
| `HcdStagePublishedLocked` | 1211 | 33 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdStageCopyOut` | 1254 | 52 | c | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic) | hcdStageCopy; hcdStageQemuDetached; types: PURB, _URB_ISOCH_TRANSFER | split inside |
| `hcdStageCopyWait` | 1317 | 34 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | hcdStageArmLocked; hcdStageKick | stays |
| `HcdStageComplete` | 1362 | 50 | a | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | hcdStageCopyOut; hcdStageCopyWait; hcdStageHoldTakeLocked; hcdStageKick | stays |
| `hcdStageRetryCopies` | 1421 | 61 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdIoDeferred; hcdStageCopyOut; hcdStageCopyWait | stays |
| `HcdStageCancelLocked` | 1492 | 25 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `hcdStageDpc` | 1522 | 22 | a | InterlockedDecrement: none (atomic) | hcdStageHoldTake; hcdStagePass; hcdStageRetryCopies | stays |
| `hcdStageTimerDpc` | 1545 | 17 | a | InterlockedDecrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdStagePass; hcdStageRetryCopies | stays |
| `hcdStageHoldPassEnd` | 1566 | 10 | a | InterlockedDecrement: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdStagePass | stays |
| `hcdStageHoldDpc` | 1587 | 71 | a | InterlockedDecrement x2: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2); KeSetTimer: timer or tick (choice 5) | HcdIoDeferred; hcdStageCopyOut; hcdStageCopyWait; hcdStageFill; hcdStageHoldPassEnd; and 3 more | stays |
| `hcdStageSlabReserve` | 1666 | 32 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdDmaStreamAlloc (dma_alloc) | host shim |
| `hcdStageSmalls` | 1700 | 9 | b | - | - | moves (with its callers) |
| `HcdStagePipeOpen` | 1718 | 69 | c | - | HcdDmaStreamAlloc (dma_alloc); HcdStagePipeClose; hcdStageSlabReserve | moves (src/xhci) |
| `HcdStagePipeClose` | 1791 | 37 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdDmaStreamFree (dma_free) | host shim |
| `HcdStageStreamsOpen` | 1834 | 43 | c | - | HcdDmaStreamAlloc (dma_alloc) | moves (src/xhci) |
| `HcdStageStreamsClose` | 1880 | 9 | a | - | HcdDmaStreamFree (dma_free) | host shim |
| `HcdStageInitObjects` | 1896 | 20 | a | KeInitializeDpc x3: kick (the host DPC); KeInitializeSpinLock: host creates the lock; KeInitializeTimer x2: timer or tick (choice 5) | - | host shim |
| `HcdStageOpen` | 1926 | 130 | c | InterlockedExchange x4: none (atomic); IoIsWdmVersionAvailable: none (system identity) | HcdDmaStreamAlloc (dma_alloc); HcdPoolAlloc (mem_alloc); HcdPoolWindowMdl; hcdStageProbeOpen | moves (src/xhci) |
| `HcdStageCloseAdmission` | 2060 | 6 | a | InterlockedExchange: none (atomic) | hcdStageKick | stays |
| `HcdStageDrain` | 2073 | 18 | a | InterlockedDecrement: none (atomic); InterlockedExchange: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeCancelTimer: timer or tick (choice 5); KeDelayExecutionThread: sleep; KeReleaseSpinLock: a lock (see 3.2) | - | host shim |
| `HcdStageNotes` | 2094 | 40 | a | - | - | stays |
| `HcdStageClose` | 2142 | 33 | a | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | HcdDmaStreamFree (dma_free); HcdPoolFree (mem_free); HcdPoolWindowMdlFree; hcdStageProbeClose | stays |
| `HcdStageCopyHead` | 2179 | 25 | a | InterlockedExchange x2: none (atomic); IoBuildPartialMdl: client buffer (choice 6); MmGetMdlByteCount: client buffer (choice 6); MmGetMdlVirtualAddress: client buffer (choice 6); MmUnmapLockedPages: client buffer (choice 6) | hcdStageMap | stays |

### 4.19 `rdcu_hcd_io.c` (was `hcd_io.c`)

4262 lines, 97 functions (3408 lines inside them). The URB transfer path: a request onto one of the pipe's preallocated records, through staging, onto the ring, and back; the done list; the wide pump; isochronous admission and publish; cancellation; the device going.

- **Verdict:** Splits; the hardest. Moves (to `src/xhci` or the common transfer layer): the publish (`HcdIoMapped`, `hcdChunkPublished`), the wide pump (`hcdWide*`), the retire (`hcdIoRetire`), the pipe pause and idle tests, the marking of a pipe's records for cancel. Split inside: `HcdIoDeferred` (262 lines: completion, staging give-back, next chunk, `IoCompleteRequest`), `hcdFill` (167: MDL and transfer buffer), `hcdIsoPublish` (144) and the other isochronous functions (URB isochronous packets), `HcdIoAbortMark` (the cancel spin lock). Stays: IRP queues, cancel routines, the device going.
- **Would move:** 32 functions, 965 function lines (about 1210 with comments). Split inside: 7 functions, 769 lines, not counted as moving.
- **Depends on:** `HCD_XFER` holds `PIRP` and `PMDL`, `HCD_PIPE` holds IRP lists (`Waiting`, `Held`): both structures split. `HcdTscRead`/`HcdTscStamp` (x86 `rdtsc` by `_emit`) time each transfer for the statistics (G8). 0006 choice 1: the URB path builds the foundation's transfer object or a form the adapter converts.
- **State the moving functions name:** 16 fields of `HCD_CONTROLLER`, of which 1 have a kernel type or a Windows structure: `DoneList` (LIST_ENTRY).

| Function | Line | Lines | Class | Kernel calls: contract service | Windows-side callees, wrappers | Fate |
|---|---|---|---|---|---|---|
| `HcdIoPipeInitCount` | 45 | 24 | b | - | - | moves (src/xhci) |
| `HcdIoPipeInit` | 70 | 4 | b | - | - | moves (with its callers) |
| `HcdIoPipeInitEp0` | 78 | 12 | b | - | - | moves (with its callers) |
| `HcdTscRead` | 102 | 23 | a | - | - | stays |
| `hcdCpuId` | 128 | 32 | a | - | - | stays |
| `HcdTscStamp` | 163 | 19 | a | KeGetCurrentIrql: none (context query); KeLowerIrql: none (raise to deferred); KeRaiseIrql: none (raise to deferred) | - | stays |
| `hcdIsData` | 184 | 5 | a | - | - | stays |
| `hcdPlanChunk` | 200 | 37 | a | MmGetMdlVirtualAddress: client buffer (choice 6) | - | host shim |
| `hcdMulti` | 242 | 7 | a | - | - | stays |
| `hcdWideClaim` | 263 | 37 | c | MmGetMdlVirtualAddress: client buffer (choice 6) | - | moves (src/xhci) |
| `hcdWideRelease` | 305 | 12 | a | - | - | stays |
| `hcdRefillQueue` | 320 | 8 | a | - | - | stays |
| `hcdWideDoorbell` | 332 | 20 | c | - | - | moves (src/xhci) |
| `hcdWideBigOne` | 365 | 75 | c | - | HcdTscStamp | moves (src/xhci) |
| `hcdWidePump` | 450 | 109 | c | - | HcdTscStamp | moves (src/xhci) |
| `hcdWidePublishLocked` | 563 | 29 | c | - | - | moves (src/xhci) |
| `hcdWideMapped` | 600 | 27 | a | - | HcdIoDeferred | stays |
| `hcdWideRetired` | 636 | 48 | c | - | HcdThreadWake (wake_work); HcdTscStamp | moves (src/xhci) |
| `HcdIoRefillFlush` | 692 | 25 | b | - | - | moves (with its callers) |
| `HcdIoWideStop` | 726 | 28 | c | - | HcdStageCancelLocked | moves (src/xhci) |
| `hcdWideHeldEnd` | 758 | 10 | b | - | - | moves (with its callers) |
| `HcdIoTruncating` | 772 | 7 | b | - | - | moves (with its callers) |
| `hcdCancel` | 791 | 42 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); IoReleaseCancelSpinLock: Windows | HcdThreadWake (wake_work); HcdIoDeferred | stays |
| `hcdCancelOn` | 836 | 18 | a | IoSetCancelRoutine x2: Windows | HcdThreadWake (wake_work) | stays |
| `hcdCancelOff` | 858 | 9 | a | IoAcquireCancelSpinLock: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows | - | stays |
| `hcdTakeRecord` | 870 | 40 | a | - | HcdTscStamp | stays |
| `hcdWaitCancel` | 931 | 43 | a | InterlockedDecrement x3: none (atomic); InterlockedIncrement x2: none (atomic); IoGetCurrentIrpStackLocation: Windows; IoReleaseCancelSpinLock: Windows | HcdIoRefuseLater; hcdWaitingLaunch; hcdWaitingStart | stays |
| `hcdPark` | 977 | 17 | a | InterlockedIncrement: none (atomic); IoMarkIrpPending: Windows; IoSetCancelRoutine x2: Windows | - | stays |
| `hcdWaitingTake` | 997 | 15 | a | IoSetCancelRoutine: Windows | types: PIRP | stays |
| `hcdWaitingFlush` | 1014 | 12 | a | - | hcdWaitingTake; types: PIRP | stays |
| `hcdWaitingRefuse` | 1031 | 34 | a | InterlockedDecrement x2: none (atomic); IoGetCurrentIrpStackLocation: Windows | HcdIoPark; HcdIoRefuseLater; types: PIRP | stays |
| `hcdRecordRelease` | 1072 | 25 | a | - | HcdTscStamp; hcdWaitingTake; types: PIRP | stays |
| `hcdWaitingStart` | 1107 | 28 | a | - | hcdTakeRecord; hcdWaitingTake; types: PIRP | stays |
| `hcdWaitingLaunch` | 1139 | 11 | a | IoGetCurrentIrpStackLocation: Windows | hcdLaunch | stays |
| `hcdStart` | 1156 | 28 | a | - | HcdDmaMapQueue; HcdStageSubmit | stays |
| `hcdRefuse` | 1188 | 6 | a | InterlockedDecrement: none (atomic) | HcdIoRefuseLater | stays |
| `hcdPipeFromHandle` | 1201 | 27 | a | - | - | stays |
| `hcdIsoBlock` | 1241 | 5 | b | - | - | moves (src/xhci) |
| `hcdIsoAdmit` | 1261 | 49 | c | InterlockedIncrement x2: none (atomic) | types: PURB, _URB_ISOCH_TRANSFER | split inside |
| `hcdSgPa` | 1313 | 16 | a | - | - | stays |
| `hcdIsoFill` | 1339 | 57 | c | - | types: PURB, _URB_ISOCH_TRANSFER | split inside |
| `hcdIsoPublish` | 1414 | 144 | c | KeQuerySystemTime: clock_ms | HcdTscStamp; types: PURB, _URB_ISOCH_TRANSFER | split inside |
| `hcdIsoComplete` | 1570 | 42 | c | - | types: PURB, _URB_ISOCH_TRANSFER | split inside |
| `HcdIoIsoRefused` | 1616 | 25 | a | - | types: PURB, URB_FUNCTION_ISOCH_TRANSFER, _URB_ISOCH_TRANSFER | stays |
| `hcdFill` | 1652 | 167 | c | InterlockedIncrement x9: none (atomic); MmGetMdlByteCount: client buffer (choice 6); MmGetMdlVirtualAddress: client buffer (choice 6) | HcdPoolMdlBuild; HcdPoolMdlFree; hcdIsoAdmit; hcdPlanChunk; types: PURB | split inside |
| `hcdGo` | 1829 | 44 | a | - | HcdIoDeferred; hcdCancelOn; hcdStart | stays |
| `hcdLaunch` | 1882 | 46 | a | InterlockedDecrement x2: none (atomic); IoGetCurrentIrpStackLocation: Windows | HcdIoRefuseLater; hcdFill; hcdGo; hcdRecordRelease; types: PIRP | stays |
| `HcdIoSubmit` | 1938 | 116 | a | InterlockedDecrement x3: none (atomic); InterlockedIncrement x2: none (atomic); IoMarkIrpPending: Windows | HcdIoHoldUnreadable; HcdIoRefuseLater; hcdLaunch; hcdPark; hcdRefuse; and 3 more; types: PURB | stays |
| `hcdChunkPublished` | 2062 | 22 | c | - | HcdTscStamp | moves (src/xhci) |
| `HcdIoMapped` | 2102 | 153 | c | - | HcdIoDeferred; HcdStagePublishedLocked; HcdTscStamp; hcdIsoPublish; hcdWideMapped | moves (src/xhci) |
| `HcdIoPipeRelease` | 2266 | 83 | a | - | HcdIoDeferred; hcdStart | stays |
| `hcdStreamAt` | 2353 | 7 | a | - | - | stays |
| `HcdIoPipePause` | 2372 | 13 | a | - | - | stays |
| `HcdIoPipePauseLocked` | 2389 | 10 | b | - | - | moves (with its callers) |
| `hcdIoPipeIdleLocked` | 2401 | 17 | b | - | - | moves (with its callers) |
| `HcdIoDeviceIdleLocked` | 2419 | 14 | b | - | - | moves (with its callers) |
| `HcdIoPipeUnpauseLocked` | 2434 | 14 | b | - | - | moves (with its callers) |
| `HcdIoPipeResume` | 2449 | 21 | a | - | HcdIoPipeRelease | stays |
| `hcdCancelAllOne` | 2477 | 47 | c | - | HcdIoDeferred; hcdWaitingFlush; hcdWaitingRefuse | moves (with its callers) |
| `HcdIoPipeMarkAll` | 2540 | 33 | c | - | HcdIoDeferred; hcdWaitingFlush; hcdWaitingRefuse | moves (with its callers) |
| `HcdIoPipeCancelAll` | 2574 | 12 | b | - | - | moves (with its callers) |
| `hcdCancelPdoPipe` | 2602 | 34 | a | IoSetCancelRoutine: Windows | types: PIRP | stays |
| `HcdIoCancelPdo` | 2637 | 37 | c | - | HcdThreadWake (wake_work); HcdIoDeferred; hcdCancelPdoPipe; hcdWaitingRefuse | moves (with its callers) |
| `hcdWaitCancelledOne` | 2680 | 53 | a | KeDelayExecutionThread: sleep | HcdIoDeferred | stays |
| `HcdIoPipeWaitCancelled` | 2734 | 10 | a | - | hcdWaitCancelledOne | stays |
| `HcdIoPipeWaitCancelledFor` | 2751 | 16 | a | - | hcdWaitCancelledOne | stays |
| `hcdIoRetire` | 2775 | 39 | c | - | HcdTscStamp | moves (src/xhci) |
| `HcdIoRetired` | 2815 | 4 | b | - | - | moves (with its callers) |
| `HcdIoRemoved` | 2820 | 4 | b | - | - | moves (with its callers) |
| `hcdXferNotes` | 2853 | 50 | a | InterlockedIncrement x3: none (atomic) | types: PURB, URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER | stays |
| `HcdIoDeferred` | 2904 | 262 | c | InterlockedDecrement x2: none (atomic); InterlockedIncrement: none (atomic); IoCompleteRequest: Windows; IoGetCurrentIrpStackLocation: Windows | HcdDmaMapQueue; HcdDmaUnmap; HcdIoPark; HcdIoPipeRelease; HcdIoRefuseLater; and 9 more; types: PIRP, PURB | split inside |
| `hcdDrainOne` | 3179 | 62 | c | - | HcdBotXferRetired; HcdHubXferRetired; HcdIoDeferred; hcdWaitingFlush; hcdWaitingRefuse | moves (src/xhci) |
| `HcdIoDrainPipe` | 3242 | 10 | b | - | - | moves (with its callers) |
| `hcdWaitPipeOne` | 3257 | 29 | a | KeDelayExecutionThread: sleep | HcdIoDeferred | stays |
| `HcdIoWaitPipe` | 3287 | 10 | a | - | hcdWaitPipeOne | stays |
| `HcdIoDeviceDrain` | 3317 | 32 | a | - | HcdCfgFailDevice; HcdCfgFlushDevice; HcdDoorFlushDevice | stays |
| `hcdShutDrainDevice` | 3353 | 12 | b | - | - | moves (with its callers) |
| `HcdIoShutFlush` | 3379 | 19 | c | - | - | moves (with its callers) |
| `HcdIoDeviceGone` | 3399 | 26 | a | KeDelayExecutionThread: sleep | HcdIoDeferred; HcdIoDeviceDrain | stays |
| `hcdAbortedLocked` | 3489 | 23 | b | - | - | moves (src/common) |
| `HcdIoStamp` | 3521 | 13 | a | IoAcquireCancelSpinLock: Windows; IoReleaseCancelSpinLock: Windows | - | stays |
| `HcdIoPark` | 3535 | 92 | a | IoAcquireCancelSpinLock: Windows; IoMarkIrpPending: Windows; IoReleaseCancelSpinLock x3: Windows; IoSetCancelRoutine: Windows | hcdParkedComplete; types: PURB, URB_FUNCTION_ISOCH_TRANSFER | stays |
| `HcdIoHoldUnreadable` | 3641 | 14 | a | InterlockedDecrement: none (atomic); InterlockedIncrement: none (atomic); IoMarkIrpPending: Windows | HcdIoPark; HcdIoRefuseLater | stays |
| `HcdIoAbortMark` | 3676 | 48 | c | IoAcquireCancelSpinLock: Windows; IoReleaseCancelSpinLock: Windows | - | split inside |
| `HcdIoQemuHorizon` | 3729 | 11 | a | IoAcquireCancelSpinLock: Windows; IoReleaseCancelSpinLock: Windows | - | stays |
| `hcdParkedComplete` | 3742 | 10 | a | InterlockedDecrement: none (atomic); IoCompleteRequest: Windows; IoGetCurrentIrpStackLocation: Windows | types: PURB | stays |
| `hcdParkedCancel` | 3756 | 12 | a | IoReleaseCancelSpinLock: Windows | hcdParkedComplete | stays |
| `HcdIoParkedRelease` | 3772 | 42 | a | IoAcquireCancelSpinLock: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows | hcdParkedComplete; types: PIRP | stays |
| `HcdIoParkCloseAll` | 3830 | 43 | a | InterlockedExchange: none (atomic); IoAcquireCancelSpinLock: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows; KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | hcdParkedComplete; types: PIRP | stays |
| `HcdIoIsoRelease` | 3896 | 47 | a | IoAcquireCancelSpinLock: Windows; IoGetCurrentIrpStackLocation: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows | hcdParkedComplete; types: PIRP, PURB, URB_FUNCTION_ISOCH_TRANSFER | stays |
| `HcdIoGoneClaim` | 3969 | 61 | a | IoAcquireCancelSpinLock: Windows; IoGetCurrentIrpStackLocation: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows | types: PIRP, PURB, URB_FUNCTION_ISOCH_TRANSFER | stays |
| `HcdIoGoneFinish` | 4041 | 32 | a | InterlockedDecrement: none (atomic); IoCompleteRequest: Windows | hcdParkedComplete; types: PIRP | stays |
| `HcdIoRefuseLater` | 4107 | 25 | a | InterlockedIncrement x2: none (atomic); IoAcquireCancelSpinLock: Windows; IoMarkIrpPending: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows; KeSetTimer: timer or tick (choice 5) | types: PURB | stays |
| `hcdRefusedCancel` | 4137 | 19 | a | InterlockedDecrement: none (atomic); IoCompleteRequest: Windows; IoGetCurrentIrpStackLocation x2: Windows; IoReleaseCancelSpinLock: Windows | types: PURB | stays |
| `hcdRefusedDpc` | 4160 | 61 | a | InterlockedDecrement x2: none (atomic); IoAcquireCancelSpinLock: Windows; IoCompleteRequest: Windows; IoGetCurrentIrpStackLocation: Windows; IoReleaseCancelSpinLock: Windows; IoSetCancelRoutine: Windows | types: PIRP, PURB | stays |
| `HcdIoRefusedInit` | 4224 | 27 | a | IoIsWdmVersionAvailable: none (system identity); KeInitializeDpc: kick (the host DPC); KeInitializeTimer: timer or tick (choice 5) | - | host shim |
| `HcdIoRefusedDrain` | 4254 | 9 | a | KeDelayExecutionThread: sleep | - | host shim |

### 4.20 `rdcu_acpi.c` (was `xhci_acpi.c`)

753 lines, 18 functions. **Stays whole.** The firmware tables' pure half (`xhci_acpi.c` in xHCI98). DDK-free; Windows matter; record 0001 4.2 places it here.

(a), 18 functions, 657 lines: `xhaGet`, `xhaPut`, `xhaRound`, `xhaSumZero`, `XhaFadtDsdt`, `XhaMcfgWindows`, `XhaFindRsdp`, `XhaAnswer`, `xhaBounds`, `xhaRead`, `xhaRsdp`, `xhaLate`, `xhaHeader`, `xhaWhole`, `xhaRoot`, `xhaEntry`, `xhaPlan`, `XhaReadSet`.

### 4.21 `rdcu_dname.c` (was `xhci_dname.c`)

90 lines, 9 functions. **Stays whole.** Device names. DDK-free; Windows matter; record 0001 4.2.

(a), 9 functions, 73 lines: `XhciDnameForm`, `XhciDnameAlias`, `XhciDnameInit`, `XhciDnameClaim`, `XhciDnameClaimDown`, `XhciDnameRelease`, `XhciDnameHeld`, `XhciDnameProbeFree`, `XhciDnameDeleteReleases`.

### 4.22 `rdcu_hcd_acpi.c` (was `hcd_acpi.c`)

343 lines, 11 functions. **Stays whole.** The firmware tables request on 98 SE and ME: physical memory read through `MmMapIoSpace`. Windows-only.

(a), 11 functions, 285 lines: `HcdAcpiInit`, `HcdAcpiOpen`, `hcdAcpiFreeSet`, `hcdAcpiDetach`, `HcdAcpiForget`, `hcdAcpiPut`, `hcdAcpiRead`, `hcdAcpiAlloc`, `hcdAcpiFree`, `hcdAcpiNowMs`, `HcdAcpiRequest`.

### 4.23 `rdcu_hcd_door.c` (was `hcd_door.c`)

3586 lines, 86 functions. **Stays whole.** The user-mode door: CREATE, CLOSE, the controller's and hubs' IOCTLs, the snapshot reader's pass-through, the query and firmware-table requests. Windows. Its snapshot words (`hcdDoorHcd`, 213 lines, and the `hcdDoor*Word` helpers, about 430 lines of (b)) compose core state into the Tree's wire format through `XhciSnap*` (`xhci_snap.c`, placed in `src/common`): whether they go with it is Q4; 0006 has `log_read` but no snapshot read (G16).

(a), 67 functions, 1382 lines: `hcdPut16`, `hcdPut32`, `hcdGet32`, `hcdZero`, `hcdCopy`, `hcdFormatName`, `hcdAnswerName`, `hcdDriverKey`, `hcdWriteSymbolicName`, `hcdInterfaceOn`, `hcdInterfaceOff`, `hcdLink`, `HcdDoorInit`, `hcdNameClaim`, `hcdNameClaimDown`, `hcdNameRelease`, `hcdNameFree`, `hcdNameMake`, `hcdNameDelete`, `HcdDoorGateEnter`, `HcdDoorGateLeave`, `HcdDoorControllerStart`, `HcdDoorControllerStop`, `HcdDoorControllerRemove`, `HcdDoorRootHubStart`, `HcdDoorRootHubStop`, `HcdDoorRootHubRemove`, `HcdDoorHubStart`, `HcdDoorHubStop`, `HcdDoorDeviceStart`, `HcdDoorDeviceStop`, `HcdDoorHubRemove`, `HcdDoorCreateClose`, `hcdSnapshotBuildFlags`, `hcdDoorTraceWord`, `hcdDoorRegionWords`, `hcdDoorIdPlaceWord`, `hcdDoorIsoPipes`, `hcdDoorTeleWord`, `hcdDoorXportCount`, `hcdDoorXportWord`, `hcdDoorFallbackSlots`, `hcdDoorCounterWord`, `hcdDoorQryWord`, `hcdDoorPci`, `hcdDoorUserRequest`, `HcdDoorControllerIoctl`, `hcdDoorHubConnection`, `hcdDoorConnection`, `hcdDoorPortValid`, `hcdDoorNodeInfo`, `hcdDoorDeviceRef`, `hcdDoorFinish`, `hcdDoorCancel`, `hcdDoorPend`, `hcdDoorTake`, `hcdDoorRefuseOf`, `hcdDoorRefuse`, `HcdDoorCleanup`, `HcdDoorFlushDevice`, `HcdDoorQueueOpen`, `HcdDoorQueueClose`, `HcdDoorService`, `hcdDoorConnDriverKey`, `hcdDoorConnName`, `HcdDoorRootHubIoctl`, `HcdDoorHubIoctl`.

(b) by the scan, 9 functions, 426 lines (no kernel call, but see the verdict): `hcdDoorPorts`, `hcdDoorContextsWord`, `hcdDoorSlots`, `hcdDoorHcdPortWord`, `hcdDoorIsoWord`, `hcdDoorSuspWord`, `hcdDoorControllerInfo`, `hcdDoorDeviceLocked`, `hcdDoorLocation`.

(c), 10 functions, 939 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `hcdDoorHcd` | 1581 | 213 | KeQuerySystemTime: clock_ms | snap, tol | - |
| `hcdDoorSnapshot` | 1848 | 182 | - | pci | HcdPowerGateLeave; HcdPowerGateTry; hcdDoorHcd |
| `hcdDoorQuery` | 2093 | 83 | - | caps, tol | HcdDoorGateEnter; HcdDoorGateLeave |
| `hcdDoorHolds` | 2187 | 47 | - | - | HcdDoorGateEnter; HcdDoorGateLeave |
| `hcdDoorRecovery` | 2250 | 100 | - | tol | HcdDoorGateEnter; HcdDoorGateLeave; HcdRetryStatusLocked |
| `hcdDoorConnInfo` | 2772 | 46 | - | hub | hcdDoorConnection |
| `hcdDoorConnInfoV2` | 2826 | 34 | - | caps, hub | hcdDoorConnection |
| `hcdDoorServeOne` | 3164 | 68 | IoGetCurrentIrpStackLocation: Windows | hub, pipe | HcdThreadControlDoor; hcdDoorFinish |
| `hcdDoorDescriptor` | 3289 | 51 | - | desc, hub | hcdDoorConnection; hcdDoorPend |
| `hcdDoorNodeIoctl` | 3413 | 115 | IoGetCurrentIrpStackLocation: Windows; IoIsWdmVersionAvailable: none (system identity) | hub | HcdCompleteIrp; hcdDoorConnDriverKey; hcdDoorConnInfo; hcdDoorConnInfoV2; and 3 more |

### 4.24 `rdcu_hcd_entry.c` (was `hcd_entry.c`)

363 lines, 10 functions. **Stays whole.** DriverEntry, AddDevice, the dispatch table, `HcdCompleteIrp`, `HcdIoEnter`/`Leave`, `HcdPassDown`. Windows-only.

(a), 10 functions, 302 lines: `HcdIoEnter`, `HcdIoLeave`, `HcdCompleteIrp`, `HcdPassDown`, `DriverEntry`, `hcdUnload`, `hcdAddDevice`, `hcdDispatchPnp`, `hcdDispatchPower`, `hcdDispatchOther`.

### 4.25 `rdcu_hcd_hubfdo.c` (was `hcd_hubfdo.c`)

622 lines, 19 functions. **Stays whole.** An external hub's FDO. Windows-only.

(a), 19 functions, 491 lines: `hcdHubIoEnter`, `hcdHubIoLeave`, `hcdHubControllerEnter`, `hcdHubControllerLeave`, `hcdHubPassDown`, `hcdHubSignal`, `HcdHubAddDevice`, `hcdHubStarted`, `hcdHubSettle`, `HcdHubFdoPnp`, `hcdHubSystemComplete`, `hcdHubPowerWork`, `hcdHubSystemDeviceDone`, `hcdHubSystemDone`, `hcdHubD0Done`, `HcdHubFdoPower`, `HcdHubFdoCleanup`, `HcdHubFdoSystemControl`, `HcdHubFdoDeviceControl`.

### 4.26 `rdcu_hcd_inj.c` (was `hcd_inj.c`)

4019 lines, 103 functions. **Stays whole.** Fault injection, the qemu flavour only. A test aid, which 0006 leaves out. Its hooks are called from code that moves: enum 10 sites, cfg 15, retry 6, ctl 18, hub 1, susp 1, stage 1 (Q3).

(a), 44 functions, 773 lines: `HcdInjStartHeld`, `HcdInjStartRelease`, `HcdInjEventTake`, `HcdInjEventDone`, `HcdInjWithholds`, `hcdInjQueueDrain`, `hcdInjIrqArm`, `hcdInjRetryArm`, `HcdInjRetryFailNow`, `HcdInjRetryRunEnd`, `HcdInjRetryOnes`, `HcdInjRetryPortsc`, `HcdInjRecoverEarlyTake`, `HcdInjDecodeAnswer`, `HcdInjResetWritten`, `HcdInjClearHalt`, `HcdInjSetInterface`, `HcdInjEnumDesc`, `HcdInjRecycleConfigure`, `hcdInjQueueTake`, `hcdInjQueueRelease`, `HcdInjSelectConfigure`, `HcdInjRestartRace`, `HcdInjRepairRace`, `hcdInjPortEvent`, `hcdInjSend`, `hcdInjOwnCommand`, `hcdInjDeliver`, `hcdInjBulkPipe`, `hcdInjBulkRing`, `hcdInjBulkAbandon`, `hcdInjInTd`, `hcdInjTdOf`, `hcdInjArmBulk`, `HcdInjStreamStart`, `HcdInjPswStep`, `hcdInjReaderNow`, `hcdInjReaderExit`, `hcdInjReader`, `HcdInjReaderStart`, `HcdInjReaderStop`, `hcdInjHangPlace`, `HcdInjHangSubmitted`, `hcdInjQsEndNoteLocked`.

(b) by the scan, 10 functions, 263 lines (no kernel call, but see the verdict): `hcdInjRunning`, `hcdInjPickPort`, `hcdInjRing`, `hcdInjCtxDequeue`, `hcdInjRetrySurvives`, `hcdInjPick`, `hcdInjBulkKick`, `hcdInjBulkLoseEvent`, `hcdInjBulkHead`, `hcdInjStreamApply`.

(c), 49 functions, 2197 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `HcdInjIsrDrop` | 163 | 15 | InterlockedIncrement x2: none (atomic) | inj | - |
| `HcdInjContainNoProof` | 210 | 15 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjPortscRead` | 228 | 15 | KeAcquireSpinLock: a lock (see 3.2); KeGetCurrentIrql: none (context query); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjPortscWrite` | 245 | 15 | KeAcquireSpinLock: a lock (see 3.2); KeGetCurrentIrql: none (context query); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjUsbsts` | 264 | 10 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjHealthUsbsts` | 279 | 12 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjEventSwallow` | 304 | 58 | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | inj | hcdInjQueueDrain |
| `HcdInjDoorbell` | 423 | 15 | KeAcquireSpinLock: a lock (see 3.2); KeGetCurrentIrql: none (context query); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjEpState` | 441 | 24 | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2) | inj | - |
| `HcdInjEp0Doorbell` | 503 | 48 | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | inj, pci, ring | HcdTolNow (clock_ms); hcdInjQueueDrain |
| `HcdInjPciCommand` | 553 | 10 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjClear` | 583 | 41 | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | inj | hcdInjIrqArm |
| `HcdInjRetryHeld` | 737 | 31 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | tol | HcdTolNow (clock_ms) |
| `HcdInjSweepBreak` | 802 | 22 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | - |
| `HcdInjCmdRingReset` | 844 | 12 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjResetAnswer` | 890 | 26 | KeAcquireSpinLock: a lock (see 3.2); KeQuerySystemTime: clock_ms; KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjRendezvous` | 1086 | 57 | InterlockedExchange x2: none (atomic); KeDelayExecutionThread: sleep; KeSetEvent: event_set | inj | hcdInjQueueRelease |
| `HcdInjStaleArm` | 1175 | 21 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | ring | - |
| `hcdInjRaceRing` | 1203 | 52 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | pci, stream | - |
| `HcdInjStart` | 1280 | 62 | InterlockedExchange: none (atomic); KeAcquireSpinLock: a lock (see 3.2); KeInitializeEvent x2: event_init; KeReleaseSpinLock: a lock (see 3.2) | inj | HcdTolNow (clock_ms); HcdCtlQemuReadDword; hcdInjClear; hcdInjQsStart |
| `hcdInjHardware` | 1395 | 60 | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | inj, pci, port | HcdPowerGateEnter; HcdPowerGateLeave; hcdInjPortEvent |
| `hcdInjAbandon` | 1535 | 14 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjStop` | 1570 | 88 | KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2) | inj, ring | hcdInjAbandon; hcdInjOwnCommand |
| `hcdInjHeldRing` | 1663 | 11 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjHeldSecond` | 1680 | 44 | KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2) | inj | hcdInjAbandon; hcdInjDeliver; hcdInjStop |
| `HcdInjCommand` | 1773 | 142 | KeAcquireSpinLock x4: a lock (see 3.2); KeReleaseSpinLock x4: a lock (see 3.2) | init, inj, mem | hcdInjHeldRing; hcdInjHeldSecond; hcdInjSend |
| `hcdInjPipeFire` | 1965 | 90 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj, ring | HcdTolNow (clock_ms); hcdInjAbandon; hcdInjDeliver; hcdInjStop |
| `HcdInjService` | 2069 | 134 | KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2) | inj, tol | HcdTolNow (clock_ms); hcdInjBulkFire; hcdInjBulkRelease; hcdInjPipeFire |
| `hcdInjBulkRelease` | 2278 | 9 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjBulkGiveUp` | 2307 | 11 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjBulkSetDequeue` | 2546 | 35 | - | ring, stream | hcdInjOwnCommand |
| `hcdInjBulkStop` | 2592 | 107 | KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2) | inj, ring | HcdCfgQemuStreamResync; hcdInjBulkAbandon; hcdInjBulkGiveUp; hcdInjBulkSetDequeue; and 1 more |
| `hcdInjBulkFire` | 2706 | 102 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | hcdInjBulkAbandon; hcdInjBulkRelease; hcdInjBulkSetDequeue; hcdInjBulkStop; and 1 more |
| `hcdInjArmEndpoint` | 2812 | 23 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjDisarmEndpoint` | 2840 | 23 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjFire` | 2950 | 222 | KeAcquireSpinLock x8: a lock (see 3.2); KeReleaseSpinLock x8: a lock (see 3.2) | inj | hcdInjArmBulk; hcdInjArmEndpoint; hcdInjClear; hcdInjDeliver; and 5 more |
| `hcdInjTakeValue` | 3176 | 14 | - | inj | hcdInjFire |
| `HcdInjPoll` | 3200 | 69 | InterlockedExchange: none (atomic); KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | inj | HcdTolNow (clock_ms); HcdDrainPending; HcdPowerGateEnter; HcdPowerGateLeave; and 3 more |
| `HcdInjHangCommand` | 3467 | 35 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjCmdDoorbell` | 3524 | 89 | KeAcquireSpinLock: a lock (see 3.2); KeClearEvent: event_reset; KeReleaseSpinLock: a lock (see 3.2); KeSetEvent: event_set | inj | HcdTolNow (clock_ms) |
| `HcdInjCmdAbortWritten` | 3616 | 59 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | inj, pci, ring | hcdInjQueueDrain |
| `HcdInjHangLate` | 3677 | 18 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjWaitLook` | 3708 | 27 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | HcdTolNow (clock_ms); HcdTolCycleMark |
| `HcdInjHangPortGone` | 3737 | 18 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `hcdInjQsStart` | 3775 | 13 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2); KeSetEvent: event_set | inj | - |
| `hcdInjQsArm` | 3791 | 34 | KeAcquireSpinLock: a lock (see 3.2); KeClearEvent: event_reset; KeReleaseSpinLock: a lock (see 3.2) | inj | - |
| `HcdInjExercise` | 3852 | 93 | KeAcquireSpinLock x3: a lock (see 3.2); KeReleaseSpinLock x3: a lock (see 3.2); KeSetEvent x4: event_set | inj | HcdTolNow (clock_ms) |
| `HcdInjRealEnter` | 3959 | 41 | KeAcquireSpinLock: a lock (see 3.2); KeQuerySystemTime x2: clock_ms; KeReleaseSpinLock: a lock (see 3.2); KeSetEvent: event_set | inj | HcdThreadWake (wake_work); HcdWaitEvent (event_wait) |
| `HcdInjRealLeave` | 4003 | 11 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | inj | - |

### 4.27 `rdcu_hcd_msi86.c` (was `hcd_msi86.c`)

1214 lines, 31 functions. **Stays whole.** Message-signalled interrupts on Vista and later, the x86 helper's binding, IRP_MN_FILTER_RESOURCE_REQUIREMENTS. Windows; record 0001 places `xhci_msi.c` here long term.

(a), 22 functions, 407 lines: `hcdMsiNt6`, `hcdMsiNt`, `hcdMsiTraceList`, `HcdMsiTraceLife`, `HcdMsiTraceStart`, `HcdMsiCountersStart`, `hcdMsiReadSwitches`, `HcdMsiStartValues`, `hcdHlprDone`, `hcdHlprMsiServed`, `HcdHlprTimerRoutine`, `HcdMsiStartLook`, `HcdMsiRemove`, `HcdMsiFindRoutineLook`, `HcdMsgNtInit`, `HcdMsgNtFindRoutine`, `HcdMsiResolve`, `HcdMsiRoutines`, `HcdMsiSystem`, `HcdMsiNoLineOffered`, `hcdMsiSnap`, `hcdMsiStripNone`.

(b) by the scan, 1 functions, 4 lines (no kernel call, but see the verdict): `hcdMsiVersion`.

(c), 8 functions, 535 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `hcdMsiTrace` | 133 | 17 | InterlockedIncrement x2: none (atomic) | msi | - |
| `HcdMsiAddDevice` | 304 | 20 | - | msi | HcdReadValueDword; hcdMsiNt; hcdMsiReadSwitches |
| `hcdHlprLook` | 354 | 111 | IoAllocateIrp: Windows; IoCallDriver: Windows; IoFreeIrp: Windows; IoGetDeviceObjectPointer: Windows; IoGetNextIrpStackLocation: Windows; KeInitializeEvent: event_init; and 2 more | hlpr, msi | HcdWaitEvent (event_wait); HcdMsiTraceLife; hcdMsiNt6 |
| `hcdHlprEvent` | 466 | 6 | - | msi | hcdHlprLook |
| `hcdMsiReplace` | 789 | 31 | - | msi | HcdPoolAllocRequirements (mem_alloc); HcdPoolFreeForeign (mem_free) |
| `hcdMsiStripNt5` | 849 | 36 | - | msi | hcdMsiReplace; hcdMsiStripNone |
| `hcdMsiFilterNt5` | 900 | 127 | - | msi, poll | HcdCompleteIrp; HcdForwardAndWait; HcdMsiTraceLife; hcdMsiReplace; and 2 more |
| `HcdMsiFilter` | 1028 | 187 | - | msi, poll | HcdCompleteIrp; HcdForwardAndWait; HcdMsiTraceLife; HcdPassDown; and 6 more |

### 4.28 `rdcu_hcd_pdo.c` (was `hcd_pdo.c`)

3994 lines, 86 functions. **Stays whole.** The device PDOs: ids, instance ids from the serial number, BusRelations, the dormant and serial-hold lists. Windows presentation; its pure functions (`hcdXportDecide`, `hcdSerialTakenLocked`, `hcdDormant*`) decide Windows matters (which PDO, which id). The moving enumeration calls into it (G15).

(a), 64 functions, 1934 lines: `hcdPut`, `hcdPutHex`, `hcdPutDecimal`, `hcdHandOff`, `hcdClassTriple`, `hcdPortNotify`, `hcdDeletePdo`, `hcdXportKeep`, `hcdXportCount`, `hcdSilentDecide`, `hcdHubFindLocked`, `hcdAncestorGoneLocked`, `hcdInvalidateFor`, `hcdBytesEqual`, `hcdDormantSame`, `hcdDormantKeep`, `HcdDevicePdoDormantAll`, `hcdSameVidPid`, `HcdSerialInit`, `HcdSerialControllerAdd`, `HcdSerialControllerRemove`, `HcdSerialHold`, `HcdSerialUnhold`, `HcdSerialUnique`, `hcdIdRemember`, `hcdSerialDuplicateCount`, `hcdDormantChooseLocked`, `hcdDormantRevive`, `hcdGroupParentLocked`, `hcdDormantRemoved`, `hcdDormantWait`, `hcdGoneSweep`, `hcdUnlinkLocked`, `HcdDevicePdoGone`, `HcdDevicePdoExists`, `hcdWaitBusy`, `hcdDeleteChain`, `HcdPdoRetireInit`, `HcdPdoRetire`, `HcdPdoReapRetired`, `HcdRelationsGiveBack`, `hcdCarriedLocked`, `HcdDevicePdoRelations`, `HcdDevicePdoRepresent`, `HcdDevicePdoRepresentAsk`, `HcdDevicePdoReleaseAll`, `hcdPdoRefusalsWait`, `hcdPdoQuiesce`, `hcdPdoFunctionRelease`, `hcdPdoStarted`, `hcdCarryEnd`, `hcdCarryAsk`, `hcdPdoStartIrp`, `hcdPdoOrphanRemoved`, `hcdPdoRemoved`, `hcdDeviceCapabilities`, `hcdQueryInterfaceTrace`, `hcdQueryInterfaceNote`, `hcdPdoNotesReset`, `hcdPdoPnpNote`, `HcdPdoBusInformation`, `HcdDevicePdoPnp`, `HcdDevicePdoPower`, `hcdDevicePdoPowerBusy`.

(b) by the scan, 8 functions, 283 lines (no kernel call, but see the verdict): `hcdXportDecide`, `hcdPresentedParent`, `hcdDormantRetireLocked`, `hcdSerialTakenLocked`, `hcdSerialTwinLocked`, `hcdDormantRetireSerialLocked`, `hcdDormantFindLocked`, `hcdCarrySelfLocked`.

(c), 14 functions, 922 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `hcdFunctionQueryId` | 172 | 38 | - | func | HcdCompleteIrp; hcdHandOff |
| `hcdXportQueryId` | 216 | 30 | - | xport | HcdCompleteIrp; hcdHandOff |
| `hcdHubQueryId` | 251 | 35 | - | hub | HcdCompleteIrp; hcdHandOff |
| `hcdCompositeQueryId` | 292 | 35 | - | func | HcdCompleteIrp; hcdHandOff |
| `hcdInstanceQueryId` | 332 | 25 | - | func | HcdCompleteIrp; hcdHandOff |
| `hcdDeviceQueryId` | 358 | 102 | - | func | HcdCompleteIrp; hcdCompositeQueryId; hcdFunctionQueryId; hcdHandOff; and 3 more |
| `hcdXportRefusal` | 780 | 48 | - | xport | HcdHoldRequestUsb2 |
| `hcdPdoNew` | 880 | 124 | InterlockedIncrement x2: none (atomic); IoCreateDevice: Windows; IoDeleteDevice: Windows; RtlInitUnicodeString: Windows | func, hub | HcdPoolAlloc (mem_alloc); HcdIoRefusedInit |
| `hcdSerialTakenElsewhere` | 1432 | 27 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | func | - |
| `hcdXportFlags` | 1866 | 25 | - | pci, quirk, stream | HcdCtlBulkOnlyOwnId; HcdCtlForceBulkOnly |
| `HcdDevicePdoCreate` | 1904 | 214 | IoIsWdmVersionAvailable: none (system identity); KeAcquireSpinLock x4: a lock (see 3.2); KeReleaseSpinLock x6: a lock (see 3.2) | func | HcdCfgParentConfigure; HcdDeviceReadSerial; HcdDeviceReadText; HcdDeviceSerialDefer; and 7 more |
| `HcdDevicePdoLetGo` | 2710 | 25 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | enum | - |
| `HcdDevicePdoRepresentFunctions` | 2872 | 165 | KeAcquireSpinLock x2: a lock (see 3.2); KeReleaseSpinLock x2: a lock (see 3.2) | func | HcdSuspUnlinkFinish; HcdSuspUnlinkLocked; hcdDeletePdo; hcdInvalidateFor; and 2 more |
| `hcdPdoGhostStart` | 3293 | 29 | InterlockedIncrement: none (atomic); IoIsWdmVersionAvailable: none (system identity); KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | func | - |

### 4.29 `rdcu_hcd_pnp.c` (was `hcd_pnp.c`)

356 lines, 5 functions. **Stays whole.** PnP for the controller FDO. Windows-only; the start and stop it calls are `rdcu_hcd_ctl.c`'s.

(a), 5 functions, 328 lines: `hcdSignalOnComplete`, `HcdForwardAndWait`, `hcdStart`, `hcdRemove`, `HcdControllerPnp`.

### 4.30 `rdcu_hcd_pool.c` (was `hcd_pool.c`)

230 lines, 16 functions. **Stays whole.** The only pool and MDL calls: the host's `mem_alloc`/`mem_free`.

(a), 16 functions, 122 lines: `HcdPoolInit`, `HcdPoolAlloc`, `HcdPoolFree`, `HcdPoolOutstandingCount`, `HcdPoolAllocHandedOff`, `HcdPoolAllocRequirements`, `HcdPoolAllocClient`, `HcdPoolFreeClient`, `HcdPoolAllocAcpi`, `HcdPoolFreeAcpi`, `HcdPoolClientCount`, `HcdPoolFreeForeign`, `HcdPoolMdlBuild`, `HcdPoolMdlFree`, `HcdPoolWindowMdl`, `HcdPoolWindowMdlFree`.

### 4.31 `rdcu_hcd_rh.c` (was `hcd_rh.c`)

811 lines, 24 functions. **Stays whole.** The root hub's PDO and FDO. Windows-only (`hcdRhOrphan` takes the root-hub PDO's own lock and names `ext->` of that PDO's extension, not the core's).

(a), 23 functions, 678 lines: `hcdWcsLen`, `hcdCopyId`, `hcdRootHubName`, `HcdRootHubCreatePdo`, `HcdRootHubDeletePdo`, `HcdControllerBusRelations`, `hcdRootHubQueryId`, `hcdRootHubCapabilities`, `HcdRootHubPdoPnp`, `HcdRootHubPdoPower`, `hcdRhIoEnter`, `hcdRhIoLeave`, `hcdRhControllerEnter`, `hcdRhControllerLeave`, `hcdRhPassDown`, `hcdRhSignal`, `hcdRhSettle`, `HcdRootHubAddDevice`, `HcdRootHubFdoPnp`, `HcdRootHubFdoPower`, `HcdRootHubFdoCleanup`, `HcdRootHubFdoSystemControl`, `HcdRootHubFdoDeviceControl`.

(c), 1 functions, 11 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `hcdRhOrphan` | 102 | 11 | KeAcquireSpinLock: a lock (see 3.2); KeReleaseSpinLock: a lock (see 3.2) | - | - |

### 4.32 `rdcu_hcd_tmr.c` (was `hcd_tmr.c`)

470 lines, 12 functions. **Stays whole.** The finer timer's thread and its resolution request: the host's tick for polled delivery. Its decisions are `xhci_poll.c`'s (`XhciPollTmr*`). It shows that the core asks for a tick period that changes at run time (G9).

(a), 9 functions, 157 lines: `HcdTmrSignalLocked`, `HcdTmrActiveLocked`, `HcdTmrBoundaryLocked`, `HcdTmrGrantLocked`, `HcdTmrBar`, `hcdTmrHlprCountersLocked`, `HcdTmrCreate`, `HcdTmrStopEarly`, `HcdTmrJoin`.

(c), 3 functions, 189 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `HcdTmrInitObjects` | 46 | 12 | KeInitializeEvent: event_init | poll | - |
| `HcdTmrStartReset` | 66 | 33 | KeAcquireSpinLock: a lock (see 3.2); KeInitializeEvent: event_init; KeReleaseSpinLock: a lock (see 3.2) | poll | - |
| `hcdTmrThread` | 185 | 144 | KeAcquireSpinLock: a lock (see 3.2); KeDelayExecutionThread: sleep; KeQuerySystemTime: clock_ms; KeReleaseSpinLock: a lock (see 3.2); KeWaitForSingleObject: event_wait; PsTerminateSystemThread: Windows | poll | HcdHlprTimerRoutine |

### 4.33 `rdcu_hcd_urb.c` (was `hcd_urb.c`)

4009 lines, 94 functions. **Stays whole.** URB dispatch onto the bus's paths, the bus interfaces, the client's control requests. Windows (URB). It holds USB-generic translation (section 6) that a later UHCI, OHCI or EHCI WDM driver of this repository would share: a shared Windows-side layer, not core code (Q8).

(a), 84 functions, 2097 lines: `hcdBusBandwidth`, `hcdCount`, `hcdUrbComplete`, `hcdQemuUrbLine`, `hcdQemuUrbOf`, `HcdQemuUrbIn`, `HcdQemuUrbOut`, `HcdQemuUrbEvent`, `HcdUrbOut`, `hcdGoneLater`, `hcdDeviceRef`, `hcdIsFeature`, `hcdIsControl`, `hcdIsochRequest`, `HcdUrbIoRequest`, `hcdTransferParsed`, `hcdTransferUrb`, `hcdFunctionConfig`, `hcdGhostUrb`, `hcdQemuAbortGap`, `hcdHeldEndpoint`, `hcdUnreadable`, `hcdUrbMinLength`, `hcdPortStatus`, `hcdBusInfo`, `hcdHubCount`, `hcdCyclePort`, `hcdResetPortIoctl`, `hcdDeviceHandle`, `hcdIdleCancel`, `hcdIdleSubmit`, `HcdUrbIdleDrain`, `hcdTopologyAddress`, `hcdRecordFailure`, `HcdUrbInit`, `hcdBusifClaim`, `HcdUrbBusifRelease`, `hcdBusifEnter`, `hcdBusifLeave`, `hcdBusifReference`, `hcdBusifDereference`, `hcdBusifVersion`, `hcdBusifIsoOut`, `hcdBusifHighSpeed`, `hcdBusifLogEntry`, `hcdBusifBusTimeEx`, `HcdUrbIsUsbdiQuery`, `HcdUrbQueryInterface`, `hcdUsbdxInit`, `HcdUrbUsbdxForeignFrees`, `HcdUrbIsUsbdxQuery`, `hcdUsbdxRaw`, `hcdUsbdxList`, `hcdUsbdxNoReference`, `hcdUsbdxUnregister`, `hcdUsbdxUrbAllocate`, `hcdUsbdxIsochAllocate`, `hcdUsbdxListRead`, `hcdUsbdxSelectConfig`, `hcdUsbdxSelectInterface`, `hcdUsbdxUrbFree`, `hcdUsbdxV1Note`, `HcdUrbQueryUsbdx`, `hcdUsbdxCapNote`, `hcdCapabilityIoctl`, `hcdStaticStreamsUrb`, `hcdStreamsIoctl`, `hcdTelemetryIoctl`, `hcdPolicyIoctl`, `hcdIoctlSlot`, `hcdIoctlRefusedNote`, `HcdDevicePdoInternalIoctl`, `HcdCompRecordRelease`, `hcdCompSwap`, `hcdCompEnter`, `hcdCompLeave`, `HcdCompositeForget`, `HcdCompRecordRef`, `hcdCompDescriptor`, `HcdCompositePdoInternalIoctl`, `hcdCompDone`, `hcdCompSend`, `hcdCompGetDescriptor`, `HcdCompositeSelectDown`.

(c), 10 functions, 761 lines:

| Function | Line | Lines | Kernel calls: contract service | Core files called | Windows-side callees |
|---|---|---|---|---|---|
| `hcdControlRequest` | 509 | 87 | - | pipe | - |
| `hcdCopyAnswer` | 757 | 42 | MmGetMdlByteCount: client buffer (choice 6) | func | HcdCompleteIrp; HcdIoRefuseLater; hcdCount |
| `hcdGhostSelect` | 813 | 87 | InterlockedIncrement: none (atomic) | pipe | HcdCompleteIrp; HcdIoRefuseLater |
| `hcdFunctionControl` | 969 | 26 | - | func | HcdIoRefuseLater; hcdCount; hcdFunctionConfig; hcdTransferParsed |
| `hcdSubmitUrb` | 1199 | 191 | InterlockedIncrement x2: none (atomic) | init, pipe | HcdCfgQueue; HcdCompleteIrp; HcdIoAbortMark; HcdIoIsoRelease; and 11 more |
| `hcdBusifBusTime` | 1853 | 21 | KeGetCurrentIrql: none (context query) | init | hcdBusifEnter; hcdBusifLeave |
| `hcdBusifBusInformation` | 1885 | 27 | - | pipe | hcdBusifEnter; hcdBusifLeave |
| `hcdBusifControllerType` | 1957 | 37 | - | - | hcdBusifEnter; hcdBusifLeave |
| `hcdResumeStateIoctl` | 2861 | 73 | InterlockedDecrement x2: none (atomic) | enum | HcdThreadWake (wake_work); HcdCompleteIrp; hcdDeviceRef |
| `hcdCompSelect` | 3557 | 170 | - | pipe | HcdPoolAlloc (mem_alloc); HcdCompleteIrp; hcdCompSwap; hcdCount; and 1 more |

### 4.34 `rdcu_qry.c` (was `xhci_qry.c`)

281 lines, 5 functions. **Stays whole.** The query request's answer. DDK-free; Windows matter; record 0001 4.2.

(a), 5 functions, 262 lines: `xhqPut`, `xhqGet`, `XhciQryAnswer`, `XhciHoldsAnswer`, `XhciRecoveryAnswer`.

### 4.35 `rdcu_silent.c` (was `xhci_silent.c`)

179 lines, 8 functions. **Stays whole.** The 98 SE and ME silent install. DDK-free; Windows matter; record 0001 4.2.

(a), 8 functions, 154 lines: `XhciSilentGate`, `XhciSilentReset`, `XhciSilentAdd`, `XhciSilentEnd`, `xhciSilentEntry`, `XhciSilentWalk`, `XhciSilentMatch`, `XhciSilentPdo`.

### 4.36 `rdcu_usbdx.c` (was `xhci_usbdx.c`)

474 lines, 30 functions. **Stays whole.** Windows 8's client contract (`GUID_USBD_INTERFACE_V1`). DDK-free; Windows matter; record 0001 4.2.

(a), 30 functions, 389 lines: `XhciUsbdxV1Bytes`, `XhciUsbdxV1Check`, `XhciUsbdxCapBlockBytes`, `XhciUsbdxCapBlockCheck`, `XhciUsbdxCapabilityId`, `XhciUsbdxCapability`, `XhciUsbdxMaxStreams`, `XhciUsbdxIsochBytes`, `XhciUsbdxInterfaceBytes`, `XhciUsbdxSelectLayout`, `xhciUsbdxPut16`, `xhciUsbdxPut32`, `xhciUsbdxShape`, `XhciUsbdxSelectBytes`, `XhciUsbdxSelectFill`, `XhciUsbdxOpenCheck`, `XhciUsbdxCloseCheck`, `XhciUsbdxGrantCheck`, `XhciUsbdxStreamsUsbd`, `XhciUsbdxIoctlAlias`, `XhciUsbdxShortOk`, `xhciUsbdxSat`, `XhciUsbdxNoteSeen`, `XhciUsbdxNoteWanted`, `XhciUsbdxNoteQiVs`, `XhciUsbdxNoteV1`, `XhciUsbdxNoteCap`, `XhciUsbdxNoteStreams`, `XhciUsbdxNoteXfer`, `XhciUsbdxNoteLengths`.

## 5. Headers

No header in `src/wdm` or `src/include` holds an inline function (a search for `__inline`, `FORCEINLINE` and `static` definitions in headers found none). The function-like macros of `rdcu_hcd.h` (was `hcd.h`) are accessors and packers (`HcdIoXferOf`, `HCD_PIPE_BYTES`, `HcdPdoIsParent`, `HcdPdoOwnsPipe`, `HcdHubPort`, `HCD_DEV_FROZEN`, `HCD_XFER_CANCEL_STATUS`, `HcdControllerFromExt`, `HCD_SET_COMPLETION_ALWAYS`, `HCD_URB_OUT`, `HCD_PSW_MOMENT`, two qemu staging decoders).

`rdcu_hcd.h` (4,343 lines) holds controller-specific definitions beside the WDM objects. Its structures, with the kernel types each holds (fields read with comments removed):

| Structure | Lines | Kernel or Windows types in it | Where it would go |
|---|---|---|---|
| `HCD_CONTROLLER` | 1696-3038 | KSPIN_LOCK, KEVENT, KTIMER, KDPC, PKINTERRUPT, PDMA_ADAPTER, PDEVICE_OBJECT, PIRP, PMDL, LIST_ENTRY, UNICODE_STRING, HANDLE, WORK_QUEUE_ITEM, DEVICE_POWER_STATE, the embedded `XHCI_EXTENSION Hc` | Splits. 663 fields parsed; the moving functions name 307 of them (section 8.1). The core's part would be a structure of its own, the host keeping a pointer, not an embedding; `HcdControllerFromExt` then goes |
| `HCD_USB_DEVICE` | 689-952 | LIST_ENTRY (`SlowDeferred`), PDEVICE_OBJECT (`Pdo`) | The device record: core, with the PDO pointer and the deferred IRP list left on the host side |
| `HCD_PIPE` | 472-629 | LIST_ENTRY (`Waiting`, `Held`: IRPs), PHYSICAL_ADDRESS | Splits: ring and engine state to the core, IRP queues to the host |
| `HCD_XFER` | 300-399 | LIST_ENTRY, PIRP, PMDL | Splits: the record to the core's transfer object (0006 choice 1), the IRP and MDL to the host |
| `HCD_PORT` | 1311-1427 | none | Core, as it stands |
| `HCD_HUB` | 1446-1481 | KTIMER (`RearmTimer`, a deadline) | Core, the timer becoming a deadline on `clock_ms` |
| `HCD_HOLD, HCD_HOLD_TO` | 1505-1543 | none | Core, as they stand |
| `HCD_STREAMS, HCD_ISO_PAGE, HCD_ISO_BLOCK, HCD_STAGE_SLAB` | 274-684, 3907-3911 | PHYSICAL_ADDRESS | Core, with a 32-bit device address in place of PHYSICAL_ADDRESS (0006 principle 2) |
| `HCD_STRICT_SNAP, HCD_SUSP_SETTLE (PIRP), HCD_TEXT_READ, HCD_WIDE_ENTRY, HCD_COMP_RECORD, HCD_UAS_TELE` |  | PIRP in HCD_SUSP_SETTLE only | With the file that uses each |
| `HCD_COMMON, HCD_TIMER, HCD_TMR, HCD_IO_REQUEST, HCD_DEVICE_PDO, HCD_ROOTHUB_PDO, HCD_ROOTHUB_FDO, HCD_HUB_FDO, HCD_IO_*_PARAMETERS, HCD_IO_MESSAGE_INFO, HCD_URB_OPEN_STREAMS, HCD_STREAM_INFO` |  | device objects, power states, DPCs, timers, IRPs, MDLs, interrupts | Host |

The constants of `rdcu_hcd.h` that are bus policy numbers (for example `HCD_DEBOUNCE_MS`, `HCD_RESET_WAIT_MS` and the others at the top of `rdcu_hcd_enum.c`, which are in that file, not the header) move with the code that uses them.

`src/include`: `rdcu_version.h`, `rdcu_verpk.h` (version), `rdcu_qry.h` (was `xhci_qry.h`: the query answer's layout, "constants only", shared with the Tree), `rdcu_acpi.h` (was `xhci_acpi.h`: the firmware tables request), `rdcu_xfer.h` (the private transfer-size interface for the UAS driver). None holds code; `rdcu_qry.h` and `rdcu_xfer.h` carry controller-related numbers in a Windows wire format and stay with the interfaces they define. `src/wdm` headers `rdcu_acpib.h`, `rdcu_cmiso.h`, `rdcu_dname.h`, `rdcu_qryb.h`, `rdcu_silent.h`, `rdcu_usbdx.h` serve the staying DDK-free files and stay with them.

## 6. Where each moving part would go: src/xhci or the shared part

The moving code is not all xHCI-specific. Record 0006 assumes, in its choice 1(b), "the common enumerator for UHCI, OHCI and EHCI; for xHCI, xHCI98's machine and a driver of it written in `src/xhci` from what `hcd_enum.c`, `hcd_hub.c`, `hcd_sshub.c` and `hcd_cfg.c` do". Under 1(a) the hub class and enumeration would be common to every controller. Read against that, the USB-generic logic found (by file head comments, function names and the functions read; the rest is not read line by line):

- **The USB 2.0 hub class** (`rdcu_hcd_hub.c`, 1487 function lines moving): hub descriptor, port power, port status and change bits, port reset and resume, TT buffer clear, the status-change pipe's rearm. xHCI-specific inside it: the Configure Endpoint that marks the slot a hub (`HcdCfgHubOpen`), the Route String and TT fields of the topology.
- **The USB 3 hub class** (`rdcu_hcd_sshub.c`, 639 lines): SET_HUB_DEPTH, the SuperSpeed hub descriptor, warm reset, the extended port status. xHCI-specific: the Configure Endpoint in `HcdSsHubConfigure`.
- **Descriptor and string reads** in `rdcu_hcd_enum.c` (by name: `hcdHoldSerialForm`, `HcdDeviceReadSerial`, `hcdSerialDeferGone`, `HcdDeviceSerialDefer`, `HcdDeviceReadText`, `hcdBosHalt`, `hcdSettleRememberHubPort`, `hcdHubQuiet`, `hcdHubParents`, `hcdHubPortChanged`, `hcdHubService`; 450 lines): device identity, serial number with its language id and retries, device text. Generic requests carried over the xHCI EP0 path.
- **The Bulk-Only medium check** (`rdcu_hcd_bot.c`, 634 lines): a mass-storage class sequence inside the bus (record 0001: "a device kind inside the bus"); generic, and arguably a class driver's matter, beside `xhci_bot.c` in `src/common`.
- **Interface and alternate setting selection** in `rdcu_hcd_cfg.c` (`hcdCfgSetInterface` and the parts of the selects that walk interface and endpoint descriptors; the walk itself is `xhci_pipe.c`'s, placed in `src/common`). The endpoint commands are xHCI's.
- **Selective suspend of a device behind a USB 2.0 hub** in `rdcu_hcd_susp.c` (by name: `hcdSuspHubFailed`, `HcdSuspHubSample`, `HcdSuspSsHubSample`): hub-class SET_FEATURE(PORT_SUSPEND) and the resume signalling; U3 and Function Suspend are SuperSpeed, the root port's are xHCI's.
- **URB to transfer translation** (`rdcu_hcd_urb.c` and the URB-facing parts of `rdcu_hcd_io.c` and `rdcu_hcd_cfg.c`): generic across controllers, but URBs are Windows's, so this is a candidate for a shared Windows-side layer of this repository that a later UHCI, OHCI or EHCI WDM driver uses, not for rdc-usb-core (Q8).

What is xHCI-specific: slots and their commands (Enable and Disable Slot, Address Device with or without BSR, Evaluate Context, Configure Endpoint, Stop and Reset Endpoint, Set TR Dequeue), PORTSC and the root ports, the SuperSpeed link states as `xhci_link.c` judges them, the holds of a USB 3 device seen on its USB 2 companion port, streams, the event ring, polled delivery, the recovery, containment and retry, the quirks, strict mode, staging as it is built.

## 7. What 0006 already covers

Mapped one to one by the moving code: `ctl_lock`/`ctl_unlock` (through the core's own `XhciControllerLock*`), `sleep`, `stall`, `clock_ms` (including the deadline timers), `event_init`/`event_set`/`event_wait`, `wake_work`, `kick`, `pci_read`/`pci_write` for this controller, `mem_alloc`/`mem_free`, `dma_alloc`/`dma_free`, `dma_keep`, `report_failed`, `log_line`, `config_get` (if pull is chosen), the register accessors. The entries `ctl_interrupt`, `ctl_deferred`, `ctl_work`, `ctl_start`, `ctl_stop`, `ctl_release`, `ctl_suspend`, `ctl_resume` have bodies in `hcdIsr`, `hcdIsrDpc`, the thread's pass (`hcdPoll`, `HcdEnumService`), `hcdStartBody`, `hcdStopBody`, `hcdRelease`, and `rdcu_hcd_power.c`'s `hcdSuspendSettled` and `hcdResume`.

## 8. Summary

### 8.1 Files, verdicts and lines

Lines moving are function lines (name to closing brace) as counted; "with comments" scales that by the file's ratio of all lines to function lines and is an estimate.

| File (was) | Lines | Functions | Verdict | Functions moving | Function lines moving | With comments, about | Destination |
|---|---|---|---|---|---|---|---|
| `rdcu_hcd_strict.c` (`hcd_strict.c`) | 291 | 11 | moves whole | 11 | 231 | 290 | src/xhci |
| `rdcu_regsrc.c` (`xhci_regsrc.c`) | 54 | 5 | moves whole | 5 | 41 | 50 | src/common (Q5) |
| `rdcu_hcd_svc.c` (`hcd_svc.c`) | 848 | 30 | splits | 9 | 156 | 210 | src/xhci or src/common (choice 7) |
| `rdcu_hcd_dma.c` (`hcd_dma.c`) | 1140 | 31 | stays, one function moves | 1 | 57 | 70 | src/xhci |
| `rdcu_hcd_log.c` (`hcd_log.c`) | 698 | 7 | splits | 5 | 546 | 650 | src/common |
| `rdcu_hcd_retry.c` (`hcd_retry.c`) | 702 | 20 | moves but one shim | 19 | 558 | 690 | src/common with xhci_retry (record 0001) |
| `rdcu_hcd_quirk.c` (`hcd_quirk.c`) | 771 | 26 | splits | 17 | 441 | 630 | src/xhci |
| `rdcu_hcd_dev.c` (`hcd_dev.c`) | 1242 | 42 | splits | 27 | 747 | 970 | src/xhci, device layer |
| `rdcu_hcd_poll.c` (`hcd_poll.c`) | 888 | 26 | splits | 24 | 702 | 870 | src/xhci |
| `rdcu_hcd_ctl.c` (`hcd_ctl.c`) | 5481 | 117 | splits | 27 | 820 | 1070 | src/xhci |
| `rdcu_hcd_power.c` (`hcd_power.c`) | 901 | 19 | splits | 5 | 194 | 250 | src/xhci (ctl_suspend, ctl_resume) |
| `rdcu_hcd_sshub.c` (`hcd_sshub.c`) | 827 | 16 | moves but one shim | 15 | 639 | 820 | src/common or src/xhci (Q1) |
| `rdcu_hcd_hub.c` (`hcd_hub.c`) | 2013 | 46 | splits | 38 | 1487 | 1910 | src/common or src/xhci (Q1) |
| `rdcu_hcd_bot.c` (`hcd_bot.c`) | 842 | 23 | splits | 15 | 634 | 760 | src/common |
| `rdcu_hcd_enum.c` (`hcd_enum.c`) | 8844 | 191 | splits | 150 | 6254 | 7910 | src/xhci, descriptor reads src/common |
| `rdcu_hcd_cfg.c` (`hcd_cfg.c`) | 7760 | 165 | splits | 78 | 3351 | 4270 | src/xhci |
| `rdcu_hcd_susp.c` (`hcd_susp.c`) | 4339 | 130 | splits | 51 | 1471 | 1890 | src/xhci |
| `rdcu_hcd_stage.c` (`hcd_stage.c`) | 2203 | 52 | splits | 9 | 518 | 650 | src/xhci |
| `rdcu_hcd_io.c` (`hcd_io.c`) | 4262 | 97 | splits | 32 | 965 | 1210 | src/xhci and the common transfer layer |
| `rdcu_acpi.c` (`xhci_acpi.c`) | 753 | 18 | stays whole | 0 | 0 | 0 | - |
| `rdcu_dname.c` (`xhci_dname.c`) | 90 | 9 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_acpi.c` (`hcd_acpi.c`) | 343 | 11 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_door.c` (`hcd_door.c`) | 3586 | 86 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_entry.c` (`hcd_entry.c`) | 363 | 10 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_hubfdo.c` (`hcd_hubfdo.c`) | 622 | 19 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_inj.c` (`hcd_inj.c`) | 4019 | 103 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_msi86.c` (`hcd_msi86.c`) | 1214 | 31 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_pdo.c` (`hcd_pdo.c`) | 3994 | 86 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_pnp.c` (`hcd_pnp.c`) | 356 | 5 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_pool.c` (`hcd_pool.c`) | 230 | 16 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_rh.c` (`hcd_rh.c`) | 811 | 24 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_tmr.c` (`hcd_tmr.c`) | 470 | 12 | stays whole | 0 | 0 | 0 | - |
| `rdcu_hcd_urb.c` (`hcd_urb.c`) | 4009 | 94 | stays whole | 0 | 0 | 0 | - |
| `rdcu_qry.c` (`xhci_qry.c`) | 281 | 5 | stays whole | 0 | 0 | 0 | - |
| `rdcu_silent.c` (`xhci_silent.c`) | 179 | 8 | stays whole | 0 | 0 | 0 | - |
| `rdcu_usbdx.c` (`xhci_usbdx.c`) | 474 | 30 | stays whole | 0 | 0 | 0 | - |
| **All** | 65900 | 1621 | | 538 | 19812 | 25170 | |

Not in the count: `hcdStartBody` and `hcdStopBody` (431 lines, orchestration that becomes `ctl_start` and `ctl_stop`), and the functions to split inside (cfg 922 lines, io 769, susp 420, stage 52), part of whose lines would move. The moving functions name 307 distinct fields of the 663 parsed in `HCD_CONTROLLER` and 78 distinct fields of `XHCI_EXTENSION`.

### 8.2 A suggested order

Easiest and most independent first. Each step needs what is named beside it decided or supplied first.

1. `rdcu_hcd_strict.c`. No kernel call; five fields; its callers in enum and ctl call it across the boundary until they move. Nothing of 0006 needed.
2. `rdcu_regsrc.c`. Pure; only if Q5 is answered "core".
3. The recorders, `HcdSvcEventRing` and `hcdSvcRequestReset` of `rdcu_hcd_svc.c`; `hcdDmaEventRingOpen` of `rdcu_hcd_dma.c`. Choice 7 (who owns the failure) for the reset request; the event ring's pick needs only `dma_alloc`.
4. `rdcu_hcd_log.c`'s counter trace and flush decision. `log_line`; Q9 for the counter block's home; G6 for the IRQL test.
5. `rdcu_hcd_retry.c`. `clock_ms`, `wake_work`; G4 (the power gate); Q3 (six hook sites); it is called from inside `hcdRecover`'s hold, so the recovery's boundary must be drawn first or the commit called across it.
6. `rdcu_hcd_quirk.c`. `pci_read`/`pci_write`, `stall`, `config_get`, events; G13 (a shutdown entry).
7. `rdcu_hcd_dev.c`. The core's own call-outs become internal; needs the completion hand-off to the transfer layer (choice 1) and `event_set`, `wake_work`.
8. `rdcu_hcd_poll.c`, with the controller part of `hcdIsr` and `hcdIsrDpc`. Choice 5 decided; G5 (`KeSynchronizeExecution`); G3 (`PollLock`); G9 (a deferred run at a stated time). `rdcu_hcd_tmr.c` stays as the host's tick.
9. The recovery, containment and backstop of `rdcu_hcd_ctl.c`; then `rdcu_hcd_power.c`'s suspend and resume parts. Choices 7 and 8; G4, G7; the start and stop orchestration as `ctl_start`/`ctl_stop`/`ctl_release`.
10. The thread executor as one step: `rdcu_hcd_enum.c`, `rdcu_hcd_sshub.c`, `rdcu_hcd_hub.c`, `rdcu_hcd_bot.c`, `rdcu_hcd_cfg.c`, `rdcu_hcd_susp.c`. Choices 1, 2 and 3 (Q1, Q2); G14 (synchronous EP0 transfer), G15 (device presentation upcalls), G2, G3; Q3. These call each other throughout (`HcdThreadControl`, `hcdCommand`, `HcdHubPortStatus`, `HcdCfgHubOpen`, `HcdSuspHubSample`), so moving one alone leaves dozens of calls across the boundary; sshub and hub are the most separable, after the control path.
11. `rdcu_hcd_stage.c` and `rdcu_hcd_io.c`. Choice 6, choice 1's transfer model; G3 (`StageLock`), G8, G18; the split of `HCD_XFER` and `HCD_PIPE`.
12. `rdcu_hcd_door.c`'s snapshot words. Only if Q4 is answered "core"; G16.

### 8.3 Gaps in the host contract

Services the moving code needs that record 0006 lacks, and open choices of 0006 this code bears on.

| Gap | What | Evidence |
|---|---|---|
| G1 | Atomic operations. | `InterlockedIncrement`, `InterlockedDecrement`, `InterlockedExchange` in moving code (counters, `HcdHoldRequestUsb2`, `HcdEnumService`, `hcdIsr`, `hcdRearmPeek`, `HcdPollPeekLocked`, `hcdSuspIdleBatchLocked`, `HcdQuirkShutdownFlush`). 0006 mentions an atomic exchange only for the interrupt entry's pending word (choice 10). |
| G2 | `event_reset` with the controller lock held. | `hcdCommandArm` and `hcdThreadControlQuiet` clear the waiter's event in the same hold that reads the engine idle or submits, so that a completion published under the lock is never lost (`hcdCommandArm`'s comment). 0006's list of services allowed under the lock has `event_set` but not `event_reset`. |
| G3 | A lock beside the controller lock. | `StageLock` (staging admission), `SuspDoneLock` and `cb->Lock` (suspend), `PollLock` once the poller's decisions are the core's; each taken inside the controller lock. 0006 has the controller lock and, under 4(a), a shared lock; neither fits a second per-controller lock taken inside the first. |
| G4 | Serialization of the work entry with suspend, resume, stop and recovery. | The power gate, a mutex at PASSIVE_LEVEL, because on WDM the resume runs from a power IRP's completion or a work item while the controller thread runs. 0006 says work context is "not nested in itself" and lists start, stop and power entries as work, but not whether two of them may run at once. Either the host guarantees they do not, or a work-context mutex is a service. |
| G5 | Running a function beside the interrupt entry. | `KeSynchronizeExecution` in `hcdPollRetireLocked` and `HcdPollContain`. 0006 choice 10 says what the interrupt entry may touch, not how deferred code excludes it. |
| G6 | Asking the current context. | `KeGetCurrentIrql` in `HcdLogFlush` (refuses above PASSIVE_LEVEL), and in staying code (urb, io, hubfdo, power, svc). 0006 has no query; the fake host knows the context, the core does not. |
| G7 | Running deferred-context code from work context. | `KeRaiseIrql`/`KeLowerIrql` around core calls in `hcdRecover`, `hcdPoll`, `hcdStartBody`, `hcdStopBody`. 0006 has no way for a work entry to ask that a step run as deferred. |
| G8 | A fine timestamp. | `HcdTscRead` (x86 `rdtsc`) for the transfer statistics (`XhciXstat*`). 0006 has `clock_ms` only, and a microsecond clock for the connection manager alone. |
| G9 | Timers beyond the command watchdog, and a deferred run at a stated time. | Timers with DPCs for polled delivery (`PollTimer`), staging (`StageTimer`, `StageHoldTimer`), the frame and tolerance clocks (`FrameTimer`, `TolTimer`), a PDO's refusal (`RefuseTimer`), and the finer timer whose period the core changes at run time (`XhciPollTmrWant`). 0006 choice 5 names the watchdog as `HcdSvcArmTimer`'s only user and leaves open "how an earlier deferred run at a stated time is asked for". |
| G10 | Another PCI function's configuration space, and a physical window that is not a BAR. | The PIRQ routing reads 00:14.0 and 00:1F.0 by `HalGetBusData` and maps the chipset's RCBA page by `MmMapIoSpace` (`hcdPirqSlot`, `hcdPirqMap`), for `xhci_pirq.c`. 0006's `pci_read` is "this controller's" and its register window covers the BARs only. |
| G11 | Writing a setting. | `hcdPswRecord` writes `RdcUsbReadyAtStart` into a volatile key (`ZwSetValueKey`) and reads it back at the next start. 0006 has `config_get` only. |
| G12 | The host's identity. | `IoIsWdmVersionAvailable` (47 sites in 14 files) decides by Windows version: in moving code in `HcdStageOpen`; beside it in `hcdReadValues`, `hcdNoRouteStripDecide`, `hcdHeldLine`, `HcdDevicePdoCreate` and others that stay. 0006 gives the core no host identity or capability word. |
| G13 | A shutdown entry. | `HcdQuirkShutdown` (Q4, Q5 of record 20) runs at system shutdown before D3, distinct from suspend and stop. 0006 has `ctl_suspend`, `ctl_resume`, `ctl_stop`. |
| G14 | A synchronous control transfer from work context. | `HcdThreadControl*` (enum), used by hub, sshub, enum, cfg and the door: one EP0 transfer into the controller's one scratch buffer, waited with a deadline and the tolerance cycle's marks. 0006 has `xfer_submit` and `event_wait`, from which it can be built; whether it is a device-layer operation of `src/common` is choice 1. |
| G15 | Telling the host a device arrived, left or changed. | The moving enumeration calls `HcdDevicePdoCreate`, `HcdDevicePdoGone`, `HcdDevicePdoRepresentFunctions`, `HcdDevicePdoDormantAll`, `HcdSerialUnique`, `HcdSerialHold`/`Unhold`. 0006 says the device layer's interface is part of the contract (choice 1) but names no such upcall. |
| G16 | A snapshot read. | The door composes the Tree's snapshot from core state (`XhciSnap*`, `hc->Counters`, `XHCI_EXTENSION` fields). 0006 has `log_read` only. |
| G17 | Test hooks. | The qemu flavour's `HcdInj*` hooks are called from moving code (about 50 sites). 0006 leaves them to a fault-injection record. |
| G18 | CPU access to a client buffer. | Staging copies to and from the client's pages through an MDL's system address (`MmGetMdlVirtualAddress`, `MmMapLockedPagesSpecifyCache`, `IoBuildPartialMdl`). 0006 choice 6 speaks of page lists and of copying, but no service gives the core a mapping to copy through. |
| G19 | The host handle from the core's state. | `HcdControllerFromExt` (44 uses in ctl, dev, inj, log, poll, svc) finds `HCD_CONTROLLER` from the embedded `XHCI_EXTENSION`. 0006 passes a `host` handle at start; the moved code must hold it instead. |

Open choices of 0006 that this code bears on (evidence, not a settlement):

- **Choice 1:** the executor is one cluster (enum, cfg, hub, sshub, susp, bot), with the synchronous EP0 path and the PDO upcalls as its edges; that is the scope of "a driver of it written in `src/xhci`" under 1(b).
- **Choice 2:** `hcdCfgCancelPipe` (189 lines) takes a pipe's ring records off after Stop Endpoint on the thread, and `HcdIoPipeMarkAll` marks them without waiting, as 0006 reads.
- **Choice 3:** the wait sites of 3.4 are what "resumable from the start" would rewrite.
- **Choice 4:** per-controller locks only, apart from the global `hcdSerialLock` and `HcdLedgerLock`, both on the Windows side.
- **Choice 5:** several timers, not one (G9); the finer timer's period requested at run time.
- **Choice 7:** `hcdSvcRequestReset` does what 7(c) describes; under 7(a) it moves as it is (8.2, step 3).
- **Choice 12:** every configuration-space access of the moving code (quirks, containment's bus-master proof) is at PASSIVE_LEVEL, as 12(a).
- **Choice 15:** `hcdReadValues` (372 lines, 35 calls of `hcdReadDword` and its kin) reads the settings at start and writes them into `XHCI_EXTENSION` and `HCD_CONTROLLER` fields: "pushed" today.

### 8.4 Risks

- **Lock order moves into the contract.** Today: the power gate, then the controller lock, then `PollLock`, `StageLock` or `InjLock`; `KeSynchronizeExecution` with the controller lock held or none, never with `PollLock` (poll's head comment); the retry's state written under the controller lock, its port evidence the thread's alone (retry's head comment). Each moved lock becomes a rule of the contract, checked by the fake host.
- **IRQL.** Functions named `...Locked` run at DISPATCH_LEVEL; the thread raises to DISPATCH_LEVEL around core calls (G7); `HcdLogFlush` refuses above PASSIVE_LEVEL. These statements are not yet at every function (task 2.10, F1): splitting a file before its tags are added loses the statement where the code was read.
- **Work inside a lock hold.** Cancel routines are set and IRPs marked pending inside controller-lock holds in cfg and susp; taking them out reorders them against the state change beside them, which is where a cancel racing a completion is decided.
- **Waits change timing.** A deadline `KTIMER` read with a zero wait and an event wait of `HCD_WAIT_SLICE_MS` (100 ms) slices become `clock_ms` comparisons (no coarser than 16 ms in 0006) and `event_wait`, whose results follow 0006's precedence (cancelled over signalled over timed out); `hcdCommandWaitDone` takes one more zero-time look after a deadline passes so a late thread does not read a completion as a timeout, an ordering a service must keep. Under stall and poll (DOS, choice 3(a)) the deferred entry runs inside the wait, which it does not on WDM.
- **A call per register access** if choice 13(b) is taken; the moving code reads PORTSC and the operational registers in loops (enum, hub, susp).
- **Layouts read from outside.** `hc->Counters` and parts of `XHCI_EXTENSION` are read by the Tree and by the device matrix through fixed offsets (`gen-offsets.ps1`); the maintainers kept xHCI98's layouts (record 0001, Q17). Splitting `HCD_CONTROLLER` must keep those offsets or change the readers with a record.
- **Behaviour of the test build.** The qemu flavour's hooks sit in the moving code; moving without them changes what the device matrix exercises.
- **A partial move.** The executor's files call each other throughout; moving them one at a time leaves many calls across the boundary for a while, each a temporary interface.

### 8.5 Questions for the maintainers

- Q1. The hub classes (`rdcu_hcd_hub.c`, `rdcu_hcd_sshub.c`), the descriptor and string reads and the Bulk-Only medium check: (a) `src/common`, shared with UHCI, OHCI and EHCI (0006 choice 1(a)); (b) `src/xhci`, as 0006 assumes under 1(b); (c) the hub classes common and the rest in `src/xhci`.
- Q2. The executor's waits: (a) moved as they are, each mapped to `sleep` or `event_wait` (fits WDM and NT, not DOS's "Return and resume"); (b) rewritten as resumable states before or as they move (0006 choice 3(b)); (c) moved as they are now, rewritten under a later record. The order of 8.2 depends on it.
- Q3. The qemu flavour's hooks in moving code: (a) a hook table in the core for the test build; (b) left out of the moved code, a change to what the test build exercises; (c) the moves that carry hooks wait for the fault-injection record.
- Q4. The door's snapshot words: (a) stay here as the Tree's wire format over a snapshot read the contract adds; (b) move into the core with `xhci_snap.c`.
- Q5. `rdcu_regsrc.c` (was `xhci_regsrc.c`): (a) to the core, as record 0001 section 4.2 places it; (b) stays, its decisions being about Windows registry keys, and `xhci_psw.h` stops including its header.
- Q6. The power gate (G4): (a) a host guarantee that no work entry runs during suspend, resume, stop or recovery; (b) a work-context mutex in the contract.
- Q7. The second locks (G3): (a) services of the contract with a stated order; (b) the code restructured to run under the controller lock alone (a timing change, with its record); (c) host-internal, the code that takes them staying on the host side.
- Q8. URB to transfer translation (`rdcu_hcd_urb.c`): (a) stays in `src/wdm` as a Windows-side layer later WDM controller drivers share; (b) its URB-independent part goes to the core's transfer layer.
- Q9. The counter block `hc->Counters`: (a) moves into the core's structure with its layout kept; (b) stays on the host side, the core writing through an accessor.
- Q10. Timing of the split: (a) the moves that need no open choice of 0006 (8.2, steps 1 to 6) go first, now; (b) every move waits for 0006's choices 1 to 8; (c) the moves wait until task 2.10 has tagged each file.
- Q11. The gaps G1 to G19: which become services of 0006, which become rules of a host, and which are answered by keeping that code on the host side.

### 8.6 What was not read

- Function bodies other than those listed in 2.3 were classified by the scan, not read line by line; in particular the bodies of `rdcu_hcd_cfg.c`, `rdcu_hcd_susp.c`, `rdcu_hcd_io.c`, `rdcu_hcd_stage.c`, `rdcu_hcd_door.c`, `rdcu_hcd_pdo.c`, `rdcu_hcd_urb.c`, `rdcu_hcd_inj.c` and most of `rdcu_hcd_enum.c`.
- Code in `#else` branches was not classified (no function is defined only there; bodies that differ by branch were read in their first branch).
- Calls hidden in macros, and calls through function pointers other than the DMA adapter's table, are not counted.
- rdc-usb-core's candidate was read only for its function names, not for what its functions do.

## 9. Decided

The maintainers' answers to the questions of 8.5. Each is to be carried into the record that owns it: rdc-usb-core's host contract (record 0006) for the services and rules, design record 0001 here for the placement.

- Q1 (maintainers: "Beside xHCI first, shared later"): the hub classes, the descriptor and string reads and the Bulk-Only medium check move unchanged beside the xHCI code first, and are made shared when the first other controller type needs them.
- Q2 (maintainers: "Move as is, rewrite later"): the executor's waits move as they are, mapped to the contract's sleep and wait services; their rewrite into resumable steps is a later design record.
- Q3 (maintainers: "A hook table in the core"): the test build's hooks in moving code go through a table in the core that only the test build fills.
- Q4 and Q8 (maintainers: "Both stay"): the door's snapshot words and the URB translation stay in rdc-usb-windows as Windows-side layers; the contract gains a snapshot read for the door.
- Q5 (maintainers: "Stays in src/wdm"): `rdcu_regsrc.c` stays, and `xhci_psw.h` stops including its header. This changes design record 0001, section 4.2. The moves that need no open choice are then three.
- Q6 (maintainers: "The host guarantees it"): the contract states that a host runs no work entry during suspend, resume, stop or recovery; no mutex service.
- Q7 (maintainers: "Add them to the contract"): the second locks become named locks of the contract with a stated order.
- Q9 (maintainers: "In the core, layout kept"): the counter block moves into the core's structure with its layout unchanged.
- Q10 (maintainers: "After the baseline reading"): the moves that need no open choice start after the baseline reading (`roadmap.md`, task 2.11).
- Q11 is open: the gaps G1 to G19 are settled one by one, except G3 and G4, answered by Q7 and Q6, G16 by Q4, and G17 by Q3.

## 10. The order of the moves, as adopted for the work

Adopted for the work, open to the maintainers; these are not the maintainers' words. They refine 8.2 after the code of the first candidates was read again.

- **The first three moves keep narrow boundaries.** `rdcu_hcd_strict.c` whole: it updates counters and emits notes (line 108) and inspects controller contexts without deciding admission (line 205). From `rdcu_hcd_svc.c`, the reason-record manipulation only (line 654 records a supplied place); the capture of the device's place, which reads `SlotDevice` and `HcdDeviceVidPid` (line 629), stays on the host side for now or goes through an adapter. From `rdcu_hcd_log.c`, the trace of a supplied counter block only (line 488).
- **Not in the first three,** because each settles a choice the contract still holds open: `hcdSvcRequestReset` (it masks interrupts, marks failure and wakes recovery, `rdcu_hcd_svc.c` 766-782; recovery ownership is open in record 0006); the full log flush (`rdcu_hcd_log.c` 434; it needs the proposed work-context rule, G6); counter start-up (`rdcu_hcd_log.c` 635; atomic and global state, G1).
- **`rdcu_regsrc.c` does not move** (section 9, Q5). `roadmap.md`, task 2.11, names it among the first moves in one sentence written before that answer; section 9 governs.
- **Fourth to sixth, each conditional on what it needs being settled, not a licence to pass an open choice:** retry orchestration (`rdcu_hcd_retry.c` commits inside recovery's lock hold, line 7, and enters the power gate, line 389, so recovery's boundary comes first; it also reads system time, lines 49-57, which cannot silently become a clock with another origin or another behaviour across suspend); controller quirks (`rdcu_hcd_quirk.c` 298-334 uses PCI access and stalls, 666-722 holds host-specific flush waiting: the proposed shutdown entry comes first and flush coordination stays host-side); device and event routing (`rdcu_hcd_dev.c` 281 and 337 hand retired transfers to `HcdIoRetired`: the completion hand-off and the event and wake services come first). If retry's timing stays unsettled, quirks go ahead of it.
- **The thread executor** (`rdcu_hcd_enum.c`, `rdcu_hcd_hub.c`, `rdcu_hcd_sshub.c`, `rdcu_hcd_bot.c`, `rdcu_hcd_cfg.c`, `rdcu_hcd_susp.c`) still moves as one step, later; rdc-usb-core's record 0007 (the parked work stack) removes the need to rewrite its call graph before it moves.

### 10.1 The first three moves, as made

Made on the boundaries above; what was run and read is in `docs/testing/split-first-moves.md`. Line numbers here are xHCI98's (commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`), as the range map gives them; the `rdcu_hcd_*.c` files here hold the same lines, shifted where a region of this tree changed their count.

**How the comparison holds a move.** Before the moves each tree was compared whole-file with xHCI98's: rdc-usb-core's candidate with its `xhci_*` files, `src/wdm` with its `hcd_*` files. A move is now a source-range map, rdc-usb-core's `scripts/arrival/hcd-ranges.json`, the design of its WINUSB 1.4 extraction (`scripts/arrival-usbnt/ranges.py`, with a second map): every line of each xHCI98 source a move touches is placed once, in a file of rdc-usb-core or left with this tree in the file named, each range pinned by its SHA-1, each edit a moved file makes pinned with its reason. rdc-usb-core's `ranges.py check --map` compares each moved file with its ranges by C tokens; this tree's `scripts/arrival-wdm/arrival.py check` compares each file with its source less the moved ranges and fails a moved range that changed, overlaps a region here or is still here, a range left with the wrong file, and a source moved whole that is still listed (`scripts/arrival-wdm/README.md`). Each source line is compared once, in the tree that holds it; both comparisons stayed at 0 differences after each move.

**Where the code landed: `candidate/xhci98`, not `src/xhci`** (proposed): the moved code is xHCI98's, unadapted, and includes the candidate's headers, which reach `ntddk.h`; under `src/` it would break that tree's rule. It sits beside the xHCI code (maintainers: "Beside xHCI first, shared later") and moves into `src/xhci` with the candidate in rdc-usb-core's Phase 4. Its files take the core's naming (`xhci_...`); the functions and types keep their names.

**What each needs.** Read and scanned (C tokens, comments removed, every identifier and every call resolved to the candidate's functions and macros, the macros' bodies scanned again): no kernel call, no macro that hides one, and no Windows type but `HCD_CONTROLLER`, which the first move replaces; no service of `hcd_svc.h` is needed by any of them, and none was invented; no `HcdInj*` hook is in any of them, so the hook table (maintainers: "A hook table in the core") is not built yet. Each moved file was also compiled alone as the host suites compile the core (MSVC 6.0, `/W3 /WX /Za /DXHCI_HOST_TEST`, no kit header), with and without the trace channel.

| Move | What moved (xHCI98 source lines) | To (rdc-usb-core) | What changed in it | What stayed here, and why |
|---|---|---|---|---|
| 1 | `hcd_strict.c` whole (1-291), 11 functions; `hcd.h` 2500-2502 (the slot map and the two note maps of `HCD_CONTROLLER`) and 3574-3590 (`HCD_STRICT_SNAP`, the four declarations) | `candidate/xhci98/xhci_strictchk.c`, `xhci_strictchk.h` | `HCD_CONTROLLER` holds Windows types, so the functions take the core's `XHCI_STRICT_RUN`: the three maps, under their names, and pointers to the extension and to the counter block; `HcdStrictStart` binds both at each start (two parameters). The counter block stays where it is, its layout unchanged, until it moves into the core (maintainers: "In the core, layout kept"); that is a move of its own, since every `hc->Counters` site would change | `HCD_CONTROLLER.StrictOn`, read from `RdcUsbXhciCommandCheck` at start (`hcdReadValues`, `rdcu_hcd_ctl.c`), which the command path tests before each call; the controller keeps the core's state as `hc->Strict`; the six call sites pass it |
| 2 | `hcd_svc.c` 672-696, `hcdSvcRecordRecLocked` (the reason record counted, kept in the why ring when it begins a recovery, the failure noted) | `candidate/xhci98/xhci_whyrec.c`; `xhci_whyrec.h` written new | No longer `static`; nothing else | `hcdSvcWhyPlaceLocked`, the capture of the device's place: it reads `SlotDevice`, the host's `HCD_USB_DEVICE` and `HcdDeviceVidPid`, which are not the core's, so it stays and hands the place over; its three callers; `hcdSvcRequestReset` and its two entries (lines 745-829 there), since recovery's ownership is open in record 0006 (choice 7) |
| 3 | `hcd_log.c` 481-603, `hcdCountersTrace` with its `#ifdef XHCI_DBG_TRACE` | `candidate/xhci98/xhci_cntrace.c`; `xhci_cntrace.h` written new | No longer `static`; nothing else | `HcdLogFlush`, the full flush: it asks the current IRQL, which record 0006 would make a statement of context (G6, "no context query", proposed in record 0006, agreed under the maintainers' blanket decision (maintainers: "Existing and future")); `HcdCountersStart`: the start number is drawn for every controller of the image by an interlocked increment of a global (G1); `HcdCountersPoll`, which fills the block under the controller lock from host fields and the quirk publisher and then calls the trace |

**Comments.** The moved files' comments say why in plain words, with no citation of xHCI98's tasks, records or tools (rdc-usb-core's `find_citations.py` finds none), and every moved function states its context in the contract's words (work, deferred; lock held or not). The comments left here are as they were, but for those of `rdcu_hcd.h` and `rdcu_hcd_svc.c` that described what moved.

**Images.** No behaviour changes; the code that changed is the first move's state access (a pointer to the extension and to the counter block instead of fields of the controller, two stores at the start, the state's address at six call sites), which changed the code section by +32 bytes on x86 release, +2 on x86 qemu, -176 on amd64 release and +32 on amd64 qemu; the second and third moves left every section as the first did. The record gives the sizes.

**Questions this leaves for the maintainers:** whether moved code belongs in `candidate/xhci98` until Phase 4 (proposed above), which rdc-usb-core's `AGENTS.md` layout row, "xHCI98's `xhci_*` core files", does not yet say; whether moved functions and types keep xHCI98's names (`HcdStrict*`, `HCD_STRICT_SNAP`, `hcdSvcRecordRecLocked`, `hcdCountersTrace`) until the adaptation renames them, or take the core's now; and whether `XHCI_STRICT_RUN`'s pointer to the counter block should wait for the counter block's own move instead.

### 10.2 The fourth to sixth moves, as made

Made on the method of 10.1; what was run and read is in `docs/testing/split-moves-4-to-6.md`. The rule for this batch: a function moves when what it reaches is the core's own state and functions, the services the candidate's seam already declares (`hcd_svc.h`) or a decided item of record 0006 (the hook table, the counter block, the named locks, the power gate as a host rule); a function that needs a proposed or open item stays, and the item is set out as a choice (`notes-wdm-executor-move.md`, section 8, for those the executor shares). Where a moved function took `HCD_CONTROLLER` but reached nothing of it but the extension it embeds, it takes the core's `XHCI_EXTENSION` and its callers here pass `&hc->Hc`; where it wrote the counter block, it takes a pointer to the block as strict mode's state holds one. Each moved file was scanned and read for kernel calls, Windows types and calls into this tree: none, and none of the test build's hooks, so the hook table is still not built. Each compiles alone as the host suites compile the core (MSVC 6.0, `/W3 /WX /Za /DXHCI_HOST_TEST`), plain, with the trace channel and with the qemu flavour's define.

| Move | What moved (xHCI98 source lines) | To (rdc-usb-core) | What changed in it | What stayed here, and why |
|---|---|---|---|---|
| 4 | `hcd_retry.c` 110-126 (`hcdRetryRevalLocked`), 540-546 (`HcdRetryDefersLocked`), 548-553 (`HcdRetryAttemptLocked`), 594-610 (`HcdRetryStop`), 612-625 (`HcdRetryLeave`), 627-636 (`HcdRetryPowerLocked`), 698-707 (`HcdRetryReleaseProved`): 7 functions; `hcd.h` 4149-4150, 4153-4156, 4158 (six declarations) | `candidate/xhci98/xhci_retryctl.c`, `xhci_retryctl.h` | `XHCI_EXTENSION` in place of `HCD_CONTROLLER` (the local holding `&hc->Hc` removed); `hcdRetryRevalLocked` no longer `static`; its declaration added | `hcdRetryInputsLocked` (13 fields of the host's state: power and Plug and Play state, message-interrupt state, slot records, thread flags), and with it the sweep (`hcdRetrySweep`, `hcdRetryBreakAll`, `hcdRetryFeed`, which feeds the host's location observer, `hcdRetryManaged`), the thread's step (it takes the power gate, which under the host rule is the host's, and reads the system time) and the commit (two hooks of the test build, the system time, the host's `TerminalReleased`); `HcdRetryRecoverEndLocked` and `HcdRetryResumeLatched` (the host's resume state, message interrupts); `HcdRetryStatusLocked`, `hcdRetrySysNow`, `hcdRetrySeconds` (the system time: no service, choice G of the executor note); `HcdRetryStart` (the port evidence in the host's structure, to move with the sweep) |
| 5 | `hcd_quirk.c` 152-157 (`HcdQuirkStartBegin`), 224-231 (`HcdQuirkMsiRefused`), 233-270 (`HcdQuirkPublishLocked`), 768-778 (`HcdQuirkLinkPadded`): 4 functions; `hcd.h` 4218, 4220-4221, 4230 (four declarations) | `candidate/xhci98/xhci_quirkctl.c`, `xhci_quirkctl.h` | `XHCI_EXTENSION` in place of `HCD_CONTROLLER`; the counter block's copy also takes `PXHCIHC_COUNTERS` (the local holding `&hc->Counters` removed) | The value reads (the host's settings; record 0006's choice 15, pull or push, is open) and the identity read through the configuration service with its caches for the resource filter; the ASMedia flow-control write (it stalls between configuration reads: `stall` is a base service, but the seam declares none and the moved file could not compile alone with the kit's call); the AMD bit and the two shutdown quirks (the host's started, mapped and D0 state; the shutdown on `ctl_shutdown`, G13, proposed); the shutdown's log flush (atomics, G1, proposed; the host's thread and events); `HcdQuirkResumed` (the host's port records); `HcdQuirkLinkNoOp` (the host's device speed); `hcdQuirkPublish`, `hcdQuirkNote`, `hcdQuirkWindow`, static helpers whose callers all stay |
| 6 | `hcd_dev.c` 609-620 (`hcdTolSumQueue`), 1043-1048 (`XhciSlotDeferredWorkForced`), 1159-1163 (`XhciSlotResumeSweep`), 1223-1242 (`XhciRootHubDeferredWork`, `XhciRootHubDeferredReport`, `XhciRootHubRetireOperations`): 6 functions | `candidate/xhci98/xhci_devcall.c`; `xhci_devcall.h` written new | `hcdTolSumQueue` no longer `static`, its declaration written new; `UNREFERENCED_PARAMETER` defined for the build host where no kit header has | Every other call-out of the device layer: they reach the host's controller through `HcdControllerFromExt` (G19, proposed) and its device and pipe records (`HCD_USB_DEVICE`, `HCD_PIPE`, which hold IRP queues; choice 1), hand retired transfers to the host's transfer path (`HcdIoRetired`, `HcdBotXferRetired`, `HcdHubXferRetired`: the completion hand-off, choice 1), or set the host's events and wake its thread; `hcdTolCountEvent`, `HcdTraceLocked`, `HcdTraceCapture`, `hcdStreamHaltDrain` (the system time, `hcdSysUnitsNow`); `hcdDevStopUntouched` and `hcdEventStream` (the host's pipe record) |

**What was not moved although decided.** The counter block: about 430 lines in 18 files name it, 150 of them in the executor's six files; moving it now means a path change at every one, and an arrived core header changed outside the range map; the executor note's choice F sets out when and how. The hook table: no moved function holds a hook; the executor's 21 functions with 25 hook sites will need it. The named locks: the poll lock's and staging lock's users are the poller and staging (the survey's steps 8 and 11), which need `irq_sync` (G5), the atomics (G1) and `xbuf_map` (G18), all proposed.

**Images.** No behaviour changes. The code section changed by +10, +10, +32 and +64 bytes (x86 release and qemu, amd64 release and qemu) at the fourth move and by +36, +36, +48 and +48 at the fifth, from the moved functions' own objects and their alignment and the extension's and the counter block's addresses passed at the call sites; the sixth changed no section.

**The thread executor** is inventoried in `notes-wdm-executor-move.md`: its files and line ranges, kernel calls and Windows names, the service of each need, what record 0007 changes in it, the order of sub-steps, and the choices of record 0006 to decide first. Under record 0006's reading of those choices (adopted for the work, open to the maintainers) it recounts the boundary (its section 3.1) and gives the shortest path to a DOS host, with the sizes of this section's table 8.1 (its section 7.1).
