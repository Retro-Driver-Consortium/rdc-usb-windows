# 0041 - Carried from xHCI98: on the VIA VL805 no Low- or Full-Speed device ever appears

**State:** fixed in xHCI98 (its 2.3.0.0); applies here: the fix is rdc-usb-core's controller logic. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/13-via-vl805-usb2-integrated-hub-speed-ids.md` (xHCI98's issue 13).

## What xHCI98 recorded

On a VIA Labs VL805 (`1106:3483`) PCIe add-in card under Windows 98 SE (a real machine), a Low- or Full-Speed device on any connector never appeared - no device, no error - while High-Speed and SuperSpeed devices worked. The controller's USB 2.0 speed table names only its integrated hub's High-Speed link (the single PSI DWORD `01E00023`, with HSO and IHI set, as xHCI 1.2c allows for a High-speed-only root with an integrated hub), and the driver inverted that table for the speed of every device behind the hub, refusing Full- and Low-Speed children whose IDs the table does not list. Fixed by a gated default-ID fallback for a Full- or Low-Speed device behind a hub when the table is silent on both the class and the ID (`XhciUsb2HubSpeedFallback`, on by default).

## Whether it applies here

- Yes: rdc-usb-core's `src/xhci/xhci_caps.c` (`XhciPortPsivForHubChild`) decides the fallback with the collision check and leaves the root port's own decode unchanged, and `src/xhci/xhci_hubctl.c` (`HcdHubPlace`, `HcdDeviceSpeedClass`, `hcdHubSpeedNote`) places the child, carries the provenance and notes refusals and fallbacks; `src/xhci/xhci_adapt_off.c` notes `pci.vl805.fw`.
- Held here by rdc-usb-core's `tests/xhci98/test_caps.c` (`test_replay_vl805`, `test_hub_child_fallback`) and `tests/host/test_x98_speedhub.c` (a `HcdHubPlace` replay of Full- and Low-Speed children behind the VL805's High-Speed hub, with the fallback enabled and disabled). On Windows XP SP3 the QEMU VL805 model served a Full-Speed keyboard and a Low-Speed mouse below its High-Speed hub. The original failure on a physical VL805 remains unread here.

## Controller types

xHCI alone: the USB 2.0 PSI speed table and the integrated-hub flag are xHCI, and rdc-usb-core's EHCI, UHCI and OHCI fake controllers have no such table.

## Held here

The host tests named above and the single XP SP3 emulator reading `x13vl805` in the [post-split xHCI record](../testing/post-split-xhci.md#xhci98-issue-cases-and-controller-coexistence). The PASS comes from rejudging the saved run after the hub matcher was corrected.
