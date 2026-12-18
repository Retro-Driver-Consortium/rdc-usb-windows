# rdcuehci.sys on rdc-usb-core 0.1.7.0: standby on Windows XP, and the older controllers

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

Guest readings of `rdcuehci.sys` after both core pins moved to rdc-usb-core 0.1.7.0 (`c343f888`, host contract 0.42) and the wake path changed (design record 0015, section 5.4.4.1). Every reading is an emulator reading on QEMU, and a single one.

## What was run

| Image | SHA-256 |
|---|---|
| `rdcuehci.sys`, qemu flavour | `56fd7e12b8c99f9ea30f1f876784f30fb89eacd03045d599c4a566bf8090ce0d` |
| `rdcuehci.sys`, release flavour | `b1111e0723a7bdde1df70b3cbcd7bae0dedb18c00ee3c1480f3288f5dba03398` |

Both were built at `ae627896a`. The sources of the driver are the same at the merge into 0.1.9.0.

- **The XP standby legs** use `tests/guests/ehci/run_sleep.py`. The EHCI leg used a copy of it with one more controller, QEMU's `usb-ehci` (8086:24CD), which the repository's rig does not have.
- **The 98 SE leg** is the stress suite's `98se-ehci`, on the 0.1.8.0 package with this `rdcuehci.sys` in place of its own.
- **The NT 4.0 and 95 legs** are the class rig's storage case `msc-stick` under rdc-winwdm 1.3, as in [rdcuehci-uhci-ohci-line.md](rdcuehci-uhci-ohci-line.md), with this driver in place of the earlier one.

## The readings

| Leg | Image | Result |
|---|---|---|
| XP SP3, PIIX3 UHCI, standby (`sleep110-xp-uhci`) | qemu | passed, every check. The suspend answered 0. At the wake the core answered that the state was lost, and the driver started the controller again with its line. Interrupt claims: 591 at the suspend, 1497 in the last count. The file from before the standby was read and a new one written, and both are equal on the host |
| XP SP3, PCI OHCI, standby (`sleep110-xp-ohci`) | qemu | passed, every check, the same way. Claims: 928, then 1929 |
| XP SP3, `usb-ehci`, standby (`sleep110-xp-ehci`) | qemu | passed, every check, the same way (CONFIGFLAG read 0 at the wake). The stick came back at high speed. Claims: 425, then 923 |
| 98 SE, `usb-ehci` (`corepin-98se-ehci`) | release | each of the eight checks true: six plug and unplug cycles, 3 MB copied to and from the stick and compared, safe removal, the Tree's report and quick save, the restart of the controller refused cleanly, no freeze, a clean shutdown. The suite's verdict is INCOMPLETE and its exit 4, as for every run with a replaced driver |
| NT 4.0, PCI OHCI (`corepin-nt40-ohci`) | qemu | passed, every check. 228 claims, 0 declines. The stick was read, written and read back |
| 95 OSR2, PIIX3 UHCI (`corepin-95osr2-uhci`) | release | passed, each of the 16 checks that ran: the drive came, a file was read, 256 KB written and compared on the host, the stick unplugged, the letter gone, the stick plugged again, the letter back. Nine items were not read: eight need a probe build of the storage driver and one a CD model. The drive took about 35 minutes to appear on a loaded test machine |

## What the readings do not show

- **The resume with the controller's state kept.** QEMU resets the controller in S3, so each standby leg takes the restart (issue 0104).
- **The new handling of a PCI header that does not come back.** No leg reached it. It rests on the host suites `test_ehci` and `test_ehcipci`.
- **A standby on 98 SE, ME, 2000, 95 or NT**, and the release flavour in a standby.
- **UHCI or OHCI under this driver on 98 SE to XP as shipped.** The shipped INF binds the EHCI alone there. The XP legs used a test INF.
