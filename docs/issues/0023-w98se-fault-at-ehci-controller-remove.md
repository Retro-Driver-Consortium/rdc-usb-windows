# 0023 - Windows 98 SE: a fatal exception 0E when Device Manager removes the EHCI controller

**State:** cause found and fixed (below, "Cause and fix"); read before and after on 98 SE and ME in QEMU. Not read on a machine or on the ICH9 set; the release flavour was read on 98 SE by three removals, with no fault (`../testing/issue-0016-0020-dpc-watch.md`). As first recorded: open; emulator, two readings, one with each of two builds of `rdcuehci.sys`; the cause not looked into.

## Seen

Windows 98 SE with no USB 2.0 stack (`w98se-nonusb.qcow2`, `docs/testing/ehci-base-images.md`), QEMU 11.1.0, `usb-ehci` alone, no device plugged, `rdcuehci.sys`'s qemu flavour installed by the Add New Hardware wizard, a cold start, Device Manager, "USB 2.0 Enhanced Host Controller (RDC)", Remove, OK: "A fatal exception 0E has occurred at 0028:C0031AC7. The current application will be terminated." The driver's log ends with the stop of the controller and "removed from the core: EHCI at 00:07.0"; no line after it. After a key the confirmation dialog was on the screen, the rest of it not redrawn.

| Build | Log before it | Address |
|---|---|---|
| `wt/hback6` (design record 0015, section 5.3.1), SHA-256 `75722bf8a4a536c4c91305d51759ff4081291b32d6fe2b00f71c22aefb1d2b91` | controller stop, halted, the hand-back made at the remove, removed | `0028:C0031AC7` |
| `dev` at `8e2a026`, with no hand-back, SHA-256 `350ee8ff3297575db234656c90d7cc96baad70e6adfef455956eec5310e85184` | controller stop, halted, removed | `0028:C0031AC7` |

So the hand-back to the firmware is not its cause. `E0CM.EXE disable` and `enable` of the same controller on the same guest did not fault, nor did a shut down.

## Not known when first recorded

Whether the fault is the driver's (what it does after `IRP_MN_REMOVE_DEVICE` of the controller with its root hub's devnode) or Windows'; whether it happens on the ICH9 set, on ME, with the release flavour, or on a machine. Single readings, one per build.

## Cause and fix

`docs/testing/issue-0016-0020-dpc-watch.md`, "The unload". The removal unloads the driver, and the unload waited for its worker thread by the thread's kept handle (`ZwWaitForSingleObject`), the thread having been told to end just before. With a log line written before that wait and one after it, the fault came between them: on 98 SE at `0028:C0031AC7`, this issue's address, by `E0CM.EXE remove`; on ME at `0028:C003137B`. With the wait replaced by one on an event that the thread sets as its last contact with the image (`WorkerEnd9x` in `rdcu_ehci_pnp.c`, the method of `rdcuxhci.sys`'s `HcdThreadEnd9x`; design record 0023, section 5.1), and nothing else changed, the same removals do not fault: on 98 SE by `E0CM.EXE` once and by Device Manager's Remove twice, the second after the driver was installed and loaded again; on ME by `E0CM.EXE` three times, the driver loaded and started again after each. `src/wdm/rdcu_hcd_ctl.c` records the same fault of a wait on the thread's object on 98 SE (at `0028:C00312EE`). That the thread had ended when the wait began, and not merely been told to, was not read; why Windows faults there was not looked into.

WINUSB 1.4-pre, checked in its source: its NT line's `Unload` (`src/nt/src/wdmmain.c`, line 994) waits with `KeWaitForSingleObject` on its worker's referenced object. That stack is not its 98 and ME one, so it has not this case and no fix of it.

## WDM level overrides and other host paths

A WKW120 supplement can raise the WDM level returned on Windows 98 SE
and ME. The kernel and its thread wait behaviour stay the same. Apply
design record 0025's platform answer before a WDM level selects a path
that requires NT.

The NDIS 5 miniport reads the platform facts in DriverEntry before it
registers with NDIS. It requires a positive NT answer and WDM 1.10 for a
thread-object join and for direct upcalls. Its worker end uses the same
predicate as its start. VMM and an unsure answer both use the chained
event end, the event join and the deferred upcalls. A missing path or
a path that disagrees with the code selector leaves the answer unsure.

The xHCI driver requires a positive NT answer as well as the previous
level before it supplies bus information for a USB function or reports
USBDI 0x600. Other PDO bus information and the supported interface
structure versions follow their existing rules. On NT, each changed
decision retains its previous WDM threshold.

The host checks cover each selector in the source and exercise the
platform and level combinations, including the miniport with a missing
or unexpected path. In the [raised-level CONFIGMG emulator readings](../testing/platform-answer.md#raised-wdm-levels-on-the-98-family),
the function-drivers join fix carries the cure of the two faults at
`0028:C00312EE` and `0028:C0030BA2`. This repository's platform
change in `c6b5ba857` neither cures nor is needed for those two faults
in that rig. The original EHCI worker-removal result above was read in
its own rig. NDIS 5 halt and removal, deferred upcalls and the two
xHCI replies with a raised level on Windows 98 SE and ME remain owed
under task 2.12-R.
