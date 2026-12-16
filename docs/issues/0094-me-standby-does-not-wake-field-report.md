# Windows Me standby does not wake (field report, unconfirmed cause)

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, awaiting the reporter's split test. The cause is not known.

## What was reported

A user with a laptop running Windows Me, with rdc-winwdm v1.3 and this project's USB drivers installed, says the computer goes into standby and never wakes. The user suspects the USB drivers. The same laptop has a mini-PCI Atheros Wi-Fi card (AR9220) that shows Code 2 in Device Manager with the Atheros Windows 7 package; that is a separate matter, recorded as issue 0028 in rdc-winwdm. Nothing has been read on this project's side: no trace, no registry export, and no run with the drivers removed.

## What is being asked

A split test on the same laptop, each case ending in one standby and one wake attempt:

1. As it is now.
2. With the Atheros card's device node disabled in Device Manager, the rest unchanged. The card is already in Code 2, so no Wi-Fi driver is running; this case tests the failed device node.
3. With the RDC USB drivers removed (Uninstall in Setup, or the USB controllers returned to Windows' own drivers), the Atheros card as in case 1. rdc-winwdm stays installed in all three cases.

The reading that says which side it is: if case 3 still never wakes, the USB drivers are not the sole cause (rdc-winwdm and the failed Atheros node remain); if case 2 wakes and case 1 does not, the failed Atheros device node is the suspect; if only case 3 wakes, the USB side is; if cases 2 and 3 both wake, neither removal alone is the cause and the two together need a further split, for example with rdc-winwdm removed as well.

## Relation to other issues

- [0073](0073-me-xhci-standby-bulk-only-disk.md): Windows Me standby with a Bulk-Only disk on the xHCI driver, an emulator reading where the power manager's completion for the sleep request never runs. That is the closest known stall, but it was read on the xHCI driver with a disk attached; this report names no controller type and no disk.
- [0074](0074-me-post-install-power-off-hang.md): a Windows Me power-off stall in the system's own code, seen with the RDC xHCI driver not bound. It shows Windows Me can stall in its own power path without this project's driver.
- [0025](0025-me-fault-at-shut-down-after-refused-standby.md): a fatal exception 0E at shut down after a standby Windows Me refused, seen with no driver of this project loaded (the binding's part not read).

Until the split test is read, none of these is shown to be the same fault.
