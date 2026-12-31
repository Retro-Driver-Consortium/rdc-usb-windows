# 0271 - Host controller start refusals: line fallback, BAR above 4 GB, Bus Master Enable, rdcuehci's hidden failures, register widths

**State.** Proposed; the maintainers chose each change from a read-only audit of every start refusal in the host controller drivers. Changes `rdcuxhci.sys`, `rdcuehci.sys`, the USB Tree, the build's source checks and the 98 SE rig. Pairs with rdc-usb-core record 0113 (scratchpad count, Bus Master Enable grant at resume). Related: [issue 0105](../issues/0105-amd-matisse-xhci-five-protocol-groups-code-10.md).

## 1. Why

The audit compared each refusal with what Linux, Windows' own drivers and USBWIN 1.3 do with the same controller. Five places either declined a controller the others start, or started it wrongly:

1. `rdcuxhci.sys` polled after a failed `IoConnectInterrupt` only on 2000 and XP; on 95, 98 SE, ME, NT 3.1 to 4.0 and Vista and later the start failed.
2. On 95, 98 SE and ME a register BAR above 4 GB was handed to VMM's `MmMapIoSpace` without a check. Whether VMM truncates the address is unknown; a truncated mapping would write some other device's registers.
3. A controller whose PCI Command register had Bus Master Enable clear was refused at the core's step 3 on every system, because this host never granted the core the set (`RDCU_CAP_XHCI_RESTORE_BME`, core record 0108). On 95, 98 SE, ME and NT 3.1 to 4.0 nothing else sets the bit.
4. `rdcuehci.sys` completed the Plug and Play start with success when its core failed to start (`CoreAdd`): Device Manager showed a working controller with a dead bus.
5. `rdcuehci.sys` built the core with `RDCU_REG_INLINE`, so the core's register reads were inline volatile dereferences. MSVC 6.0 at `/Oxs` can narrow `RdcuSvcRegRead32(b, o) & BIT` to a byte read, which a controller's register need not answer correctly. No read was narrowed in the built image, but nothing stopped a later change from being.

## 2. rdcuxhci.sys: polling when the line cannot be connected

`hcdConnect`: under `RdcUsbInterruptMode` 0 (automatic, `XHCI_POLL_MODE_AUTO`), a granted line that `IoConnectInterrupt` refuses is polled on every Windows the driver runs on, as 2000 and XP already were. The notes `intr.line.connect.status`, `intr.delivery` and `intr.reason` (`XHCI_POLL_R_AUTO_LINE_NOT_CONNECTED`) say so in the log; they are written after the core's start so the core's log reset does not lose them. Mode 1 (the line) still fails the start, with the start-failure record's step 9 (the interrupt not connected). Mode 2 (polling) is unchanged.

The user documents say (draft wording, `docs/using/settings.md`): "0: if Windows grants a line that cannot be connected, the controller is polled; 1: the start fails instead".

## 3. rdcuxhci.sys: a BAR above 4 GB on Windows 95, 98 SE and ME

Under VMM (`RdcuPlatIsVmm()`), a memory BAR whose raw or translated address has a nonzero high half refuses the start before `MmMapIoSpace` with `STATUS_DEVICE_CONFIGURATION_ERROR` and a start-failure record: step 7 (the registers not mapped), detail 8 (`RDCU_SFR_AT_BAR_HIGH`), the BAR fields holding the translated address when it is the high one, else the raw. The Tree's text (draft) tells the user the registers lie above 4 GB, which this Windows cannot reach, and to turn off Above 4G Decoding in the firmware setup.

`RDCUPFW.VXD` cannot move the BAR: it closes a bridge's prefetchable window above 4 GB and logs an xHCI BAR above 4 GB, and the xHCI BAR is a non-prefetchable window it does not touch (`src/vxd/pfw/README.md`). Relocating a BAR at `Sys_Critical_Init` would need free decoded space below 4 GB behind every bridge on the path, which RDCUPFW does not track; so the driver refuses rather than map a wrong address.

On NT the driver logs the translated BAR when the mapping fails (x86 at first, x64 too since section 3.1). A failed mapping refuses the start as before.

`rdcuehci.sys` already refused a raw memory window above 4 GB (`RDCU_EHCI_PICK_HIGH`); under VMM it now also refuses a translated one, before mapping, with the translated address in the record (`RdcuEhciPickWindow`).

### 3.1 The mapping held to its address on NT

An earlier form of section 3 took it that NT's `MmMapIoSpace` refuses an address it cannot map. It does not: a page table entry keeps fewer address bits than a 64-bit BAR has, how many depends on the kernel, and the bits above are dropped without a word, so another address is mapped ([issue 0139](../issues/0139-nt-high-bar-mapped-at-another-address.md)).

`rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` now map their register window through one helper, `RdcuMapWindow` (`src/wdm/rdcumap.h`), x86 and x64 alike. Where the platform answer is not VMM:

- a range that runs past the end of the 64-bit address space is refused before it is mapped;
- a window whose last byte lies above 4 GB is mapped, and before anything is read or written there `MmGetPhysicalAddress` is asked where its first and last bytes lead. When either is not the address asked for, the window is unmapped and the start fails.

A window below 4 GB is mapped with the same one call as before, and so is every window under VMM: section 3's refusal comes first in `rdcuxhci.sys` and `rdcuehci.sys`. `rdcucm.sys` makes no such refusal on 98 and ME, and this section does not add one (issue 0139).

The failed start ends as a failed mapping does (Code 10), with `STATUS_DEVICE_CONFIGURATION_ERROR` and the address in the driver's log: `start.map.bar.low` and `.high` in `rdcuxhci.sys`, `cm.bar.unmapped.low` and `.high` in `rdcucm.sys`, one line in `rdcuehci.sys`. The start-failure record of the first and the last has step 7, detail 8 and the translated address; the Tree shows section 3's text for `rdcuxhci.sys`. `rdcucm.sys` keeps its log in memory and opens its query device only after a start that succeeds, so these lines, as those of its other failed starts, are read with `RdcUsbCmLogDebugView` at 1 alone.

No limit is written down: the kernel's own answer is the test, so a kernel that keeps more bits is served as far as it reaches. `rdcuxhci.sys` and `rdcucm.sys` gain one import, `MmGetPhysicalAddress`. The one x86 image loads on every system, so the name was held to each:

| System | What answers it | Read in |
|---|---|---|
| 98 first edition, 98 SE, ME | `ntkern.vxd` | `docs/gap-analysis/wdm9x.csv` |
| 95 | `WINWDM.386`, the table that also answers `MmMapIoSpace` | rdc-winwdm 1.7 and 1.10, `src/kernel/vxd_mem.c` |
| NT 3.1 to 4.0 | the kernel's own export; rdc-winwdm's `WDMHOST.SYS` 1.7 and 1.10 import it too | `docs/gap-analysis/usbnt-exports.csv`; that file's import table |
| 2000, XP | the kernel | `docs/gap-analysis/wdm98se.csv` |
| Vista to 10, XP x64 | the kernel | the `ntoskrnl.lib` of WDK 7.1 (`wnet`, `wlh`, `win7`), 8.1 and 10 (22621) |

`rdcuehci.sys` has had the same import on all the x86 systems. `scripts/check-imports.ps1` holds the lists to the first four rows' tables. `rdcuehci.sys` still refuses a raw window above 4 GB before this (`RDCU_EHCI_PICK_HIGH`), so there the helper stands for a translated address alone.

The other mappings the drivers' own code makes are from 32-bit addresses (the chipset's RCBA page, the ACPI tables it reads, ECAM pages) and are left as they were. The message library (`src/wdm/msi4nt.h`) maps the MSI-X table, and ACPI tables of its own at 64-bit addresses. It checks both from 1.1.2 on; with an earlier copy of that header, in interrupt mode 4, an MSI-X table above the kernel's reach is still written through a wrong mapping, and such an ACPI table is read through one.

## 4. rdcuxhci.sys: Bus Master Enable clear at start

The maintainers' rules, with core record 0113 section 3:

- **Which hosts grant.** Windows 95, 98 SE and ME (VMM) and NT 3.1 to 4.0 under rdc-winwdm (`hcdBmeHost`: `RdcuPlatIsVmm()` or the legacy NT pool check, since rdc-winwdm may answer a newer WDM version). On 2000 and later the PCI bus driver sets the bit when it starts the device; there the host does not grant, records the Command register it found, and a clear bit still refuses at the core's step 3.
- **The host never sets the controller's bit.** The core sets it at its restore step, after the handoff, the halt and HCRST, with the controller halted and before the event ring's ERSTBA write (core record 0108, section 3). A release build writes the controller's Command at start in two cases: the fence of section 4.1 clears Bus Master Enable before a bridge is opened, and the write it already made stays: clearing INTx Disable for a line delivery at the step point after HCRST (`hcdIntxEnable`), which leaves Bus Master Enable as it reads. `PciCommandValid` stays false: the value the host reads is not a saved firmware Command for the hand-back (core record 0057, step 4b).
- **Upstream bridges.** Before granting, the host walks the PCI-to-PCI bridges from bus 0 to the controller's bus (type 1 headers whose secondary to subordinate range holds the next bus; `hcdBmeBridges`) and reads each one's Command register. A bridge with Memory Space clear does not pass the controller's register cycles: the start is refused with `STATUS_DEVICE_CONFIGURATION_ERROR` and a start-failure record: step 14, detail 9 (`RDCU_SFR_AT_BRIDGE`), detail 2 the bridge's bus, device and function in bits 31:16 and its Command register in 15:0. A bridge with Memory Space set and only Bus Master Enable clear has that bit set by the host, refuses the same way when it cannot be set, and on NT where the bridge cannot be written lets the start go on: section 4.1 has the rule. The Tree's text says a PCI bridge above the controller does not pass its memory or DMA. A controller on bus 0 has no bridge to check. Where the controller's location or the route cannot be established and no blocked bridge was found before that, the host logs it, writes nothing and grants anyway; the core's read-back still proves the set.
- **Resume.** `hcdResumeOnContract`, which both the D0 completion (`hcdD0Finish`) and the direct system-power path call, checks the bridges again, and sets Bus Master Enable again where only it is clear, before `RdcuCtlResume`; a bridge still off latches and logs the refusal through `hcdD0Refused`. A device D0 IRP completes with the refusal and leaves the recorded and reported device power unchanged. The direct S0 path preserves the system IRP's status. Both paths keep `SuspendedInD0` set so a later D0 can retry. The core carries the start's grant into the resume and sets the bit again after its halt proof (core record 0113, section 3.2).
- **Messages.** A message-signalled interrupt is a memory write by the controller. On 95, 98 SE and ME there is no message delivery (mode 3 is Vista and later; mode 4 runs as 0 there). On NT 3.1 to 4.0 under rdc-winwdm the unsupported test mode 4 (since 0.2.0.0: using MSI4NT) is a message delivery: the start never states the grant with `RDCU_IRQ_MESSAGE`, so under mode 4 a clear bit is still refused at the core's step 3, as before. The controller raises no interrupt before Run/Stop and INTE, which follow the core's restore step.
- **Evidence.** On granting hosts the log notes the Command register the host found at start (`bme.found`), before any test hook; together with the core's `bme.clear.granted` or `bme.set.granted` this answers, per machine, whether the system's PCI enumerator set the bit.

**Test build.** The QEMU flavour reads `RdcUsbQemuClearBme` (machine-wide `DWORD`, default 0). On a granting host it clears Bus Master Enable alone before the contract's start, reads it back and logs the values (`qemu.bme.cleared`), standing in for firmware that left the bit clear. Clearing the bit only stops mastering (PCI Local Bus 3.0, section 6.2.2). While it is armed on 98 SE and ME the driver's log lines also go to port E9h so the rig can read the core's notes.

### 4.1 Bus Master Enable clear on an upstream bridge

**The fault.** The first form of this section refused every bridge with Bus Master Enable clear, on the ground that only firmware or Windows can repair a bridge's Command register. On the hosts that grant, Windows does not always do so. Read on the QEMU Alpine Ridge model, rdc-winwdm 1.5's `WINWDM.386`: with Windows 95 OSR2 the bridges pass the check; with Windows 95's first release bridge 00:08.0 still reads 0103h when the driver starts, the value the emulator's firmware gave it. The refusal took the controller away there, where the driver without the check started it.

**What the bit does.** With Bus Master Enable clear, a conventional bridge initiates no transaction on its primary interface for its secondary side (PCI-to-PCI Bridge Architecture 1.2, section 3.2.5.3), and a Root Port or the downstream side of a Switch Port handles every Memory and I/O Request going upstream as an Unsupported Request (PCI Express Base Specification 2.0, section 7.5.1.1). On a real machine the controller's DMA stops at such a bridge.

**Unproven.** The QEMU model does not enforce the bit on a bridge: the driver without the check moved data through one with the bit clear. So that driver's success says nothing about a real machine, where its first fetch would fail; and a start read in the emulator with this section's driver shows the write and the start after it, not that real DMA passes again. No real machine with such a bridge has been read.

**Where it can occur.** Windows 95's first release (read) and NT 3.1 to 4.0 (NT 4.0 read, with QEMU's `pci-bridge`; the others expected) have no driver that manages a PCI-to-PCI bridge, so the bit is what the firmware left. Firmware sets it on the way to the devices it uses itself; a bridge above a port with nothing to boot from, a Thunderbolt port or a hot-plug port may be left clear. OSR2 sets it (read). 98 SE and ME are expected to; `rdcucm.sys` besides restores the Command register of the tunnel bridges it sets up there. On 2000 and later this driver walks no bridge, writes none and grants nothing, as before.

A Windows 95 controller behind a bridge needs an rdc-winwdm that gives its function a configuration space: any version on the first release, whose ids name the bus, and 1.5 on OSR2, whose ids name the bridge path.

**The rule.** On the hosts that grant, the driver sets Bus Master Enable in each bridge on the controller's route that has Memory Space set and only Bus Master Enable clear, after making the controller itself unable to master.

1. *The walk, read only.* As in section 4: one bridge for every hop. Memory Space clear anywhere refuses the start at once, as before. A location or a route that cannot be established is logged and granted as before, with nothing written, unless a bridge already found on the route has Bus Master Enable clear: the walk does not repair a route it does not know whole, so that start is refused as before.
2. *The controller fenced.* First the number of processors is settled (below): where the ports may not be used, nothing is written ("Where the bridge cannot be written"). Otherwise, if the controller's own Bus Master Enable is set (rdc-winwdm sets it at the start), the driver clears that bit, through its own configuration route, and reads it back. Opening the bridge then lets no stale or firmware-owned DMA of this controller through: the core finds the bit clear under the grant, exactly as when the firmware left it so, and sets it itself after the handoff, the halt and HCRST, or at a resume after its halt proof (core record 0113, section 3). A controller that does not read back clear is refused, and no bridge is written. When the start fails before the core sets the bit, it is left clear: the bridge stopped the controller's DMA before this start touched it, so the firmware loses nothing it had, and the next start sets the bit again under its own grant. A start that fails after the core has set it ends with the controller halted and the bit set, as every start does.
3. *The route once more.* The walk is repeated, read only, and every hop must be the bridge the first walk found, with Memory Space still set; otherwise the start is refused and no bridge is written.
4. *The bridges, from the root bus down.* One 16-bit write of each Command register, the value just read with bit 2 added. Status, in the upper half and cleared by writing ones, is outside the write. Memory Space, I/O Space, the windows and the bus numbers are never written: a bridge that decodes nothing may have no valid windows, and opening it could claim another device's addresses.
5. *The proof.* Each bridge is read back. The first that cannot be set, or does not read back set, refuses the start as before, detail 2 holding its location and its Command register as last read, which can show both bits set when the bridge's identity no longer compared. Those already set stay set.

At a resume the same check runs before `RdcuCtlResume`. A resume the core would not attempt (`hcdResumeContained`) writes nothing; a blocked bridge refuses it as before, so the latched retry is not reached across it. Each later resume walks the route again.

**The write.** `HalSetBusDataByOffset` does not serve: rdc-winwdm's, on Windows 95 and on NT, refuses a write to a bridge's Command register, and `NTKERN.VXD`'s on 98 SE and ME writes nothing (record 0112). The bridge is not this driver's device, so it has no PDO to send a configuration request to. The driver uses configuration mechanism 1, ports CF8h and CFCh, in inline assembly as `RDCUPFW.SYS`, rdc-winwdm and the driver's message library do; that adds no import. The code is compiled for x86 only; the amd64 driver never grants.

One section with interrupts disabled holds the whole sequence, for each bridge:

- the address register is saved;
- each dword is selected by its own address, written to CF8h and read back equal. A chipset without mechanism 1 does not hold it, and nothing more is written;
- the identity is read and compared with what the HAL read in the walk: vendor and device, class, header type and the three bus numbers. Two ports of one switch have the same ids; their bus numbers differ. A bridge that has gone, been replaced or been renumbered does not compare;
- the Command register is read again. All ones, or Memory Space now clear, ends it; Bus Master Enable now set needs no write;
- the 16-bit write; the Command register and the identity read back;
- the saved address is restored, on every way out, and the interrupt flag put back as it was.

One section is enough because there is one processor: nothing else runs between the first access and the last. An access of other code that the section interrupted between its address and its data finds its address again. VMM runs one processor. On NT the driver asks `KeQueryActiveProcessors`, looked up by name through the helper device, which rdc-winwdm's `WDMHOST.SYS` itself provides there (`HcdMsgNtFindRoutine` fetches the lookup at a first use too). rdc-winwdm 1.2 answers from the kernel's count, `KeNumberProcessors`, which every NT 3.1 to 4.0 exports (`docs/gap-analysis/usbnt-exports.csv`); 1.5 answers the kernel's own mask of active processors, and nothing on a kernel whose mask it cannot find. The driver writes only when the answer is processor 0 alone. With more processors, or no answer (no helper, or a host that cannot verify the mask), another processor could be inside the HAL's own access, so nothing is written. The section makes no call, waits for nothing and logs nothing. The comparison proves at the same time that the ports reach the function the HAL read. Link loss cannot be held off by it: a bridge unplugged during it reads back all ones, which is a failure, not a proof.

**Where the bridge cannot be written.** On NT 3.1 to 4.0 with more than one processor, or with no answer about them (no helper, a host that cannot verify the mask, or a mask that is not processor 0 alone), the driver cannot repair the bridge without risk to another processor's configuration access. At a start it then does not refuse a bridge whose only fault is Bus Master Enable, on a route it knows whole: it notes the bridge (`pci.bridge.master.failed`, reason 1), writes nothing, and starts the controller as the driver before section 4 did, the controller's own bit untouched. That driver started such a controller, at least in the emulator, and a refusal would take that away. QEMU passes the DMA and the start succeeds. A real bridge that enforces the bit drops it. Where the controller then reports Host Controller Error, or does not leave the halted state, when it is set running, the core's start fails; otherwise the start succeeds and the controller moves no data, its commands and transfers timing out, as with the driver before section 4. On some machines the port above may also report the refused request as an error. When the core's start fails while waiting at Run for the controller to leave the halted state, with Host Controller Error or Host System Error in a USBSTS it read whole (the only failure that lost DMA alone explains; Host System Error alone does not fail a start that runs), the start-failure record names the bridge: step 14, detail 9, detail 2 its location and its Command register, so that the Tree's text is the one about the bridge; the core's step and status go to the log as `pci.bridge.blocked.start` (the step in 31:16, its status in 15:0). Any other failure keeps its own record, with the bridge in the log. A route too long to keep, Memory Space clear, or a route that cannot be known past a blocked bridge refuses as before. A resume is not a start: there a bridge that cannot be written refuses as before.

**The log.** The first sixteen hops of a route and notes of at most eight bridges written are kept; a blocked bridge on a longer route is refused, also where the bridge cannot be written. The notes are written once the core's start has reset the log, or at once on a refusal, on a start that fails before the core's, and at a resume: `pci.bridge.master.set` for each bridge written, its location in 31:16 and the Command register found in 15:0; `pci.bridge.master.fence` with the controller's Command register before step 2; `pci.bridge.master.failed`, the location in 31:16 and a reason in 15:0 (1 the processors, which at a start is not a refusal, 2 mechanism 1, 3 the identity, 4 the Command register not usable, 5 not set on the read-back, 6 the controller not fenced, 7 the route too long); then `pci.bridge.command.refused` as before. `bme.found` is read after the fence, so beside `pci.bridge.master.fence` it says nothing about the system.

**Sharing and undoing.** Setting the bit opens the bridge for every function behind it, but a function masters only if its own bit is set, and then the bridge was stopping a device already told to run. That is the state OSR2 leaves and firmware leaves on the way to its own devices. No component owns the bridge on these systems and none can be asked. `rdcucm.sys` writes a tunnel bridge's Command register, on 98 SE and ME, when it sets a tunnel up or restores one at a wake; a restore that runs after this check with the bit clear in its saved value would block the bridge again. The value it saved is the one Windows left, which is expected to have the bit set there. The bit stays set at stop, at removal and after a failed start: other functions may be using the bridge and the driver cannot tell. Nothing is kept for the bridge, so its removal leaves nothing to undo.

**Not changed here.** `rdcuehci.sys` and `rdcucm.sys` do not check the bridges above them (issue 0113).

**Alternatives not taken.**

- *Log it and go on, everywhere.* Kept only where the bridge cannot be written (above). In the emulator this gives the same start. On a real machine it starts a controller whose first fetch is refused upstream, and the start fails later with a misleading cause.
- *Set it in rdc-winwdm.* Its start already sets the function's own bits, and the bridges above could follow, for every hosted driver. It does not serve 98 SE and ME, nor the rdc-winwdm releases already in use. It may still come; this rule then finds the bit set and writes nothing.
- *Keep the refusal.* It takes a controller from a system on which one write may repair it.

rdc-usb-core record 0113, section 3.1, rule 3 says that nothing writes a bridge's Command register; for this host this section replaces that sentence. The core is unchanged and never sees a bridge.

## 5. rdcuehci.sys: a core that fails to start fails the start

`CoreAdd` now returns its outcome. Its failures (controller not located, configuration header unread, no memory for its state, registers not mapped, window probe refused, `RdcuCtlCreate` refused, `HcStart` failed) each already wrote the start-failure record (record 0261). Now:

- **Synchronous start.** The controller's state is destroyed (`CoreRemove`; after a failed `HcStart` the firmware hand-back still comes first, section 5.3.1 of record 0015), the owned row and the FDO's slot are withdrawn, the door is stopped, and the start completes with `STATUS_DEVICE_CONFIGURATION_ERROR` (Code 10). This includes 2000 and XP, and 98 SE and ME when take-over runs during the start. `FdoStartFailed` with step 0 keeps the record `CoreAdd` wrote. On 98 SE and ME the door is kept open, as after any failed start, so the Tree can read the log.
- **Deferred take-over on 98 SE and ME** (`TakeOverStarts`, after the start completed): the device is reported failed (`PNP_DEVICE_FAILED` through `IRP_MN_QUERY_PNP_DEVICE_STATE`, `IoInvalidateDeviceState`) and no root hub is made. In the 98 SE QEMU ICH9 reading, the PnP start completed successfully before `CoreAdd` failed. NTKERN stopped the device and CONFIGMG recorded problem 33, status `199866C6` (not started). Device Manager shows Code 33. The Tree shows the start-failure record (step 13, code -13) and reads the log through the door.
- **Deliberate successes kept.** `RdcUsbDisableControllers` leaving a controller type alone still succeeds and clears the record. An EHCI started beside companions that Windows' own drivers serve still succeeds; the companions serve the handed-off ports (record 0015).

**Interrupt modes in rdcuehci.sys**, by the same rule as `rdcuxhci.sys`: mode 0 polls when a granted line cannot be connected, and a core start that fails on a connected line is retried polled, as before. Mode 1 (the line) now fails the start when a granted line cannot be connected (step 9), and does not retry polled when the core's start fails on the line; a line Windows does not grant is still polled, as `docs/using/ehci.md` says. Mode 2 is unchanged. The settings text carries the same draft wording as section 2.

**Test build.** The QEMU flavour reads `RdcUsbQemuCoreFail` (machine-wide `DWORD`, default 0): nonzero makes the core's creation fail inside `CoreAdd`, recorded as step 13 (another step of the controller's initialisation). The problem is Code 10 for a synchronous failure or Code 33 after deferred take-over (`docs/using/settings-ehci.md`).

## 6. rdcuehci.sys: register accessors out of line

`src/wdm/ehci/sources` no longer defines `RDCU_REG_INLINE`. `rdcu_ehci_os.c` defines `RdcuSvcRegRead8/16/32` and `RdcuSvcRegWrite8/16/32` as functions, each a volatile access of its own width that returns or writes the whole value, with no mask a compiler could narrow; the core's masks are applied by the caller to a value already read at full width. The imports are unchanged (plain volatile accesses, not the kit's `READ_REGISTER_*`), and both import allow-list checks pass. The listing of both flavours shows each accessor reading at its own width.

The gate: `scripts/check-mmio-width.ps1`, one of `build.ps1`'s source checks, fails when any DDK build's `sources` or flags define `RDCU_REG_INLINE`, or when an EHCI C source or header defines it. The source check also catches definitions reached through a header included before `rdcuhost.h`. The disassembly width scanner of rdc-platform-drivers is the model for a listing check, should an inline form ever be wanted back.

## 7. What stays

- Every other refusal of the audit (record 0261's steps): a short or all-ones capability window, the coexistence refusal beside WINUSB's NT driver, more controllers than served, the forced delivery modes that cannot be met, mode 4's checks.
- rdcuehci's raw-window checks and its polling backup alongside the line.
- On 2000 and later, Bus Master Enable remains the PCI bus driver's.

## 8. Tests

Host (each new check fails on the code before this record; `docs/testing/xhci-start-refusals.md`, `docs/testing/rdcuehci-vmm-translated-window.md`):

- `test_xhci_start` (`tests/host/run-xhci-start.py`): a failed connect under modes 0, 1 and 2 on each family (VMM, NT 4-class, 2000 and XP, Vista and later); raw and translated high BARs on VMM refused before the map, NT unchanged; the grant on VMM and NT 4-class and not on 2000 and later, never with a message delivery; the bridge walk (a bridge with memory off refused and nothing written; with only BME off the controller fenced first, then each bridge set by one 16-bit write that leaves Status and every other bit, root side first; a blocked bridge before an unknown hop refused; mechanism 1 absent, a bridge gone, replaced by one of the same ids with other bus numbers, with memory lost since the walk, or not taking the bit; a controller that cannot be fenced; NT with two processors or an unknown count; an address register in use by interrupted code restored on every way out; both on, the controller on bus 0, the route unknown); the D0 path checking the bridges before the controller; a bridge refusal preserving the S0 completion status and the reported and recorded device state on a D0 failure, with both paths retrying after the bridge recovers; INTx Disable cleared only after HCRST and the controller's own Bus Master Enable never set by the host; the QEMU hook clearing only BME, read back.
- `test_ehci` and `test_trlgx`: every `CoreAdd` failure failing the start with its record kept, `RdcUsbDisableControllers` succeeding, the deferred path reporting the device failed with no root hub, modes 0, 1 and 2 with a failed connect on each family, the VMM translated-window refusal.
- `test_map` (x86 and x64): section 3.1's helper on a kernel that keeps 36, 37, 38 or 40 address bits, or none above 4 GB, and under VMM, with `rdcucm.sys`'s lines around the call; `test_xhci_start` and `test_trlgx` hold the refusal in the other two drivers.
- `check-mmio-width.ps1` fails on the old `sources` line. Its self-tests also plant a definition in a C source and in a header included before `rdcuhost.h`.
- The rig's self-tests (`tests/guests/rig98/test_rig98_eval.py`, `test_rig98_failstart.py`) for the two new readings below.

Guest (emulator) readings, recorded in [the guest test record](../testing/host-controller-start-refusals-guests.md):

- 98 SE, `qemu-xhci`, the QEMU flavour, `run_rig98.py --clear-bme`: the hook's read-back with the bit clear, the core's `bme.clear.granted`, a started controller with its ports, keyboard and stick.
- The xHCI behind a PCI-to-PCI bridge: Windows 95's first release (`pci.bridge.master.set`, the controller and its root hub started, a USB disk written and read back) with the driver without this section as the control (refused); OSR2, 98 SE and XP started with no bridge written. NT 3.1 to 4.0, ME and the resume path are covered by host tests only.
- 98 SE and XP, xHCI and ICH9 EHCI, normal starts with the new drivers (no regression).
- 98 SE, ICH9 EHCI, `run_rig98.py --fail-core`: a stopped devnode at Code 10 or 33 and the record, step 13, in the Tree. Code 33 requires the deferred take-over and failed-device report in debugcon. Both Tree reports must match the devnode code. The rig self-test checks the deferred reading and altered copies.
- Registers above 4 GB on NT (section 3.1): 7, 8.1 and 10 x64 with the controller at 1016 GB; XP and XP x64 with an address set by a test filter, within and beyond the kernel's reach. No guest's Windows gave the driver an address beyond its reach by itself.
