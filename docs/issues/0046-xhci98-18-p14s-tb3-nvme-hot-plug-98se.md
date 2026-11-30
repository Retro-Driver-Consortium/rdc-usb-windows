# 0046 - Carried from xHCI98: the ThinkPad P14s Gen 1 under Windows 98 SE, a Thunderbolt NVMe enclosure hot-plugged to a drive letter

**State:** working in xHCI98 as built; applies here: it is the P14s reading of issue 17's fix. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/18-p14s-gen1-tb3-nvme-hot-plug-98se.md` (xHCI98's issue 18).

## What xHCI98 recorded

On the owner's ThinkPad P14s Gen 1 under Windows 98 SE (a real machine), an ORICO NVMe enclosure built on the ASMedia ASM2464 and plugged in after the start went from Code 29 to a drive letter in three prototypes - bus numbers, then memory windows, then the interrupt line - exactly as issue 17's mechanism predicted; the same enclosure present at power-on had always worked. The build as merged places the windows largest alignment first and re-opens a stopped chain given back by a re-plug that did not reset it.

## Whether it applies here

- Yes: the same fix and files as issue 17 (rdc-usb-core's `src/usb4/tbt_brnum.c`, rdc-usb-windows' `src/wdm/cm/rdcu_cm_cfgwk.c`), held by rdc-usb-core's `tests/xhci98/test_tbt_brnum.c` (`test_windows_order_and_stale`, `test_irq_stale`, `test_empty_bus_and_alignment`, `test_reopen`). Not reproduced in a guest.

## Controller types

As issue 17: PCI bridge configuration behind a Thunderbolt tunnel, which by cause hits any PCI function Windows 98 must configure, whatever USB controller the system also has.

## Held here

The host tests named above; no guest reading.
