# 0042 - Carried from xHCI98: an asynchronous USB audio device plays only hiss on Windows 7

**State:** fixed in xHCI98 (its 2.3.0.0 re-cut); applies here: the fix is rdc-usb-core's controller logic. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/14-async-audio-explicit-startframe-no-cfc.md` (xHCI98's issue 14).

## What xHCI98 recorded

On the Dell Latitude E7250 (Intel `8086:9CB1` xHCI, a real machine) under Windows 7 x64, a Creative Sound Blaster Play! 2 (`041E:323D`, Full Speed, an asynchronous UAC 1.0 device with an explicit feedback endpoint) played only hiss. The controller reports no Contiguous Frame ID, and the driver refused every isochronous request that named a frame - which Windows 7's `usbaudio.sys` does for every request of an asynchronous stream - instead of scheduling it another way. Fixed by scheduling without CFC as xHCI 4.11.2.5 allows: a Frame ID on the first TD of a fresh data flow, Start Isoch ASAP on the rest, never a refusal where the frame cannot be named exactly.

## Whether it applies here

- Yes: the decision is rdc-usb-core's `src/xhci/xhci_xfer.c` (`XhciXferIsoFramePolicy`, `XhciXferIsoStartPlan`, `XhciXferIsoFlowNext`) and its publication `src/xhci/xhci_xferio.c` (`hcdIsoPublish`), with the context-creation and dry-ring hooks in `src/xhci/xhci_cfgctl.c` and `src/xhci/xhci_devev.c`.
- Held here by rdc-usb-core's `tests/xhci98/test_td.c` (`test_iso_start_plan`). Not reproduced in a guest: QEMU offers no asynchronous audio device, and the Play! 2 is not read here.

## Controller types

xHCI alone: Contiguous Frame ID and Frame-ID scheduling are xHCI, and the older controllers schedule isochronous frames their own way.

## Held here

The host test named above; no guest reading.
