# 0039 - Carried from xHCI98: on Intel Sunrise Point-LP a SuperSpeed device is never enumerated

**State:** fixed in xHCI98 (its 2.2.0.0); applies here: the fix is rdc-usb-core's controller logic. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/11-sunrise-point-ssic-psi-table.md` (xHCI98's issue 11).

## What xHCI98 recorded

On the Intel Sunrise Point-LP xHCI (`8086:9D2F`, the ThinkPad E460 under Windows 98 SE and the HP EliteBook 850 G5, real machines), a SuperSpeed device was never enumerated - the link trained and PORTSC read speed ID 4, but no Enable Slot was ever issued. The driver read the controller's non-empty USB 3 speed table as replacing the default IDs, and on this controller the table lists only Intel's SSIC rates (IDs 1 to 3), not ID 4, so the reset completed with an unknown speed and enumeration failed before Enable Slot. Fixed by falling back to the default mapping for unlisted IDs 4 to 7 on a USB 3.x protocol (a listed entry still wins), in the rate lookup and in the SuperSpeed hub's inverse lookup too.

## Whether it applies here

- Yes: the decode lives in rdc-usb-core's `src/xhci/xhci_caps.c` (`xhciProtocolRateFor`, `XhciPortPsivForSpeed`, `XhciPortPsivForHubChild`) and `src/xhci/xhci_sshub.c` (`XhciSsHubPsiv`, `XhciSsHubAdoptSpeed`), which carry the fallback and the listed-entry-wins rule.
- Held here by rdc-usb-core's `tests/xhci98/test_caps.c` (`test_replay_e460`, `test_unlisted_fallback`), `tests/xhci98/test_link.c` (`test_e460_port13`) and `tests/host/test_x98_speedroot.c` (which drives the reset action through speed decoding into Enable Slot), and the guest rig leg `tests/guests/x98reg` `x11e460` (PASS in one Windows XP SP3 emulator run).

## Controller types

xHCI alone: the USB 3 PSI speed table and the PORTSC speed ID are xHCI, and rdc-usb-core's EHCI, UHCI and OHCI fake controllers have no such table. Windows 10 and 11 ran the same E460 ports at SuperSpeed; their decoding was not read.

## Held here

The host tests named above and the single emulator readings `x11e460` on XP SP3 (test-build stimulus) and `x11psi` on XP SP3 and 98 SE (QEMU speed-table model) in the [post-split xHCI record](../testing/post-split-xhci.md#xhci98-issue-cases-and-controller-coexistence).
