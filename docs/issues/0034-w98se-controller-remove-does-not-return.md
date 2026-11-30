# 0034 - Windows 98 SE: the configuration manager's remove of the controller does not return

**State:** closed: fixed; emulator. `rdcuxhci.sys`'s event wait for the core (`RdcuSvcEventWait`, `src/wdm/rdcu_hcd_svc.c`) never answered "signalled", so the root hub's removal waited for ever on an event already set ("Cause", below). With the fix the remove returned in 4 of 4 tries ("Fix", below).

## Seen

Windows 98 SE in QEMU (11.1.0), TCG, on overlays of one installation made on xHCI98's `vm/t26/win98-clean.qcow2` (98 SE with NUSB 3.3; the base only read), through the exit matrix's 98 SE leg (`tests/guests/matrix`, `run_matrix.py one --guest 98se`, phase 2), on `qemu-xhci` with QEMU's `usb-kbd` on root port 1, `usb-mouse` on port 2, the stick on port 3 and, where the table says so, `usb-audio` on port 4.

Phase 2 installs the devices, reads them, disables and enables the controller through the configuration manager (`E0CM.EXE disable` and `enable`), reads the stick, the keyboard and the mouse again, writes the device tree (`tree-enabled`) and then removes the controller through the configuration manager (`E0CM.EXE remove`), after which it scans for it again and goes on to the stick's unplug. In every try below the steps up to `tree-enabled` passed, and the remove's step never reported its exit (`E0 EXIT cm-remove`):

| Tries | `rdcuxhci.sys` | `usb-audio` | After `tree-enabled` |
|---|---|---|---|
| 6 | built from `2c0aa3ee` (rdc-usb-core `693e4f34`), release flavour, with diagnostic marks (below), in the package of `d3b417e3` | plugged | no exit of the remove; no further progress until the queue ended each try after 75 minutes |
| 5 | the whole build of `e683401a` (rdc-usb-core `4fc6603c`), rebuilt with the diagnostic marks only, laid out by `tests/guests/installer/make_pkg.py` | plugged | no exit of the remove 15 minutes after `tree-enabled` |
| 1 | the same | not plugged | the same |
| 3 | the whole build of `5cb25653` (the batch that moved the xHCI driver onto rdc-usb-core's contract; rdc-usb-core `693e4f34`), no marks, laid out the same way | not plugged | the same; a kernel debugger attached (below) |

With `rdcuxhci.sys` built from `a97ff8db` (rdc-usb-core `ad249ca`) or `b00cbbbc` (rdc-usb-core `25946d7`), in the package of `d3b417e3`, `usb-audio` plugged, each of 7 counted tries passed the remove and went on to the stick's unplug. The whole build of `bfd1df66`, the commit before `5cb25653`, passed the remove in its one try (single). So the stop came in 15 of 15 tries with images from `5cb25653` on, and in none of 8 with images from before it.

The diagnostic marks are lines `MK <tag> <tick>` written by the driver to QEMU's debug port (`0xE9`) at the teardown's steps in rdc-usb-core's `hcdSubtreeGo` (freeze, report, stop), at each relations request and at each device PDO's REMOVE. In the marked tries the last marks are one teardown of the controller's devices (each frozen, reported missing and its relations requested), with no mark after it; in a try of `a97ff8db` the same teardown is followed by four relations requests and the rest of the phase.

## Where it stops

WDEB386 on the guest's second serial port broke in 15 minutes after `tree-enabled` in the three tries of `5cb25653`. The stack of the thread in the remove, each return address named against that build's image and its symbols, was the same in all three:

- NTKERN's `IoCallDriver`, into `hcdDispatchPnp`;
- `HcdRootHubFdoPnp`, its `IRP_MN_REMOVE_DEVICE` branch (`src/wdm/rdcu_hcd_rh.c`);
- `HcdEnumDetach` (rdc-usb-core `src/xhci/xhci_enumctl.c`), in its loop that waits for the controller thread's detach (`EnumDetachDone`) and waits again for as long as the wait answers "timed out";
- `RdcuSvcEventWait`, in its slice's `KeWaitForSingleObject`.

In two of the tries the guest's memory was read at the stop (its ring-0 arenas, saved by the rig through QEMU's monitor). The core's state there: the root hub's detach request cleared and `EnumDetachDone` signalled, a notification event, so the controller thread had done the detach and set the event; the remove still waited on it. The QEMU trace of the first of them ends with the detach's Disable Slot for each device (the others' traces not read).

## Cause

`RdcuSvcEventWait` asked its decision of `hcdWaitDecide`, which answered 0 for "not decided yet" and `RDCU_WAIT_SIGNALLED` for a signalled event; the contract defines `RDCU_WAIT_SIGNALLED` as 0 (`rdcuhost.h`). The wait took a signalled event for an undecided one, waited out its time and answered `RDCU_WAIT_TIMED_OUT`. A synchronization event's signal was taken in the same decision and so lost; a notification event stayed set and every later wait on it timed out the same way. `HcdEnumDetach` waits until its wait does not time out, so the root hub's REMOVE never returned. Every other event wait the core makes on this host (its command waits among them) also ran to its own time before the fix, unless the cancel word ended it, whatever the event's state.

The decision and the wait came with the commit that made the contract's waits end early for the cancel word (`2da82ee9`, design record 0060, step W3); before it, the wait returned `KeWaitForSingleObject`'s answer. It is this repository's own code, not WINUSB's: no WINUSB 1.4-pre comparison applies.

## Fix

The wait's course is the shared host unit's (`RdcuWsvcWaitRun`, `src/wdm/rdcu_wsvc_pure.c`): it decides before each slice and after the last, ends on the first decision that is "cancelled" or "signalled", in the unit's own values, which are never its undecided value, and answers "timed out" once the time has passed on the clock. `RdcuSvcEventWait` maps that answer to the contract's. The host suite `test_wsvc` reads the course: signalled for an event set before the wait and for one set during it, each kind of event; timed out after the time, across the clock's wrap and with slices answered early; cancelled over a set event, which stays set.

The whole build of this branch's fix, laid out as in the table above, passed the remove in each of 4 tries of the same leg: 2 with `usb-audio` plugged and 2 without, the kernel debugger attached in those 2; each reported the remove's exit and went on to the stick's unplug. After the unplug, 3 of the 4 tries ended clean and 1 stopped (issue 0002's fault, not this issue's).

## Not known

- Whether the wait's fault played a part in issue 0002 (the core's command waits ran to their time while it stood): not shown; issue 0002's own rise came before it (`b00cbbbc`), and 1 of the 4 tries of the fix still stopped after the unplug.
- Windows ME, real hardware, and the remove through Device Manager: not read.
