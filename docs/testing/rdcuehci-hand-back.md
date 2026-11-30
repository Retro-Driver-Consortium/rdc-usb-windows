# rdcuehci.sys: the controller given back to its firmware

What `rdcuehci.sys` does at each path where design record 0015, section 5.3.1, gives a controller back to its firmware through rdc-usb-core's record 0043 (`UsbBiosReturn`; roadmap task 6.3; questions 590 to 592 and 594). Every guest reading is an emulator reading, in QEMU under TCG, and each is single. QEMU has no firmware that owns a controller, so nothing here shows a firmware taking one back.

## What was built

Branch `wt/hback6` at `25c3bc6`, against rdc-usb-core `86e0fd7` (`src/wdm/ehci/core.commit`): both flavours, no compiler or linker warning. qemu flavour, 137,711 bytes, SHA-256 `75722bf8a4a536c4c91305d51759ff4081291b32d6fe2b00f71c22aefb1d2b91` (read); release 136,973 bytes, `e1f4a90f196096b326694838397239b2b79cd6892febfe320f625ef21267dd63` (not read). `tests/run-host-tests.ps1`: exit 0, `test_ehci` 1,041 checks, 0 failures. The imports (53, each in its list), text, settings and arrival checks passed on this source before `dev` was merged.

## The guests

| Guest | Base | Controller |
|---|---|---|
| 98 SE, no USB 2.0 stack | `w98se-nonusb.qcow2` (`ehci-base-images.md`) | `usb-ehci` |
| ME | xHCI98's `t37me/winme-stock-base.qcow2` | `usb-ehci` |
| 2000 SP3 | `w2k-sp3.qcow2` (`ehci-base-images.md`) | the ICH9 set; and, on another overlay, the ICH9 set beside `usb-ehci`, the driver installed for `usb-ehci` alone |

QEMU 11.1.0, `tests/guests/rdcu-9x/vm9x.py` and the machines of `rdcuehci-dev-readings.md`, on qcow2 overlays deleted afterwards; the driver installed by each system's wizard from the medium; the log on port E9h. 2000's base stopped at the msgina message (`ehci-base-images.md`, question 235) at nearly every start; it was cleared by the message's Restart as a warm restart, at the first on one overlay and after several on another, never by a cold start of a new overlay (eight tried). No USB device was plugged in.

## What was read

| Path | 98 SE, `usb-ehci` | ME, `usb-ehci` | 2000 SP3, `usb-ehci` | 2000 SP3, ICH9 set |
|---|---|---|---|---|
| Disable (`E0CM.EXE disable`) | Stopped and removed from the core; **no hand-back and no line of one**: the stop's path, not the remove's (question 594) | The same | `BIOS hand-back: relinquished, the firmware asked for no SMI (0)`, `hand-back to the firmware at the remove answered 0`; unloaded | `no hand-back to the firmware at the remove (companions present, HCSPARAMS 00003206)`; unloaded |
| Enable after it | Started, 6 ports | Started, 6 ports | Loaded and started, 6 ports | Loaded and started, 6 ports |
| S5 | Restart and shut down: the hand-back, `at S5 answered 0`, then the stop's and the device request's lines; QEMU ended | Restart: the same; QEMU ended | Shut down: the same; "It is now safe to turn off your computer" | Shut down: `no hand-back to the firmware at S5 (companions present, ...)`; the same screen |
| Restart in MS-DOS mode | S5 sent: the hand-back, `at S5 answered 0`; the DOS prompt; `EXIT` started Windows again, the driver loaded and started the controller | Not offered by ME | Not offered | Not offered |
| Device Manager's Remove | The hand-back, `at the remove answered 0`, removed from the core; then a fatal exception 0E at `0028:C0031AC7`, the same with `dev`'s driver with no hand-back (issue 0023) | Not read | Not read | Not read |

The EHCI is owed at every start: QEMU's carries a USB Legacy Support capability, BIOS Owned clear, and the core's start writes OS Owned. At S5 the order is as section 5.3.1 gives it: the stop, the hand-back, the device state, the device request's return.

## Not read

- A firmware taking a controller back; a machine.
- On Windows 2000 and XP, record the relinquish-only case if observed.
  If firmware reasserts BIOS Owned after the forced clear and both
  semaphores are set at hand-back, the core clears OS Owned and leaves
  the operational registers and PCI Command untouched (rdc-usb-core
  record 0086).
- XP's first release; ME's and 2000's Device Manager Remove; a failed start's hand-back, a stop as gone, a surprise removal, a rebalance; the release flavour; a device on the controller at any of these paths.

## Host checks of PCI PDO writes

The fake PDO in `test_ehcipci` held an earlier PCI write and the fence's
own Command write past the caller's return. A pending write blocked
the fence even when configuration space read as gone. After late
completion the test observed one release of the IRP, buffer and device
references. A gone read with no pending write still proved the fence.

On branch `wt/postsplit-ehciown` at `f784c63d`, pinned to
rdc-usb-core `64a8fa07`, the host suites passed serially: `test_ehcipci`
(479 checks), `test_ehcistage` (239), `test_ehciiso` (20,877) and
`test_ehci` on x86 and amd64 (2,494 each). The x86 release and QEMU
drivers built using the core pin with zero compiler or linker warnings.
Import checks passed for 74 release imports and 75 QEMU imports.

The Windows 98 SE native DOS exit and Windows ME S5 readings for the
PDO route and EHCI ownership are still owed under 18.6-R. Record the
Windows 2000 and XP relinquish-only case under the same task if observed.
