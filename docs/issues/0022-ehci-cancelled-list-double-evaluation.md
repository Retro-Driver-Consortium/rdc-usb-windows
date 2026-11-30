# 0022 - `rdcuehci.sys`: a cancelled request moved by an `InsertTailList` that takes it off its list four times

**State:** fixed, on `dev` since issue 0018's merge (`6c6a5a9`; the fix's own commit, apart from issue 0018's work), held by a host test and an altered copy; one emulator reading after it (below). Found by an independent review of issue 0018's branch, after a reading there stopped Windows ME at a cancel (issue 0018, "After an independent review"). On `dev` as well.

## The defect

`src/wdm/ehci/usbdi.c` moves cancelled requests from one list to another in two places:

- `CancelIrp`, the cancel routine of a request queued for the default pipe or a pipe: the requests it ended are moved onto the cancelled list the worker completes from (`InsertTailList(&Cancelled, RemoveHeadList(&done))`);
- `UsbdiService`, the worker: the cancelled list moved onto a local list before the IRPs are completed (`InsertTailList(&done, RemoveHeadList(&Cancelled))`).

The image is built with the Windows 2000 DDK, whose `InsertTailList` is a macro that names its entry argument four times (`inc/ddk/ntddk.h`, the `InsertTailList` definition: the entry's `Flink`, its `Blink`, the old tail's `Flink` and the head's `Blink` are each set from `(Entry)`). The DDK's `RemoveHeadList` is a statement that gives no value; `rdcu_ehci_usbdi.h` replaces it with a function that returns the first entry, unlinked, as the XP kit's inline function does (WINUSB 1.4 (its NT line, as it stood at 1.3), where `usbdi.c` comes from, builds with that kit, whose `InsertTailList` is an inline function and names its entry once). So with this image each of the two lines takes an entry off its list four times: with one entry on the list, the first evaluation takes the request, and the next ones take the list's head itself, which is then linked into the other list as if it were a request; with more, four requests are taken and only the last is linked whole. The worker then completes a pointer computed back from the head (`CompleteList`, `CONTAINING_RECORD`) as an IRP, or loses requests.

**Which requests take the path.** A request cancelled while it waits, not yet on the wire (`CancelIrp`, `!r->OnWire`): `Finish` puts its IRP on the cancelled list for the worker, and the worker's move above takes it. A request cancelled on the wire is completed by its transfer's completion and does not take it. In the readings before issue 0018's ghost every cancel seen was of a read on the wire; the ghost's held reads were never on the wire, so the first ghost build took the path at its first cancel.

## Seen

Issue 0018, "After an independent review": Windows ME in QEMU, `rdcuehci.sys`'s qemu flavour at `00f2419`, the ghost's held read cancelled by `hidusb.sys`; the log `cancel irp c1463090 ... wire 0`, `irp c1463090 done 10000`, then `irp ff0669a0 completed` (a pointer that is not the IRP), and ME stopped at a page fault in ring 0 ("Error: 0E : 0028 : C0012D2C"). Single reading. The ghost was then given a cancel routine of its own (`937d353`), which avoided the path without mending it.

## Possibly the cause of issues 0016 and 0020

Unproven. Issues 0016 (a stick read on ME waiting with nothing queued at the controller) and 0020 (ME stopping at a controller's disable with a stick mounted) each read a wait with no request at the controller. A request cancelled before the wire and lost or completed wrongly by this move would leave its class driver waiting for a completion that never comes; a disable cancels the class drivers' requests. No trace of either issue shows a cancel with `wire 0`; whether one came is not in their logs.

**Read since: not their cause** (`docs/testing/issue-0016-0020-after-0022.md`). With this fix in the image both issues still stopped Windows ME, and no log of those readings has a `wire 0` cancel: at each stop the stick's last request was on the wire and completed at the controller, and the driver's worker thread, which collects completions, was not run again by ME (question 580).

## The fix

`RdcuEhciLinkAppendAll` (`src/wdm/ehci/rdcu_ehci_pure.c`): every entry of one list appended to another in order, each taken off into a variable of its own before it is inserted, so the insert names a plain variable. `usbdi.c`'s two lines call it on `LIST_ENTRY`s, whose layout the build checks against the function's own entry type. No other line of the repository gives a list macro an argument with a side effect: searched in `src/wdm/ehci`, `src/wdm`, `src/nt` and `src/vxd` for `InsertTailList`, `InsertHeadList`, `RemoveEntryList`, `PushEntryList`, `PopEntryList` and the `ExInterlocked` list calls with a call, an increment or a decrement in an argument, and for local redefinitions of those macros; only `rdcu_ehci_usbdi.h`'s `RemoveHeadList` is redefined, and only these two lines used it inside another list macro.

**Affected files:** `src/wdm/ehci/usbdi.c` (the two moves, a region of its arrival each), `src/wdm/ehci/rdcu_ehci_pure.c` and `.h` (the move), `tests/host/test_ehci.c`.

**Tests.** `test_link_move` moves lists of none to four entries onto a list holding one, and checks that the source is left empty and whole, that every entry arrives once in order and that the source's head is never linked in, each walk bounded. Altered copies of `rdcu_ehci_pure.c`: the removal given to the insert as its entry argument, the defect's shape (5 failures); one entry left behind (8 failures).

## Read after the fix

Issue 0018's testing record, "After issue 0022's fix": Windows ME in QEMU with this fix and issue 0018's retired-hub and closed-ghost changes (`3536f69`), single readings: the keyboard's disable and enable by `E0CM`, given back and typing after; the keyboard unplugged while disabled, its ghost's two held reads cancelled and completed, the shell live, the keyboard plugged again handed to Windows; a shut down ending at S5. The path itself, a request cancelled before the wire, was not provoked with a device behind it.
