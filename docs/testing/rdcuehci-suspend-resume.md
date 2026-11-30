# rdcuehci.sys: record 0041's entries, suspend and resume (task 24.6)

What was built, run and read for roadmap task 24.6 (design record 0015, section 5.4; questions 290 to 298 and 410 to 413): the change to rdc-usb-core's per-controller entries (record 0015, section 5.4.12, step 3; question 297 (a)), then the power code of section 5.4, on branch `wt/ehcipm`. Every guest reading here is an emulator reading, in QEMU, under TCG, and each is single unless a count is given. Nothing was read on a machine.

## Answer

- **The build and the checks pass.** Both flavours of `rdcuehci.sys` link with no warning against rdc-usb-core `b999a79` (its task 3.29, record 0042's pair, and task 3.27, record 0041's entries); the release image imports 53 calls, each in `rdcuehci.sys-x86.allow`, the two new rows (`PoRequestPowerIrp`, `IoInvalidateDeviceState`) registered by Windows 98 first edition's `ntkern.vxd` and read in the export table of 2000's first release's `NTOSKRNL.EXE`; the host suites pass, `test_ehci` with 638 checks; every one of 38 altered copies of `rdcu_ehci_pure.c` fails its test.
- **On Windows ME (ICH9 set) the controller was suspended with its devices kept and resumed, four times, and the stick worked after.** ME sent its standby to the driver each time (S3, then D3 requested by the driver: the core's suspend `USB_OK`, the ports with a device suspended), and each time ME then refused the standby itself and woke at once (D0, the core's resume `USB_OK`, the ports resumed, S0). QEMU never entered S3, so the controller was never powered down: these are readings of the kept path in a sleep that did not happen, not of a sleep. The stick was written and read back in the guest after the first (`RAND2.BIN`, `fc /b` equal).
- **ME refuses standby on this guest without the driver too.** With the controller's devnode disabled (the driver not loaded) ME gave the same refusal ("cannot hibernate or standby at this time because it may be configuring a device"). So no S3, no wake from QEMU's monitor, and no lost-state fallback was read on ME. Cause in the guest not established; the ACPI devnodes ME had no driver for (problem 28) were disabled first and changed nothing.
- **At S5, as first built, ME did not end its shut down or its restart.** The driver logged S5 and its stop, and no device request after it; the screen stayed black (shut down) or at a text-mode cursor (restart) until QEMU was ended from the host. Read twice (a shut down, a restart). With the device request made from `DispatchPower` and the stop made at it (question 413), a shut down and a restart each ended QEMU, the log showing S5, D3, the controller stopped, the device request's callback (read once each).
- **After an independent review of the code** (section "After the independent review of the code"): a power rundown per FDO drained at its removal, no ordinary stop of a function not in D0, the S5 stop whatever device state is held, a system query answered by its device query (questions 414 to 417); built and checked, `test_ehci` 667 checks, eleven new altered copies each failing; on ME the system query and its device query read once, then the same refused standby, and a shut down ending QEMU.
- **Not read:** Windows 98 SE, 2000 and XP's first release; any sleep a guest entered; the lost-state fallback (`USB_ERR_LOST` and the restart); a stick removed during a sleep; the companions' devices across a sleep; the device layer's root hub FDO's own D3 and D0 (they log nothing); every failure row of section 5.4.6 but by the host suite.

## What was built

This repository on `wt/ehcipm`, the commits named below, built in its own worktree with `scripts\build-ehci.ps1`, the core a detached worktree of rdc-usb-core at `b999a7976dba73186e8437badb025b649081372e`, the commit `src/wdm/ehci/core.commit` names, with no change in it; the Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them.

| Step | Commit | What |
|---|---|---|
| Record 0041's entries | `0cc1d2c` | Each FDO adds, starts, stops, releases and removes its own controller; `CoreRestart` and `RdcuEhciRestart` gone, question 189's limit with them; the FDO's location by the host's walk (question 411) |
| The power code | `c4cb2d1` | Section 5.4 (questions 290 to 298, 410, 412); `usbdi.c`'s power job before its check of a sleeping device |
| S5 | `3f378a5` | The S5 device request from the dispatch, the stop at it (question 413) |
| `dev` merged | `7542e09` | `build-ehci.ps1` from `dev`, `-CoreDir` the core's root; built again, the same sizes |

The images read in the guest, qemu flavour:

| Image | Bytes | SHA-256 | Read |
|---|---|---|---|
| `c4cb2d1`'s build | 124,895 | `94036be6134dd9656619260086e4b915ee1fc191dbe41aaabb36237fbfabf0fa` | ME, starts s3 and s4 |
| `3f378a5`'s build | 125,023 | `a9cfda7247a70b01ba368672497233bca559e6dbc6e5dfb36186e5a718c4c2cc` | ME, starts s5 to s7 |

The release flavour at `3f378a5` (124,285 bytes, `bc5a7b50abc49e9c39ee88b8c7e3af1dbee0fa58dd568056a7eae12760e24dcf`) was not read in a guest.

## The checks

- **The build:** both flavours, no compiler or linker warning, at each commit above; after the merge of `dev`, `build-ehci.ps1` with `RDCU_CORE_ROOT` the core worktree's root, the same sizes.
- **The imports:** `check-imports.ps1`: the release image, 53 imports, each in its list. The two new rows were read in `I386/NTOSKRNL.EX_` of `win2k/win2k-pro-5.00.2195.1-retail-en.iso` (`7z e`, the cabinet expanded with 7-Zip, the export directory read with a script of the standard library, nothing run): `PoRequestPowerIrp` and `IoInvalidateDeviceState` both present.
- **The arrival:** `scripts/arrival-nt/arrival.py check --plan scripts/arrival-nt/ehci-usbnt.json`: 1 file, 18,418 code tokens, 44 permitted regions (42 before; the two of `JobW`'s order, each with its reason, made by `arrival.py regions` and the manifest row by `arrival.py manifest`), 0 differences.
- **The text and the settings:** `check-text.ps1` passed; `check-settings.ps1` passed, 183 settings (no setting added).
- **The host suites:** `tests/run-host-tests.ps1 -Rebuild` with MSVC 6.0, `-CoreDir` the core worktree's root, after the merge: all 34 legs passed, `test_ehci` 638 checks and 0 failures (432 after the first step: `test_find` in place of `test_restart`).
- **Not run:** the full build (`build-all.cmd`), the checks' self-tests (`tests/test-checks.ps1`), any other compiler for `test_ehci` (the runner builds it with MSVC 6.0 alone).

### The host tests of the power path

In `tests/host/test_ehci.c`, on `rdcu_ehci_pure.c` (record 0015, section 5.4.13): the device state for each system state (`DeviceState[Sx]` as given; D3 for unspecified, D0 and out of range; a system state out of range read nowhere); the action for every row of section 5.4.2's first table, started or not, and which actions pend their request; the one owner of `PoStartNextPowerIrp` on each path, each path walked through the places the section names, exactly one call and none after the request leaves; the stop at a device request under a held S5 and the suspend otherwise; every row of section 5.4.6's table for the suspend and the resume as steps in order (the synchronization after `USB_OK` alone, the disconnect before the release, the state lowered last, the stop as gone with no register read, memory kept, reported); the wake's gate (D0 failed below, a controller stopped for the sleep, a refused suspend); the configuration header (as at the start, BAR0 0, Memory Space Enable cleared, both, bus mastering left to the core, all ones, the status half of the dword); the restart's steps with each failure; the power management capability's walk; and the search for an FDO's own function.

### The altered copies

Each a copy of `rdcu_ehci_pure.c` with one behaviour changed, built into `test_ehci` with MSVC 6.0 as the runner builds it, and run; the unaltered file passes (638 checks). All 38 fail:

| Behaviour changed | How it failed |
|---|---|
| The search refuses a raw address of 0; matches EHCI's class only; follows the multi-function rule | 1 failure each |
| S1 to S5 take the PDO's `DeviceState`; D0 given for a sleeping state reads D3; a system state out of range is read nowhere | 2, 1 and 2 failures |
| S5 is the stop; a request to an FDO not started touches nothing; low to low is recorded only; a query is passed; a recorded state is not pended | 1, 2, 1, 2 and 1 failures |
| The owner of `PoStartNextPowerIrp` at the resume, at S0, at S1 to S4 and at S5 with no device request, at S0 with no D0 | 1 or 2 failures each |
| The stop under a held S5, only at S5 | 1 failure each |
| The synchronization after `USB_OK`; the disconnect before the release; the state lowered last; `USB_ERR_NODEV` at the suspend keeping the memory; `USB_ERR_BUSY` at the suspend releasing nothing; an unexpected answer as `USB_ERR_IO` | 2, 6, 6, 1, 2 and 10 failures |
| `USB_ERR_LOST` asking the restart; `USB_ERR_IO` at the resume taking the stopped path; the stop as gone reading no register | 1 failure each |
| The gate: D0 failed below, a controller stopped for the sleep, a refused suspend | 2, 1 and 1 failures |
| The header: Memory Space Enable compared; bus mastering left to the core; the command's 16 bits | 1, 2 and 1 failures |
| The restart: a kept release starts nothing; an interrupt not connected stops the controller; a failed start is reported | 2, 1 and 1 failures |
| The capability walk: a looping list ends; PMCSR within the bytes read | did not end (ended by the host after 180 s); 1 failure |

At the first run two of them passed (a system state out of range, the command's 16 bits) and one never ended (the loop); the two tests were made stronger before the run above, and the loop is caught by the program not ending.

## The readings

The guest: QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu; abbreviated commit `e470268ff4`), TCG, by `tests/guests/rdcu-9x/vm9x.py` as `rdcuehci-device-layer.md` ran it, `--controller ich9` (`ich9-usb-ehci1` at 00:1d.7 with `ich9-usb-uhci1` to `3`) and the new `--sleep` (`-global PIIX4_PM.disable_s3=0 -global PIIX4_PM.disable_s4=0`). The image: xHCI98's `vm/t37me/winme-stock-base.qcow2` (Windows ME 4.90.3000; SHA-256 `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2`), only read, through one overlay, deleted after. The driver installed from its INF by the Add New Hardware wizard as `tests/guests/rdcu-9x/README.md` gives it for ME; the stick `vm9x.py`'s (`usb-storage`, serial `RDSTICK0001`) on root port 3; QEMU's `usb-kbd` and `usb-mouse` (high speed as QEMU makes them, so on the EHCI) and `usb-hub` (full speed, so on a companion) on ports 1, 2 and 4.

**The start (step 1's code).** The log's start, unchanged at each start: the controller added and started by its own entries, with no discovery over a set:

```
usbnt: controller start: registers at febf1000, 4096 bytes
usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem febf1000
usbnt: ehci: 6 ports, 3 companion controller(s)
usbnt: 00:1d.7 (8086:293a): started, 6 ports
usbnt: power: BAR0 febf1000, command 0107, power management capability at 00, power state 255
usbnt: power: the PDO's DeviceState S0 to S5: 1 1 4 4 4 4 (1 D0 to 4 D3, 0 unspecified)
```

QEMU's ICH9 EHCI has no PCI power management capability (its capabilities pointer reads 00h), so no power state could be logged (255). ME's PCI enumerator gave D0 for S1 and D3 for S2 to S5; the driver's choice for S1 would then be D3 (section 5.4.2), not read, since ME only offered standby.

**Standby (S3), first image.** With the stick, the keyboard and the mouse on the EHCI and the hub on a companion, the stick written and read (`RAND1.BIN`, equal), then Start, Shut Down, "Stand by":

```
usbnt: power: S3 at IRQL 0, held D0: action 3
usbnt: power: D3 at IRQL 0, held D0: action 6
usbnt: ehci: suspended, 3 port(s) suspended
usbnt: power: D3: the core's suspend answered 0
usbnt: power: D0 at IRQL 0, held D3: action 7
usbnt: power: D0 from D3, power state 255
usbnt: power: D0 answered 00000000 below, power state 255
usbnt: ehci: resumed, 3 port(s) resumed
usbnt: resume: the core answered 0
usbnt: power: D0 completed at IRQL 0
usbnt: power: S0 at IRQL 0, held D0: action 5
usbnt: power: S0 completed (00000000) at IRQL 0
```

ME then showed "Your computer cannot hibernate or standby at this time because it may be configuring a device. Please wait five minutes and try again." QEMU's status stayed `running`. The stick was written and read again after (`RAND2.BIN`, equal). The same after five minutes. At three of the four refusals with the driver ME sent the controller D0 before S0, and the S0 that followed found it in D0; at the fourth (nothing plugged) S0 came first and the driver's own D0 request followed it, as section 5.4.2 orders. Every request was handled at IRQL 0 and every completion the driver made was at IRQL 0.

**Standby, later image.** After the ACPI devnodes with no driver were disabled (`GPE0_RESOURCES`, `PCI_HOTPLUG_RESOURCES`, `QEMU0002`, `PNP0103`, problem 28 before, 22 after; five `PNP0C0F` at problem 9 and three `IRQHOLDER` at problem 10 left): with the stick alone (`RAND3.BIN` written and read before), one port suspended and resumed, the same refusal; with nothing plugged, no port, the same refusal. Then the controller's devnode disabled (`ConfigFlags` 1, the driver not loaded): the same refusal. Four refusals with the driver, one without.

**Shut down and restart (S5), first image.** Shut down from Start:

```
usbnt: power: S5 at IRQL 0, held D0: action 4
usbnt: device 1: removed
usbnt: device 2: removed
usbnt: device 0: removed
usbnt: power: S5: the controller at febf1000 stopped
```

Nothing after; the screen black and QEMU running six minutes later. QEMU's monitor then read `CONFIGFLAG` 0 (`xp` at the operational registers' 40h, `febf1060`) and each `PORTSC` with a device 1005h (connected, enabled, port power, `PortOwner` 0); the port with the hub 3002h (`PortOwner` 1). QEMU was ended from the host. A restart (`SHExitWindowsEx 2`) on the next start: S5 and the stop, nothing after, a text-mode cursor, ended from the host. The next start ran ScanDisk ("Improper shutdown detected") both times.

**Shut down and restart, later image** (question 413): a shut down with the stick on port 3, then a restart with nothing plugged:

```
usbnt: power: S5 at IRQL 0, held D0: action 4
usbnt: power: D3 at IRQL 0, held D0: action 6
usbnt: device 0: removed
usbnt: power: S5: the controller at febf1000 stopped
usbnt: power: the device request for S5 returned (00000000)
```

QEMU ended at each (a power off, and a restart under `-action reboot=shutdown`); the next start ran no ScanDisk.

## After the independent review of the code

An independent review of `f9be723` asked for five changes before a merge; they are commit `ba4733e`, after `dev` was merged again at `a1ff341` (`dev` at `c770be5`):

- **The FDO's power rundown** (question 417): each FDO, the controller's and the root hub's, hubs' and composites', counts the power requests in progress from their dispatch to their last step (a count biased by 1 at `AddDevice`, an event set at 0), and `IRP_MN_REMOVE_DEVICE` drops the bias and waits for that event before it stops the controller and detaches and deletes the FDO. `IO_REMOVE_LOCK` is not used: its calls are registered by no Windows 98 first edition (`gap-analysis/wdm9x.csv`). The count is the driver's own; no code was taken from another project.
- **No ordinary stop of a function not in D0** (question 415): the FDO's stop and remove, the S5 stop and the stop for a sleep with no device request make the core's stop as gone (`UsbStopController(hc, TRUE)`: no register reached, the memory kept) when the FDO's device state is not D0.
- **S5 whatever device state is held** (question 416): under a held S5 every device request to D1, D2 or D3 makes the S5 stop, from D0 the ordinary one and from a low state the one as gone; before, a request equal to the state held was recorded only.
- **A system query answered by its device query** (question 414): a system query for S1 to S5 to a started controller FDO is pended, the device query for the mapped state requested from `DispatchPower`, and the system query passed down or completed with that query's answer from the system work item; the node FDOs the same for S1 to S4 with D3.
- **Record 0015's superseded rows** marked where they stand (sections 5.4.2, 5.4.5 and 5.4.6).

**Built and checked at `ba4733e`:** both flavours with no warning (release 125,533 bytes, SHA-256 `236a6981cb6c8f239f919e3c90c83f776877b190bb6a541cab823295043d6e80`; qemu 126,271 bytes, `6c5048debdc04cb3b2724dac1d40324c6f550a6dd2b140f1ecb756a7e7d938d0`); `check-imports.ps1` 53 imports, each in the list (no row added); the arrival check 44 regions, 0 differences; the text check; the settings check (183 settings); `tests/run-host-tests.ps1 -Rebuild`, all 34 legs, `test_ehci` 667 checks. Eleven new altered copies of `rdcu_ehci_pure.c`, each failing its test: the system query's device query, its S0 and not-started rows, the S5 stop as gone from a low state, the S5 stop whatever state is held, only to a started FDO, only under a held S5, the stop as gone for a function not in D0, the rundown's last reference, and the owners of `PoStartNextPowerIrp` for a system query with and without its device query. `RdcuEhciLowAction` and its two altered copies went with the change; the other 36 copies of the list above were run at `3f378a5` and their functions are unchanged since.

**Read on ME, the qemu image of `ba4733e`** (a new overlay of the same base, the same ICH9 set, `--sleep`; the host's processors at 85 to 91 percent, so the guest ran slowly; single readings): the install by the wizard, the start as above; the stick written and read (`RAND1.BIN`, equal); then standby:

```
usbnt: power: query S3 at IRQL 0, held D0: action 8
usbnt: power: the device query for S3 returned (00000000)
usbnt: power: S3 at IRQL 0, held D0: action 3
usbnt: power: D3 at IRQL 0, held D0: action 6
usbnt: ehci: suspended, 1 port(s) suspended
usbnt: power: D3: the core's suspend answered 0
usbnt: power: the device request for S3 returned (00000000)
usbnt: power: D0 at IRQL 0, held D3: action 7
usbnt: power: D0 from D3, power state 255
usbnt: power: D0 answered 00000000 below, power state 255
usbnt: ehci: resumed, 1 port(s) resumed
usbnt: resume: the core answered 0
usbnt: power: D0 completed at IRQL 0
usbnt: power: S0 at IRQL 0, held D0: action 5
usbnt: power: the device request for S0 returned (00000000)
usbnt: power: S0 completed (00000000) at IRQL 0
```

ME's system query reached the driver, which made the device query and passed the system query on when it succeeded; ME then refused the standby as before, and the stick was written and read after (`RAND2.BIN`, equal). A shut down: S5, the device request with action 9 (the S5 stop from D0), the stop, the request's callback, and QEMU ended.

**The node FDOs** (a later finding of the review): they made their device query, and their D3 and D0 requests, without knowing whether they were started. They now keep a started flag (set by a start that succeeded, cleared at a stop, a surprise removal and the remove) and pass a system request or query on unchanged while not started (`RdcuEhciNodeSysAction`, question 414); the commit after `42d4bb5`, built with no warning (release 125,645 bytes, qemu 126,383), 53 imports, the arrival check 0 differences, the text and settings checks, the host suites (34 legs, `test_ehci` 679 checks); three more altered copies each failing (a node FDO not started passing, S5 passed, S0's query passed). Not read on a guest: QEMU offers no high-speed hub or composite device, so the only node FDO in a reading is the root hub's, which starts with the controller.

**Not read after the review:** S5 from a low device state (ME sends the controller no D3 outside its standby, which it raises to D0 again before anything else; the row is held by the host suite alone); a remove of the controller while a power request is in progress, and any remove (the rundown is held by the code's order and the suite's count alone); a system query that fails.

## What a maintainer may want to see

1. **ME on this QEMU machine does not enter standby**, with or without this driver, so the sleep itself, the wake from QEMU's monitor and the lost-state fallback (which QEMU's wake was expected to give) are still to be read: on 2000 or XP with ACPI, on ME on another machine model, or on a machine. 2000 SP3's base runs without ACPI (hibernation would be the state to read there), and the harness that starts it (`tests/guests/bases/baseimg.py start`) has no debug console for the qemu flavour's log.
2. **The aborted standby is itself a reading of the kept path**: the core's suspend and resume answered `USB_OK` around a D3 and D0 the bus driver did nothing with, and the stick kept its devnode and worked after.
3. **The S5 change came from a reading**: the device request made from the system work item was never dispatched on ME at S5, where the one made in `DispatchPower` at S3 was. Whether 2000 and XP would have sent it is not read; the change makes both systems take the path ME was read to take.
4. **QEMU's EHCI model keeps `PortOwner` 0 on ports with a device after `CONFIGFLAG` is written 0** (EHCI 1.0, section 4.2: the ports default to the companions when `CONFIGFLAG` is 0); so in QEMU a high-speed device is not seen to go to a companion after the stop.
