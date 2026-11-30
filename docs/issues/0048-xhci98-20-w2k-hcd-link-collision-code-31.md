# 0048 - Carried from xHCI98: on Windows 2000 a collision on a controller's HCD link name keeps the driver image loaded, and the next start fails with Code 31

**State:** fixed in xHCI98 (its 3.3.0.0); applies here: the name handling is rdc-usb-windows'. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/20-w2k-hcd-link-collision-code-31.md` (xHCI98's issue 20).

## What xHCI98 recorded

On Windows 2000 (the emulator only), a create of a controller's already-taken `\DosDevices\HCD<n>` name fails and adds a pointer reference to the link holding the name that nothing releases, so the controller's FDO and the driver image stay after a remove, and the next start, disable, update or uninstall fails with Code 31 until Windows restarts - when Windows' own EHCI starts after it, with a second controller, or with a program. Fixed by a driver-wide record of the numbers this driver holds, and on NT a `\DosDevices\XHCI98HC<k>` door name, with an `HCD<m>` alias on 2000, XP and XP x64 (Vista and later get the door alone) whose target is the door's link, not the FDO, so a colliding create does not pin the FDO or driver image.

## Whether it applies here

- Yes: rdc-usb-windows' `src/wdm/rdcu_hcd_door.c` holds the driver-wide name record (`XhciDnameClaim`), makes the `RDCUXHC<k>` door and the `HCD<m>` alias, and releases a number only after a successful or already-gone delete, and `src/wdm/ehci/rdcu_ehci_door.c` (`RdcuEhciDoorCtrlStart`) carries the corresponding `RDCUEHC` door/alias handling; `src/tree/rdcutree.c` and `src/tree/rdcu_tr_snap.c` discover the `RDCUXHC` names on NT.
- Held here by rdc-usb-windows' `tests/host/test_dname.c` (`test_claim`, `test_held`, `test_full_and_wrap`, `test_form_alias`, `test_claim_down`, `test_status`); the Windows object-reference leak is not read in a guest.

## Controller types

OS behaviour (the `\DosDevices\HCD<n>` name), so it is controller-independent: on Windows 2000 this project claims that name for xHCI and EHCI and Windows' own EHCI, OHCI and UHCI drivers claim it too; the UHCI and OHCI cores are bound only on NT 3.1 to 4.0 and Windows 95 (`docs/design/0052-uhci-ohci-wdm-older-systems.md`), so they are only potential scope for a replacement stack.

## Held here

The host tests named above; no guest reading.
