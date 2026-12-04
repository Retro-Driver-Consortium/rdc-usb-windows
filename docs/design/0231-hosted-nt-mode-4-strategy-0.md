# 0231 - Forced interrupt mode 4, strategy 0, on NT 3.1 to 4.0 under WDMHOST

Status: proposed. Later release: hosted NT 3.1 to 4.0 stays behind the later-release gating of record 0227.
Scope: roadmap task 25.3-R (the controller's guest readings); rdc-winwdm question 671, option A (maintainers: "make it work").
Amends record 0009, section 13.4 (its withholding of `IoReportResourceUsage`); the rest of record 0009 stands as written.

## 1. What changes and what stays

Forced interrupt mode 4 (`RdcUsbInterruptMode` 4) with the default strategy 0 refuses to start on NT 3.1, 3.50, 3.51 and 4.0 under `WDMHOST.SYS`: the start fails with `STATUS_DEVICE_CONFIGURATION_ERROR` (0xC0000182) after `msg4.claim` = 5. The cause is the one named in record 0009, section 13.4: `hcdMsgNtResolve` answers NULL for `IoReportResourceUsage`, so msi4nt, which asks for that legacy name on its class 4 when `IoReportResourceForDetection` is absent, has no way to report the claim.

Changes:

- `hcdMsgNtResolve` passes `IoReportResourceUsage` through to the host's lookup when, and only when, the kernel qualifies as hosted NT 3.x/4.0: the version routine is found, the major version is 3 or 4 and all three standard names (affinity, active processors, current processor) resolve. This is the same test, `RdcuM4Hosted`, that already qualifies the hosted exception to the NT 5 resource-map veto of strategy 1. The HCD's dispatch class must also be the NT 5 one (the class `RdcuM4SystemClass` gives NT without WDM 6.0): `RdcuM4ExposeLegacyReport` tests both, so a host that qualifies by version and names but answers WDM 6.0 never gets the reporter. Both are pure functions in `rdcu_m4gate.c` and are host-tested.
- On a qualified host (the same two conditions) the claim is made exclusive (section 6).

Unchanged: the explicit claim and release calls; strategy 1 with its PCI veto and privacy assertion; the refusal table; the start policy that a forced 4 which cannot be served refuses the start; mode 0 on every system; Windows 2000, XP, Server 2003 and XP x64 (major 5: they have `IoReportResourceForDetection`, and the name stays withheld there); Windows 98 SE and Me (a 4 runs as 0); Windows 95 under `WINWDM.386` (not NT). `WDMHOST.SYS` needs no change: it already answers `IoReportResourceUsage` through `ioReportResourceUsageShim`, which maps the hosted driver object to its real host driver and forwards the owner device, lists, override flag, conflict flag and status unchanged.

## 2. Which hosts qualify

A host qualifies when `RdcuM4Hosted(found, major, names)` is true: `PsGetVersion` resolved through the host's routine service, major version 3 or 4, and the affinity, active-processors and current-processor names all resolved. Version 5 and later never qualify. msi4nt separately requires its x86 class 4 build, WDM 1.10 and the same kernel facts before it asks for the legacy name, and asks only when the detection reporter is absent, so a host lowered to WDM 1.0 never reaches the legacy reporter. The result is the one answer for the whole boot; it is computed from resolved names, not from the version number alone.

## 3. Lock order against WDMHOST's PnP gate

Read from the sources, not yet from a guest:

- The START of the controller runs on the thread that holds WDMHOST's boot lock and `pnpMutex` (a synchronization event owned by that thread), in the System process: DriverEntry of `WDMHOST.SYS`, or the thread `RDCUBOOT` creates, or HOSTCTL's work item. STOP and REMOVE run under the same `pnpMutex` on the work item's thread, also the System process.
- The driver's order is `pnpMutex` then the door gate; the power gate is taken under the door gate for the reset, released before `hcdConnect`, and taken again after the connection. No controller spin lock, `HcdMsg4Lock` or `HcdMsgNtLock` is held across the claim or the connect: `HcdMsgNtLock` is held only for the one-time library initialisation and let go before the claim.
- msi4nt's report runs inline when the caller is the System process (the normal case on this path); otherwise, and for the temporary listener's connect and disconnect, it hands the work to its own dedicated system thread and waits for it. That thread's work calls the host's report shim (which takes no `pnpMutex` and no host gate: `WhRealDriver` is a list lookup), native connect and disconnect, and the processor arrival look. Registry and owner creation run on the caller's thread. No path from the library's thread to `pnpMutex` or the door gate exists in the code read, so the dependency of the PnP thread on that thread is not a cycle. The proof covers WDMHOST and this driver; it does not cover native kernel internals or a registry callback another driver registered that waits on a different thread entering PnP.
- STOP joins the shutdown thread before taking the door gate, stops the controller thread, and releases under the door gate and the power gate, with no spin lock held across the library's disconnect and release. `QUERY_STOP` and `CANCEL_STOP` take the power gate alone.

The rule for any later change: a claim or a withdrawal is never made from a thread that holds a spin lock, and nothing the library's thread needs (the host's report shim, the registry wrappers, the pool) may wait for `pnpMutex`.

## 4. Arbitration waits

The library waits for the quiet interval once per successfully connected temporary listener (the driver passes 500 ms). With the default pools (the legacy ISA pool, no configured line) that is at most seven candidates, 3500 ms. A configured line (`RdcUsbMsiIsaIrq`) is one candidate, 500 ms. The upper pool is not part of the default and is not qualified here. Beyond those programmed waits the report, the thread handoff and the registry scan have no deadline of their own, so the worst-case elapsed time is not bounded by the library. `RDCUBOOT` waits at most 30000 ms for the host's start; the default 3500 ms is under that. WDMHOST's START, STOP and REMOVE dispatches carry no timeout, and the report and the thread handoff have no demonstrated deadline. When the provider's wait ends the provider's thread can go on while the start attempt is still pending; the attempt may then finish, be refused (the claim or the connection fails), or take longer still. A slow or stuck start is a possible outcome that was not seen in the readings and is not excluded.

## 5. Competing claims

The report is a named, device-owned, exclusive, latched reservation with override off. A line another driver already claimed comes back from the kernel as a conflict; the library takes the returned status `STATUS_CONFLICTING_ADDRESSES`, or the conflict flag, as a conflict. A failure status with the flag or the status alone rejects that candidate (reason 9) and the library tries the next. A success with the flag set means a reservation may have been made: it is withdrawn first, and if that withdrawal fails the search stops with `CLAIM_KEPT` (12), the claim is kept and the controller enters the refusal table. When no candidate is left the claim returns `NO_VECTORS` (4) and the start refuses with delivery none and reason 0x21 (`msg4.claim` = 4, `intr.reason` = 0x21), status 0xC0000182, with nothing programmed. A failed report that is not a conflict is `UNSUPPORTED` or `NO_MEMORY` with reason 0x22. Whether the four kernels return the conflict as an error status or as success with the flag set is not known from the sources and is a reading (section 8). Two controllers of the same image: with the exclusive claim of section 6 the second controller needs its own line; the first stays claimed.

## 6. The claim on the one-CPU PIC (decision)

msi4nt rejects a shared ISA candidate on the one-CPU Standard PC path (PIC) with `HAL_UNSUPPORTED` (3) before it reports. The driver's installed default, `RdcUsbMsiShare` 8, requests a shared claim, so with only the resolver change strategy 0 would still refuse on every Standard PC guest. The recommended option, lane decision: on a qualified hosted NT the claim is made exclusive (no SHARE and no JOIN_FIRST, one member), whatever `RdcUsbMsiShare` says. Cost: a second controller of the image needs a line of its own. The registry value is unchanged and still applies on Windows 2000 and later. If the maintainers want sharing there, that is question 2140.

## 7. Withdrawal, and what a failure does

The existing order is kept and is the same code the NT 5 path uses: the controller is halted or its interrupt mask is read back as set; the gate closes the ISR; the library proves MSI or MSI-X off and drains the destination processor; the interrupt is disconnected; only then does `HcdMsgNtReleaseClaim` send the empty-list report that withdraws the claim. In a shared claim only the last member reports (not reached under section 6).

- A report that fails without a conflict leaves no reservation; the owner is deleted and the start refuses.
- A withdrawal that fails (`CLAIM_KEPT`) keeps the owner and the claim for the boot, and the controller's location enters the refusal table, so a later start of that controller is refused rather than reusing a line it might still signal. The image is kept for the boot (`HcdDmaKeepImage`), so `DriverUnload` does not run and cannot free what is retained.
- Silence, absence or the drain not provable with a live connection: bus mastering is cleared and the connection is quarantined (the vector, trampoline and claim are retained and no empty report is sent).
- `QUERY_STOP` disconnects and keeps the reservation; `CANCEL_STOP` reconnects without a new report. A real STOP withdraws; the following START makes a new claim and may be given the same line.
- A crash of the hosted driver before its teardown has no per-claim recovery in the host: the stale report holds the line until the next boot. This is a stated limit.

## 8. How it is tested

Host: `tests/host/test_m4gate.c` (the pure gates), `tests/test-m4resolve.py` (the real resolver body and the real claim-option body, each extracted from the driver source and run against doubles: a qualified host passes the legacy name and builds an exclusive claim; every other fact set answers NULL and keeps the configured sharing; near-miss names and the configured-line case are untouched) and the altered copies of that script, each required to fail on its own named assertion and not on a build error: filter always on, filter always off, major 5 accepted, version prerequisite removed, each of the three standard names ignored, the system class ignored, always share, never exclusive, exclusive on major 5, and the claim-option call site bypassed or its flags and member count fixed.

Guest, emulator readings (QEMU `pc` machine, `qemu-xhci`, a `usb-storage` stick, the current `WDMHOST.SYS` of rdc-winwdm, a local APIC unless stated), each a single reading with the final `rdcuxhci.sys` (x86 release, SHA-256 `01a5369c5fa1fc6030286c668472abab6a6fb7dc300256a472b90a1a07308267`), on NT 3.1 (Standard PC HAL), 3.50 and 3.51 (Standard PC) and 4.0 (`halapic.dll`, one processor):

- Mode 4, strategy 0 starts: start device 0, interrupt delivery 4 (MSI-X), the No Op witness seen with a claimed interrupt, the stick under the root hub (`m4nt-nt31-basic-f1`, `m4nt-nt35-basic-f1`, `m4nt-nt351-basic-f1`, `m4nt-nt40-basic-f1`). The claim's own status words are logged only when the claim fails, so a successful reading shows the claim through the witness, the delivery and the release below.
- Stop and start again (`HOSTCTL restart 0`), then removal (`HOSTCTL eject 0`): disconnect 0 and release 0 after each stop, the stick listed again after the restart, a new claim made by the restart (the same four jobs).
- Competing claim, `RdcUsbMsiIsaIrq` 6 (the floppy controller's line): `msg4.claim` 4 (no vectors) with a conflict recorded for that line, `intr.reason` 0x21, start device C0000182, nothing hung, the host answering afterwards (`m4nt-nt31-conflict6-f1`, `m4nt-nt35-conflict6-f1`, `m4nt-nt351-conflict6-f1`, `m4nt-nt40-conflict6-f1`).
- No local APIC (NT 3.51 on `pentium,-apic`): `msg4.claim` 3, refused with C0000182 (`m4nt-nt351-noapic-f1`).
- Mode 0: delivery 1 (the line), start 0, the stick listed, no claim (`m4nt-nt31-mode0-f1`, `m4nt-nt35-mode0-f1`, `m4nt-nt351-mode0-f1`, `m4nt-nt40-mode0-f1`).
- The first readings with the earlier builds of this branch (`-r1` to `-r3`) show the same: with the shared claim (the build before section 6) the claim is refused with status 3 on the Standard PC HAL (`m4nt-nt31-basic-r1`).

Windows XP and Windows 98 SE: see section 8.1.

### 8.1 Windows 2000, XP and 98 SE

Windows 2000, XP, Server 2003 and XP x64 are major 5 and the gate is closed there, so the code they run is the same as before except two additions: the qualification lookup that finds them not hosted, and one log line (`msg4.claim.share`). Windows 98 SE and Me run a 4 as 0 (record 0009, section 13). Windows XP was read in a guest (mode 0, mode 4 and a control built from the starting commit, `docs/testing/rdcuxhci-mode4-winwdm.md`: mode 4 on XP does not always enumerate, with the old driver as well, so the change is not the cause). Windows 98 SE was NOT read for stick enumeration: a guest run with the second rig (default setting, INF mode 4 and a control from the starting commit) did not enumerate the stick in any of the three, so the failure is present in the control as well, and nothing is claimed as a pass. What covers it is the host tests and the platform answer (98 SE runs mode 4 as 0, so the library is never initialised there).

## 9. What is supported and what is not

Supported when this record is built and read: forced mode 4, strategy 0, exclusive claim, one controller per line, on the four hosted systems, on the one-processor Standard PC HAL (NT 3.1, 3.50, 3.51) and on `halapic.dll` (NT 4.0), with a local APIC. Not supported or not read: multiprocessor and other HALs, a claim shared between controllers, the upper pool, a conflict that the native arbiter reports as success with the conflict flag (the four kernels' returns were not told apart), a failed withdrawal, recovery from a hosted driver crash, and any start that must complete inside the boot provider's 30000 ms wait when arbitration is slow.

## 10. Questions

2140. Should a hosted NT claim be allowed to share a line between two controllers of the image (the library refuses the share on the one-CPU PIC), or stay exclusive as section 6 takes it? Recommended option, lane decision: exclusive.
