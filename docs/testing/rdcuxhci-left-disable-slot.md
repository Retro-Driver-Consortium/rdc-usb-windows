# The refused Disable Slot after a root hub's removal (XP Setup's F6 reading)

Why the test build of `rdcuxhci.sys` issued a Disable Slot that `qemu-xhci` refused with Slot Not Enabled, followed by a controller reset, in both Windows XP SP3 Setup readings with the F6 choice `RDCUXW2K` (`docs/testing/phase8-f6-and-test-signing.md` on `wt/pkg`), and the reading of the fix. Emulator readings, single, in QEMU 11.1.0. Nothing here was read on a real machine.

## The trace as Setup left it

In graphical Setup, when the controller and its root hub were installed again from `OemDir`, the 0xE9 trace read:

```
rdcuxhci: strict: refused, completion code=0000000B
rdcuxhci: strict: refused, the table passed it, type/slot/dci/slotst/epst before=0A010040
rdcuxhci: hcd: controller reset requested, ...
```

Decoded with `xhci_strictchk.c`'s layout: TRB type 0x0A (Disable Slot), slot 1, DCI 0, the slot state 4 (Configured, read from the Output Device Context and the strict map's enabled bit), completion code 0x0B (Slot Not Enabled, xHCI 1.2 section 6.4.5). The strict map still held slot 1 enabled, so no HCRST this driver knew of and no Disable Slot it saw confirmed came between the slot's Enable Slot and this command. `qemu-xhci` answers Slot Not Enabled only for a slot it holds disabled (`hw/usb/hcd-xhci.c`, `xhci_get_slot`), and it disables a slot only at a Disable Slot or an HCRST; it leaves the Output Device Context as it was, so the context still read Configured.

## The cause: a Disable Slot issued twice

The root hub's removal, which Setup's install of the root hub from `OemDir` sends, runs `HcdEnumDetach` (`src/wdm/rdcu_hcd_enum.c`). It raises the route's bit `HCD_LEAVE_DETACH` before it wakes the controller thread, and the thread's detach then runs with the bit raised:

1. `hcdDetach` -> `hcdDetachPort` -> `hcdSubtreeGo(HCD_GO_DETACH)` -> `hcdDeviceGo` -> `hcdDisableRecord` -> `hcdDisableSlotId` submits Disable Slot for slot 1 (the keyboard on root port 1). The command is admitted: no debt stands yet.
2. `hcdCommandWaitIsolated` looks at the verdict once at once after the doorbell. Unless the event DPC has already matched the completion, `XhciTolWaitVerdict` answers `XHCI_WAIT_LEFT` (the route's bit), and `XhciLeftDebtLeave` records the debt: Owed, type 10, slot 1, a device named. `hcdDisableSlotId` returns `HCD_DISABLE_LEFT`; the record is quarantined as owed (`OwedQuarantine`).
3. The other devices' Disable Slots are refused at admission (`hcdLeftAdmit`), nothing submitted, and their records are owed too.
4. The controller completes the first Disable Slot with Success; `XhciSlotCommandEvent` (rdc-usb-core `candidate/xhci98/xhci_devev.c`) records it on the debt: End DONE, code Success. The slot is disabled in the controller; `HcdStrictAfter` never sees this completion, so the strict map keeps slot 1 enabled.
5. At the next powered pass with no route's bit raised, `hcdLeftService` moves the debt to SETTLING and lists every owed record (`hcdLeftListLocked`); "a left command that names a device lists nothing of its own: its record's mark carries the rest". So slot 1 is listed as an owed record, and `hcdLeftSettleRecord` issues its Disable Slot a second time.
6. The controller refuses it: Slot Not Enabled. `hcdLeftSettleRecord` returns `HCD_SETTLE_FAILED` with `XHCI_WHY_DISABLE_SLOT`; `hcdLeftFailLocked` and `hcdLeftClearRelease` request the controller reset. Its invalidation drops the remaining records, the root hub's start enumerates afresh, and the devices work again.

So the reset is the driver's own reaction to the refused second command, and the second command is the driver's mistake: the settlement does not look at how the left command itself ended. The waiter's first look races the completion, which is why the refusal is seen in some readings and not in others; the handling applies where `IsolationApplies` is set, which is the qemu flavour on `qemu-xhci` and the release build on 8086:1E31 (`hcdTolApplies`), or any controller with `RdcUsbDeviceIsolation` 2. Why the Windows 2000 reading did not show it was not read.

## The fix

`hcdLeftSettleRecord` first asks `hcdLeftOwnDisableDone`: when the left command was this record's own Disable Slot and its own completion, matched by TRB and generation, came back Success, the record is given back as a confirmed Disable Slot gives it back (`hcdSlotDisabled`, `hcdRecordGiveBack`) with no Stop Endpoint and no second Disable Slot; the strict map is told of the disable (`hcdLeftStrictDisabled`, through `HcdStrictAfter`), the test build traces `hcd: settlement, left Disable Slot confirmed, slot`, and every build notes `cmd.settle.own` in the log ring. Every other case is as before: a left Disable Slot that ended otherwise, or a left command of another type, still settles through the stops and the Disable Slot. The code is `src/wdm/rdcu_hcd_enum.c`, the settlement's own file in this tree; nothing of rdc-usb-core changes.

## The readings

The trigger without Setup: the root hub installed again from the package's INF (`RDCUDEV havedisk <medium>\PKG\rdcuxhci.inf USB\RDCUXHCI_ROOT_HUB`), which removes and starts the root hub as Setup's install does, 15 times, 40 s apart, with a `usb-kbd` on root port 1 and a blank 256 MB `usb-storage` stick on port 4, both started. Windows XP SP3 under `-machine pc -cpu pentium3 -smp 2 -accel tcg,thread=multi -m 1024`, `qemu-xhci` (`p2=4,p3=4`), on an overlay of an image of the `tests/guests/rdcu-nt` readings with the qemu flavour's package installed and the controller, root hub, keyboard and stick bound; the image under test copied into `System32\drivers` and the guest restarted before the loop. The trace counted from the 0xE9 log of the loop's start.

| Build | Root hub reinstalls | Root hub detaches | Disable Slot refused (code 0x0B) | Controller resets requested | Settlement's own branch taken | Devices enumerated | After the loop |
|---|---|---|---|---|---|---|---|
| Before: `rdcuxhci.sys` qemu x86 `6a2809ee0a37b1e845c776d9b8e314f0371e9cc296ef6e394bf7c19691578fde` (the image of the Phase 8 XP readings) | 15, each exit 0 | 15 | 6 (the strict lines once, as the map traces each pair once per start: `0A010040`) | 6 | - | 34 | controller, root hub, keyboard (HID Keyboard Device), stick (USB Mass Storage Device, its disk) present, problem 0 |
| The fix without its trace line: `77a01c54f8c1cb602e579ff4ff42ecc6436042375dab81dc5eaecb83ce70b8ef` | 15, each exit 0 | 15 | 0 | 0 | not traced | 34 | the same |
| The fix as committed: `a854ece45695cc8fa21b7e5045c7fd4c43bcf3cbc1a7b83cc6945fc76128b36e` | 15, each exit 0 | 15 | 0 | 0 | 7 (slot 1 six times, slot 2 once: the device whose Disable Slot went first) | 34 | the same |

In the before reading each refusal reads as Setup's did: `hcd: root hub detaching, dropping every device`, one `command: completion matched outstanding TRB` (the first Disable Slot, slot 1; the stick's was not submitted), the root hub's start, then `event: command completion, code=0000000B`, the two strict lines and `hcd: controller reset requested`. With the fix as committed, where the wait was left: the detach's one Disable Slot completes, the root hub starts, the settlement traces `left Disable Slot confirmed, slot=00000001` and issues the other owed record's Disable Slot (slot 2, completed Success), and the enumeration that follows is given slot 1 and slot 2 again by Enable Slot.

Builds: `wt/xpslot` built with `scripts/build-wdm.ps1` against rdc-usb-core `7442a893bbe0289cacb8e28257b04812c9deb1f8` (the commit `src/wdm/core.commit` names), every image linked; `scripts/check-text.ps1` passes; the arrival check (`scripts/arrival-wdm/arrival.py check`, xHCI98's repository read only) 0 differences, the change's two regions in `scripts/arrival-wdm/permitted-differences.json`. The before image is `wt/pkg` at `aa0706d`'s, with rdc-usb-core `b3b7c8e`, whose `candidate/xhci98` is the same.

## Not read

- **Setup itself** with the fixed image: the F6 floppy was not made again and XP Setup was not run.
- **The release flavour** on a listed controller (8086:1E31), the amd64 image in a guest, Windows 2000, Vista and later.
- **Repeats**: each reading is single.
