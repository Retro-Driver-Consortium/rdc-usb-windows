# rdcuehci.sys: a drive's storage transport, the link-speed answer and the High Speed fitting (design record 0079)

What was run for design record 0079 (task 5.3's `rdcuehci.sys` half; questions 1900 to 1904), on what, and what was seen. Guest readings here are emulator readings (QEMU), each single.

## Host

The readings below retain the values read at the time. The `RdcUsbForceBulkOnly` value of `1` in `rdcuehcw.inf` and its `check-wwinf` exception were superseded by design record 0079, section 8 (question 1920).

- `tests/run-host-tests.ps1` (MSVC 6.0) against rdc-usb-core at the pin `1126f4cd`, after `dev` was merged into the branch: 113 suites, each "0 failures". `test_ehci`: 2327 checks, 0 failures, with the cases of record 0079, section 6 (the transport's flags, the decision on a whole device and on a function, the ids `XhciXportId` and `XhciFuncInstanceId` give, the High Speed fitting and the selection walk over the fitted copy). `test_ntinst`: 932 checks, 0 failures (`rdcuehcw.inf`'s two new values read as `1`).
- `scripts/build-ehci.ps1`: `rdcuehci.sys` x86 release 227,933 bytes and x86 qemu 229,629 bytes, 0 compiler or linker warning lines, with its INF check.
- `scripts/check-wwinf.ps1` (7 INFs, `rdcuehcw.inf`'s `RdcUsbForceBulkOnly` held to `1`), `scripts/check-settings.ps1` (193 settings), the arrival check of `usbdi.c` (159 permitted regions, 0 differences) and of the xHCI files (0 differences), `scripts/check-arrival-sha.ps1`, `scripts/check-text.ps1`, `scripts/check-lists.ps1` and `scripts/gather-fragments.py check`: each passed.
- `tests/guests/ehci/test_ehci_eval.py`: 102 tests passed (the rig's `--device uas` form).

Not host-tested (driver code with no pure half, read at the review): the order in `SelectConfig`, the latch in `RdcuEhciOsStartSettings`, the dormant path in `Covered`, `IfHighSpeed`, and `UsbdiQueryId`'s use of the answers.

## Guests

Rig `tests/guests/ehci` (`run_ehci.py`), Windows XP RTM, QEMU's ICH9 set (the EHCI at 00:1d.7 and three UHCI companions), the branch's qemu-flavour `rdcuehci.sys` installed by Have Disk.

| Reading | Device on the EHCI's port 3 | Outcome |
|---|---|---|
| `xprtm`, `--device stick` | QEMU `usb-storage` (Bulk-Only alone) | every check passed: the stick on the driver's root hub, written, read and compared on the host; the keyboard on a companion; the log door |
| `xprtm`, `--device uas` | QEMU `usb-uas` (UAS alone) with a `scsi-hd` | every check passed: `rdcuas.sys` installed by Have Disk on `USB\VID_46F4&PID_0003\EHUAS0001` (exit 0), the devnode problem 0 with service `rdcuas` on the driver's root hub and no `Prot_50` among its compatible ids, the drive written, read and compared on the host; the keyboard; the log door. A first run of this reading failed in the rig alone (its fallback install looked for the tool's exit 2, the tool exits 1), fixed and run again |

In both UAS runs the driver's log (port 0xE9) shows the device `46f4:0003` at high speed and `storage transport 2 (reason 2), alternate 0`: UAS, the reason a UAS-only device (`XHCI_XPORT_WHY_UAS_ONLY`).

## Not read

A drive that offers both UAS and Bulk-Only (no such model on this rig), `RdcUsbForceBulkOnly` set, the Bulk-Only form's own entry (`&BOT`), a dormant devnode replaced after a change, a SuperSpeed configuration fitted on a High Speed link (QEMU's `usb-uas` gives its High Speed descriptors on an EHCI), Windows 2000, 98 SE and ME, and Windows 95 and NT 3.1 to 4.0 (`rdcuehcw.inf`). These readings are owed in release 1 under [roadmap task 5.3-R](../roadmap.md) (question 2025).
