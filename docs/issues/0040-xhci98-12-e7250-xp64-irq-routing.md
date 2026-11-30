# 0040 - Carried from xHCI98: the Dell Latitude E7250, the BIOS routing the xHCI's interrupt to a different IRQ from the one Windows connects

**State:** fixed in xHCI98 (its 2.3.0.0); applies here: the routing repair is rdc-usb-core's, its wiring rdc-usb-windows'. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/12-e7250-xp64-boot-enable-slot-refused.md` (xHCI98's issue 12).

## What xHCI98 recorded

On the Dell Latitude E7250 (Intel Wildcat Point-LP xHCI `8086:9CB1` with LPC `8086:9CC3`, a real machine) under Windows XP x64 and Windows 7 x64, USB devices crawled, hung or failed: the BIOS routed the xHCI's INTA in the PCH (`D20IR`) to a different IRQ from the one its ACPI tables gave Windows, so the controller's line interrupt never reached the ISR and everything waited on the lost-interrupt backstop. A device present at boot could also fail "no slot", because the start's No Op completion was never delivered and each Enable Slot met a busy command engine. Fixed by a gated routing quirk that repairs `D20IR` to the IRQ Windows assigned, a bounded BUSY retry for Enable Slot, polled event delivery with a run-time dead-line move, MSI on Vista and 7, and the RESET_PIPE ordering correction xHCI 4.6.8 requires (Reset Endpoint, the TT clear, the device's clear, Set TR Dequeue, then the doorbell; a device clear that fails leaves the pipe halted).

## Whether it applies here

- Yes: rdc-usb-core's `src/xhci/xhci_pirq.c` (`XhciPirqRun`) derives the target PIRQ and performs the guarded 16-bit write with read-back; rdc-usb-windows' `src/wdm/rdcu_hcd_ctl.c` runs it at start and D0 return and `hcdMsgConnect` there connects message-signalled interrupts with line fallback, the INFs request MSI. The BUSY retry is rdc-usb-core's `src/xhci/xhci_enumctl.c` (`hcdCommandBusy`), the dead-line move `src/xhci/xhci_poller.c` (`XhciPollWatchLook`), the backstop `src/xhci/xhci_ctltimers.c` (`xhciTolFire`) and `src/xhci/xhci_ctl.c` (`XhciCtlBackstopTick`), and the RESET_PIPE order `src/xhci/xhci_cfgctl.c` (`hcdCfgReset`).
- Held here by rdc-usb-core's `tests/xhci98/test_pirq.c` (`test_e7250`, `test_pic`, `test_delivery`), `tests/host/test_xhci_ep0ctl.c` (`case_busy`), `tests/xhci98/test_enum.c` (`test_busy`), `tests/host/test_xhci_poller.c` (`caseMove`), `tests/xhci98/test_poll.c` (`test_watch_look`), `tests/host/test_xhci_ctltimers.c` (`caseClock`), `tests/host/test_xhci_ctl.c` (`caseBackstop`) and `tests/host/test_x98_resetorder.c` (the RESET_PIPE order), and rdc-usb-windows' `tests/host/test_msi.c` (`test_cap`); the guest rig legs `tests/guests/x98reg` `x12busy` and `x12dead` (both PASS in one Windows XP SP3 emulator run). `tests/host/test_x98_ehci.c`, `test_x98_uhci.c` and `test_x98_ohci.c` are older-core dead-interrupt-line analogues, not reproductions of the Intel `D20IR` mismatch. The physical E7250 routing mismatch is not read here.

## Controller types

The cause is PCI interrupt routing (the PCH's `D20IR`), which by cause hits any PCI function whose line interrupt the BIOS routes wrong - xHCI and EHCI (and UHCI and OHCI on the older systems this project serves), and Windows' own line-driven drivers; Windows' own xHCI driver avoids it by using MSI. This project's repair is Intel-PCH-specific and written for the xHCI line.

## Held here

The host tests and the XP SP3 `x12busy` and `x12dead` legs named above. The [post-split xHCI record](../testing/post-split-xhci.md#xhci98-issue-cases-and-controller-coexistence) also records single XP SP3 readings with the D20IR model: a routing write with repair enabled, and zero writes with automatic polling when repair was off. The disabled-routing PASS comes from rejudging the saved run after the report matcher was corrected.
