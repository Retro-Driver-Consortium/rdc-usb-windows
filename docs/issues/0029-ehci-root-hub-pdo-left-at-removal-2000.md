# 0029 - Windows 2000: the root hub's PDO left after the EHCI controller is removed, and a `net stop rdcuehci` seen not to return

**State:** fixed, on `dev` (`wt/ehci2kstop`, merged with batch 3), read in an emulator on 2000 SP4 and XP SP3. The report that `net stop rdcuehci` does not return was a test artifact: the command line typed into the Run box was cut short. What was found while reading it is a defect of this driver: on Windows 2000 the root hub's PDO outlived its controller's removal and kept the image loaded.

## The report

`wt/q580`'s test record (`docs/testing/issue-0016-0020-dpc-watch.md` on that branch, "The release image: unload and removal on 2000 SP4, XP SP3 and 98 SE"): on Windows 2000 SP4 in QEMU, `usb-ehci` alone, no device plugged, the driver installed at the first desktop by `RDCUDEV havedisk`, after `RDCUDEV remove` of the controller "`net stop` did not return" in 4 of 5 new overlays, and in one overlay with `dev`'s release image. XP SP3 unloaded the image at each disable; 98 SE's removals did not fault.

## What "did not return" was

That reading typed one command line into the Run box (`tests/guests/ctllen/ctl.py run`), its parts joined by `&` and each writing to COM1, and took the absence of anything after its `NETSTOP` marker on COM1 for a `net stop` that had not returned. Two things make that absence carry no information:

- **The Run box keeps less than 259 characters.** Command lines of a known length typed into it on 2000 SP4, each ending with an `echo` of a marker to COM1: at 250 characters the marker came, at 259, 262 and 300 it did not, while the first `echo` of each did. Single readings, one guest. The reading's line had two forms (its shell scripts, not tracked). The 333-character form, read in its last two overlays (one of them with `dev`'s image), puts `net stop rdcuehci` at characters 247 to 263, so the cut falls inside it and the marker after it was never typed. The 274-character form, read in its first three, has no marker after `net stop`, only an `RDCUDEV svc` written to COM1, and the cut falls inside that `RDCUDEV` command.
- **`net.exe`'s own messages do not reach COM1.** `net helpmsg 3521 >COM1` wrote nothing to COM1 and the line went on to its next `echo`; `net stop rdcuehci` with its output in a file wrote its message there.

Its 333-character form, rebuilt from that reading's commands, gave no marker after `net stop` in 6 of 6 new overlays with `dev`'s release image or the diagnostic images below, and in 2 of 2 with this branch's fixed image, after which the service had already stopped. In one of the last two, a list of processes (WMI's `Win32_Process`, written to a file) showed no `net.exe` and no `cmd.exe` of that line still running.

With the commands sent one at a time through a command agent on COM2 instead, `net stop rdcuehci` (its output in a file, waited for up to 100 s) returned and the service was stopped in each of 6 new overlays, 3 with `dev`'s release image and one with each diagnostic image; and a 225-character form of the reported line (without its first `RDCUDEV svc` and its `RDCUDEV show`) typed into the Run box reached its last marker in 2 of 2, the service stopped.

## What was found

On 2000 SP4 the root hub's devnode (`USB\RDCUEHCI_ROOT_HUB`) had no driver installed (problem 1, "not started", in `RDCUDEV show`). A diagnostic build of the qemu flavour (below) logged every PnP request at the root hub's PDO and its fate at the controller's removal; in two overlays, one by each procedure, the PDO was sent `IRP_MN_QUERY_ID`, `IRP_MN_QUERY_CAPABILITIES`, `IRP_MN_QUERY_DEVICE_TEXT`, `IRP_MN_QUERY_RESOURCE_REQUIREMENTS`, `IRP_MN_QUERY_BUS_INFORMATION` and `IRP_MN_QUERY_RESOURCES`, and at the controller's removal no `IRP_MN_REMOVE_DEVICE`. `RootHubDrop` (`src/wdm/ehci/rdcu_ehci_pnp.c`) then kept it for the remove it waits for ("roothubdrop: ... reported 1 removereceived 0 refcount 0 -> orphaned"), which never came.

So the image stayed loaded after the removal: `RDCUDEV svc` gave state 4 (running) right after `RDCUDEV remove` in each of the 13 readings of `dev`'s image or the diagnostic images where it was read. Where a `net stop` came next (through the agent), the unload ran with that PDO still on the driver's list ("unload: device 81ecc150 kind 2 refcount 0 reported 1 removereceived 0", kind 2 the root hub's PDO), and the unload deletes no device, so the device object outlived the image. That a device object left this way could fault when anything later reaches it is inferred, not read.

Ruled out on the way, by the first diagnostic build: the worker thread's handle. `DriverEntry` and the unload both ran in process `82092860`, the one the worker thread itself logged at its end (a thread of `PsCreateSystemThread` with no process handle, so the system process); the handle referenced the worker's thread object at both; and the unload's 10 s wait on it returned 0, in each of the 3 readings that reached the unload with these lines. The count of queued jobs (`RdcuEhciJobs`) the unload waits for was 0 at its start in the 2 readings that logged it.

## The fix

`wt/ehci2kstop`, as design record 0015's section 5.3.2 states it: at the controller's removal, `RootHubDrop` deletes the root hub's PDO, as before, when PnP removed it or never learned of it, and now also on 2000 and XP (`IoIsWdmVersionAvailable(1, 0x10)`) when it never started and was not surprise-removed (`RdcuEhciRootHubDropDeletes`, `rdcu_ehci_pure.c`; `EverStarted` set at its `IRP_MN_START_DEVICE`, `SurpriseReceived` at its `IRP_MN_SURPRISE_REMOVAL`). A PDO that started, or was surprise-removed, and still waits for its remove is kept for it, as before, on every system; 98 SE and ME are unchanged. A remove that reaches a PDO already deleted is answered and deletes nothing (`Deleted`), and the orphan's own delete takes its device object before it completes the request. `test_ehci` holds the decision's table.

After the fix, on 2000 SP4, the service was stopped right after the removal (state 1, win32 exit 31, as XP shows after a disable) with no `net stop`; the qemu flavour logged "unloaded: 4 contiguous block(s) given back, 0 devnode(s) left" after the removal's lines; `net stop rdcuehci` answered "service is not started".

## Readings

Emulator readings, QEMU 11.1.0 under TCG, `usb-ehci` alone, no device plugged, each guest a new overlay of a read-only base, deleted after.

| Image | Bytes | SHA-256 |
|---|---|---|
| `rdcuehci.sys`, release, `dev` `a64b6c7` | 137,533 | `84662ef42ccad5446d79c9418baba38a89ce6a5caf4e93db8563f13d2e18f165` |
| the same, qemu flavour with log lines added (diagnostic 1: the worker's handle, process and wait), not tracked | 138,685 | `75637590780b17c0fb36d6a5f2494052cda1940ec60af996e5c594f8fc732042` |
| diagnostic 2 (1 and the unload's start, its jobs and devices, each job queued), not tracked | 139,005 | `e3e916ab750be7a21037e760fad66a7786fd91622e467c4d3ae5fc2665c39875` |
| diagnostic 3 (2 and the root hub's PDO: each PnP request, its fate at the removal, the device list at the unload), not tracked | 139,389 | `53725dafe3babee0a03aeb5d7840ac5b9c68ea4e2d570d28696bab8339eb2c00` |
| `rdcuehci.sys`, release, `wt/ehci2kstop` | 137,677 | `85a04a9f294b23df1d1369c13c073115ca0f487fe9f5a4f26e35d25e421fb3ae` |
| `rdcuehci.sys`, qemu flavour, `wt/ehci2kstop` | 138,189 | `836a58ba039c507d00e5974bed8ac608113b6df15bc90914ec9507a51c9a7703` |
| `rdcuehci.inf` | | `9261a5ee57bbc4e39dfefe318dc9cfbe747e598b63922dc90e6c36a83f33dce2` |

Every image built with `scripts/build-ehci.ps1` on rdc-usb-core `46435a5` (`src/wdm/ehci/core.commit`), 0 compiler or linker warning lines. The branch's images were built from its sources before the issue's number was written into its comments; nothing else changed. Bases: xHCI98's `win2k-clean.qcow2` (`6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df`) and `winxp-base.qcow2` (`533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d`), `w98se-nonusb.qcow2` (`4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`). `RDCUDEV.EXE` (`tests/guests/rdcu-nt/guest/rdcudev.c`): the reported reading's build (`5b69d9aab8475d3d9ede57011ebd19a5de474ef05a6e5f2ed96ef5ac8b85e705`) in its procedure and on XP, an earlier build (`ba8353908ea47cd67ebde831161d2f80e846af3d37bd322e8b3b7887798d9e76`) with the agent. The agent is a test program, not tracked.

| System | Image | Procedure | Result |
|---|---|---|---|
| 2000 SP4 | `dev` release, 3 overlays (one of them started once without the EHCI and then with `/debug` in `boot.ini`; the debugger never connected); diagnostic 1, 2 and 3, one each | agent: `havedisk`, `remove`, `net stop` | after the removal state 4 where read (5 of 6); `net stop` returned, state 1, in each |
| 2000 SP4 | `dev` release, 2 overlays | the 225-character form of the report's line, in the Run box | state 4 after the removal; the last marker came; state 1 |
| 2000 SP4 | `dev` release, 2; diagnostic 1, 2 and 3: 2, 1 and 1 | the report's Run box line | state 4 after the removal; no marker after `net stop` (the line cut short) |
| 2000 SP4 | branch release, 2 overlays | the report's Run box line | state 1, win32 exit 31, after the removal; no marker after `net stop` (the line cut short) |
| 2000 SP4 | branch release, 2 overlays; branch qemu flavour, 1 | agent: `havedisk`, `remove`, `net stop` | state 1, win32 exit 31, after each removal; `net stop`: "service is not started"; the qemu flavour's "unloaded" line after the removal |
| XP SP3 | branch release, 1 overlay | `havedisk` (the unsigned driver box: Continue Anyway), 3 disables and enables, `remove`, `net stop` | after each disable state 1, win32 exit 31; after each enable state 4 and the controller started, problem 0; after the removal state 1; `net stop`: "service is not started" |
| 98 SE | branch qemu flavour, 1 overlay | the wizard, `D:\RDCU`, a restart, a cold start, `E0CM remove` | "A fatal exception 0E has occurred at 0028:C0031AC7" after the log's "removed from the core": issue 0023's address and log, whose fix (`WorkerEnd9x`) is on `wt/q580` and not in `dev`. That this change plays no part in it is inferred from the decision's rows for 98 SE and ME being unchanged, not read |

The images read are the fix's first form, before the surprise-removal exception and the order of the late remove were added; those two do not act in these readings (no surprise removal and no remove after the drop were made), neither was exercised in a guest here. The surprise-removal decision is held by `test_ehci`; the late remove's handling and the order of the orphan's delete were checked by reading the source only. So the 2000 SP4 removal and unload were read 3 times with the fix, and XP SP3's 3 disables and one removal once; each is single where the table says one. `dev` `e79060e` was merged into the branch, which changed no file the EHCI images are built from. With the fix's present form both flavours were built again, not run in a guest: release 137,709 bytes, SHA-256 `e089fc3ddb889ac5ea4ccb4cc9b50187029e513f07d80403419e6dc342940180`; qemu 138,221 bytes, `3a5110baa72f83f28d4c48298b22d26552e24785b36b37e91a7c770750499a82`; 0 warning lines each; `check-imports.ps1`: release 53 imports, qemu 55, each in its list. `tests\run-host-tests.ps1 -Rebuild`, rdc-usb-core at `src\wdm\core.commit`'s `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`: 50 suites, each "0 failures", `test_ehci` 1065 checks.

## In xHCI98 and WINUSB 1.4

`rdcu_ehci_pnp.c` is written for this repository, not taken from WINUSB; both were read for the same path all the same.

- xHCI98 3.6.0.0 (`044021d`), `src/hcd_rh.c`, `HcdRootHubDeletePdo` (SHA-256 `8c5488d15d18280d97ac8fb73b8fce5787671c3f1030d79c19efb8e8e79bfcbb`): the same rule, the root hub's PDO deleted at the controller's removal only when it was removed or never reported, else kept for its own remove. Whether its root hub's devnode is ever left without a driver on 2000 is not read.
- WINUSB 1.4-pre, `src/nt/src/wdmtree.c`, `WdmTreeHcGone` (SHA-256 `4d6131c70c096e686142cf1840760823e831e4988adb008fb8147250fe9dbaf7`): at the controller's removal it frees only the nodes already removed; the others wait for their own remove. The same rule; not solved for a node that never starts, if 2000 leaves one there, which is not read. Its worker thread is referenced by object in `DriverEntry` (`src/nt/src/wdmmain.c`, SHA-256 `fc513a4dd52abf9320f6dd15d6585c5be4867defa5729747ba0126e916281c6b`); this driver keeps the handle, in which the readings above found no fault.

## Not known

- Whether 2000 sends no remove to every devnode that never started, or only in this case; whether XP sends one (XP unloaded the image at each disable; its root hub devnode's state there was not read).
- The device layer's devnodes (`RdcuEhciTreeDropChildren`, `rdcu_ehci_tree.c`) keep the same rule; a hub's or device's devnode with no driver on 2000 was not read.
- What `net stop` would have done in the reported procedure had its line been whole is answered by the agent's readings, not by that procedure.
- ME; the ICH9 set; a machine.
