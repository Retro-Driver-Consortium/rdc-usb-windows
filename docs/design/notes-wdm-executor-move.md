# Notes: the thread executor's move into rdc-usb-core, an inventory

**Status: a note for the maintainers, preparing roadmap task 2.11's move of the thread executor (the survey's section 8.2, step 10, and section 10). The choices it needs are at the end, each as options with a recommendation, and beside each the reading adopted for the work, open to the maintainers, in record 0006. Section 3.1 recounts the boundary under that reading; section 7 gives the order of sub-steps and the shortest path to a DOS host. The first two steps of that path are made: the core's own state with the host's access adapted (section 10) and the reset transition in the core (section 11), which also gives the next step's inputs. Section 12 designs the third, the I/O and staging controller operations and the device-event routing; section 13 records its first parts (the events, the three layers' fields, the list link and the records) and what remains of it.**

## 1. What this is

The survey (`notes-wdm-split-survey.md`) found that the six files of the controller thread's executor, `rdcu_hcd_enum.c`, `rdcu_hcd_hub.c`, `rdcu_hcd_sshub.c`, `rdcu_hcd_bot.c`, `rdcu_hcd_cfg.c` and `rdcu_hcd_susp.c`, call each other throughout and must move as one step (its sections 8.2 and 10), after the moves that need no open choice. The fourth to sixth moves are made (its section 10.2). This note is the inventory that step needs: the files and line ranges, every kernel call and Windows name inside them, the contract service each need maps to, what rdc-usb-core's record 0007 (the parked work stack) changes in them, the order of sub-steps that keeps every commit building, and the choices of record 0006 that must be decided first.

## 2. Sources and method

- The six files at xHCI98 3.6.0.0 (https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`), `src/hcd_enum.c`, `src/hcd_hub.c`, `src/hcd_sshub.c`, `src/hcd_bot.c`, `src/hcd_cfg.c`, `src/hcd_susp.c`. Line numbers here are those files', as rdc-usb-core's range map gives them; this tree's `rdcu_hcd_*.c` hold the same lines, shifted where a region of `scripts/arrival-wdm/permitted-differences.json` changed their count. No line of the six has moved yet.
- A scan, not tracked, of the survey's kind (its section 2.2): comments, strings and character literals removed, preprocessor lines dropped and both branches of every `#if` kept; a function is a top-level name with a parameter list and a body. It found the survey's function counts in each of the six files (571 functions). Calls were resolved against every `hcd_*.c` of xHCI98 and rdc-usb-core's `candidate/xhci98` at its commit `454c958` (the sixth move); kernel names as the survey counts them. A Windows name is one of the IRP, URB, `IOCTL_`, `USBD_` information, device object, power state, `HANDLE`, MDL and `STATUS_` names other than `STATUS_SUCCESS` (a wait's result). "Waits" is the closure over the call graph of the six and the thirteen files record 0007 names, with `hcd_inj.c` left out, from `KeDelayExecutionThread`, `KeWaitForSingleObject`, `KeStallExecutionProcessor` and the wrappers record 0007 lists. A loop is a `for` or `while` with a braced body.
- The fate of a function is the scan's, by rule: **moves as it is** when it holds no Windows name and no Windows-only kernel call (I/O manager, power manager, process and object manager, work items, MDLs); **splits inside** when it holds one and also calls the core or a contract need; **stays** otherwise. The rule is mechanical: a function it puts in "moves" may still name a field of the host's structures (section 5), and the split functions were not read line by line.
- What was read in full for this note: the fourth to sixth moves' sources (`hcd_retry.c`, `hcd_quirk.c`, `hcd_dev.c`), record 0006's services, gaps and choices 1, 2, 6, 7 and 8, and record 0007. The six files' bodies were classified by the scan, with the survey's and record 0007's readings of them (the survey's section 2.3; record 0007's section 2.1).

The figures differ a little from record 0007's (it counts 260 waiting functions over seven files, the controller file `rdcu_hcd_ctl.c` among them, 230 in these six; this scan finds 229): the graphs differ in how a call through a macro and a static of the same name in two files are resolved. The function lists below are this scan's.

## 3. The files

| File (xHCI98; here `rdcu_` + the same name) | Lines | Functions | Move as they are (functions, function lines) | Split inside (functions, lines) | Stay (functions, lines) | Wait, directly or through a callee | Loops whose body waits directly (loops in functions) | Loops around a waiting call (loops in functions; functions not stopping on `hcdHalted`) |
|---|---|---|---|---|---|---|---|---|
| `src/hcd_enum.c` | 8844 | 191 | 191, 6990 | 0, 0 | 0, 0 | 75 | 12 (11) | 39 (19; 9) |
| `src/hcd_hub.c` | 2013 | 46 | 46, 1569 | 0, 0 | 0, 0 | 24 | 3 (3) | 11 (8; 8) |
| `src/hcd_sshub.c` | 827 | 16 | 16, 646 | 0, 0 | 0, 0 | 10 | 1 (1) | 1 (1; 1) |
| `src/hcd_bot.c` | 842 | 23 | 22, 698 | 0, 0 | 1, 9 | 6 | 2 (2) | 0 (0; 0) |
| `src/hcd_cfg.c` | 7760 | 165 | 140, 4595 | 15, 1314 | 10, 180 | 72 | 0 (0) | 31 (23; 23) |
| `src/hcd_susp.c` | 4339 | 130 | 93, 2114 | 30, 1160 | 7, 98 | 42 | 18 (15) | 14 (11; 8) |
| **The six** | 24625 | 571 | 508, 16612 | 45, 2474 | 18, 287 | 229 | 36 (32) | 96 (62; 49) |

| File | Functions that move as they are, as source line spans (a span runs from its first function's name to its last one's closing brace; the comments between go with them) |
|---|---|
| `src/hcd_enum.c` | 118-8844 |
| `src/hcd_hub.c` | 90-2013 |
| `src/hcd_sshub.c` | 73-827 |
| `src/hcd_bot.c` | 56-114, 129-842 |
| `src/hcd_cfg.c` | 129-138, 426-437, 613-2164, 2472-2725, 2762-2960, 3232-3517, 3782-7028, 7182-7281, 7348-7566 |
| `src/hcd_susp.c` | 78-168, 182-354, 426-439, 553-559, 592-611, 670-687, 724-750, 799-867, 988-1003, 1043-1071, 1133-2660, 2771-2821, 3193-3201, 3302-3322, 3353-3596, 3765-3854, 4113-4147, 4257-4338 |

| File | Function | Source lines | Fate | Windows names it holds |
|---|---|---|---|---|
| `bot.c` | `hcdBotMdlBytes` | 119-127 | stays | `MmGetMdlByteCount`, `PMDL` |
| `cfg.c` | `hcdCfgUrbOf` | 93-103 | stays | `IOCTL_INTERNAL_USB_SUBMIT_URB`, `IoGetCurrentIrpStackLocation`, `PIO_STACK_LOCATION`, `PIRP`, `PURB` |
| `cfg.c` | `hcdCfgHeldHandle` | 108-123 | stays | `PURB`, `URB_FUNCTION_RESET_PIPE` |
| `cfg.c` | `HcdCfgQueue` | 142-226 | splits | `IoMarkIrpPending`, `PIRP`, `PURB`, `STATUS_NO_SUCH_DEVICE`, `STATUS_PENDING`, `STATUS_UNSUCCESSFUL`, `URB_FUNCTION_ABORT_PIPE`, `URB_FUNCTION_SELECT_CONFIGURATION` |
| `cfg.c` | `HcdCfgDeviceQueuedLocked` | 230-246 | stays | `IRP`, `PIRP` |
| `cfg.c` | `hcdCfgComplete` | 250-276 | splits | `IoCompleteRequest`, `PIRP`, `PURB`, `STATUS_CANCELLED`, `STATUS_NO_SUCH_DEVICE`, `STATUS_UNSUCCESSFUL` |
| `cfg.c` | `hcdCfgDeferredHas` | 291-302 | stays | `PIRP` |
| `cfg.c` | `hcdCfgDeferCancel` | 306-322 | splits | `IoReleaseCancelSpinLock`, `PDEVICE_OBJECT`, `PIRP` |
| `cfg.c` | `hcdCfgDefer` | 328-354 | splits | `IoSetCancelRoutine`, `PIRP` |
| `cfg.c` | `hcdCfgDeferredTake` | 359-384 | stays | `IRP`, `IoSetCancelRoutine`, `PIRP` |
| `cfg.c` | `HcdCfgFlushPdoDeferred` | 394-422 | splits | `IRP`, `IoSetCancelRoutine`, `PIRP` |
| `cfg.c` | `hcdCfgHoldUnreadable` | 450-481 | splits | `PIRP`, `PURB`, `URB_FUNCTION_ABORT_PIPE` |
| `cfg.c` | `hcdCfgTakeDevice` | 487-506 | splits | `IRP`, `PIRP` |
| `cfg.c` | `HcdCfgFlushDevice` | 511-528 | stays | `IRP`, `PIRP` |
| `cfg.c` | `HcdCfgFailDevice` | 540-560 | splits | `IRP`, `PIRP` |
| `cfg.c` | `HcdCfgShutFlush` | 573-604 | splits | `IRP`, `PIRP` |
| `cfg.c` | `hcdCfgNeedLength` | 2175-2181 | stays | `USBD_INTERFACE_INFORMATION`, `USBD_PIPE_INFORMATION` |
| `cfg.c` | `hcdCfgSelectOnce` | 2183-2448 | splits | `PURB`, `USBD_INTERFACE_INFORMATION`, `USBD_PIPE_HANDLE`, `USBD_PIPE_INFORMATION`, `_URB_SELECT_CONFIGURATION` |
| `cfg.c` | `hcdCfgSelect` | 2454-2463 | stays | `PURB` |
| `cfg.c` | `hcdCfgSwitchAnswer` | 2729-2749 | stays | `USBD_PIPE_HANDLE` |
| `cfg.c` | `hcdCfgSelectInterface` | 3010-3221 | splits | `PURB`, `USBD_INTERFACE_INFORMATION`, `USBD_PIPE_INFORMATION`, `_URB_SELECT_INTERFACE` |
| `cfg.c` | `hcdCfgSelectFunction` | 3541-3770 | splits | `PURB`, `USBD_INTERFACE_INFORMATION`, `USBD_PIPE_INFORMATION`, `_URB_SELECT_CONFIGURATION` |
| `cfg.c` | `hcdCfgStaticStreams` | 7041-7126 | splits | `PURB` |
| `cfg.c` | `hcdCfgStreamsRequest` | 7132-7174 | splits | `IOCTL_XHCI98_OPEN_STREAMS`, `IoCompleteRequest`, `IoGetCurrentIrpStackLocation`, `PIRP`, `STATUS_DEVICE_BUSY`, `STATUS_INSUFFICIENT_RESOURCES`, `STATUS_INVALID_PARAMETER`, `STATUS_NOT_SUPPORTED`, `STATUS_NO_SUCH_DEVICE`, `STATUS_UNSUCCESSFUL` |
| `cfg.c` | `hcdCfgRetryContended` | 7296-7337 | stays | `IOCTL_INTERNAL_USB_RESET_PORT`, `IRP`, `IoGetCurrentIrpStackLocation`, `PIRP`, `PURB` |
| `cfg.c` | `HcdCfgService` | 7574-7760 | splits | `IOCTL_XHCI98_CLOSE_STREAMS`, `IOCTL_XHCI98_OPEN_STREAMS`, `IRP`, `IoGetCurrentIrpStackLocation`, `PIRP`, `PURB` |
| `susp.c` | `hcdSuspPdo` | 171-175 | stays | `PDEVICE_OBJECT` |
| `susp.c` | `hcdSuspCompletePower` | 379-405 | splits | `IoCompleteRequest`, `PIRP`, `POWER_STATE`, `PoSetPowerState`, `PoStartNextPowerIrp`, `PowerDeviceD0` |
| `susp.c` | `hcdSuspCompleteWake` | 408-415 | splits | `IoCompleteRequest`, `PIRP`, `PoStartNextPowerIrp` |
| `susp.c` | `hcdSuspReportD0` | 444-466 | splits | `POWER_STATE`, `PoSetPowerState`, `PowerDeviceD0` |
| `susp.c` | `hcdSuspTake` | 483-492 | stays | `PIRP` |
| `susp.c` | `hcdSuspDoneComplete` | 564-588 | splits | `PIRP` |
| `susp.c` | `hcdSuspDoneExit` | 616-625 | splits | `PsTerminateSystemThread` |
| `susp.c` | `hcdSuspDoneThread` | 634-667 | splits | `IRP` |
| `susp.c` | `hcdSuspDoneCreate` | 692-715 | splits | `HANDLE`, `ObReferenceObjectByHandle`, `PsCreateSystemThread`, `ZwClose` |
| `susp.c` | `hcdSuspDoneJoin` | 760-788 | splits | `ObDereferenceObject`, `ObReferenceObjectByHandle`, `ZwClose` |
| `susp.c` | `hcdSuspDefer` | 877-891 | splits | `PIRP` |
| `susp.c` | `hcdSuspFinishT` | 894-919 | stays | `STATUS_NOT_SUPPORTED` |
| `susp.c` | `hcdSuspFinish` | 921-945 | stays | `STATUS_NOT_SUPPORTED` |
| `susp.c` | `hcdSuspClaimWakes` | 955-984 | splits | `IoSetCancelRoutine`, `PIRP` |
| `susp.c` | `hcdSuspITake` | 1028-1037 | stays | `PIRP` |
| `susp.c` | `hcdSuspIdleStatus` | 1074-1085 | stays | `STATUS_CANCELLED`, `STATUS_POWER_STATE_INVALID` |
| `susp.c` | `hcdSuspIdleTriggerLocked` | 1095-1121 | splits | `IoSetCancelRoutine`, `PIRP` |
| `susp.c` | `HcdSuspCfgExit` | 2674-2762 | splits | `IoSetCancelRoutine`, `PIRP` |
| `susp.c` | `hcdSuspWakeCancelWork` | 2827-2836 | stays | `IoGetCurrentIrpStackLocation`, `PIRP`, `STATUS_CANCELLED` |
| `susp.c` | `hcdSuspWakeCancel` | 2848-2874 | splits | `ExInitializeWorkItem`, `ExQueueWorkItem`, `IoReleaseCancelSpinLock`, `PDEVICE_OBJECT`, `PIRP` |
| `susp.c` | `HcdSuspPdoSetPower` | 2884-2973 | splits | `IoGetCurrentIrpStackLocation`, `IoMarkIrpPending`, `PIO_STACK_LOCATION`, `PIRP`, `PoSetPowerState`, `PoStartNextPowerIrp`, `PowerDeviceD0`, `PowerDeviceD3`, `STATUS_PENDING` |
| `susp.c` | `HcdSuspPdoWaitWake` | 2983-3075 | splits | `IoGetCurrentIrpStackLocation`, `IoMarkIrpPending`, `IoSetCancelRoutine`, `PIO_STACK_LOCATION`, `PIRP`, `PoStartNextPowerIrp`, `STATUS_CANCELLED`, `STATUS_DEVICE_BUSY`, `STATUS_INVALID_DEVICE_STATE`, `STATUS_NOT_SUPPORTED`, `STATUS_NO_SUCH_DEVICE`, `STATUS_PENDING` |
| `susp.c` | `HcdSuspPdoCaps` | 3079-3102 | splits | `DEVICE_POWER_STATE`, `PowerDeviceUnspecified` |
| `susp.c` | `hcdSuspSlotFinish` | 3107-3122 | splits | `STATUS_CANCELLED` |
| `susp.c` | `hcdSuspSlotCloseLocked` | 3130-3154 | splits | `IoSetCancelRoutine`, `PIRP` |
| `susp.c` | `HcdSuspPdoClose` | 3162-3188 | splits | `STATUS_CANCELLED`, `STATUS_NO_SUCH_DEVICE` |
| `susp.c` | `HcdSuspPdoReopen` | 3210-3293 | splits | `POWER_STATE`, `PoSetPowerState`, `PowerDeviceD0` |
| `susp.c` | `HcdSuspUnlinkFinish` | 3326-3342 | splits | `STATUS_CANCELLED`, `STATUS_NO_SUCH_DEVICE` |
| `susp.c` | `hcdSuspIdleCancel` | 3609-3648 | splits | `IoReleaseCancelSpinLock`, `PDEVICE_OBJECT`, `PIRP`, `STATUS_CANCELLED` |
| `susp.c` | `HcdSuspIdleSubmit` | 3659-3711 | splits | `IoMarkIrpPending`, `IoSetCancelRoutine`, `PIRP`, `STATUS_CANCELLED`, `STATUS_DEVICE_BUSY`, `STATUS_NO_SUCH_DEVICE`, `STATUS_PENDING` |
| `susp.c` | `HcdSuspIdleSystem` | 3720-3746 | splits | `SYSTEM_POWER_STATE` |
| `susp.c` | `hcdSuspCbClaim` | 3864-3928 | splits | `IoSetCancelRoutine`, `PIRP`, `STATUS_CANCELLED` |
| `susp.c` | `hcdSuspCbReturned` | 3939-4001 | splits | `IoSetCancelRoutine`, `PIRP`, `STATUS_CANCELLED` |
| `susp.c` | `hcdSuspCbThread` | 4014-4079 | splits | `PsTerminateSystemThread`, `STATUS_CANCELLED` |
| `susp.c` | `hcdSuspCbExitWait` | 4086-4104 | splits | `ObDereferenceObject` |
| `susp.c` | `hcdSuspCbDetach` | 4155-4187 | splits | `IoSetCancelRoutine`, `PIRP`, `STATUS_CANCELLED` |
| `susp.c` | `HcdSuspCbStart` | 4196-4245 | splits | `HANDLE`, `PsCreateSystemThread`, `STATUS_INSUFFICIENT_RESOURCES`, `ZwClose` |

"Wait" counts the functions that wait, directly or through a callee. Of the 18 functions that stay, ten are the configuration's IRP and URB plumbing (`hcdCfgUrbOf`, `hcdCfgHeldHandle`, `HcdCfgDeviceQueuedLocked`, `hcdCfgDeferredHas`, `hcdCfgDeferredTake`, `HcdCfgFlushDevice`, `hcdCfgNeedLength`, `hcdCfgSelect`, `hcdCfgSwitchAnswer`, `hcdCfgRetryContended`), seven the suspend executor's IRP and power plumbing, and one Bulk-Only's MDL length (`hcdBotMdlBytes`). The 45 that split hold controller logic and an IRP, a URB, a power state or a system thread in one body: the URB-facing parts of SELECT_CONFIGURATION, SELECT_INTERFACE and the streams requests in `rdcu_hcd_cfg.c` (survey Q8 keeps the URB translation here), the deferred IRP queues of a device, and in `rdcu_hcd_susp.c` the PDO's power IRPs, the wait-wake and idle IRPs with their cancel routines, and the suspend executor's own threads (`hcdSuspDoneThread`, `hcdSuspCbThread` and their creation and joins), which record 0007 keeps on the Windows side. Each such function splits at its IRP: the host keeps the IRP's queueing, cancel routine and completion; the decision under the controller lock moves (the survey's risk "Work inside a lock hold" applies: a cancel routine is set and an IRP marked pending inside a hold in `hcdSuspIdleTriggerLocked`, `hcdSuspSlotCloseLocked`, `HcdSuspPdoWaitWake` and `HcdCfgQueue`, and taking them out reorders them against the state change beside them).

### 3.1 The recount under choices A, H and I

The tables above are the scan's, by its mechanical rule. Record 0006's reading of choices A, H and I, adopted for the work, open to the maintainers (its section "The executor move's choices, A to I"; section 8 below), changes where the boundary falls, and 508 / 45 / 18 is not it. Recounted by reading the functions those choices touch and the 45 the scan split, in this tree's `rdcu_hcd_*.c` at commit `1d16fa9` (their line numbers; for `rdcu_hcd_enum.c` one line more than the source lines above, the others the same). The rule read:

- **A:** the core's state is its own, allocated apart; the host's records stay the host's. A function that reads or writes a host-only record or field (the PDO record `HCD_DEVICE_PDO` and its power, idle and wake state; the IRP lists `SlowIrps`, `SlowDeferred`, a pipe's `Waiting` and the done list; a transfer's MDL) cannot move as it is. It **splits** where it also holds controller logic, and **stays** where its state is all the host's, its reads of core state then explicit accessors and the core's pure decisions it calls (`XhciSusp*`, `XhciPipe*`, already in the candidate) called across. A test of `dev->Pdo` for presence only, or the PDO's group read where the device's own `PdoGroup` holds the same value, is a **pinned edit** of a function that still moves whole.
- **H:** the four Windows version checks stay with the threads they serve.
- **I:** the completion workers, the callback lifetimes and the abandoned list stay host-side, with every function that creates, parks, grows, kicks, joins or drains them; `hcdRkeepFlags` splits at its `PdoListLock` read.

| File | Move whole (functions, lines) | Split (functions, lines) | Stay (functions, lines) |
|---|---|---|---|
| `rdcu_hcd_enum.c` | 190, 6879 | 1, 112 | 0, 0 |
| `rdcu_hcd_hub.c` | 46, 1569 | 0, 0 | 0, 0 |
| `rdcu_hcd_sshub.c` | 16, 646 | 0, 0 | 0, 0 |
| `rdcu_hcd_bot.c` | 18, 586 | 1, 87 | 4, 34 |
| `rdcu_hcd_cfg.c` | 134, 4173 | 10, 1428 | 21, 488 |
| `rdcu_hcd_susp.c` | 43, 807 | 15, 720 | 72, 1845 |
| **The six** | **447, 14660** | **27, 2347** | **97, 2367** |

The same scan of this tree gives the table above's 508 (16,613 lines), 45 (2,474) and 18 (287). 99 functions change class: 41 from whole to stay, 20 from whole to split, 38 from split to stay; none becomes whole. 13 functions stay whole with a pinned edit. The suspend executor moves least: its per-function power state (`PwrState`, `PwrWanted`, `PwrIrp`, `WaitWakeIrp`, `FwArmed`, the idle slot and entry) is in the PDO record, so the decisions that read it split there and the PDO's power, wake and idle dispatch stays the host's. Moving those fields into a core record per function, the PDO keeping a pointer to it, would return most of the suspend splits to whole functions with pinned edits; that is a choice for the state structure's sub-step (section 7, step 3), not taken here.

**Whole to split (20).**

| Function (lines) | Why | Where the cut falls, and what crosses it |
|---|---|---|
| enum `hcdRkeepFlags` (6400-6511) | I | The PDO walk under `PdoListLock` (6489-6509) is the host's; the rest the core's. Crosses: the STARTED, SUSPENDED and BUSY flags the walk yields. |
| bot `HcdBotXferEnd` (267-353) | A | The MDL's flags in the short-IN trace (344-349) and the buffer's bytes (through the three stays below) are the host's. Crosses: a CPU address of the answer's bytes (record 0006's `xbuf_map`, G18) and the trace word. |
| cfg `hcdCfgPipeBusyOne` (5258-5271) | A | The pipe's `Waiting` IRP list (5264). Crosses: whether IRPs wait. |
| cfg `hcdCfgCancelPipe` (5735-5923) | A | The held records completed onto the done list (5771-5788), the completion hand-off. Crosses: each cancelled transfer, by its callback (choice 1 as adopted). |
| cfg `hcdCfgStreamsOpen` (6733-6913) | A | `HcdPdoOwnsPipe` (6755) and the PDO's speed class (6782). Crosses: whether the function owns the pipe; the class. |
| cfg `hcdCfgStreamsCloseHandle` (7009-7028) | A | `HcdPdoOwnsPipe` (7017). Crosses: as above. |
| susp `hcdSuspServes` (198-218) | A | The PDO's presence, hub flag, chain length and speed class (206-217). Crosses: those four reads. |
| susp `hcdSuspArmedAll` (245-256) | A | The PDOs' `FwArmed` union (251-253). Crosses: the union. |
| susp `hcdSuspFwNote` (274-314) | A | The PDOs' ownership masks (286-292). Crosses: the masks, in chain order. |
| susp `hcdSuspClaimDue` (988-1003) | A | The WAIT_WAKE claim (996), into the host's taken list. Crosses: the watermark; the count claimed. |
| susp `hcdSuspIdleEndLocked` (1133-1151) | A | Both PDO walks (1139-1150). Crosses: whether a callback runs; the episode's settlement asked. |
| susp `hcdSuspIdleOwnD0Locked` (1156-1163) | A | The PDO's idle trigger (1159). Crosses: the trigger. |
| susp `hcdSuspIdleBatchLocked` (1190-1239) | A | The PDO reads and each PDO's entry queued (1203-1216, 1224-1236). Crosses: the functions' idle inputs; the batch number and epoch. |
| susp `hcdSuspSsArm` (1584-1633) | A | The PDOs' `ArmNow` and `FwArmed`, read and written (1599-1628). Crosses: per function, the interfaces to arm and those armed. |
| susp `hcdSuspSsDisarm` (1641-1662) | A | The PDOs' `FwArmed` (1647-1657). Crosses: as above. |
| susp `hcdSuspEndLocked` (1986-2031) | A | The claims (2003, 2018), the functions' read for the latch (2021), the episode's end (2029). Crosses: the claim counts; the functions' state. |
| susp `hcdSuspRun` (2039-2206) | A | The functions' read (2021) and the claims' completion and undeferral after the hold; the PDO group in its notes and cycle (2167, 2196) a pinned edit to `dev->PdoGroup`. Crosses: the functions' state; the taken lists. |
| susp `hcdSuspDecideOne` (2217-2356) | A | The functions' read and the writes back (`WokeHold`, `ArmNow`, `PwrState`), the D-IRP claims (2278-2320), the callback thread's kick (2349). Crosses: the functions' state in and out; the claims. |
| susp `hcdSuspSample` (2410-2438) | A | The wake claim and its completion (2422-2427); the group a pinned edit. Crosses: the claim. |
| susp `HcdSuspDeviceInit` (2567-2575) | A | The deferred IRP list's initialization (2570). Crosses: nothing but the call. |

**Whole to stay (41).** For A: bot `hcdBotReqBytes`, `hcdBotXferBytes`, `hcdBotXferBytesCopy` (a client buffer reached through its MDL: the host's, `xbuf_map`); cfg `HcdCfgUndefer` (the slow IRP list), `hcdCfgHandle` (a `USBD_CONFIGURATION_HANDLE` made from the PDO); susp `hcdSuspChainLength`, `hcdSuspSs`, `hcdSuspOwn`, `hcdSuspRead` (reads of the PDO chain), `hcdSuspReportEnter`, `hcdSuspReportLeave` (the PDO's power-report flag, ordering `PoSetPowerState`), `hcdSuspIFinish`, `hcdSuspIFinishT` (idle IRP completion and hand-off), `hcdSuspIdleDetachLocked` (the PDO's idle entry), `hcdSuspRemoteWake`, `hcdSuspPdoEligible`, `hcdSuspPdoWasEligible`, `hcdSuspSiblingD0` (reads of a PDO for its dispatch), `HcdSuspPdoRundown`, `HcdSuspUnlinkLocked`, `HcdSuspIdleRundown`, `HcdSuspQemuStopNote` (a PDO's teardown and its note). For H: susp `hcdSuspWakeOff9x` (a Windows 98 choice, called only by the PDO's dispatch). For I: susp `hcdSuspDoneNow` (the workers' clock; choice G), `hcdSuspDoneKickLocked`, `hcdSuspDoneAlloc`, `hcdSuspDoneNew`, `hcdSuspDoneGrowStep`, `hcdSuspGrowThread`, `HcdSuspDoneStart`, `HcdSuspDoneDrain` (the completion workers), `HcdSuspSettleStale`, `HcdSuspSettleLatched` (claims handed to the workers inside their hold count, under `PdoListLock`), `hcdSuspCbKick`, `hcdSuspCbMove`, `hcdSuspCbAbandon`, `hcdSuspCbPhase`, `hcdSuspCbJoin`, `HcdSuspCbStop` (the callback thread's lifetime), `HcdSuspDriverInit`, `HcdSuspDriverUnload` (the abandoned list).

**The 45 the scan split, each read.** 7 still split; 38 stay.

| Function (lines) | Now | Where the cut falls, and what crosses it |
|---|---|---|
| cfg `HcdCfgQueue` (142-226) | stays (A) | No cut: the IRP's admission and queueing are the host's. What it reads of the core under the controller lock (151-223: the containment's `Unreadable`, `dev->Gone`, `ShutLatched`, the lookup `hcdCfgHeldEndpoint`; `dev->BotLatch` written) becomes accessors. |
| cfg `hcdCfgComplete` (250-276) | stays (A) | No cut: the IRP's completion; the core's status maps (`XhciPipeNtStatus`, `XhciPipeUsbdIsCancel`) called across. |
| cfg `hcdCfgDeferCancel` (306-322) | stays (A) | No cut: a cancel routine; the controller lock taken to unlink from the device's deferred list. |
| cfg `hcdCfgDefer` (328-354) | stays (A) | No cut: the deferral and its cancel routine; one counter (`SuspSlowDeferred`, 342) an accessor. |
| cfg `HcdCfgFlushPdoDeferred` (394-422) | stays (A) | No cut: the PDO's teardown; nothing of the core but the lock. |
| cfg `hcdCfgHoldUnreadable` (450-481) | stays (A) | No cut: a URB parked on its PDO; the endpoint lookup (473) an accessor. |
| cfg `hcdCfgTakeDevice` (487-506) | stays (A) | No cut: IRP lists only. |
| cfg `HcdCfgFailDevice` (540-560) | stays (A) | No cut: IRP completions; one note (558) through the core's log. |
| cfg `HcdCfgShutFlush` (573-604) | stays (A) | No cut: IRP lists; the core's slot table walked under the lock (585-589), an accessor. |
| cfg `hcdCfgSelectOnce` (2183-2448) | splits | The URB's checks and its interface list (2209-2232, 2283-2318), each pipe's answer into the URB (2350-2354) and the handle (2255, 2443) are the host's; the deconfigure and the descriptor's copy (2236-2275), each pipe's opening (2331-2348) and the Configure Endpoint with its rollback (2359-2441) the core's. The URB walk and the pipe opening share one loop, so the cut is not one line: the host turns the URB's list into a neutral request first and writes the answers after. Crosses: the configuration descriptor; per interface its number and alternate; per pipe its parameters and handle; one status. |
| cfg `hcdCfgSelectInterface` (3010-3221) | splits | The URB, its configuration handle and the function's mask checked (3045-3098) and the interface's answer (3212-3216) are the host's; the switch (3103-3200) the core's. The switch record keeps pointers into the URB's pipe information (`sw.Info`, 3157), which the answer writes: they become a neutral answer array. Crosses: interface and alternate, the function's mask, the composite record, the pipes' answers, one status. |
| cfg `hcdCfgSelectFunction` (3541-3770) | splits | The URB's interface list and the PDO's mask (3575-3655), the answers (3720-3726) and the handle (3766) are the host's; the function's close or unconfigure (3658-3673) and the switch (3679-3765) the core's; `sw.Info` as above. Crosses: the interfaces asked, the function's mask and first interface, the answers, one status. |
| cfg `hcdCfgStaticStreams` (7041-7126) | splits | The URB decoded (7057-7082), the usbdx notes (7103-7123) and the status (7125) are the host's; the streams' open or close the core's. Crosses: the pipe, the stream count, the answer. |
| cfg `hcdCfgStreamsRequest` (7132-7174) | splits | The IOCTL's argument (7140) and the status and completion (7147-7172) are the host's; the open or close (7142-7144) the core's. Crosses: as above. |
| cfg `HcdCfgService` (7574-7760) | splits | The slow IRP queue (7613-7625, 7662-7664), the dispatch by URB function (7682-7754), the function's mask (7649-7655), `HcdPdoOwnsPipe` (7723) and the completion (7758) are the host's; the releases owed (7591, 7638-7661) and the operations called (select, abort, reset, port reset) the core's. Crosses: the device, the function's mask, the pipe, one status. |
| susp `hcdSuspCompletePower` (379-405) | stays (A) | No cut: a power IRP's completion. |
| susp `hcdSuspCompleteWake` (408-415) | stays (A) | No cut: a WAIT_WAKE's completion. |
| susp `hcdSuspReportD0` (444-466) | stays (A) | No cut: the PDO's power slot read under the controller lock, then `PoSetPowerState`. |
| susp `hcdSuspDoneComplete` (564-588) | stays (I) | No cut: a worker's completion. |
| susp `hcdSuspDoneExit` (616-625) | stays (H, I) | No cut: a worker's exit, its version check. |
| susp `hcdSuspDoneThread` (634-667) | stays (I) | No cut: a worker under `SuspDoneLock`. |
| susp `hcdSuspDoneCreate` (692-715) | stays (H, I) | No cut: a worker's creation, its version check. |
| susp `hcdSuspDoneJoin` (760-788) | stays (I) | No cut: a worker's join. |
| susp `hcdSuspDefer` (877-891) | stays (I) | No cut: an IRP handed to the workers. |
| susp `hcdSuspClaimWakes` (955-984) | stays (A) | No cut: its state is the PDOs' (`WaitWakeIrp`, `WakeStamp`, `PwrState`, `WokeHold`); the core's `XhciSuspWakeClaims` and `XhciSuspClaim` called across; the executor calls it across. |
| susp `hcdSuspIdleTriggerLocked` (1095-1121) | stays (A) | No cut: the PDO's idle slot; `XhciSuspIdleSettle` called across. |
| susp `HcdSuspCfgExit` (2674-2762) | splits | The GetStatus reads of each function's first interface and the masks written (2694-2742) are the core's; the PDO walk claiming the WAIT_WAKEs no wake function keeps (2743-2754) and their completion (2756) the host's. Crosses: the capable mask; the taken list. |
| susp `hcdSuspWakeCancel` (2848-2874) | stays (A) | No cut: a cancel routine. |
| susp `HcdSuspPdoSetPower` (2884-2973) | stays (A) | No cut: the power IRP's dispatch; its reads of `dev->Susp.State`, `PowerDown`, `ShutLatched` and `PowerEpoch` (2923-2950) become accessors; `XhciSuspAdmit` and the split `hcdSuspIdleOwnD0Locked` called across. |
| susp `HcdSuspPdoWaitWake` (2983-3075) | stays (A) | No cut: the WAIT_WAKE's dispatch; `FwCapable` and `WakeSeq` (3023-3034) accessors. |
| susp `HcdSuspPdoCaps` (3079-3102) | stays (A) | No cut: the capabilities' power half; `XhciSuspCaps` called across. |
| susp `hcdSuspSlotFinish` (3107-3122) | stays (A) | No cut: completions after a slot's close. |
| susp `hcdSuspSlotCloseLocked` (3130-3154) | stays (A) | No cut: the PDO's slot claimed and closed. |
| susp `HcdSuspPdoClose` (3162-3188) | stays (A) | No cut: the PDO's teardown. |
| susp `HcdSuspPdoReopen` (3210-3293) | stays (A) | No cut: the PDO's START; `dev->Susp.State`, `PowerDown` and `SuspOn` (3249-3263) accessors. |
| susp `HcdSuspUnlinkFinish` (3326-3342) | stays (A, I) | No cut: claims handed to the workers. |
| susp `hcdSuspIdleCancel` (3609-3648) | stays (A) | No cut: a cancel routine; the split `hcdSuspIdleEndLocked` called across. |
| susp `HcdSuspIdleSubmit` (3659-3711) | stays (A) | No cut: the idle IRP's dispatch; `XhciSuspIdleSubmit` called across. |
| susp `HcdSuspIdleSystem` (3720-3746) | stays (A) | No cut: a system power IRP's publication. |
| susp `hcdSuspCbClaim` (3864-3928) | stays (I) | No cut: the callback thread's claim. |
| susp `hcdSuspCbReturned` (3939-4001) | stays (I) | No cut: the callback's return. |
| susp `hcdSuspCbThread` (4014-4079) | stays (H, I) | No cut: the callback thread, its version check. |
| susp `hcdSuspCbExitWait` (4086-4104) | stays (I) | No cut: its join. |
| susp `hcdSuspCbDetach` (4155-4187) | stays (I) | No cut: its detachment. |
| susp `HcdSuspCbStart` (4196-4245) | stays (H, I) | No cut: its creation, its version check. |

**Whole, with a pinned edit (13).** `dev->Pdo` tested for presence only, read as a core flag the presentation upcalls keep (set when `dev_present` succeeds, cleared at `dev_absent`): enum `hcdEp0Removed`, `hcdEp0Late`, `HcdEnumFailAlone`, `hcdCreateLate`, `hcdCycleOwns`, `hcdRunAbandoned`, `hcdHoldResolve`, `hcdSlotFatalService`, `hcdCycleService`; cfg `hcdCfgFault`, `hcdCfgRestore`. The PDO's `Group` read where the device's `PdoGroup` holds it: susp `HcdSuspHubSample`, `HcdSuspSsHubSample`.

Record 0007's certain changes in section 6 follow: of the 23 loops' functions counted there as the executor's, `hcdSuspReportEnter` and `HcdSuspPdoReopen` now stay, so 21 are the executor's.

## 4. What the moving code calls, and the service of each

### 4.1 Kernel names

Every kernel name in the six files, with the functions holding it by file and by fate. A name in a function that stays is listed for completeness.

| Kernel name | Functions holding it (file, fate) | Contract service |
|---|---|---|
| `KeDelayExecutionThread` | 23 (bot moves 2, cfg moves 1, enum moves 9, hub moves 1, sshub moves 1, susp moves 6, susp splits 3) | sleep |
| `KeAcquireSpinLock` | 21 (enum moves 1, susp moves 11, susp splits 9) | host locks: PdoListLock (hcdRkeepFlags), SuspDoneLock and cb->Lock (the suspend executor), which record 0006 proposes stay host-side |
| `KeReleaseSpinLock` | 21 (enum moves 1, susp moves 11, susp splits 9) | as KeAcquireSpinLock |
| `InterlockedDecrement` | 20 (cfg splits 4, susp moves 5, susp splits 11) | atomic_add (G1, proposed) |
| `KeWaitForSingleObject` | 17 (enum moves 7, hub moves 3, susp moves 3, susp splits 4) | event_wait; with a zero time on a local timer, a clock_ms deadline read |
| `InterlockedIncrement` | 16 (cfg splits 2, enum moves 1, susp moves 6, susp splits 7) | atomic_add (G1, proposed) |
| `KeSetTimer` | 13 (enum moves 8, hub moves 3, susp moves 2) | as KeInitializeTimer |
| `KeInitializeTimer` | 12 (enum moves 7, hub moves 3, susp moves 2) | none needed: the local timer becomes a clock_ms deadline |
| `IoSetCancelRoutine` | 12 (cfg splits 2, cfg stays 1, susp splits 9) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `KeCancelTimer` | 11 (enum moves 6, hub moves 3, susp moves 2) | as KeInitializeTimer |
| `KeSetEvent` | 11 (bot moves 1, enum moves 4, susp moves 4, susp splits 2) | event_set |
| `InterlockedExchange` | 7 (enum moves 2, susp moves 3, susp splits 2) | atomic_xchg (G1, proposed) |
| `IoGetCurrentIrpStackLocation` | 7 (cfg splits 2, cfg stays 2, susp splits 2, susp stays 1) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `KeClearEvent` | 5 (enum moves 5) | event_reset, under the lock (G2, proposed) |
| `IoMarkIrpPending` | 4 (cfg splits 1, susp splits 3) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `IoCompleteRequest` | 4 (cfg splits 2, susp splits 2) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `PoSetPowerState` | 4 (susp splits 4) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `PoStartNextPowerIrp` | 4 (susp splits 4) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `IoIsWdmVersionAvailable` | 4 (susp splits 4) | host identity: a setting or a capability at start (G12, proposed) |
| `KeQuerySystemTime` | 3 (cfg moves 1, enum moves 1, susp moves 1) | clock_ms where an interval is taken; a system time otherwise (no service) |
| `IoReleaseCancelSpinLock` | 3 (cfg splits 1, susp splits 2) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `ZwClose` | 3 (susp splits 3) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `KeInitializeSpinLock` | 3 (susp moves 2, susp splits 1) | as KeAcquireSpinLock |
| `PsTerminateSystemThread` | 2 (susp splits 2) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `KeInitializeEvent` | 2 (susp moves 1, susp splits 1) | event_init |
| `ObReferenceObjectByHandle` | 2 (susp splits 2) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `PsCreateSystemThread` | 2 (susp splits 2) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `ObDereferenceObject` | 2 (susp splits 2) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `MmGetMdlByteCount` | 1 (bot stays 1) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `KeStallExecutionProcessor` | 1 (susp moves 1) | stall (record 0007: hcdSuspHold becomes a sleep that never ends early) |
| `ExInitializeWorkItem` | 1 (susp splits 1) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |
| `ExQueueWorkItem` | 1 (susp splits 1) | none: Windows-only (IRP, power, threads, objects, work items, MDL); stays with the host |

`LARGE_INTEGER` is named in 42 functions, each for a relative due time (`HcdRelativeMs`) or a time read: it goes with the timers and the clock above. `KTIMER` (10 functions) is a local deadline timer with no DPC, a `clock_ms` deadline under the contract.

### 4.2 Every need outside the six files, by contract service

Each call the moving and splitting functions make out of the six files, grouped by the service or rule of record 0006 that answers it. "Base" is a service of the record's first form (its tables of services and entries), on which every move rests; "decided" a gap or choice the maintainers have answered; "proposed" a gap drafted and not answered; "open" a choice still open.

| Need, as the moving code calls it | Functions (by file) | Contract service or rule | State in record 0006 |
|---|---|---|---|
| `HcdInjEpState`, `HcdInjSelectConfigure`, `HcdInjRendezvous`, `HcdInjStartRelease`, `HcdInjCommand`, `HcdInjHangCommand`, ... | 21 (cfg 11, enum 8, hub 1, susp 1) | the hook table (G17, ctl_hooks) | decided |
| `HcdSerialHold` | 2 (bot 1, cfg 1) | dev_serial_hold (G15) | decided |
| `HcdSerialUnhold` | 2 (bot 1, cfg 1) | dev_serial_unhold (G15) | decided |
| `HcdSerialUnique` | 1 (enum 1) | dev_serial_hold, no hold (G15) | decided |
| `HcdRelativeMs`, `KeSetTimer`, `KeInitializeTimer`, `KeCancelTimer` | 37 (enum 17, susp 12, hub 5, bot 2, sshub 1) | clock_ms deadline | base |
| `KeDelayExecutionThread` | 23 (enum 9, susp 9, bot 2, hub 1, sshub 1, cfg 1) | sleep | base |
| `HcdThreadWake` | 23 (enum 11, susp 8, cfg 3, hub 1) | wake_work | base |
| `KeWaitForSingleObject` | 17 (enum 7, susp 7, hub 3) | event_wait, or clock_ms for a deadline read | base |
| `HcdPoolFree` | 16 (cfg 7, susp 6, enum 3) | mem_free | base |
| `HcdTolNow` | 13 (enum 10, bot 2, sshub 1) | clock_ms | base |
| `KeSetEvent` | 11 (susp 6, enum 4, bot 1) | event_set | base |
| `HcdPoolAlloc` | 9 (cfg 5, enum 2, susp 2) | mem_alloc | base |
| `HcdDmaStreamFree` | 5 (cfg 5) | dma_free | base |
| `HcdDrainPending`, `HcdCommandDrain` | 3 (enum 2, bot 1) | kick | base |
| `HcdSvcDmaNotStopped`, `HcdDmaStreamKeep` | 2 (enum 1, cfg 1) | dma_keep | base |
| `HcdDmaStreamAlloc` | 2 (cfg 2) | dma_alloc | base |
| `KeInitializeEvent` | 2 (susp 2) | event_init | base |
| `HcdWaitEvent` | 1 (enum 1) | event_wait | base |
| `KeStallExecutionProcessor` | 1 (susp 1) | stall | base |
| `HcdStrictAfter`, `HcdStrictForgetSlots`, `HcdStrictBefore`, `HcdQuirkLinkPadded`, `HcdRetryReleaseProved` | 6 (enum 6) | core (moved) | core |
| `InterlockedDecrement`, `InterlockedIncrement` | 27 (susp 21, cfg 5, enum 1) | atomic_add (G1) | proposed |
| `InterlockedExchange` | 7 (susp 5, enum 2) | atomic_xchg (G1) | proposed |
| `KeClearEvent` | 5 (enum 5) | event_reset under the lock (G2) | proposed |
| `HcdDevicePdoGone` | 4 (enum 4) | dev_absent (G15) | proposed |
| `IoIsWdmVersionAvailable` | 4 (susp 4) | host identity: settings or capabilities (G12) | proposed |
| `HcdDevicePdoCreate` | 2 (enum 2) | dev_present (G15) | proposed |
| `HcdDevicePdoExists` | 1 (enum 1) | dev_absent_done (G15) | proposed |
| `HcdDevicePdoRepresentFunctions` | 1 (enum 1) | dev_refunction (G15) | proposed |
| `HcdDevicePdoDormantAll` | 1 (enum 1) | dev_dormant_all (G15) | proposed |
| `HcdIoPipeResume`, `HcdIoPipePause`, `HcdIoDrainPipe`, `HcdIoDeferred`, `HcdIoPipeCancelAll`, `HcdStagePipeClose`, ... | 50 (cfg 33, enum 8, susp 4, bot 3, hub 2) | the transfer layer (choice 1, 2, 6; the survey's step 11) | open |
| `HcdSvcRequestResetWhy`, `HcdSvcRequestResetPlaced` | 22 (enum 14, cfg 6, hub 1, bot 1) | report_failed (choice 7) | open |
| `HcdTraceLocked`, `HcdTraceCapture`, `HcdTrace`, `HcdDevStopSettle`, `HcdDevRetryReplay` | 10 (cfg 10) | the device layer, rdcu_hcd_dev.c (survey step 7) | open |
| `HcdSvcWhyPlaceLocked` | 3 (enum 3) | the place recorder (moves with the reset request, choice 7) | open |
| `HcdPollPromoteLocked` | 1 (enum 1) | the poller (choice 5, G9 decided; its move is the survey's step 8) | open |
| `HcdPollPortsBusy` | 1 (enum 1) | the poller (survey step 8) | open |
| `HcdCtlProveDmaStopped` | 1 (enum 1) | the stop order (choice 8) | open |
| `KeQuerySystemTime` | 3 (enum 1, cfg 1, susp 1) | system time: no service | none |
| `KeReleaseSpinLock`, `KeInitializeSpinLock` | 24 (susp 23, enum 1) | a host lock | host |
| `KeAcquireSpinLock` | 21 (susp 20, enum 1) | a host lock (PdoListLock, SuspDoneLock, cb->Lock) | host |
| `HcdCompleteIrp` | 9 (susp 8, cfg 1) | Windows IRP | host |
| `HcdDoorService`, `XhciUsbdxGrantCheck`, `XhciUsbdxNoteStreams`, `XhciUsbdxNoteWanted`, `XhciUsbdxStreamsUsbd` | 3 (cfg 2, enum 1) | Windows-side layer (usbdx, door) | host |
| `HcdThreadEnd9x`, `HcdThreadReference` | 3 (susp 3) | host thread (Windows) | host |
| `HcdQuirkLinkNoOp` | 1 (enum 1) | host quirk test (device speed) | host |

The calls into the other files that are not services are the edges the survey named (its section 8.3, choice 1): the transfer layer (`rdcu_hcd_io.c`, `rdcu_hcd_stage.c`: 27 functions of io and 5 of stage called, 50 calling functions, 33 of them in cfg), the device layer (`rdcu_hcd_dev.c`), the reset request (`rdcu_hcd_svc.c`), the poller (`rdcu_hcd_poll.c`) and the stop order (`rdcu_hcd_ctl.c`). The hooks of the test build are 25 sites of 20 hooks in 21 functions (cfg 11, enum 8, hub 1, susp 1): `hcdCommandBusy`, `hcdCommandEx`, `hcdEpState`, `hcdEp0Late`, `hcdThreadControlQuiet`, `hcdPerform`, `hcdPortChanged`, `HcdEnumService`, `hcdHubEpState`, `hcdCfgSwitchRollback`, `hcdCfgSwitchConfigure`, `hcdCfgSetInterfaceOne`, `hcdCfgDeqReadBack`, `hcdCfgSetDequeueOne`, `HcdCfgQemuStreamResync`, `hcdCfgEpState`, `hcdCfgDeviceClearHalt`, `hcdCfgRecycleCode`, `hcdCfgReset`, `hcdCfgCancelPipe` and `hcdSuspEpState`; under "A hook table in the core" (maintainers) the table is built with this move. Four of them (`hcdEpState`, `hcdHubEpState`, `hcdCfgEpState`, `hcdSuspEpState`) are the same read of an endpoint's state from the Output Device Context with one hook, in four files.

## 5. The host's structures the moving code names

The scan's "moves" does not mean the code names nothing of the host. The moving and splitting functions name 175 distinct fields of `HCD_CONTROLLER` (xHCI98's `hcd.h` lines 1697-3036) and 15 of `XHCI_EXTENSION`, and take the host's `HCD_USB_DEVICE`, `HCD_PIPE`, `HCD_PORT`, `HCD_HUB` and `HCD_HOLD` records (`hcd.h`; the survey's section 5) as parameters throughout. Of the 175 fields, 13 have a kernel or Windows type:

| Field | Type | Under the contract |
|---|---|---|
| `CmdDoneEvent`, `XferDoneEvent`, `EnumDetachDone` | `KEVENT` | an event of the contract (`event_init`, `event_set`, `event_wait`) |
| `LinkRecoverTimer` | `KTIMER` | a `clock_ms` deadline (record 0006, G9: "a deadline on `clock_ms`, not a run") |
| `PdoListLock`, `SuspDoneLock` | `KSPIN_LOCK` | host locks (record 0006, "The second locks": proposed to stay host-side, to be confirmed) |
| `DoneList`, `IdleQueue`, `SlowIrps`, `SuspDoneList`, `SuspDonePending` | `LIST_ENTRY` | IRP and callback lists: the host's |
| `ScratchVa`, `ScratchPa` | `PVOID`, `PHYSICAL_ADDRESS` | the controller's one scratch buffer: a `dma_alloc` block, its device address 32 bits (record 0006, principle 2) |

The other 162 are plain counters, flags, bitmaps and pointers to the records above. The precedent of the first move (strict mode's three maps went into the core's `XHCI_STRICT_RUN`, kept under their names, the host holding the structure where the maps were) carries over: the fields move into a core structure under their names, and a moved function whose parameter keeps the name `hc` reads them with its text unchanged. The records `HCD_USB_DEVICE` and `HCD_PIPE` hold IRP lists (`SlowDeferred`; `Waiting`, `Held`) and the PDO pointer, and `HCD_XFER` an IRP and an MDL; the survey's section 5 says each splits, ring and engine state to the core, IRP queues to the host. That split is choice A below.

The precedent does not carry to the executor's scale: the fields are interleaved with Windows fields in `HCD_CONTROLLER` and `HCD_USB_DEVICE` (`rdcu_hcd.h` 755, 922, 1860-1862, 1899, 2148, 2745), so one embedded structure cannot keep both their offsets and the `hc->field` expressions unchanged, and record 0006 already has the core's state as its own structure (G19). Choice A as adopted (section 8): the core's state allocated apart, the field names kept, every host access adapted by a pinned edit. And the PDO record `HCD_DEVICE_PDO`, which the scan did not count among the host's records the moving code names, holds the suspend executor's per-function state (section 3.1).

## 6. What record 0007 changes in the six files

Record 0007 (decided: the work entry's result form, the parked stack on a host with no thread, a stated time budget, power transitions waiting for the pass boundary) moves the executor first, as it is, and then changes it in its section 6's steps. In these six files:

| Step of record 0007, section 6 | Functions here | Certain or read one by one |
|---|---|---|
| 1. The result form with the move | none here: `hcdThread`'s loop body, in `rdcu_hcd_ctl.c` | certain |
| 2. The wait wrappers as services | 8: `hcdWaitEvent`, `hcdTimerFired` (enum), `hcdHubDelay` (hub), `hcdSsHubDelay` (sshub), `hcdBotSleep` (bot), `hcdCfgStopWait` (cfg), `hcdSuspPause`, `hcdSuspHold` (susp; `hcdSuspHold` from a stall loop into a `sleep` that never ends early). The ninth, `hcdSettleSleep`, is in `rdcu_hcd_ctl.c` | certain |
| 3. Terminal cancellation: the halted tests | 2: `hcdHalted` (enum), `hcdSuspHalted` (susp) | certain |
| 3. Loops whose body waits directly | 32 functions with 36 such loops: `hcdCommandBusy`, `hcdCommandWaitDone`, `hcdCommandWaitIsolated`, `hcdEp0Quiet`, `hcdThreadControlQuiet`, `hcdAwaitRunningReset`, `hcdResetPort`, `HcdDeviceReadSerial`, `HcdDeviceSerialDefer`, `hcdRun`, `hcdRkeepRestore` (enum); `HcdHubPortDebounce`, `hcdHubPortResume`, `HcdHubPortReset` (hub); `hcdSsHubResetWait` (sshub); `hcdBotXfer`, `hcdBotMediumCheck` (bot); `hcdSuspHold`, `hcdSuspReportEnter`, `hcdSuspArmDrain`, `hcdSuspPoll`, `hcdSuspRun`, `HcdSuspPdoReopen` (susp, the executor's) and `hcdSuspDoneThread`, `hcdSuspCbThread`, `hcdSuspGrowThread`, `hcdSuspDoneJoin`, `hcdSuspCbExitWait`, `HcdSuspCbStop`, `HcdSuspDoneDrain`, `HcdSuspIdleRundown`, `HcdSuspPdoRundown` (susp, the Windows side's threads, joins and rundowns, which stay) | certain for the 23 of the executor (record 0007 counts 21 over the seven files: the scans differ by `HcdSuspPdoReopen` and `hcdSuspArmDrain`, to be read) |
| 3. Loops around a call that waits | 62 functions with 96 such loops (cfg 23, enum 19, susp 11, hub 8, sshub 1), of which 49 do not already stop on `hcdHalted` or `hcdSuspHalted`: those 49 are read one by one, and changed where they would spin to a deadline after "cancelled" | up to 49 (record 0007: up to 63 over the seven files) |
| 3. Failure paths that send traffic after a failed wait | found by record 0007's host test, not by the scan: the EP0 timeout's (`hcdThreadControlQuiet`, `hcdEp0Late`, `hcdEp0Retire`), `hcdRun`'s port disable and retry, the hub resets' clears | read |
| 6. Explicit steps for selected operations | none certain: only where a measurement or sharing calls for it | later |

So in these six files the parked stack changes 33 functions for certain (8, 2 and 23) and up to 49 more, 82 in all at most, against record 0007's "about 34 certain and up to about 97" over the seven files. None of it is a change of what the code sends: step 2 changes no call site (the wrappers keep their names and signatures and their bodies become the services), and step 3 adds a test of the cancel word where a halted test already stands or is added beside the loop's own. Record 0007's order puts the move first and these changes after it, each its own commit with its host test.

## 7. The order of sub-steps

Adopted for the work, open to the maintainers, in place of the order this note first gave (which put the state structure embedded in the host's, and the six files before the controller operations they need). Each sub-step one commit pair, both comparisons at 0 differences, the four images built, the imports unchanged, as for the moves so far. The range map takes the six files whole as sources; a function that splits is cut into ranges, its host part a range left with the host and its core part a range moved, with the host's call where the cut is (section 3.1 says where each cut falls).

1. **Reconcile the contract.** Record 0006's reading of choices A to I entered (its section "The executor move's choices, A to I") and the header's first form corrected (`src/include/rdcuhost.h`: the events' kind, the wake's scheduling, the typed hook table, the transfer's pages and frames, the settings' identifiers and version), with what is still open listed there. No code moves.
2. **Correct the cuts and the dependency map.** Section 3.1's classes applied: each function's class, each split's cut by line with what crosses it, the calls the moved code makes into what stays (the PDO's power, wake and idle state; the IRP queues; the completion workers and the callback thread; the MDL accessors) declared as calls to the host, and the call graph made again with them.
3. **The state structure, with the host's access adaptations, in the same buildable pair** (choice A as adopted). The fields the moved code names, under their names, in a structure the core allocates apart from the host's; every host line that names one of them edited in the same commit pair to reach it through the core's pointer, each edit pinned with its reason; the counter block moved once into it (choice F as adopted), its readers checked and listed; the snapshot's bytes compared before and after.
4. **The hook table, registered before the first start, and the reset transition.** The test build's table of typed entries (record 0006, "The header's first form", item 17) filled before the first start, its sites calling through it; the reset request's transition and its place recording moved into the core, the host keeping only the scheduling, as `report_failed`.
5. **The six files' extraction,** every retained and every split range mapped exactly: the 447 functions that move whole (14,660 lines on this tree), the core parts of the 27 that split, the 97 that stay left with the host; every wait kept as it is ("Move as is, rewrite later"); the edges to code not moved yet through the bounded interim seam (choice B as adopted), the inventory of its calls to the host listed with the commit.
6. **`ctl_work`, correctly gated.** `hcdThread`'s loop body as the work entry, with the power gate taken once: today the recovery enters the gate itself (`hcdRecover`, `rdcu_hcd_ctl.c` 3684, reached from `hcdPoll` at 4473) and `HcdEnumService` runs under the thread's own hold (4680), and the gate is not recursive, so the work entry either keeps a pre-pass phase outside the gate or splits the gate-held bodies from the acquisition (record 0006, boundary detail (a)); never a gate entered twice.
7. **Cancellation-safe waits.** No wait returns "cancelled" before every caller above it unwinds safely from it: each wait's callers read for what they do next, and the result introduced operation by operation, each change its own commit with its host test (record 0007, step 3).
8. **Parking on a host with no thread, and its measurements.** Record 0007's parked stack on the DOS host, with the call budget, the longest step that cannot park and the work stack measured.

Step 5's size is the risk: in one commit pair about 14,660 moved lines and the core parts of 27 functions. What keeps it checkable is the range map: every line placed once, each edit pinned with its reason, and the comparison by C tokens on both sides. A dry run of steps 3 and 5 in a worktree, the map made and the images built and compared before anything is committed, is the way to learn the edits' count before the commit is made.

A comparison with 0 token differences shows that the moved text is the text; it does not show that a permitted edit behaves as the code it replaced. For the changes of timing and of cancellation (steps 6 to 8) the controller-action trace checks of record 0007 (its section 1, "How 'the same' is checked", and section 7) are kept beside the comparison.

### 7.1 The shortest path to a DOS host enumerating a device on xHCI

Adopted for the work, open to the maintainers. In order, with the sizes in function lines (the survey's section 8.1 for the layers outside the six files; section 3.1 here for the six):

1. **The state split, and the transfer's and the completion's ownership** (record 0006, choice 1 as adopted: a transfer is the core's from an accepted submit until its callback starts).
2. **The reset transition and the place recording** in the core, the host keeping only the scheduling, as `report_failed` (`rdcu_hcd_svc.c`: 9 of its 30 functions moving, 156 lines).
3. **The I/O and staging controller operations, and device-event routing** (`rdcu_hcd_io.c` 965 and `rdcu_hcd_stage.c` 518, with parts of their split functions, 769 and 52; the device and event layer, `rdcu_hcd_dev.c`, 747). Enumeration needs them first: a device's allocation calls `HcdIoPipeInitEp0` and needs `HcdStagePipeOpen` to succeed before the device is published in the slot table (`rdcu_hcd_enum.c` 906-915), and every EP0 wait depends on the event routing setting `Ep0Done` and `XferDoneEvent` (`rdcu_hcd_dev.c` 281-282), beside which a hub's and Bulk-Only's own transfers are routed (331-341).
4. **The poller with deferred delivery, and the start, recovery, containment and stop orchestration** (`rdcu_hcd_poll.c` 702; the controller operations of `rdcu_hcd_ctl.c` 820; `hcdStartBody` and `hcdStopBody`, 431).
5. **The six files and `ctl_work`** (section 3.1: 447 functions whole, 14,660 lines; the core parts of 27 split functions, 2,347 lines in all).
6. **Record 0007's unwind, the parked waits and the DOS stack glue** (the terminal cancellation's outcome; the parked `sleep` and `event_wait`; rdc-usb-dos's stack switch and work stack).
7. **Then read on DOS:** a device enumerated, a failure and its recovery, and the teardown, each recorded as what it is (on an emulator or a machine, single or repeated).

### 7.2 Seams to record for a later single enumerator

The xHCI executor stays separate until "Beside xHCI first, shared later" (maintainers) is taken up (record 0006, choice 1 as adopted). These are the places a later single enumerator meets, recorded now so that the extraction does not bury them:

- **SuperSpeed hub bring-up** mixes standard requests with the xHCI endpoint configuration: `SET_CONFIGURATION` (`rdcu_hcd_sshub.c` 232) and `SET_HUB_DEPTH` (250-251) are sent between steps of the xHCI slot's configuration, and the hub's endpoint is opened through it (`HcdCfgHubOpen`, 284).
- **The route string and the TT fields** of the slot context are built in the hub code (`HcdDeviceSlotParams`, `rdcu_hcd_hub.c` 118-145, the route at 128).
- **WINUSB 1.4's enumerator splits addressing** on its controller operation `DevSetAddress` (rdc-usb-core `src/common/usbenum.c` 288-294: a controller that addresses the device itself, as xHCI's Address Device does; from 318: the standard SET_ADDRESS).
- So the xHCI executor's structures stay private to the xHCI core, and what the two enumerators come to share are neutral operations (open the default pipe, address, read descriptors, configure, open a hub's endpoint), never an xHCI structure.

## 8. The choices of record 0006 to decide first

Each is put as the maintainers' questions have been: options, the evidence, a recommendation.

**A. The executor's state: the host's structures the moved code names (G19, proposed; choice 1).**
- (a) A core structure holding the 162 plain fields under their names, and core parts of the device, pipe, port, hub and hold records, the host's structures embedding each where its fields were (layouts kept); the moved functions take the core structure as `hc`, so their text is unchanged; the 13 kernel-typed fields become contract objects (three events, a deadline, the scratch block) or stay host-side (two locks, five lists), and the core keeps the `host` handle for its calls into the host (G19 as proposed). *Recommended*: it is the first move's method at the executor's scale, it keeps every offset the Tree and the device matrix read, and it gives the DOS host the state it needs without the Windows types.
- (b) The same, but the host finds its structure from the core's by `CONTAINING_RECORD` (as `HcdControllerFromExt` does today) instead of a handle the core keeps: no handle in the core structure, a host rule that the core structure is always embedded.
- (c) `HCD_CONTROLLER` stays the host's and opaque; the core reaches each field through an accessor: about 175 accessors, every moved line that names a field edited. Not recommended.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): neither (a) nor (b). Record 0006 already has the core's state as its own structure (G19; the header's `RDCU_CTL`), and the fields are interleaved with Windows fields in `HCD_CONTROLLER` (`rdcu_hcd.h` 1860-1862, 1899, 2148, 2745) and in the device record (755, 922), so one embedded structure cannot keep both their offsets and unchanged `hc->field` expressions. The core's state is allocated separately, the present field names kept inside it; every host access to a moved field is adapted explicitly, each a pinned edit; a layout read from outside is kept by assertions and serialization. Embedding, if ever wanted for a time, would be a recorded exception to G19. The recount this gives is section 3.1.

**B. The edges the executor calls across while their own moves wait (choice 1, 2, 6, 7, 8).** The executor calls the transfer layer 50 times from 27 io and 5 stage functions, the reset request from 22 functions, the device layer from 10, the poller from 2, the stop order from 1.
- (a) The executor moves first and calls those host functions under their names, declared in an interim seam header with the core's types only (each takes the core structure of A, not `HCD_CONTROLLER`), each to be replaced when its own move comes (survey steps 7, 8, 9, 11). *Recommended*: it is "Move as is" applied to the edges. (This note first gave as a further reason that choice 1 still held the transfer model open; it does not: record 0006 adopts the controller-neutral transfer, cancellation, the DMA selection and recovery's ownership, its choices 1, 2, 6 and 7.)
- (b) The executor waits until the transfer layer is moved and the two move together, the survey's steps 10 and 11 as one. (This note first called that one step of about 19,000 lines. That figure is the six files' own function lines, the split functions counted whole: 16,612 + 2,474 as section 3 first counted them, 17,007 as section 3.1 recounts them. The transfer layer would come on top of it: the survey's 965 moving function lines of `rdcu_hcd_io.c` and 518 of `rdcu_hcd_stage.c`, and parts of their split functions, 769 and 52 lines.)
- (c) The reset request (`hcdSvcRequestReset`, choice 7) is decided first, as 7(a), and moves before the executor, so that the executor's 22 callers call the core; the rest as (a). Smaller than (b); needs choice 7.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): (a), with (c)'s move of the reset transition ahead where practical. The interim header is a bounded extraction seam only: private, in the core's own types, with an explicit inventory of every call that still goes to the Windows host and a milestone for its removal. Recovery's ownership is adopted already (the core makes the transition, the host only schedules; today `hcdSvcRequestReset` masks and declares the failure under the controller lock, `rdcu_hcd_svc.c` 744-760), so the reset transition and the place capture move ahead where practical. The executor is not called usable by another host while its controller operations still need Windows callbacks; the shortest path to that is section 7.1.

**C. Atomic operations (G1, proposed).** 34 moving or splitting functions use `InterlockedIncrement`, `InterlockedDecrement` (27; susp 21, cfg 5, enum 1) or `InterlockedExchange` (7; susp 5, enum 2).
- (a) `atomic_add` and `atomic_xchg` as record 0006 drafts them. *Recommended*: every host can supply them (its table, "How each host would supply them"), and the sites are the suspend machine's counts and the resume keep's flag, which run across contexts.
- (b) Inline definitions per host build (record 0006, choice 13).
- (c) The sites stay host-side: the functions holding them split, about 34 more cuts.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): (a), as record 0006 has it (G1). Section 3.1 leaves many of the sites host-side anyway, with the workers and the PDO's counts.

**D. `event_reset` with the controller lock held (G2, proposed).** 5 functions of enum (`hcdCommandArm` and `hcdThreadControlQuiet` among them) clear the waiter's event in the hold that reads the engine idle.
- (a) Added to the services the controller lock allows. *Recommended*: it never waits on any host, and the order it keeps (a completion published under the lock is never lost) is the code's own.
- (b) The code restructured to clear the event outside the hold: a change of order, with its own record.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): (a), as record 0006 has it (G2).

**E. Telling the host a device arrived, left or changed (G15's upcalls, proposed; its serial hold decided).** 9 functions of enum call `HcdDevicePdoCreate` (2), `HcdDevicePdoGone` (4), `HcdDevicePdoExists`, `HcdDevicePdoRepresentFunctions`, `HcdDevicePdoDormantAll`.
- (a) The upcalls `dev_present`, `dev_absent`, `dev_absent_done`, `dev_refunction`, `dev_dormant_all` as record 0006 drafts them. *Recommended*: they are xHCI98's own calls, one to one.
- (b) The enumeration returns what changed in the work entry's result and the host presents it after the pass: a change of when a device is presented, against "Move as is".
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): (a), as record 0006 has it (G15). Beside it: a DOS host must be able to park the whole call chain, an upcall included that calls a core helper which waits (`HcdDevicePdoCreate` reading the serial, the configuration and the text through the moving code, record 0006 G15), so one parked stack holds host and core frames; and the opaque device interface must expose what presentation needs (the device's information and the serial, text and configuration helpers; record 0006 lists it as still open).

**F. The counter block's place (decided that it moves, layout kept; when and how open).** About 430 lines in 18 files of `src/wdm` name the counter block, 150 of them in the six files; the moved strict mode and quirk copy reach it through a pointer.
- (a) Moved with step 2, as a member of the executor's core structure (choice A), at the offset it has in `HCD_CONTROLLER` today, so that the door's copy and the readers by offset see the same bytes. *Recommended*: the block moves once, with the code that writes most of it, and the host's 280 other lines change only their path where the structure is embedded.
- (b) Moved now, alone, into `XHCI_EXTENSION` (appended, so that no offset of the extension changes): every `hc->Counters` site of the host edited to `hc->Hc.Counters` (about 430 regions here), and an arrived core header (`xhci.h`) changed, which the range map cannot place (its lines would be a permitted difference of the candidate's arrival, not a moved range).
- (c) Left in the host's structure, the core reaching it by a pointer bound at the start (as strict mode and the quirk copy do now), until a record moves it.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): the core's ownership and the unchanged layout stand; (a)'s reason, today's absolute offset inside `HCD_CONTROLLER`, is not an established need. The door takes `&hc->Counters`, serializes words from it and asserts the block's size and the internal offsets of its computed words (`rdcu_hcd_door.c` 1543, 1603, 1783-1806); the log publishes the block's own address (`rdcu_hcd_log.c` 511-530); xHCI98's matrix generator emits offsets inside `XHCIHC_COUNTERS` (`scripts/vm-matrix/gen-offsets.ps1` 275, 279), read at that address. So the block moves once, into the core-owned state of A (section 7, step 3), with the snapshot's schema-6 bytes, the block's internal offsets and the door's computed-word substitutions kept; every private reader by offset is checked and listed with the move: the door's assertions and copies (1543, 1603, 2102), the log's published address, the matrix's generator, and the Tree through the snapshot.

**G. A system time (no gap drafted).** 3 functions of the six (`KeQuerySystemTime` in enum, cfg and susp), and in the code that stayed behind the fourth and sixth moves the retry's backoff (`hcdRetrySysNow`, units of 2^20 x 100 ns) and the `at` notes and stream trace (`hcdSysUnitsNow`), read the system time, which keeps advancing across a suspend and has a fixed origin; `clock_ms` is monotonic with another origin.
- (a) A service `clock_sys()`: a 32-bit count of a stated unit (2^20 x 100 ns, about 0.1 s) since a fixed origin, advancing across suspend; on WDM and NT the system time as today, on DOS the BIOS date and time, in a VxD the system's. *Recommended*: the retry's backoff is counted in the system time today, which goes on across a suspend, and the notes' times are read beside the system's own logs; a host with no such time states it, and the core falls back to `clock_ms`.
- (b) `clock_ms` everywhere, the host crediting a suspend's length to it: one clock, but the notes' times lose their origin.
- (c) The host passes the time in: every caller's signature changes, which "Move as is" avoids.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): none of the three: there is no single coarse replacement. The retry counts in units of 2^20 x 100 ns (`rdcu_hcd_retry.c` 59-65) and the configuration's trace times use the same conversion (`rdcu_hcd_cfg.c` 1395-1396); but the settle's clock returns the low 32 bits of 100 ns time (`HcdEnumSettleClock`, `rdcu_hcd_enum.c` 8595-8601), whose elapsed time divides by 10,000 (`XhciEnumElapsedMs`, rdc-usb-core `candidate/xhci98/xhci_enum.c` 612-615), and the suspend workers' clock returns the same low word (`hcdSuspDoneNow`, `rdcu_hcd_susp.c` 553-559). The workers' timing stays host-side with the workers (I); a system-time service is defined, with its units, origin, availability and fallback, for the remaining users; the existing conversions are kept as they are in the extraction.

**H. The host's identity (G12, proposed).** 4 functions of susp call `IoIsWdmVersionAvailable` to choose by Windows version.
- (a) Each such choice becomes a setting whose default the host chooses for its system, or a capability stated at the start, as record 0006 drafts. *Recommended*.
- (b) A host identity word given at the start: simpler to carry, but the core then decides by system, which record 0006 drafts against.
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): the principle stands, but not for these four. The checks (`rdcu_hcd_susp.c` 619, 702, 4073, 4230) choose Windows thread-exit and object-reference behaviour (98 SE's and ME's exit flag, NT's referenced thread object), not controller behaviour, so they stay host-side with the worker and callback threads they serve (section 3.1); a setting or a capability only for behaviour that truly crosses the boundary.

**I. The second locks the suspend executor takes (record 0006, "The second locks", proposed reading to be confirmed).** `SuspDoneLock` and an idle callback's `cb->Lock` (susp, 20 functions), and `PdoListLock` (enum, `hcdRkeepFlags`).
- (a) As record 0006 proposes: the functions that take them (the callback lifetime, the completion list, the PDO list) stay host-side, and only the pure decisions they call move. *Recommended*: it adds no lock to the contract, and those functions are the Windows side's threads and IRPs already (section 3's "splits").
- (b) `cb->Lock` a third named lock per controller and the abandoned list a global of the contract: a global lock in the moving code (record 0006, choice 4).
- **Adopted for the work, open to the maintainers** (record 0006, "The executor move's choices, A to I"): (a) stands, and the inventory is corrected for it. Section 3 first put every function of `rdcu_hcd_enum.c` and several of the workers' helpers among those that move as they are; but record 0006 keeps the callback lifetimes, the completion workers and the abandoned list host-side (its G3 exclusion; `hcdSuspDoneThread` under `SuspDoneLock`, `rdcu_hcd_susp.c` 644; `hcdSuspCbMove` under the callback's lock, 3808), and `hcdRkeepFlags` reads the PDOs' Windows state under `PdoListLock` (`rdcu_hcd_enum.c` 6489-6509). So 508 / 45 / 18 was not the final boundary; section 3.1 recounts it.

The other needs are answered: the hook table and the serial hold decided, the waits mapped to the base services ("Move as is, rewrite later"), the power gate a host rule, the timers with a DPC outside these six files (`defer_at`, decided), and the synchronous control transfer (G14) a core operation that moves with the code that defines it.

## 9. What was not done

- No line of the six files moved; no sub-step was dry-run.
- The 45 functions the scan split were read for where the cut falls, with the functions choices A, H and I touch (section 3.1); the other functions were not read one by one, and a host field named through a macro or a type the patterns of section 3.1 did not catch may move a few more. The 49 loops around a waiting call were not read for their stop.
- The 162 plain fields were not checked one by one against the readers by offset (the door, `gen-offsets.ps1`). Under choice A as adopted no offset of `HCD_CONTROLLER` is kept by place; the readers by offset are listed under choice F, and the check is theirs, made at sub-step 3.
- Calls through function pointers and macros are not in the graph (as in the survey and record 0007).

## 10. The state structure (section 7, step 3), as designed for the work

Adopted for the work, open to the maintainers, under choice A as adopted (section 8). Written before its code; what was done is section 11.

### 10.1 Names, files, the host's pointer

- **The structure:** `XHCI_CORE` (`PXHCI_CORE`), the core's own state for a controller, in rdc-usb-core's `candidate/xhci98/xhci_core.h`, with its allocation and release in `xhci_core.c` (`XhciCoreCreate(host)`, `XhciCoreFree(core)`). Its first member is `Host`, the host's handle kept as an opaque pointer (G19); the moved fields follow under their names, in their source order.
- **The host's side:** `HCD_CONTROLLER` keeps one pointer, `struct _XHCI_CORE *Core`. A host access `hc->Field` to a moved field becomes `hc->Core->Field`; `&hc->Hc` becomes `&hc->Core->Hc`. `HcdControllerFromExt(ext)`, today `CONTAINING_RECORD` of `HCD_CONTROLLER`, becomes the core structure's `Host`, found through `CONTAINING_RECORD(ext, XHCI_CORE, Hc)`.
- **Why one pointer and the names kept:** the moving code (the six files, and later `rdcu_hcd_io.c`, `rdcu_hcd_stage.c`, `rdcu_hcd_dev.c`, `rdcu_hcd_poll.c` and `rdcu_hcd_ctl.c`'s operations) names the fields as `hc->Field`. When it moves, its `hc` becomes a `PXHCI_CORE` and its text stays as xHCI98's (a type rename of the parameter, not an edit of each line); until then the host's lines carry the one extra step.

### 10.2 Allocation and lifetime

- `XhciCoreCreate` allocates the structure through the host's pool (`HcdPoolAlloc`, the interim form of `mem_alloc`, declared in `xhci_core.h` as a call to the host, as the six files call it), zeroes it with a byte loop (the kit's `RtlZeroMemory` arrives as an unlisted `memset` import, `rdcu_hcd_entry.c` 187-188) and keeps the handle. It fails with no allocation left.
- The host calls it in `AddDevice` (`hcdAddDevice`, `rdcu_hcd_entry.c`) right after `IoCreateDevice`, before any field is touched (`HcdControllerInitObjects` initializes moved fields), and fails `AddDevice` with `STATUS_INSUFFICIENT_RESOURCES` if it fails; the attach failure frees it before `IoDeleteDevice`. `XhciCoreFree` is called by the removal (`hcdRemove`, `rdcu_hcd_pnp.c`) just before the FDO's `IoDeleteDevice`, after the stop, the root hub's PDO and the detach; where the removal keeps the extension for a quarantined DMA map (`MapQuarantined`), it keeps the core state with it, since the late HAL call reads the controller.
- So on WDM the core state lives as long as the FDO, across every PnP stop and start, rebalance, suspend and recovery, as the fields did; what each start zeroes it zeroes as before (the counter block at every start, its start number counted across the image). Under the contract that is wider than one `RdcuCtlStart` to `RdcuCtlRelease`: the contract's allocation of `RDCU_CTL` (G19) has to allow a state kept across starts, or a create and destroy pair around them. Raised for record 0006, not settled here.
- The pool count the log reports (`pool.outstanding`, `rdcu_hcd_log.c` 240) counts the block: one more per controller while it lives, 0 after every removal as before.

### 10.3 Which fields move

Of the 176 fields of `HCD_CONTROLLER` the six files name through `hc` (this tree; the scan of section 5 counted 175 over the moving and splitting functions), **150 move**; 26 stay with the host:

| Stay | Why |
|---|---|
| `PdoListLock`, `SuspDoneLock` | Host locks (choice I; record 0006, "The second locks"). |
| `DoneList`, `SlowIrps`, `IdleQueue`, `SuspDoneList`, `SuspDonePending` | IRP and callback lists (choice A). |
| `SuspDoneCount`, `SuspDoneIdle`, `SuspDoneStop`, `SuspDoneStalled`, `SuspDoneStallSince`, `SuspGrower`, `SuspGrowStop`, `SuspDoneHolds`, `SuspDoneClosed`, `SuspCb` | The completion workers and the callback thread (choice I). |
| `SuspPdos` | Pointers to the host's PDO records (choice A; 10.5). |
| `CmdDoneEvent`, `XferDoneEvent`, `EnumDetachDone` | Kernel events (10.4). |
| `LinkRecoverTimer` | A kernel timer with no DPC (10.4). |
| `ScratchVa`, `ScratchPa` | The scratch block's addresses, a `PHYSICAL_ADDRESS` (10.4). |
| `Hubs` | `HCD_HUB` holds a kernel timer, `RearmTimer` (10.4). |
| `SuspendSleep` | A `SYSTEM_POWER_STATE`, the system's power state of the last suspend: a Windows type (found when group 4 was made; this section first counted it among the moving fields). |

The 150 move in four groups, each one commit pair: **1**, the extension `Hc` (`XHCI_EXTENSION`, which the host embeds today); **2**, the counter block and the statistics: `Counters`, `Xstat`, `Xpipe`, `Strict`, `StrictOn`; **3**, the records and the slot table: `Ports`, `Holds`, `HoldTo`, `SlotDevice`, the port bitmaps `PortChange`, `PortPdoStarted`, `PortPdoRemoved`, `PortCycle`, `PortCycleSerial`, `PortCycleCharge`, `PortRepresent`, `PortRepresentSerial`, and `IdPlaces`, `IdPlaceClock`; **4**, the other 130, the executor's command, EP0, enumeration, settle, resume keep, suspend and quirk words.

**The records.** `HCD_PORT`, `HCD_HOLD` and `HCD_HOLD_TO` move whole into `xhci_core.h` with group 3, with the constants their arrays need (`HCD_MAX_HUBS`, `HCD_HUB_MAX_PORTS`, `HCD_PORT_COUNT`, `HCD_ID_PLACES`, `HCD_PORT_WORDS`): they hold no Windows field (a port's device is a pointer, written `struct _HCD_USB_DEVICE *`, the one edit). `HCD_HUB` stays (its timer). The device and pipe records, `HCD_USB_DEVICE` and `HCD_PIPE`, stay the host's types in this step: the core state reaches them by pointer (`SlotDevice[]`, `ThreadEp0Dev`, `StreamDeqRefused`), and their Windows fields (the device's `Pdo` and `SlowDeferred`; the pipe's `Waiting` and `Held` IRP lists and its DMA addresses `IsoPagePa`, `StagePa`, `ReserveOwnPa`) are the transfer layer's, so they split with it (section 7.1, step 3).

**Strict mode's state.** `Strict` is the field the first move added to `HCD_CONTROLLER` in place of strict mode's three maps (a region of this tree at the source's line 2503); it moves as an inserted line of `xhci_core.h`, and that region of this tree goes.

### 10.4 The kernel-typed fields

Under the contract an event is `RDCU_EVENT` storage (record 0006, the header's item 7), a lock a named lock or a host lock, a local deadline timer a `clock_ms` deadline and a timer with a DPC a `defer_at` deadline (G9), the scratch block a `dma_alloc` block with a 32-bit device address (principle 2). None of the 13 has a DPC, so none is a `defer_at` deadline. In this step:

- The two locks and the five lists stay the host's (above).
- The three events stay in `HCD_CONTROLLER` until the code that waits on them becomes `event_wait` (step 5 with record 0007's step 2): as `RDCU_EVENT` storage they would need `src/include/rdcuhost.h` in the WDM build, which stages the core's `candidate/xhci98` alone (`scripts\build-wdm.ps1`), and each of their host sites a cast. That is a question at the end of this step's record.
- `LinkRecoverTimer` and the hub's `RearmTimer` are local timers with no DPC, waited on or read with a zero wait (`hcdTimerFired`, `rdcu_hcd_enum.c` 5014; `rdcu_hcd_hub.c` 1179): each becomes a `clock_ms` deadline with the code that arms it, a change of that code, not of the structure. Until then they stay host-side, and `HCD_HUB` with the second.
- `ScratchVa` and `ScratchPa` stay until the DMA service's move gives the block its 32-bit device address.
- So `xhci_core.h` holds no kernel type: it compiles as a host unit, as the moved files before it.

### 10.5 The PDO's power, wake and idle fields (section 3.1's open choice)

Decided for the work by reading the suspend code: **left in `HCD_DEVICE_PDO`, and the suspend functions that read them split or stay as section 3.1 has them.**

- What reads them: 24 fields (`PwrState`, `PwrWanted`, `PwrDxEpoch`, `PwrClosed`, `PwrSeq`, `WokeHold`, `WakeStamp`, `PwrSwitch`, `PwrStarted`, `FwArmed`, `ArmNow`, `PowerPending`, `PwrReport` and the idle slot's `IdleState`, `IdleOwed`, `IdleBatchCur`, `IdleEntryBatch`, `IdleEntryEpoch`, `IdleQueued`, `IdleEntryOwned`, `IdleRunning`, `IdleQuarantined`, `IdlePinned`, `IdlePending`), 173 sites: `rdcu_hcd_susp.c` 155, `rdcu_hcd_pdo.c` 13, `rdcu_hcd_urb.c` 3, `rdcu_hcd_enum.c` 2.
- xHCI98 already draws this boundary: `hcdSuspRead` (`rdcu_hcd_susp.c` 319-354) copies each function's PDO state into the controller's `XHCI_SUSP_FUNC` array (`SuspFuncs`, which moves with group 4), the core's pure decisions (`XhciSusp*`, in the candidate) decide on it, and the results are written back to the PDOs. The cut is that copy and its write-backs.
- Moving them would cost: a core record per function whose lifetime is the PDO's, which PnP controls (dormant PDOs, the gone list, `HcdSuspPdoReopen`), so new allocation code in the host's PnP paths (`rdcu_hcd_pdo.c`); a chain of those records kept in step with the PDOs' `Sibling` chain and `SuspPdos[]`, which every walk follows; and the IRP fields (`PwrIrp`, `WaitWakeIrp`, `IdleSlot`, `IdleIrp`, the idle callback and its `IdleEntry` link) stay on the PDO either way, so the claims and completions in `hcdSuspDecideOne`, `hcdSuspRun`, `hcdSuspEndLocked`, `hcdSuspSample`, `hcdSuspClaimDue` and `HcdSuspCfgExit` still split. What it would gain: about 14 functions of some 260 lines back to whole (`hcdSuspServes`, `hcdSuspArmedAll`, `hcdSuspFwNote`, `hcdSuspSsArm`, `hcdSuspSsDisarm`, `hcdSuspIdleOwnD0Locked`, `hcdSuspChainLength`, `hcdSuspSs`, `hcdSuspOwn`, `hcdSuspRead`, `hcdSuspPdoEligible`, `hcdSuspPdoWasEligible`, `hcdSuspSiblingD0`, `HcdSuspUnlinkLocked`), against the 720 split and 1,845 staying lines of the file.
- Leaving them costs the splits section 3.1 lists (15 in `rdcu_hcd_susp.c`), at the copy xHCI98 already has. Not close: left.

### 10.6 How the host's accesses are checked

About 2,860 host lines name a moved field as `hc->Field`: too many for regions, one each. `scripts/arrival-wdm/arrival.py` takes a field-path rule in `permitted-differences.json` (`field_moves`): for the listed fields, the source's `hc -> Field`, as C tokens, becomes `hc -> Core -> Field` before the comparison, and nothing else does; each entry pins its count of sites per source file, so a site gained or lost fails the check as a difference would. A host access through another name (`pdo->Controller->Hc`, `sync->Hc->Hc`, a macro's `(hc)->Ports`) is a region of its own with its reason. Sites by file and group (this tree at `69fcc74`; through `hc` only):

| File | 1 | 2 | 3 | 4 | All |
|---|---|---|---|---|---|
| `rdcu_hcd_enum.c` | 253 | 32 | 174 | 303 | 762 |
| `rdcu_hcd_cfg.c` | 261 | 49 | 17 | 54 | 381 |
| `rdcu_hcd_susp.c` | 97 | 53 | 6 | 47 | 203 |
| `rdcu_hcd_ctl.c` | 72 | 55 | 1 | 70 | 198 |
| `rdcu_hcd_inj.c` | 145 | 2 | 12 | 28 | 187 |
| `rdcu_hcd_io.c` | 95 | 47 | 4 | 27 | 173 |
| `rdcu_hcd_log.c` | 9 | 124 | 10 | 25 | 168 |
| `rdcu_hcd_door.c` | 66 | 9 | 18 | 4 | 97 |
| `rdcu_hcd_dev.c` | 21 | 8 | 8 | 36 | 73 |
| `rdcu_hcd_power.c` | 43 | 0 | 0 | 26 | 69 |
| `rdcu_hcd_hub.c` | 39 | 13 | 3 | 13 | 68 |
| `rdcu_hcd_urb.c` | 38 | 22 | 3 | 5 | 68 |
| `rdcu_hcd_stage.c` | 49 | 0 | 0 | 16 | 65 |
| `rdcu_hcd_poll.c` | 20 | 38 | 2 | 0 | 60 |
| `rdcu_hcd_pdo.c` | 25 | 9 | 7 | 12 | 53 |
| `rdcu_hcd_bot.c` | 27 | 0 | 2 | 15 | 44 |
| `rdcu_hcd_dma.c` | 21 | 10 | 0 | 12 | 43 |
| `rdcu_hcd_tmr.c` | 19 | 23 | 0 | 0 | 42 |
| `rdcu_hcd_retry.c` | 10 | 0 | 4 | 21 | 35 |
| `rdcu_hcd_quirk.c` | 20 | 1 | 1 | 4 | 26 |
| `rdcu_hcd_sshub.c` | 10 | 13 | 0 | 1 | 24 |
| `rdcu_hcd_svc.c` | 6 | 0 | 1 | 4 | 11 |
| `rdcu_hcd_pnp.c` | 8 | 0 | 0 | 2 | 10 |
| `rdcu_hcd_msi86.c` | 3 | 1 | 0 | 0 | 4 |
| **All** | **1,357** | **509** | **273** | **725** | **2,864** |

Beside them some 20 accesses through another name, regions. On the core's side the field lines of `HCD_CONTROLLER` (xHCI98's `hcd.h`) become ranges of `xhci_core.h` in `scripts/arrival/hcd-ranges.json`, each pinned; the lines around them (the structure's opening and close, the host pointer, a `XHCI_FLAVOUR_QEMU` test around a run of moved lines) are edits with their reasons.

### 10.7 The counter block (choice F)

`Counters` moves with group 2, its type `XHCIHC_COUNTERS` unchanged, so the block's bytes, its internal offsets, the snapshot's schema 6 and the door's computed words are as they were; only where the block lies changes, inside the separately allocated `XHCI_CORE`. Its private readers by offset, each checked: the door's assertions of its size and of the offsets of its computed words, and its copies (`rdcu_hcd_door.c`), which take `&hc->Counters` and become `&hc->Core->Counters`; the log's published address of the block (`rdcu_hcd_log.c` 511-530), which publishes the new address, and whose readers apply offsets inside the block; the query answer (`rdcu_qry.c`), which copies words from a pointer to the block; the USB Tree, which names the block's words in field order (`src/tree/rdcu_tr_hcctr.h`, on branch `wt/installer-tree`) and reads them from the query answer and the snapshot, never at an address; xHCI98's matrix generator (`scripts/vm-matrix/gen-offsets.ps1` 275, 279), which emits offsets inside `XHCIHC_COUNTERS` and has not come to this repository. None reads an offset of `HCD_CONTROLLER`.

## 11. What was done: the state, the reset transition, and the next step's inputs

Recorded in `docs/testing/executor-move-state-and-reset.md` (commits, checks, sizes, the guest readings). Adopted for the work, open to the maintainers, as section 10.

### 11.1 The state (section 7, step 3)

- `XHCI_CORE` in rdc-usb-core's `candidate/xhci98/xhci_core.h`, made from ranges of xHCI98's `hcd.h` by `scripts/arrival/hcd-ranges.json` (41 ranges; the structure's opening and close, the header's own lines, the `XHCI_FLAVOUR_QEMU` tests around runs of moved lines, strict mode's `Strict` and two device pointers written with their structure tag, 15 edits with their reasons); `XhciCoreCreate` and `XhciCoreFree` in `xhci_core.c`, a new file; `XhciCoreFromExt`, the way from the extension to the core's state. Both compile alone as host units: no kernel type is in the structure.
- 150 fields moved, in four commit pairs as section 10.3 has them, with the records `HCD_PORT`, `HCD_HOLD`, `HCD_HOLD_TO` and the counts their arrays take, and `HCD_SETTLE_DEFER_HUB`. 26 stay (section 10.3's table).
- 2,860 host sites became `hc->Core->Field`, checked by the field-path rule of `scripts/arrival-wdm/arrival.py` (four entries, sites pinned per file); 15 accesses through another name are regions, as are `HcdControllerFromExt` (now the core's `Host`), the include, the host's pointer, AddDevice's allocation and the removal's release.
- The code grew by 2.2% (x86 release) to 2.5% (amd64 release), the extra load of the pointer; the imports did not change.

### 11.2 The reset transition (section 7, step 4)

- `hcdSvcRequestReset`, `HcdSvcRequestResetWhy` and `HcdSvcRequestResetPlaced` (xHCI98's `hcd_svc.c` 735-829) are rdc-usb-core's `candidate/xhci98/xhci_reset.c`, with six pinned edits: the core's headers; `PXHCI_CORE` in place of `PHCD_CONTROLLER`, found by `XhciCoreFromExt`; the place of a slot's device asked of the host (`HcdSvcWhyPlacePortLocked`, twice); and `HcdSvcReportFailed(hc->Host, reason, place)`, report_failed, where the code woke the host's thread. So the core masks, latches the first failure, records the reason and place (through `xhci_whyrec.c`, moved before), defers a request under a left command's debt, and notifies; the host only schedules the recovery, as record 0006's choice 7 has it.
- What stays with the host: the read of a device's place from `HCD_USB_DEVICE` (`hcdSvcWhyPlaceLocked`, its root port, route and vendor and product), until the device record splits (11.3); then it moves whole. And `HcdSvcRecordWhyLocked`, `HcdSvcWhyStageLocked` and `HcdSvcWhyPlaceLocked`, the place's other readers, with it.
- The interim seam's inventory for this step is `xhci_reset.h`: those two calls. No moved function holds an `HcdInj*` hook, so the hook table's first form waits for the first move that carries a hook site (the six files' 25 sites, section 4.2).
- Read on Windows 7 x64 with one injected Host Controller Event: the moved transition's own trace line, the controller's sequence again, the devices dropped and enumerated again, the stick written and read after the recovery.

### 11.3 The next step's exact inputs: the I/O and staging controller operations and device-event routing (section 7.1, step 3)

What the next step moves, by the survey's section 8.1 and section 7.1 here: `rdcu_hcd_io.c` (965 function lines that move, and the core parts of its split functions, 769), `rdcu_hcd_stage.c` (518 and 52), the device and event layer `rdcu_hcd_dev.c` (747). What it needs first, read on this tree after the reset step:

- **The fields those three files still name in `HCD_CONTROLLER`** (through `hc`): in `rdcu_hcd_io.c` 25 (`CancelsRunning`, `DevicePdos`, `DoneList`, `GonePdos`, `IsoBeiTds`, `IsoPageLargestPackets`, `IsoPageLargestTrbs`, `IsoStageRefused`, `IsoStartsFirstFrameId`, `IsoStartsSia`, `IsoTdLengths`, `IsoTrbs`, `MapRegisters`, `ParkClosed`, `PdoListLock`, `RefillHead`, `RemovedPdos`, `UasTele`, `UrbsCompleted`, `UrbsGone`, `UrbsMdlShort`, `UrbsWaited`, `WaitingKicks`, `WidePool`, `WideScratch`); in `rdcu_hcd_stage.c` 65 (`BotWin`, `BotWinBusy`, `DoneList`, `IsoStageRefused`, `QemuMapProbe`, `QemuStagePool` and the 59 `Stage*` fields, among them the staging lock `StageLock`, its timers and DPCs `StageTimer`, `StageTimerDpc`, `StageHoldTimer`, `StageHoldDpc`, `StageDpc`, the MDLs `StageDirectMdl`, `StageProbeMdl`, `StageProbeMdls` and the window addresses `StageCtlPa`, `StageCtlVa`, `StageWin`); in `rdcu_hcd_dev.c` 12 (`CmdDoneEvent`, `XferDoneEvent`, `Ep0Recoveries`, `PortEvents`, `ResumeInvalidating`, `ResumeSlotsInvalidated`, `SlotFatalEvents`, `TraceCapAt`, `TraceCapHead`, `TraceCapSeq`, `TraceCapWhy`, `TraceHead`). The plain ones move into `XHCI_CORE` by the same method (a group of the field-path rule); the staging lock becomes the contract's named `stage_lock` (record 0006, G3), its timers `defer_at` deadlines (G9), the MDLs and the PDO lists stay the host's, and the three events become `RDCU_EVENT` storage once the WDM build stages `rdcuhost.h` (the question at the end of the record).
- **The device and pipe records' split** (section 10.3): `HCD_USB_DEVICE` without its `Pdo` and `SlowDeferred`, `HCD_PIPE` without its `Waiting` and `Held` IRP lists, become core records; their DMA addresses (`IsoPagePa`, `StagePa`, `ReserveOwnPa`) take the contract's 32-bit device address. With them `hcdSvcWhyPlaceLocked` moves whole and the reset transition's place call goes.
- **The transfer's hand-off** (record 0006, choice 1 as adopted): `HCD_XFER` holds an IRP and an MDL; the core's transfer is the contract's `RDCU_XFER` (`xfer_submit`, the callback once, `xbuf_map` for a client buffer, G18), the URB translation staying here.
- **Device-event routing**: `rdcu_hcd_dev.c` 281-282 sets `Ep0Done` and `XferDoneEvent`, and 331-341 routes a hub's and Bulk-Only's transfers; `XferDoneEvent` and `CmdDoneEvent` are among the events above.
- **The interim seam's inventory grows** by the host calls those functions make that the step does not move (the PDO lists under `PdoListLock`, the completion workers, the IRP queues), each listed with its milestone, as `xhci_reset.h` lists this step's two.

## 12. The I/O, staging and device-event step (section 7.1, step 3), as designed for the work

Adopted for the work, open to the maintainers, under the choices of section 8 as adopted. Written before its code; what was done is section 13. The files are this tree's at commit `e8a83c2` (the end of the reset step), their line numbers.

### 12.1 What this step settles first

- **The three events become the contract's.** `src/include/rdcuhost.h` (rdc-usb-core's, version 0.1) is staged into the WDM build with the core's files (`scripts\build-wdm.ps1`, which takes it from the core checkout's `src/include` beside the folder it builds from and holds it to `src/wdm/core.commit` as that folder is held). `CmdDoneEvent`, `XferDoneEvent` and `EnumDetachDone` move into `XHCI_CORE` as `RDCU_EVENT` storage, their kinds as `HcdControllerInitObjects` makes them (`rdcu_hcd_ctl.c` 3412-3416): the command's synchronization, the EP0 transfer's notification, the detach's notification and set at the start. The Windows host defines `RdcuSvcEventInit`, `RdcuSvcEventSet`, `RdcuSvcEventReset` and `RdcuSvcEventWait` on a `KEVENT` kept in that storage, asserting at compile time that a `KEVENT` fits it in size and alignment (16 bytes on x86, 24 on amd64, against 32). The host's sites that make, set and clear one call the services; the waits (`hcdWaitEvent`, `HcdWaitEvent`, the one `KeWaitForSingleObject` of `hcdCommandWaitDone`) are given the `KEVENT` the storage holds, as they are until record 0007's step 2 makes those wrappers `event_wait`. 26 sites in five files (`rdcu_hcd_enum.c` 16, `rdcu_hcd_dev.c` 4, `rdcu_hcd_ctl.c` 4, `rdcu_hcd_bot.c` 1, `rdcu_hcd_inj.c` 1), each a region with its reason, and the structure's three lines.
- **The core's state's lifetime.** As built in the state step (section 10.2): `XhciCoreCreate` in `AddDevice`, `XhciCoreFree` at the removal, so the state spans every PnP stop and start, separate from the start and the release. The text proposed for record 0006's next change, in its section "The executor move's choices, A to I", under A: "*The core's state outlives a start.* A host creates the core's state for a controller once, before its first `RdcuCtlStart`, and destroys it after its last `RdcuCtlRelease` (`ctl_create(host)` and `ctl_destroy(ctl)`, work context, no lock held); `RdcuCtlStart` and `RdcuCtlRelease` take that state and neither allocates nor frees it. A start zeroes what it zeroed before; what is kept across starts (the counter block's start number, the class drivers' transfer records, the identity places, the resume keep's records) stays in it. On a Plug and Play host the pair spans the device object's life, across stop and start, rebalance, suspend and recovery (rdc-usb-windows's `hcdAddDevice` and `hcdRemove`); on a host with none, the controller's whole run." Not entered in record 0006 here.

### 12.2 The counts

The scan of section 2's kind (`rdcu_hcd_io.c`, `rdcu_hcd_stage.c`, `rdcu_hcd_dev.c`; a function from its return type to its closing brace), with choice A's reading: a function **moves whole** when it touches no host-only type, field or Windows-only kernel call; **whole with pinned edits** when what it touches is a service the contract has (the staging lock, a timer or a DPC that becomes a `defer_at` deadline, a `PHYSICAL_ADDRESS` that becomes a 32-bit device address) or a field of the transfer object in place of the URB's or the IRP's (a test of `x->Irp` for presence, an isochronous packet read from the URB); **splits** when it holds controller logic and a host-only thing in one body; **stays** otherwise. The splits and the stays were read; the rest is the scan's.

| File | Functions, lines | Whole as is | Whole, pinned edits | Split | Stay |
|---|---|---|---|---|---|
| `rdcu_hcd_io.c` | 97, 3,408 | 49, 1,271 | 7, 416 | 10, 791 | 31, 930 |
| `rdcu_hcd_stage.c` | 53, 1,771 | 13, 229 | 23, 926 | 6, 413 | 11, 203 |
| `rdcu_hcd_dev.c` | 36, 925 | 35, 910 | 0, 0 | 1, 15 | 0, 0 |
| **The three** | **186, 6,104** | **97, 2,410** | **30, 1,342** | **17, 1,219** | **42, 1,133** |

Against the survey's figures (`rdcu_hcd_io.c` 965 moving and 769 split, `rdcu_hcd_stage.c` 518 and 52, `rdcu_hcd_dev.c` 747): more moves here, because the lists of records (a pipe's `Held`, the map queue and done list through a record's `Link`, staging's `StageQueue` and `StageCopyQueue`) are the core's (12.3), and staging's lock, timers and DPCs are contract services, not Windows objects.

**The splits and where each cuts.** `rdcu_hcd_io.c`: `HcdIoPipeInitCount` (the pipe's `Waiting` IRP list made, the host's); `hcdWideClaim` (the map registers and the MDL's address: the transfer's page list); `hcdFill` (the URB, the MDL, the built MDL and the map base: the host fills the transfer, the core fills the record from it); `hcdLaunch` and `HcdIoSubmit` (the IRP's admission, `IoMarkIrpPending`, the PDO's ownership of the pipe and the `Waiting` list are the host's; the record's claim, the pipe's order and the publication the core's); `hcdCancelPdoPipe` (the `Waiting` IRPs of one PDO the host's; the records' marks the core's); `hcdXferNotes` (the usbdx notes, the host's); `HcdIoDeferred` (the completion pass: the core takes each retired record off the done list and runs the transfer's callback outside the lock; the IRP's completion, the URB's status and length, the MDL's release and the map's are the callback's); `hcdWaitPipeOne` (whether IRPs wait, asked of the host); `HcdIoDeviceGone` (the class drivers' telemetry records, the host's). `rdcu_hcd_stage.c`: `hcdStageMapProbe`, `hcdStageCopy` and `HcdStageOpen` (the window MDLs built and mapped: behind `xbuf_map`), and the three DPC routines `hcdStageDpc`, `hcdStageTimerDpc`, `hcdStageHoldDpc` (the `KDPC` entry the host's, its body the timer's callback). `rdcu_hcd_dev.c`: `hcdPipeSaveBusy` (the pipe's `Waiting` list: whether IRPs wait).

**What stays.** In `rdcu_hcd_io.c` the IRP plumbing: the cancel routines and their setting (`hcdCancel`, `hcdCancelOn`, `hcdCancelOff`, `hcdWaitCancel`), the `Waiting` list (`hcdPark`, `hcdWaitingTake`, `hcdWaitingFlush`, `hcdWaitingRefuse`, `hcdWaitingStart`, `hcdWaitingLaunch`, `hcdIoPipeIdleLocked`), the record's IRP claim and release (`hcdTakeRecord`, `hcdRecordRelease`), the map's chunk plan against the adapter's map registers (`hcdPlanChunk`, until the transfer carries its pages), the refused isochronous URB (`HcdIoIsoRefused`), the PDO's parked, held, gone and refused IRPs (`HcdIoStamp`, `HcdIoPark`, `HcdIoHoldUnreadable`, `HcdIoAbortMark`, `HcdIoQemuHorizon`, `hcdParkedComplete`, `hcdParkedCancel`, `HcdIoParkedRelease`, `HcdIoParkCloseAll`, `HcdIoIsoRelease`, `HcdIoGoneClaim`, `HcdIoGoneFinish`, `HcdIoRefuseLater`, `hcdRefusedCancel`, `hcdRefusedDpc`, `HcdIoRefusedInit`). In `rdcu_hcd_stage.c` the MDL side: `hcdStageDirect`, `hcdStageWinTake`, `hcdStageWinGive`, `hcdStageMap`, `hcdStageProbeOpen`, `hcdStageProbeClose`, `hcdStageQemuDetached`, `HcdStageCopyHead`, `HcdStageClose`'s window MDLs, and the host's objects and their rundown, `HcdStageInitObjects` and `HcdStageDrain` (the stop's step 5).

### 12.3 The device and pipe records' split

The records move as the controller's fields did: their types into the core under their names, each Windows-typed field taken out to a host part the record points to, every host access adapted by a checked rule.

| Record | Core (moves, name kept) | The host's (a host part, reached through the record's `Host`) |
|---|---|---|
| `HCD_USB_DEVICE` (the device; `RDCU_DEV`) | every field but two: the slot and place, the hub's and Bulk-Only's own transfers (`HubXfer`, `BotXfer`), EP0's queue and record and `Ep0Done`, the descriptors and BOS, the configuration's pipes by DCI and the retained ones, the selective suspend's link machine, the failure, cycle and keep marks, `Refs` and `Gone`; `Controller` kept as the host's controller handle, an incomplete type to the core | `Pdo` (the PDO's device object), `SlowDeferred` (the IRPs deferred while suspended) |
| `HCD_PIPE` (an endpoint or a stream; `RDCU_PIPE`) | every field but one: rings and queues, `Held` (records, not IRPs), pause, halt, drain, cancel and exclusive state, the streams, the isochronous timing, the staging block and reserve (their device addresses 32 bits, `StagePa`, `ReserveOwnPa`, `IsoPagePa` taking `RDCU_DEVADDR`, a pinned edit at each read of `LowPart`) | `Waiting` (the IRPs no record holds yet) |
| `HCD_XFER` (a pipe's transfer record) | the engine's `XHCI_TRANSFER`, `State`, the chunk (`Offset`, `Chunk`, `ChunksPublished`), `Seq`, `Mapped`, `CancelRequested` and `CancelStatus`, the wide and refill state, `Cursor`, `Rec`, the SG list (the engine's input, `xhci_usbport.h`), the staging state, the stamps; and `Client`, the accepted `RDCU_XFER` it carries | `Irp`, `Urb`, `Mdl`, `OwnMdl`, `LengthOut`, `Pdo`, `MapBase`, `MapCount`: in the host's transfer (12.4), not in the record |
| `HCD_STREAMS`, `HCD_ISO_PAGE`, `HCD_WIDE_ENTRY`, `HCD_ISO_BLOCK`, `HCD_STAGE_SLAB` | whole, a `PHYSICAL_ADDRESS` taking `RDCU_DEVADDR` | none |

- **How each side reaches the other.** The host keeps its PDO's `Device` (the core record) as today; the core keeps, in each device and pipe record, `Host`, an opaque pointer to the host part, which the host allocates with the record's opening (`HcdIoPipeInitCount`'s caller, the device's allocation in `rdcu_hcd_enum.c`; until step 5 those are host code) and frees with it. A list link (`LIST_ENTRY`, its kit layout and the five list operations) is a plain structure the core may hold: `xhci_compat.h` declares it where no kit does, so the records' lists of records keep their text.
- **How the host's accesses are checked.** By a second rule of `scripts/arrival-wdm/arrival.py`, `record_moves`, made with its self-tests before it is used: for each listed field of a host part, the C tokens `-> F` become `-> Host -> F` before the comparison; the tool refuses a field that more than one structure of the host's headers declares (so `Pdo`, which `HCD_USB_DEVICE` and `HCD_XFER` both declare, is not taken by it, and its sites are regions), and each entry pins its sites per file, as `field_moves` does. Self-tests both ways: the sites rewritten pass; a site left, a field of another record rewritten, a field declared twice taken, a count not pinned, each fail.
- **What goes with it.** `hcdSvcWhyPlaceLocked` reads only the device record: it moves whole into `xhci_reset.c`, and the reset transition's call to the host for the place (`HcdSvcWhyPlacePortLocked`) goes.

### 12.4 The transfer object

The contract's `RDCU_XFER` (record 0006, item 1 of "What must be fixed"; the header's item 10) is what a client hands the core; `HCD_XFER` stays the core's own record of a pipe, a fixed set per pipe (no transfer allocates), and carries the accepted `RDCU_XFER` in `Client` from the record's claim to its callback.

| `HCD_XFER` today | Under the contract |
|---|---|
| `Pipe` | `RDCU_XFER.Pipe` (the record's own `Pipe` kept) |
| `Control`, `Setup` | `Setup[8]`, the pipe's type |
| `In` | `Direction` |
| `Length`, `LengthOut` | `Length`; `Actual` at completion, the host writing the URB's `TransferBufferLength` from it |
| `ShortOk` | `Flags` `RDCU_XFER_SHORT_OK` |
| `Isoch`, `Asap`, the URB's packet descriptors and start frame | `Packets`, `PacketCount`, `StartPolicy` (`RDCU_ISO_ASAP`, `RDCU_ISO_AT_FRAME`), `StartFrame`; the host copies each packet's offset and length in and its actual and status back |
| the pipe's `StreamId` | `StreamId` |
| `SysVa`; the MDL with `MapBase`, `MapCount` and the map registers | `Buffer`; `Pages`, `PageCount`, `PageOffset` (device addresses of 4,096-byte pages, the host's mapping); until the map's move the chunk's mapping is a host call (`HcdDmaMapQueue`, below) |
| `Status`, `Engine`, the engine's USBD status | `Status` (`RDCU_OK`, `RDCU_E_*`); the engine's own code for the host's finer report kept in `Core[1]` (adopted for the work, open to the maintainers) |
| `Irp`, `Urb`, `Pdo`, `Mdl`, `OwnMdl` | the host's wrapper around its `RDCU_XFER` (`Context`), never the core's |
| the core's private words | `Core[0]` the record holding it, `Core[1]` the engine's code; the rest unused |

- **Where the URB becomes a transfer:** the host, in `HcdUrbIoRequest` (`rdcu_hcd_urb.c`, the request read once at dispatch) and its io callers that stay (`hcdWaitingLaunch`, `hcdLaunch`'s host part): it fills an `RDCU_XFER` from the URB and its MDL, submits it, and parks the IRP on the pipe's `Waiting` list when the core has no record free (`RDCU_E_BUSY`), as today.
- **What the callback carries back:** the transfer, its `Status` and `Actual`, each packet's `Actual` and `Status`, and `Core[1]`; it runs once, outside every lock, in deferred context (from the core's completion pass, today `HcdIoDeferred`'s walk of the done list) or from a stop; the host's callback completes the IRP, frees an MDL it built and releases its map.
- **Cancellation:** a cancel routine (the host's) calls `xfer_cancel_request(pipe)` (today `HcdIoPipeMarkAll`: marks, wakes the thread); the thread's `xfer_cancel` (today `HcdIoPipeCancelAll` and `hcdWaitCancelledOne`'s 1 ms waits) does the hardware's part and waits until no mark is left. An IRP still on `Waiting` is the host's to cancel alone.
- **The completion pass** (adopted for the work, open to the maintainers; written before its code). `HcdIoDeferred`'s tail for one record interleaves host and core work: the URB's length and status, the built MDL's free and the cancel routine's disarm run before the record's release; the release (under the controller lock) may hand the record, and its host part with the transfer in it, to the next waiting IRP; only then is the IRP parked, refused later or completed, the counts dropped and the next IRP launched. One callback cannot both run before the release and complete the IRP after it. Of the three shapes weighed (a: the host part keeps a "done" copy written before the release; b: the transfer's `Context` names the IRP and the callback finds the URB and PDO from it; c: two host calls, one before the release and the callback after), (b) is taken, with the disarm kept as a host step before the release, as in (c), until the cancel moves with `xfer_cancel_request`. So `Context` is the IRP, where `c550b8b` made it the host part, set at both claims (`hcdTakeRecord`, and `hcdRecordRelease`'s hand-over to a waiting IRP) and NULL while the record is free. Per record, in this order:
  1. *The core's end.* The status and bytes as today; the transfer the record carries gets `Status` (`RDCU_OK` or `RDCU_E_*`), `Actual` (the bytes done) and `Core[1]` (the engine's own USBD code, which the host writes into the URB). Bulk-Only's end (`HcdBotXferEnd`, a seam call) as today.
  2. *The host's ending step, before the release* (outside every lock; the record still claimed, so it keeps its pipe): the usbdx notes, the URB's `TransferBufferLength` and status, the built MDL's free and the cancel routine's disarm (`hcdCancelOff`). The disarm stays outside the controller lock and before `hcdRecordRelease`; `CancelsRunning` keeps protecting the record's storage while a cancel routine that already ran reads it, and that routine's comparison of the IRP and `Seq` under the lock keeps refusing a cancel meant for an earlier claim (`hcdCancel`).
  3. *The core's release.* The exclusive, wide and ring-wait releases and the pipe's release as today; then, under the controller lock, the core copies the transfer into storage of the pass's own, its `Context` (the old IRP) read before the release can overwrite the claim, with the park's tokens taken while the record still keeps its pipe: `Core[2]` the park handle (NULL for the default pipe, else the pipe, an opaque token compared and never dereferenced after), `Core[3]` the pipe's parent (likewise), `Core[4]` the containment as sampled when the record was taken off the done list (not read again, and the pipe never rebuilt from the URB the ending step rewrote), `Core[5]` whether the ring had the transfer; and the device record. Then `hcdRecordRelease`: the record free, or claimed for the next waiting IRP, which becomes its transfer's `Context`.
  4. *The callback* (the host's, outside every lock, once): it receives the copy. The IRP is `Context`; its URB is the argument of the IRP's current stack location and its PDO the IRP's `DriverContext[2]`, which `HcdIoSubmit` writes under the lock before a claim and `hcdPark` before a wait. A transfer ended `DEVICE_GONE` is parked on its PDO with the tokens (`HcdIoPark`), still counted in the PDO's `UrbsPending`; one that failed before the ring had it is refused at the next tick (`HcdIoRefuseLater`); any other completes with `Core[1]`. Unless parked, `UrbsCompleted` and the PDO's `UrbsPending` drop here, after the client's completion.
  5. *The core's last.* The device's `Refs` drops, the old counts only after the old completion's tail; then the next IRP, if the release handed it the record, is launched (`hcdLaunch`, its URB and PDO from the IRP), as today.
  - *Why a copy.* The transfer's storage is the record's host part (`HCD_XFER_HOST.Xfer`), which the release reassigns to the next waiting IRP and a pipe's close may free once the record is free, even while a client's completion routine runs and resubmits; so nothing reads `Client` or `Host` of the old claim after the release, and the callback's argument is the copy, alive on the pass's stack until the callback returns. The contract keeps its meaning: the callback receives the transfer as accepted, with `Status` and `Actual` filled, and the core reads nothing of it once the callback starts; a host whose own storage is reused before its callback, as this one's is, is given a copy. A sentence saying so goes into `rdcuhost.h`'s ownership comment with the code (rdc-usb-core's rule on `src/include` applies: a comment of the contract, its record named there), and `Core[2]` to `Core[5]` are named there as this interim's words for the host's callback.
  - *Surprise removal.* The PDO's closing and parking keep their synchronization (`hcdAbortedLocked`, `HcdIoPark`'s refusal on a closed PDO); the old PDO stays counted until the client's completion has run; and a transfer that gave the controller client pages directly when the halt was not proven gets no callback and stays pinned (choice 6), as `rdcuhost.h` states.

### 12.5 Staging

- **The core's:** the selection (direct pages or staged, `XhciDmaStaging` and its default kept, choice 6), the bounce pool's bookkeeping (slabs, reserves, smalls, the isochronous shares; `hcdStageTake`, `hcdStageGiveLocked`, `hcdStageSlabReserve`, `HcdStagePipeOpen` and the streams' and pipes' closes), the admission pass and its order (`StageQueue`, `hcdStagePick`, `hcdStageFill`, `hcdStagePass`), the copy-out and its retry (`StageCopyQueue`, `hcdStageCopyWait`, `hcdStageRetryCopies`), the quarantine of a hold (`StageHold*`, `hcdStageHoldTakeLocked`, the hold's pass), the counters and notes.
- **The host's, behind `xbuf_map` and `xbuf_unmap`** (G18; optional, never waiting, an explicit failure and retry): mapping a window of the client's buffer for the CPU's copy (`IoBuildPartialMdl` and `MmMapLockedPagesSpecifyCache` on the window MDLs `StageWin`, `BotWin` and the probe's), so `hcdStageMap`, `hcdStageWinTake`, `hcdStageWinGive`, the probe and `HcdStageCopyHead` stay, and `hcdStageCopy` calls `xbuf_map` where it maps today. A refused map is the copy's existing retry (`StageMapFails`, `StageRetryMs`).
- **The lock:** `StageLock` is the contract's staging lock: `RdcuSvcStageLock(host)` returning a token and `RdcuSvcStageUnlock(host, token)`, on WDM the `KSPIN_LOCK` the host keeps; the lock order is the contract's (the controller lock, then staging, never the poll lock with it).
- **The timers:** `StageTimer` (the copies' retry, `StageRetryMs`) and `StageHoldTimer` (the hold's poll) are two logical deadlines of the core, armed through `defer_at` (G9, decided) and served by `ctl_deferred`; `StageDpc` (a pass asked from a context that cannot run it) is a deferred run asked through `kick`. Their `KTIMER` and `KDPC` stay the host's until then; `StageTimerArmed` and `StageTimerSet`, the deadlines' own state, are the core's.

### 12.6 The device-event routing

`rdcu_hcd_dev.c` is the engine's callbacks (`xhci_hw.h`: `XhciSlotCommandEvent`, `XhciSlotTransferEvent`, the save gate's, the invalidation's, the root hub's): already called by the core, they move whole into a core file of their own, `candidate/xhci98/xhci_devev.c`. The routing at 254-350 stays as it is: an EP0 retirement that is the thread's own record sets `Ep0Done` and the EP0 event (`RdcuSvcEventSet`); a URB's record goes to the done list (`HcdIoRetired`, which moves with `rdcu_hcd_io.c`), where the core's completion pass runs its callback; a hub's status-change transfer and Bulk-Only's medium check go to `HcdHubXferRetired` and `HcdBotXferRetired` (the six files: seam calls until step 5). The command's completion sets the command event (`XhciSlotCommandEvent`, `XhciSlotCommandAbortEnded`, `XhciSlotCommandLost`).

### 12.7 `rdcu_hcd_io.c`: what moves and what stays

The pipe engine moves: the pipe's set-up (`HcdIoPipeInit`, `HcdIoPipeInitEp0`), the record's fill and publication (`hcdFill`'s core part, `hcdGo`, `hcdStart`, `HcdIoMapped`, `hcdChunkPublished`), the wide entries and refills (`hcdWide*`, `HcdIoRefillFlush`, `HcdIoWideStop`, `HcdIoTruncating`), isochronous admission, fill, publication and completion, the pause and resume (`HcdIoPipePause*`, `HcdIoPipeUnpauseLocked`, `HcdIoPipeResume`, `HcdIoDeviceIdleLocked`), the release (`HcdIoPipeRelease`), the cancel marks and the cancelled wait (`HcdIoPipeMarkAll`, `hcdCancelAllOne`, `HcdIoPipeCancelAll`, `hcdWaitCancelledOne`, `HcdIoPipeWaitCancelled*`, `HcdIoCancelPdo`), the retirement and drain (`hcdIoRetire`, `HcdIoRetired`, `HcdIoRemoved`, `hcdDrainOne`, `HcdIoDrainPipe`, `HcdIoWaitPipe`, `HcdIoDeviceDrain`, `HcdIoShutFlush`), the TSC stamps. What stays: 12.2's list, the IRP's dispatch, cancel routines and completion.

### 12.8 The order of commit pairs

Each pair builds, both comparisons at 0 differences, the self-tests passing, each moved file compiled alone as a host unit, the four images built, the imports unchanged or explained:

1. The events as `RDCU_EVENT`, with `rdcuhost.h` staged (12.1).
2. The plain fields of `HCD_CONTROLLER` the three files name, by subsystem, each a group of `field_moves`: `rdcu_hcd_io.c`'s, `rdcu_hcd_stage.c`'s, `rdcu_hcd_dev.c`'s (12.9).
3. `LIST_ENTRY` for the core, the `record_moves` rule with its self-tests, then the records' types (12.3), each record one pair.
4. The transfer object: `Client` in the record, the URB's translation into `RDCU_XFER`, the callback.
5. The functions, by file: `rdcu_hcd_dev.c`, then `rdcu_hcd_stage.c`, then `rdcu_hcd_io.c`, each by `scripts/arrival/hcd-ranges.json`.

### 12.9 The fields

Of the fields of `HCD_CONTROLLER` the three files name that the state step left (section 11.3): **67 move** in three groups (11, 44 and 12), **3 become `RDCU_EVENT`** (12.1), the rest stay.

| Group | Fields that move | Stay with the host, and why |
|---|---|---|
| 5, `rdcu_hcd_io.c` | `IsoBeiTds`, `IsoPageLargestPackets`, `IsoPageLargestTrbs`, `IsoStageRefused`, `IsoStartsFirstFrameId`, `IsoStartsSia`, `IsoTdLengths`, `IsoTrbs`, `RefillHead`, `WidePool`, `WideScratch` | `DoneList` (until the completion pass moves, 12.4); `CancelsRunning`, `ParkClosed`, `WaitingKicks`, `UrbsCompleted`, `UrbsGone`, `UrbsMdlShort`, `UrbsWaited` (cancel routines, parked IRPs, URB bookkeeping); `UasTele` (the class drivers' telemetry, an IOCTL's); `MapRegisters` (the adapter's); `PdoListLock`, `DevicePdos`, `GonePdos`, `RemovedPdos` (the PDO lists) |
| 6, `rdcu_hcd_stage.c` | `QemuMapProbe`, `QemuStagePool`, and 42 `Stage*` words: the admission, pass, hold and copy state and counts, the pool's slabs and counts, `StageNt`, `StageTimerArmed`, `StageTimerSet`, `StageHoldX`, `StageSlabs` (a pointer to slab records) | `StageLock` (a host lock behind the contract's staging lock); `StageTimer`, `StageTimerDpc`, `StageHoldTimer`, `StageHoldDpc`, `StageDpc`, `StageDpcsInFlight` (kernel objects and their rundown); `StageQueue`, `StageCopyQueue` (lists, until `LIST_ENTRY` is the core's, 12.3); `StageWin`, `StageWinBusy`, `BotWin`, `BotWinBusy`, `StageProbeMdl`, `StageProbeVa`, `StageProbeMdls`, `StageProbeArmed` (MDL windows, `xbuf_map`); `StageCtlVa`, `StageCtlPa` (a DMA block's addresses, until `dma_alloc` gives the 32-bit one) |
| 7, `rdcu_hcd_dev.c` | `Ep0Recoveries`, `PortEvents`, `ResumeInvalidating`, `ResumeSlotsInvalidated`, `SlotFatalEvents`, `Trace`, `TraceCap`, `TraceCapAt`, `TraceCapHead`, `TraceCapSeq`, `TraceCapWhy`, `TraceHead` (the trace ring and its capture, two-dimensional arrays the first scan misread, added when the group was made; section 13) | none |

`IsoStageRefused` is named by both `rdcu_hcd_io.c` and `rdcu_hcd_stage.c`; it moves with group 5. Pointers to records the host still defines (`RefillHead`, `StageHoldX`, `WidePool`, `StageSlabs`) are written with their structure tags, as the state step did for the device record.

### 12.10 The interim seam after this step

The calls the moved code of this step will make to the Windows host, by the scan of the functions that move whole or with pinned edits and the core parts of the splits (50 distinct functions of this tree), each with the milestone at which it goes:

| Call (file here) | Called from | Goes at |
|---|---|---|
| `HcdThreadWake` | dev 6, io, stage | `wake_work` (base service): renamed when `ctl_work` exists (section 7, step 6) |
| `HcdHubXferRetired`, `HcdBotXferRetired`, `HcdBotAdmitLocked`, `HcdBotXferEnd` (hub, bot) | dev, io | the six files' extraction (step 5) |
| `HcdCfgFailDevice`, `HcdCfgFlushDevice`, `HcdSuspDeviceGone`, `HcdSuspNotificationLocked`, `HcdEnumLeftHcrstLocked`, `HcdDeviceVidPid`, `HcdTolCycleMark`, `HcdQuirkLinkNoOp` (cfg, susp, enum, quirk) | io, dev | step 5 |
| `HcdDmaMapQueue`, `HcdDmaUnmap` (dma) | io | the transfer's pages at submit (12.4), with the DMA layer's move |
| `HcdDmaStreamAlloc`, `HcdDmaStreamFree` (dma) | stage | `dma_alloc`, `dma_free` (base): renamed with the DMA layer's move |
| `HcdPoolAlloc`, `HcdPoolFree` (pool) | stage | `mem_alloc`, `mem_free` (base) |
| `HcdPoolMdlBuild`, `HcdPoolMdlFree`, `HcdPoolWindowMdl` (pool) | io, stage split parts | host side of the transfer and of `xbuf_map` (12.4, 12.5): stay with the host parts |
| `HcdUrbIoRequest` (urb), `HcdPdoOwnsPipe` (pdo), `XhciUsbdx*` (usbdx) | io split parts | stay with the host parts |
| `HcdRelativeMs`, `HcdTolNow` (svc) | stage | `defer_at`, `clock_ms` (base) |
| `HcdTscStamp`, `HcdTscRead` (io) | io, stage | `clock_fine` (base) |
| `HcdInjContainNoProof` (inj) | stage | the hook table (G17) |
| `HcdDoorFlushDevice` (door) | io | the door's own move (the survey's later steps) |
| the stays of `rdcu_hcd_io.c` and `rdcu_hcd_stage.c` named in 12.2 (`hcdTakeRecord`, `hcdRecordRelease`, `hcdPark`, `hcdWaitingFlush`, `hcdWaitingRefuse`, `hcdWaitingStart`, `hcdWaitingLaunch`, `hcdCancelOn`, `hcdCancelOff`, `hcdIoPipeIdleLocked`, `hcdPlanChunk`, `HcdIoIsoRefused`, `HcdIoPark`, `HcdIoHoldUnreadable`, `HcdIoRefuseLater`, `hcdStageDirect`, `hcdStageMap`, `hcdStageWinTake`, `hcdStageWinGive`, `hcdStageProbeOpen`, `hcdStageQemuDetached`) | io, stage | the transfer object (12.4) and `xbuf_map` (12.5): each becomes the host's side of a contract call, never a call from the core |

Nothing in it is a controller operation the core needs from Windows to run a transfer except the chunk's mapping (`HcdDmaMapQueue`), which the transfer's page list replaces; that is the next milestone for a DOS host after this step.

## 13. What was done of the third step, and what remains

Recorded in `docs/testing/executor-move-io-fields.md`, `docs/testing/executor-move-records.md`, `docs/testing/executor-move-device-layer.md` and `docs/testing/executor-move-completion-staging.md` (commits, checks, sizes, the guest readings). Adopted for the work, open to the maintainers, as section 12.

### 13.1 Done: the events, the fields and the records (section 12.8, pairs 1 to 3)

- **The events** (12.1). `CmdDoneEvent`, `XferDoneEvent` and `EnumDetachDone` are `RDCU_EVENT` storage in `XHCI_CORE` (three ranges of xHCI98's `hcd.h`, each line an edit, `KEVENT` to `RDCU_EVENT`; `xhci_core.h` includes `rdcuhost.h`). `scripts\build-wdm.ps1` stages `rdcuhost.h` from the core checkout and holds it to the pin. This host's four event services are in `rdcu_hcd_svc.c`, the `KEVENT` asserted to fit the storage in size and alignment; the 26 sites make, set and clear through them, and the waits take the `KEVENT` through `HcdEventKe`.
- **The fields** (12.9). Three groups of the field-path rule: 5 (`rdcu_hcd_io.c`, 11 fields, 44 sites), 6 (`rdcu_hcd_stage.c`, 44 fields, 239 sites), 7 (`rdcu_hcd_dev.c`, 12 fields, 36 sites). 220 fields of `HCD_CONTROLLER` are the core's now (150 before the step, the 3 events and 67 more here), 3,176 host sites through the rule. Every field `rdcu_hcd_dev.c` names is the core's. Two corrections against section 12: group 7 holds the trace ring `Trace` and its capture `TraceCap` too (the scan of 12.9 misread a two-dimensional array's name), and `HCD_STAGE_HOLD_COPIES`'s two accesses through its parameter are a region, found by the test build's compile.
- **No function of the three files moved**: the four functions of the place's read moved with the device record (below), and the interim seam is still `xhci_reset.h`'s two calls, the call for the place replaced by `HcdDeviceVidPid`; 12.10 is the inventory after the step's functions move.
- **The list link and the record rule** (12.3). rdc-usb-core's `candidate/xhci98/xhci_list.h` declares `LIST_ENTRY` and its operations for a build with no kit, with its host suite; `scripts/arrival-wdm/arrival.py` has the rule `record_moves` with its self-tests.
- **The plain records** (12.3). `HCD_ISO_BLOCK`, `HCD_WIDE_ENTRY`, `HCD_ISO_PAGE`, `HCD_STREAMS` and `HCD_STAGE_SLAB` are in rdc-usb-core's `candidate/xhci98/xhci_rec.h`, a header of the transfer layer's records which `xhci_core.h` includes; with them the two layout assertions that name only them and the slab's three states. A block's address in them is `RDCU_DEVADDR`. How the host's sites were kept few: `HcdDmaStreamAlloc` and `HcdDmaStreamFree`, the interim form of `dma_alloc` and `dma_free`, give and take the 32-bit device address themselves (the allocator under them already refuses a block whose high part is not 0), so each call keeps its text; the pipe's three addresses (`IsoPagePa`, `StagePa`, `ReserveOwnPa`), the controller's `StageCtlPa` and two locals take the type in place, ahead of their records' moves; what is left is fifteen reads of a low part and one of a high part, 25 regions in all, against the 71 sites section 13.2 expected.
- **The transfer record** (12.3). `HCD_XFER` is in `xhci_rec.h` with its states, `HCD_SG_ELEMENTS`, `HCD_STAGE_TD_SLABS` and its list's assertion. Its eight fields that are Windows objects or point into the client's request (`Irp`, `Urb`, `Mdl`, `OwnMdl`, `MapBase`, `MapCount`, `LengthOut`, `Pdo`) are this host's `HCD_XFER_HOST` (`rdcu_hcd.h`), which the record points to by `Host`, an incomplete type to the core. The host parts are allocated with the record: after a pipe's records (`HCD_PIPE_BYTES` counts them, `HCD_PIPE_HOSTS` finds them), after the device record for its default pipe's (`HCD_DEVICE_BYTES`, `HCD_DEVICE_EP0_HOSTS`), and in `HCD_CONTROLLER` for the register-free check's two probe records (`WideProbeHost`); `HcdIoPipeInitCount` sets each record's `Host` once, and nothing clears or copies a record after. Two corrections against section 12.3: the record rule does not fit this record, since `Irp` is declared by three structures of `rdcu_hcd_susp.c` too (the rule reads the headers' structures only and would rewrite those sites), and `Mdl`, `LengthOut` and `Pdo` by other structures of the header; every site of the eight fields is reached through the name `x`, so they are one entry of the field-path rule with `base` `x` and `into` `Host`, 97 sites in four files (`rdcu_hcd_io.c` 58, `rdcu_hcd_dma.c` 24, `rdcu_hcd_stage.c` 9, `rdcu_hcd_bot.c` 6), and the probe's two accesses through the controller are regions. `record_moves` has no entry yet.
- **The pipe record** (12.3). `HCD_PIPE` is in `xhci_rec.h` with the counts of the records a pipe carries (`HCD_PIPE_XFERS`, `HCD_STREAM_XFERS`, `HCD_ISO_PIPE_XFERS`) and the assertion on a cancel's walk (`hcd_cancel_tds`); its three block addresses are `RDCU_DEVADDR`. `Waiting` is this host's `HCD_PIPE_HOST` (`rdcu_hcd.h`), allocated with the pipe after its records' host parts (`HCD_PIPE_BYTES`; `HCD_DEVICE_BYTES` for the default pipe's), and `HcdIoPipeInitCount` sets the pipe's `Host` once. Its 11 sites (`rdcu_hcd_io.c` 9, `rdcu_hcd_cfg.c` 1, `rdcu_hcd_dev.c` 1) are the record rule's first entry: no other structure of the headers declares the field.
- **The device record and the place's read** (12.3). `HCD_USB_DEVICE` is in `xhci_rec.h`; `Pdo` and `SlowDeferred` are this host's `HCD_DEVICE_HOST`, allocated directly after the record and before its default pipe's host parts (`HCD_DEVICE_HOST_OF`), its `Host` set where the record is made in `rdcu_hcd_enum.c`. A correction against 12.3: since four other structures declare a `Pdo`, the device's 62 sites went by the field-path rule, under its two base names (entries 9 and 10: `dev`, 57 sites in six files; `Device`, 5 in two); `SlowDeferred`'s 10 sites by the record rule's second entry. `hcdSvcWhyPlaceLocked` and its three callers (`HcdSvcRecordWhyLocked`, `HcdSvcWhyStageLocked`, `HcdSvcWhyPlaceLocked`) are in `xhci_reset.c`, taking `XHCI_CORE`; `HcdSvcWhyPlacePortLocked` is gone on both sides, and the reset transition's one read through the seam is now `HcdDeviceVidPid` (`rdcu_hcd_enum.c`), a read of the device record's descriptor that could move whole and is left for the six files' step (12.10). These are the step's first functions moved: 4, none of the three files'.
- **The fields left for the lists** (12.9). `StageQueue`, `StageCopyQueue`, `DoneList`, `StageCtlVa` and `StageCtlPa` are `XHCI_CORE`'s, the slab's device address `RDCU_DEVADDR`: the field-path rule's eleventh entry, 43 sites (`rdcu_hcd_stage.c` 28, `rdcu_hcd_io.c` 12, `rdcu_hcd_dma.c` 2, `rdcu_hcd_cfg.c` 1). 225 fields of `HCD_CONTROLLER` are the core's; the field rule holds 232 field entries (222 of the controller's, the three events being regions; the transfer record's eight; the device's `Pdo` under its two base names) and 3,377 sites, the record rule 2 fields and 21 sites.
- **`Client` in the transfer record** (12.4; rdc-usb-core `c92667d`, here `c550b8b`). `HCD_XFER` holds `Client`, a pointer to the contract's `RDCU_XFER` under its structure tag, set while the record is claimed and NULL while it is free. The transfer itself is in the record's host part (`HCD_XFER_HOST.Xfer`), so no transfer allocates; `HcdIoPipeInitCount` sets each transfer's `Context` to its host part (to be the IRP under 12.4's completion pass, below) and `hcdTakeRecord` and `hcdRecordRelease` set and clear `Client` at a claim, a hand-over to a waiting IRP and a free.
- **The transfer's fill** (12.4; here `89fbc6c`, rdc-usb-core unchanged). `hcdFill`'s host part, `hcdXferOfRequest`, fills the transfer from the URB's request (the pipe, the buffer and its length, the direction, `RDCU_XFER_SHORT_OK`, the SETUP bytes, the isochronous start policy) after holding the URB's function to its pipe's type; `hcdFill` sets the engine's fields from the transfer and the pipe's type, each to the value the request gave it. The MDL, staging and map branches are unchanged: the transfer's `Pages` are not filled yet, the chunk's mapping still being `HcdDmaMapQueue` (12.10).
- **The device layer** (12.6 and 14.3; rdc-usb-core `dff40fb` and `597d79c`, here `e3dfe4e` and `f8922a5`). The functions of `rdcu_hcd_dev.c` are rdc-usb-core's `candidate/xhci98/xhci_devev.c` (seven ranges of xHCI98's `hcd_dev.c`), taking `XHCI_CORE` (`XhciCoreFromExt` where the host used `HcdControllerFromExt`) and calling the host through its handle; `xhci_devev.h`, written new, declares the functions this host calls (`HcdDevRetryReplay`, `HcdTraceLocked`, `HcdTrace`, `HcdTraceCapture`, `HcdDevStopSettle`) and the interim seam's calls into this host (12.10's rows for dev). The three command events and the EP0 event are set through `RdcuSvcEventSet`. Two corrections against 12.2: `hcdPipeSaveBusy`'s split leaves the host `HcdPipeWaiting` (whether IRPs wait for the pipe's record), and `hcdSysUnitsNow` (the system time in the notes' units) stays with the host, no service of the contract giving a system time; it is a seam call. Selective suspend's edge is built as 14.3 proposes, with two of its three entries (`XhciSuspEdgeNotification`, `XhciSuspEdgeStopSeen`): `xhci_suspedge.h` under the switch `XHCI_SUSP`, `xhci_suspedge.c` (the Device Notification Event's hook and `hcdDevStopUntouched`, two ranges), which this driver builds with the switch defined for both flavours; the third, `XhciSuspEdgeDeviceGone`, comes with `rdcu_hcd_io.c`. `HCD_DEV_FROZEN` is in `xhci_rec.h`. Every moved core file is compiled alone a fourth time without the switch. What `rdcu_hcd_dev.c` holds now is `hcdSysUnitsNow` and `HcdPipeWaiting`.

- **The completion pass** (12.4; here `cef96c7`, rdc-usb-core unchanged). Built as 12.4 designs it, with two corrections. The usbdx notes and Bulk-Only's end stay where they ran, after the core's end and before the host's ending step (`hcdXferEnding`), rather than inside that step; the order of every line is the source's. And the transfer's `Context` is set in the host part (`x->Host->Xfer.Context`) at the hand-over, so a free record's transfer names no IRP while its `Client` is NULL. `hcdXferRdcuStatus` maps the engine's USBD status to the contract's (`SUCCESS` to `RDCU_OK`, `CANCELED` to `RDCU_E_CANCELLED`, `DEVICE_GONE` to `RDCU_E_GONE`, `STALL_PID` to `RDCU_E_STALL`, `ERROR_SHORT_TRANSFER` to `RDCU_E_SHORT`, any other to `RDCU_E_IO`); the callback, `hcdXferDone`, reads only the copy. The sentence 12.4 owes `rdcuhost.h`'s ownership comment, with `Core[2]` to `Core[5]` named, goes into the contract with the services of the quirks' move (rdc-usb-core's record for them, which also changes `src/include`).
- **Staging** (12.5; rdc-usb-core `d77a5a2`, here `23e7224`). The functions 12.2 counted as whole or with pinned edits, and the hold, are rdc-usb-core's `candidate/xhci98/xhci_staging.c` (eight ranges of xHCI98's `hcd_stage.c`), its constants and the seam `xhci_staging.h`; the constants of `hcd.h` staging reads are `xhci_rec.h`'s. Corrections against 12.2 and 12.5, all for this interim: the six splits are not cut yet; what holds a Windows object stays whole with the host (the copy `hcdStageCopy`, the copy-out `hcdStageCopyOut`, which reads an isochronous URB's packets until the transfer's `Packets` are filled, the deferred routines, `HcdStageOpen`, `HcdStageClose`, `HcdStageNotes` and the stop's drain), and the core calls them through the seam. The staging lock is not yet `RdcuSvcStageLock`: the moved code keeps its `KIRQL` locals, as the controller lock's interim form `XhciControllerLockAcquire` does, and takes this host's spin lock through `HcdStageLock` and `HcdStageUnlock`; the contract's lock comes with the contract's tokens for both locks. The two timers are not yet `defer_at` deadlines: the moved code arms them through `HcdStageTimerArm` and `HcdStageHoldArm` with the same periods, since no core deferred entry serves deadlines yet. The kernel's interlocked operations in the moved code are the contract's `RdcuSvcAtomicAdd` and `RdcuSvcAtomicXchg` (G1), which this host now gives; on Windows 98's kernel, which exports no exchange-add, an add of more than one step is a run of single steps (`docs/testing/executor-move-completion-staging.md`). `xbuf_map` is not used yet: the copies stay whole with the host.
- **The pipe engine** (12.7 and 14.3; rdc-usb-core `0a20f7f`, here `3c245d9`). A record's start and publication, the wide entries and refills, the pause and resume, the cancel marks and the cancelled wait, the retirement and the drains are `xhci_xferio.c`, with `xhci_xferio.h` written new for the engine's functions and the seam's calls; the constants it reads are in `xhci_rec.h`. Corrections against 12.7 and 12.2: the functions that read a Windows object stay whole with the host, as staging's splits did (the fill from the URB and the wide entry's claim, an isochronous URB's admission, fill, publication and completion, the launch, which arms the cancel routine, the PDO's cancel, the wait for a pipe and the departing device's wait); the engine calls the isochronous fill and publication and the waiting IRPs' take and refusal through the seam, asks whether a record serves an IRP (`HcdXferHasRequest`) and waits 1 ms through the host (`HcdIoWaitTick`, sleep's interim form). The record's start is `hcdIoStart` in the core (`rdcu_hcd_pnp.c` has a static `hcdStart`). The device drain calls `XhciSuspEdgeDeviceGone`, the edge's third entry. The device layer's and staging's calls of `HcdIoRetired`, `HcdIoRefillFlush` and `HcdIoMapped` are calls within the core. Test record: `docs/testing/executor-move-transfer-path.md`.

### 13.2 What remains of the third step

In section 12.8's order, each a commit pair as before:

Items 1 to 3 are done (13.1): the list link and the record rule, every record's type, the fields left for the lists, and the transfer object with its completion pass and `Core[1]`. Item 4 is done: `rdcu_hcd_dev.c`, `rdcu_hcd_stage.c` and `rdcu_hcd_io.c` (the splits of the last two left whole with the host for this interim), with selective suspend's third edge entry, `XhciSuspEdgeDeviceGone` (14.3).

1. **`LIST_ENTRY` for the core and the `record_moves` rule** (12.3): `xhci_compat.h` declaring the list link and its five operations where no kit does, with a host test; the rule in `scripts/arrival-wdm/arrival.py` with its self-tests both ways (the sites rewritten pass; a site left, a field of another record rewritten, a field declared by two structures taken, a count other than pinned, each fail).
2. **The records' types** (12.3), one pair each: `HCD_STAGE_SLAB`, `HCD_ISO_PAGE`, `HCD_STREAMS`, `HCD_WIDE_ENTRY` and `HCD_ISO_BLOCK` (whole, `PHYSICAL_ADDRESS` to `RDCU_DEVADDR`); then `HCD_XFER` (less its IRP, URB, MDL, PDO and map fields, which go to the host's transfer); `HCD_PIPE` (less `Waiting`); `HCD_USB_DEVICE` (less `Pdo` and `SlowDeferred`), with `hcdSvcWhyPlaceLocked` moving into `xhci_reset.c` and `HcdSvcWhyPlacePortLocked` going. With them the fields 12.9 left for the lists: `StageQueue`, `StageCopyQueue`, `DoneList`.
3. **The transfer object** (12.4): `Client` in the record; the URB's translation into `RDCU_XFER` in `HcdUrbIoRequest` and the io stays; the completion callback; `Core[1]` for the engine's own code.
4. **The functions, by file**: `rdcu_hcd_dev.c` (35 whole, 910 lines, into `xhci_devev.c`; `hcdPipeSaveBusy` split), then `rdcu_hcd_stage.c` (13 whole, 23 with pinned edits, 6 split; the staging lock as `RdcuSvcStageLock`, the two timers as `defer_at` deadlines, the window maps behind `xbuf_map`), then `rdcu_hcd_io.c` (49 whole, 7 with pinned edits, 10 split). Each moved file compiled alone as a host unit; the interim seam's inventory of 12.10 written as the header of the calls to the host.

The fields of `HCD_CONTROLLER` the two files still name after this part, read again after the fields left for the lists moved: in `rdcu_hcd_io.c` 13 (`CancelsRunning`, `ParkClosed`, `WaitingKicks`, `UrbsCompleted`, `UrbsGone`, `UrbsMdlShort`, `UrbsWaited`; `UasTele`; `MapRegisters`; `PdoListLock`, `DevicePdos`, `GonePdos`, `RemovedPdos`), all the host's; in `rdcu_hcd_stage.c` 15 (12.9's list less the two queues and the control slab's addresses), all the host's, the deadlines' kernel objects among them, which become `defer_at`. `rdcu_hcd_dev.c` names none.

### 13.3 The next step's exact inputs: the poller and deferred delivery; start, recovery, containment and stop (section 7.1, step 4)

Read on this tree after this part; to be taken after the rest of step 3 (13.2), which the poller's and the stop's code call.

- **The poller, `rdcu_hcd_poll.c`** (26 functions, 718 lines): it names 27 fields of `HCD_CONTROLLER` not yet the core's: the poll lock `PollLock` (the contract's `poll_lock`, record 0006, "What must be fixed", item 3); the timer and DPCs `PollTimer`, `PollTimerDpc`, `IsrDpc` and the DPC rundown `DpcsInFlight`, `DpcClosed` (`defer_at` and the host's deferred entry; G9 decided); the interrupt `Interrupt`, `IntDelivery` (the host's; choice 10); the poll's own words `Poll`, `PollObs`, `PollValues`, `PollDelivery`, `PollReason`, `PollOwedState`, `PollPortsBusy`, `PollContainAsked`, `PollEventSeen`, `PollLastEvents`, `PollLastEventTime` (the core's); `ControllerStarted`, `SuspendedInD0`, the common buffer's record `Common`, the timer block `Tmr`, and the test build's `QemuDeadAt`, `QemuDeadClaims`, `QemuDeadLatched`, `QemuDeadLine`. The move to polling (choice 14, `hcdPollMove`) is told to the host by `RdcuSvcDeliveryPolled`.
- **Start, recovery, containment and stop, `rdcu_hcd_ctl.c`** (60 functions, 1,908 lines): 141 fields not yet the core's. The controller operations' move: the event ring's pick and route (`Evt*`), the shut flush (`ShutFlush*`), the isochronous proofs (`Iso*`), `SuspendHaltProven`, `UnplugAtOnce`, `WideSwitch`, `CancelOut`. The Windows host's stay: the BAR and its mapping (`Bar*`), the DMA adapter (`Dma`, `MapRegisters`), the common buffer's allocation (`CommonVa`, `CommonPa`), the interrupt's connection (`Int*`, `Msg*`, `MsiFilter`, `NoRoute*`, `Pirq*`), the helper (`Hlpr*`), the port switchover's (`Psw*`), the filter's (`Filter*`), the door's (`Door*`), the thread's (`ThreadObject`, `ThreadExited`, `WorkEvent`), the power gate (`PowerGate`, `PowerGateLeaves`), `LinkRecoverTimer`, `ControllerLock`, `LowerDevice`, `Pdo`, silent mode's (`Silent*`), the injection's (`Inj*`) and the test build's `Qemu*`. The orchestration to move: `hcdStartBody` and `hcdStopBody` (record 0006, choice 8: `ctl_stop`, the host's close and drain, `ctl_release`), `hcdRecover` (choice 7, run in the work entry's pre-pass phase under the power gate's rule, boundary detail (a)), the containment's entry. The power gate is the host's (decided: "The host guarantees it").
- **The core state's lifetime** (12.1): entered in record 0006 under choice A, adopted for the work, open to the maintainers, with the source-pinned inventory of what each start resets and keeps, and in `rdcuhost.h` version 0.2 as `RdcuCtlCreate` and `RdcuCtlDestroy` around the starts (rdc-usb-core `b80ce58`); `XhciCoreCreate` and `XhciCoreFree` are their interim form. The start and stop orchestration moves onto that form.

## 14. Selective suspend as a build option of the core: the reaches met, and the edge proposed

The maintainers' decision is `docs/roadmap.md`, question 77: selective suspend is a build option of the core, never built by the monolithic hosts, built by the WDM driver and off by default. What follows is this note's part of it, adopted for the work, open to the maintainers: every place where the records and functions of the third step (section 12) reach into selective suspend, and the edge proposed for each, so that the moved files do not weave the unit in. Built with the device layer's move, two entries of three (section 13.1); the third comes with `rdcu_hcd_io.c`.

### 14.1 The reaches, in the three files that move

| Where (this tree) | What it reaches | Kind |
|---|---|---|
| `rdcu_hcd_dev.c`, the Device Notification event's handler (the lines that test `hc->Core->SuspOn`, decode with `XhciSuspDnDecode` and call `HcdSuspNotificationLocked`) | the unit's switch, its pure decode (`xhci_susp.c`) and its executor's notification entry (`rdcu_hcd_susp.c`) | a call into the unit |
| `rdcu_hcd_dev.c`, the Stop Endpoint completion (`pipe->SuspStopWatch`, `pipe->SuspStopUntouched`, `hcdDevStopUntouched`) | two words of the pipe record the unit's Stop Endpoint sets and reads | state of the unit kept in a record |
| `rdcu_hcd_io.c`, `HcdIoDeviceGone` (the call of `HcdSuspDeviceGone`) | the unit's release of a device's suspend state | a call into the unit |
| `rdcu_hcd_io.c`, `hcdIoPipeIdleLocked` and `HcdIoDeviceIdleLocked` | nothing of the unit: the transfer layer's own test that a device's pipes hold nothing, which only the unit calls | an entry the unit calls |
| `rdcu_hcd_io.c`, the pause family (`HcdIoPipePause*`, `HcdIoPipeUnpauseLocked`, `HcdIoPipeResume`) | nothing of the unit: the pipe's `SuspendPause` is written and read by `rdcu_hcd_susp.c` and `rdcu_hcd_hub.c` alone, which call the pause as any caller does | an entry the unit calls |
| `rdcu_hcd_stage.c` | none found | - |

### 14.2 The reaches, in the records

| Record | Fields of the unit |
|---|---|
| `HCD_XFER` (moved, 13.1) | none |
| `HCD_PIPE` | `SuspendPause`, `SuspStopWatch`, `SuspStopUntouched` |
| `HCD_USB_DEVICE` | `Susp` (the link machine, `XHCI_SUSP_LINK`, with the notification latch), `SuspWakeDue`, `IdleBatch`, and `SlowDeferred` (the host's, the IRPs deferred while suspended) |
| `XHCI_CORE` (moved in the state step and group 4) | `SuspOn`, `SuspClockMs`, `SuspFuncs`, `SuspIdle`, `SuspNotes`, `SuspNoteCallPort`, and the test build's `QemuSuspHoldDx` |

### 14.3 The edge proposed

- **One header, `xhci_suspedge.h`, and one build switch** (the name of the switch to be the maintainers'; `XHCI_SUSP` here). The moved files include only that header for the unit. With the switch defined it declares the unit's entries the transfer and device layers call; without it, it defines each as an empty macro or a constant, so a moved file compiles and links with the unit absent and holds no test of its own.
- **The entries, three:** the Device Notification event handed over whole (`XhciSuspEdgeNotification(core, event)`, in place of the test of `SuspOn`, the decode and the call); the Stop Endpoint completion's evidence (`XhciSuspEdgeStopSeen(pipe, event, cc)`, in place of the two words' reads and writes in the device layer; `hcdDevStopUntouched` moves behind it); and the device's departure (`XhciSuspEdgeDeviceGone(dev)`). Each is one line in the moved function, a pinned edit with its reason.
- **What the unit calls stays ordinary:** `HcdIoDeviceIdleLocked` and the pause family are the transfer layer's own and are built always; the unit is one of their callers. `SuspendPause` is a word of the pipe record that no function of the three files names, so it needs no edge.
- **The records keep their fields** under their names and at their places (inert words when the unit is absent): taking them out would change the records' text for every build and cost the checked comparison more than the bytes are worth. The suspend words of `XHCI_CORE` stay likewise. If the maintainers want them gone from a build without the unit, they move together into one structure per record (`XHCI_SUSP_PIPE`, `XHCI_SUSP_DEV`), empty without the switch: a later, separate step.
- **The check:** once the first moved file carries an edge entry, each pair compiles every moved core file a fourth time, with the switch undefined, beside the three variants of section 12.8, and links nothing of `xhci_susp.c`.

What this does not cover: the unit's own files (`rdcu_hcd_susp.c`'s executor and its hooks in the PDO dispatch, the URB layer's idle notification, enumeration and the control paths), which are the six files' step (section 7, step 5) and the host's; they are listed there when that step is designed.

## 15. The splits left whole: rdc-usb-core's record 0047

Section 13.1 left every function of `rdcu_hcd_io.c` and `rdcu_hcd_stage.c` that holds controller logic and a Windows object in one body whole with this host. rdc-usb-core's design record 0047 (roadmap task 4.4 there) plans their cuts, the contract's `RDCU_XFER` the record's request (`HCD_XFER.Client`), written whole by this host before the core reads it, in eight slices: the cancel marks' request test read from the transfer; the isochronous packets in the transfer; the fill's core part; staging's copies through `RdcuSvcXbufMap`; the claim and start as interim core entries; and, after rdc-usb-core's record 0039 (start, recovery, containment and stop) is merged, the completion pass, the PDO's cancel and waits, staging's open and close. The direct path's page list (`HcdDmaMapQueue`, `hcdPlanChunk`, `hcdWideClaim`) goes with the DMA layer's own record. Its questions are rdc-usb-core's 250 to 258; this host's own are questions 350 to 353 here (`roadmap.md`).

What it changes here, slice by slice: slice 1, `HcdXferHasRequest` gone, the record's `Client` and `Irp` set and cleared together (said at `HCD_XFER_HOST`); slice 2, a list of the contract's packets in the host part of an isochronous pipe's records (question 351), with each packet's exact USBD status kept beside it: the offsets filled from the URB at the fill, the lengths derived from the offsets as today, never the descriptor's `Length`, and the actual lengths, the USBD statuses and `ErrorCount` written back into the URB in the ending step (question 352), and `hcdIsoPublish`'s read of the system time made through `hcdSysUnitsNow`; slice 3, `HCD_XFER_HOST.LengthOut` gone; slice 4, `RdcuSvcXbufMap` and `RdcuSvcXbufUnmap` defined on the window MDLs, `hcdStageCopy` and `hcdStageCopyOut` gone to the core; slice 5, `HcdIoSubmit`, `hcdLaunch` and `hcdWaitingStart` around the core's claim and start, the claim called with the controller lock held in the admission's one hold that resolves and checks the pipe (rdc-usb-core's question 255 as revised). Nothing of `rdcu_hcd_ctl.c`, `rdcu_hcd_pnp.c` or `xhci_init.c` changes in slices 1 to 5.

Slice 1 is built on branch `wt/move-4b` (`testing/executor-move-xfer-request.md`). Slices 2 and 3 are built on branch `wt/move-4c` (`testing/executor-move-xfer-slices.md`); slice 3 keeps `HCD_XFER_HOST.LengthOut` (question 400). Slices 4 and 5 are built there too; this host's x86 string-move routine stays in `rdcu_hcd_stage.c`, unused (question 401).
