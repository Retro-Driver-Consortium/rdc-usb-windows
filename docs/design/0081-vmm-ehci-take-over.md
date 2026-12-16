# 0081 - Keep the firmware's controller until KERNEL32 initialisation completes

**Status:** Agreed under the maintainers' blanket decision (AGENTS.md). The lane instructed the boundary and the implementation choices in this record are agreed.

**Roadmap:** release 1 task 24.12 and its owed reading 24.12-R; issue 0035.

## What it was written from

rdc-usb-windows commit 56c700f2: rdcu_ehci_pnp.c (FdoStart, CoreAdd,
HcStart, WorkerThread, FdoStop and the power path), rdcu_ehci_os.c,
record 0023's gate and record 0075. The Windows 98 DDK inc/win98/VMM.H:
Begin_Service_Table at line 353, VMM's table at 1324, the service at 2120,
SYSSTATE_VXDINITCOMPLETED at 3363 and SYSSTATE_KERNEL32INITED at 3365;
VMM.INC's corresponding table. The Windows 95 DDK INC32/VMM.H at line
3007 gives the same SYSSTATE_KERNEL32INITED value.
The package and hashes are recorded in docs/references/README.md and
src/wdm/cm/rdcu_cm_cfgmg.h. No third-party text or binary is added here.

The supplied external IOS-INT13.txt, SUMMARY, Q2 and FOLLOW-UP 1 and 2,
reads ME's IOS, DISKTSD, RMM and USBNTMAP. IOS init builds its DOS letter
table by reading each drive's sector 0 through IO.SYS and BIOS INT 13h.
E:'s read failed (IOS.LOG, unit 04, error 0000BABE); its serial and unit
were missing, so DISKTSD at AEP_CONFIG_DCB could not associate the USB disk
with E: and assigned F:. The error value is a later API signature, not the
read's error code. The supplied leg-timing/results/memedata.timing.me-ich9
trace-use.log, seabios-use.log and debugcon-use.log show firmware tag 999's
last read before the driver's EHCI and port resets, followed by firmware
transfer timeouts. This is a single emulator timing reading, not a reading
of this fix. The take-over ended the firmware path before IOS finished.

## 1. The original boundary (question 1970)

The choices below record the original decision. The amended boundary
after them replaces VXDINITCOMPLETED.

(a) Recommended and instructed: on RdcuPlatIsVmm(), complete PnP START
successfully but defer CoreAdd, including its first RdcuCtlStart, until
VMM_GetSystemInitState returns at least SYSSTATE_VXDINITCOMPLETED
(0x40000000). No controller register or PCI configuration write is made
by this driver while pending. IOS init runs before that state; the firmware
can serve its boot-time reads so DISKTSD can match the disk to its BIOS
letter. This is an OS lifecycle rule, not controller logic.
(b) A fixed sleep: machine speed cannot establish IOS's completion.
(c) Delay EHCI only when firmware use is guessed from legacy registers:
there is no reliable cheap disk-ownership test in this host, and checking
it would add controller-specific policy. All controllers this image serves
on VMM wait, even one firmware never used. NT and the xHCI driver stay as
they are. USB devices on 98 SE and ME may appear a few seconds later.

The amended boundary is SYSSTATE_KERNEL32INITED (0x50000000).
SYSSTATE_VXDINITCOMPLETED could leave the controller start inside the
Win32 bootstrap. Issue 0021 records faults with that timing and faults
while take-over was still deferred. The current boundary defers all of
CoreAdd through bootstrap completion as a mitigation in every interrupt
mode. The boundary itself and later values, including
exit states 0xE0000000 upward, allow take-over. Stop, shutdown and power
state still prohibit a pending start.

## 2. The service (question 1971)

(a) Recommended: a small x86 MSVC 6 inline assembly wrapper uses INT 20h
and emits service dword 0x00010111, returning EAX. VMM.H defines
WIN40SERVICES, Begin_Service_Table seeds the enum at (device id << 16)-1,
and every VMM_Service, VMM_StdCall_Service and VMM_FastCall_Service advances
it once. Count Get_VMM_Version as 0 through the 273 preceding entries;
there is no explicit numbering override in that part of the table.
VMM.INC gives the same count. VMM's device id is 0001h. The wrapper is
called only on RdcuPlatIsVmm(), at PASSIVE_LEVEL outside CoreMutex by the
worker (section 7). It preserves the other general registers. It adds no PE import.
This is a documented VMM service of the Windows 98 DDK, called from a WDM
image through the documented dynalink because NTKERN exports no equivalent.
This records why that interface is necessary under AGENTS.md's OS-internals
rule. New assembly is confined to this wrapper and authorised by this record.
(b) An NTKERN import: there is no equivalent export in the supported set.

The supported 98 SE and ME VMMs provide this service. Service availability is a prerequisite on those systems: there is no safe
missing-service probe or recovery promised for the VMM dynalink. An
unsupported compile target returns zero and keeps waiting.
There is no timeout that eventually takes firmware's controller anyway.
If state remains zero, USB devices remain unavailable; a stop or remove
can dispose of the pending start without touching hardware. A VMM missing
this documented service is unsupported and can fault at the call.

## 3. Scheduling and cancellation (question 1972)

(a) Recommended: defer the whole CoreAdd so there is no core instance to
stop, release or hand back while pending. Keep the resource slot and the
started FDO in Fdos. On VMM only, under the first gate, mark preparation
(state 4) before setting Started and publishing the FDO in Fdos, and before
reading configuration, ownership or VMM state, so the whole decision span
can be cancelled. NT sets no preparation mark and calls CoreAdd directly
without a claim. State 0 is idle or claimed, 1 waiting, 2 cancelled and 3
cancellation reported. If no wait is needed on VMM, claim 4 -> 0 by
compare-exchange before CoreAdd; a failed claim skips CoreAdd and root-hub
creation and leaves cancellation for the worker. Otherwise atomically arm
4 -> 1 only after the controller door's initialisation. Neither claim may
overwrite a power cancellation. Publish no root hub until CoreAdd has run.
Once the worker observes the boundary (section 7), it checks the pending
start decision and claims the start once, reads that controller's settings, calls CoreAdd and PowerAtStart,
then makes the root hub and invalidates BusRelations. All are serialized
with PnP by record 0023's gate (CoreMutex). Log one deferral and one
proceed line, each with the state. Existing start failure logging remains;
there is no repeated retry after a failed core start.

A stop/remove clears pending under the gate before disposing of the slot;
Host is NULL, so CoreRemove does nothing. A SET_POWER away from S0 or D0
atomically cancels a preparing or waiting start in dispatch (which may be above
PASSIVE_LEVEL). The worker consumes cancellation under the gate, reports
the FDO failed through the existing PowerFailed mechanism, and never starts
it; a new PnP start is required. No suspend, stop or hand-back of a nonexistent
core is needed. The atomic claim orders a power request racing the worker:
if the claim won, the ordinary started-controller power path waits for the
gate as before. A query alone does not cancel.

WorkerThread is created at DriverEntry and sleeps between passes; this code
does not establish whether 9x schedules it before Win32 init completes. That
is not needed: PnP START never waits for the worker or for VMM state. If it
first runs afterwards it simply takes the controller then. No timer DPC
calls the VMM service, and no gate is held while waiting for the state.
(b) Hold PnP START until the state: that can block the initialisation whose
completion is needed. (c) A new timer or thread: unnecessary with the
existing worker and gate.

## 4. Scope and the remaining firmware window (question 1973)

(a) Recommended: keep record 0075 and rdc-usb-function-drivers record
0049's boot-from-USB design. This delay retains the firmware path until
KERNEL32 initialisation completes. The boot VxD can still take over earlier
and later hand off to this driver. This change implements no boot VxD
link. Between our eventual take-over
and DISKTSD's USB disk configuration, the real-mode mapper's E: still goes
to SeaBIOS and can fail: the controller is then ours. This fix protects
IOS's initial table, not all later firmware I/O or a USB system disk.
(b) Replace the boot VxD by this delay: the uncovered window prevents that.
No IOS table is edited, no disk sector is changed by this fix, and no
registry setting, import or default is added.

## 5. Checks and order of work (question 1974)

(a) Recommended: first agree this record, then add the pure predicate and
host cases (NT at early and late states, VMM before/at/after the boundary,
and unsigned exit states), then the wrapper and gated pending lifecycle,
then the issue's fix section and required repository checks. Check the
service count against both DDK tables and confirm there is no new import.
Run test_ehci through tests/run-host-tests.ps1, the fragment check, text
check and list check. Do not build the driver in this lane.

The transition operations remain kernel interlocked calls: extracting a
pure state calculation would not test atomicity or where preparation is
published. Check cancellation before and after the state read on both the
wait and no-wait paths, including between dispatch's two cancellation
compare-exchanges. Once 4 -> 0 or the worker's 1 -> 0 wins, ordinary power
work waits for the gate; if cancellation wins, neither claim starts a core.
Stop, remove and surprise removal clear pending under the gate; unload
ends the worker after the FDOs have been removed.

24.12-R remains owed: emulator win-me-ehci and me-ich9-reread with the
stick attached at power-on, and equivalent 98 SE readings. Each must show
one drive letter, a complete 1 MiB copy read back on the host after shutdown
and a cold-start full guest read-back. Read the defer/proceed states and
verify IOS's failed-read line is absent. Also read stop, remove and power
cancellation while pending, a state that remains zero, and hot-plug
after the desktop. None of these guest readings has been made for this fix.
(b) Treat the pure test as proof of the disk fix: it does not read IOS,
firmware, worker scheduling or DISKTSD and cannot close the issue.

For the amended boundary, check VXDINITCOMPLETED, the value just below
KERNEL32INITED, KERNEL32INITED itself and later states. The confirming ME
readings must show take-over at or above KERNEL32INITED, a completed boot
with the line default and with forced polling, and interrupt claims in use
with the line.

## 6. QEMU-only pending take-over hold

The instructed test hook is RdcUsbQemuTakeOverHold, a DWORD defaulting to
zero, read only under RDCU_EHCI_FLAVOUR_QEMU at each controller start.
The controller's driver key wins over the machine key
HKLM\System\CurrentControlSet\Services\RdcUsb. Rigs write it; like the
other QEMU test values it has a test-build settings exemption, no INF row.
Keep its snapshot per FDO so another controller's settings cannot change
an already pending start. NT ignores the hold. The release flavour passes
zero to the extended pure predicate and compiles no hold read or new log.

Any nonzero hold makes the VMM decision wait indefinitely, even at or
above SYSSTATE_KERNEL32INITED. This exercises the state-remaining-zero
path while leaving the service's answer intact. PnP START still completes
and leaves core and hub creation pending. There is no sleep under the gate and no retry timeout. Existing
stop, remove, surprise removal and SET_POWER-away-from-S0/D0 cancellation
paths dispose of the pending start. Shutdown must pass through those power
paths and complete without clearing the hold. Query requests do not cancel.

The QEMU debug port emits these lines (each ends in a newline):

- `controller take-over held: RdcUsbQemuTakeOverHold`
- `controller take-over cancelled: stop`
- `controller take-over cancelled: remove`
- `controller take-over cancelled: surprise removal`
- `controller take-over cancelled: power change`

The hold line is emitted once per held start. A cancellation line is emitted
only when that request cancels a preparing or waiting start; the atomic
power transition emits it once even if both cancellation checks run.
Existing defer/proceed lines use the worker's published state (section 7).
Host cases cover
zero and nonzero hold at every boundary and exit state, and NT ignoring it.
Guest readings must show the hold, absence of proceed, the relevant
cancellation line and completed shutdown. Host checks alone establish no
guest reading and do not tick 24.12-R. No driver build is made in this lane.
The settings check also recognises the EHCI flavour macro and checks its
sources file for definition in the QEMU branch alone.

## 7. Quiet deferral during Win32 bootstrap

On rig98 me-ich9, using the release flavour with port-E9 markers,
emulator readings with take-over at KERNEL32INITED saw one fault in five
polled runs. The fault came during deferral while the worker woke every
10 ms. With the threshold and the interrupt line, there were no faults
in 15 runs. With quiet deferral there were no faults in ten runs, five
with the line and five polled. The instrumented emulator readings are rounds ehcislow-d7e1a through
ehcislow-d7e1e, ehcislow-d7e2ba through ehcislow-d7e2be,
ehcislow-d7e3a through ehcislow-d7e3e, ehcislow-d7e4a through
ehcislow-d7e4e, ehcislow-d7e5aa through ehcislow-d7e5ao,
ehcislow-d7e5ba through ehcislow-d7e5be, ehcislow-d7e6aa through
ehcislow-d7e6ae, and ehcislow-d7e6ba through ehcislow-d7e6be.

The no-driver baseline on rig98 me-ich9 (winme-stock-base.qcow2)
observed zero faults in ten emulator runs, ehcislow-d7e0a through
ehcislow-d7e0j. The package's rdcuehci.inf hardware ID was changed so
that nothing binds to the EHCI controller.
The KERNEL32INITED threshold and quiet wait are mitigations pending
confirming readings on the package. The cause remains open.

On VMM the worker checks the init state at PASSIVE_LEVEL outside the gate
and waits up to one second per check during bootstrap, with no work pass.
The worker event wakes it for unload. PnP uses the last state published
by the worker, initially zero, so a START that arrives before the worker
observes the boundary follows the pending start path. Once the worker
observes KERNEL32INITED or later it clears the quiet flag interlocked,
keeps the last state for pending and future starts, and resumes ordinary
10 ms slices. NT starts with the flag clear. The timer uses the flag alone
to arm for one second while quiet and returns to 10 ms on its next arm
after the flag clears. The QEMU hold still applies to controller take-over.

Host checks cover the state boundary and both pacing choices, drive the
worker and timer arm through the transition and NT paths. They also
check the take-over predicates and cached-state reads at both START sites.
Separate mutations bypass each predicate, cached-state read and pacing
decision.

## 8. Questions

Questions 1970 to 1974 are recorded in the lane's roadmap fragment, each
with the options above. The instructed boundary and the recommended implementation choices are
taken under the maintainers' blanket decision.
