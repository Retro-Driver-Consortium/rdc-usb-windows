# 0043 - Carried from xHCI98: Windows XP x64 Setup booted from a USB stick stops with 0x7B on a still-running firmware port reset

**State:** fixed in xHCI98 (its 2.3.1.0); applies here: the reset wait is rdc-usb-core's, the text-mode default rdc-usb-windows'. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/15-xp64-setup-usb-stick-running-port-reset.md` (xHCI98's issue 15).

## What xHCI98 recorded

Windows XP x64 text-mode Setup run from a USB stick on an Intel xHCI (a ThinkPad X230 reported, the owner's Dell Latitude E7250 reproduced; real machines) stopped with STOP 0x7B (INACCESSIBLE_BOOT_DEVICE) at the start of text mode. At the driver's first look the port's PORTSC had PR set - a port reset in progress that the driver had not started, almost certainly the firmware's own at the handoff - and the driver read "resetting" as "a reset already running", gave the port up inside one debounce, and the boot device was never looked for again. A second defect hid behind it: text-mode Setup binds only Bulk-Only ids to `usbstor`, while the transport choice defaulted to UAS, which text mode has no driver for. Fixed by waiting a running reset out within the warm-reset budget (`hcdAwaitRunningReset`) and acknowledging its PRC/WRC, and by defaulting an unread `XhciForceBulkOnly` to 1 (Bulk-Only) in text mode.

## Whether it applies here

- Yes: rdc-usb-core's `src/xhci/xhci_enumctl.c` (`hcdAwaitRunningReset`, `hcdResetPort`) waits a running reset out and acknowledges its change bits before the driver's own reset; rdc-usb-windows' `src/wdm/rdcu_hcd_ctl.c` (`HcdCtlForceBulkOnly`) returns 1 on an unread value, the INFs write 0 for an installed system, and `src/wdm/rdcu_hcd_pdo.c` (`hcdXportFlags`) applies the decision.
- Held here by rdc-usb-core's `tests/host/test_x98_enumport.c` (`case_running_reset`, `case_running_reset_stale_prc`, `case_running_reset_never`); the UAS text-mode half has no host test. Not reproduced in a guest: QEMU ends a port reset at once.

## Controller types

xHCI alone for the running reset (PORTSC's PR is xHCI). The UAS/Bulk-Only text-mode binding is Setup behaviour that would hit any controller type, but the recorded stop is the xHCI reset.

## Held here

The host tests named above; no guest reading.
