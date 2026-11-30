# 0045 - Carried from xHCI98: on Windows 98 SE and ME a PCI bridge chain a Thunderbolt tunnel brings up after the start shows Code 29

**State:** fixed in xHCI98 (its 3.0.0.0, in xhcicm.sys); applies here: the bridge numbering is rdc-usb-core's and rdc-usb-windows'. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/17-9x-tunnel-bridge-chain-code-29.md` (xHCI98's issue 17).

## What xHCI98 recorded

On Windows 98 SE and ME, a PCI-to-PCI bridge chain a Thunderbolt tunnel brings up after the start (the ThinkPad P14s Gen 1, a real machine; and the emulator) stood at Code 29: PCI.VXD never configures a hot-added bridge chain, which comes out of reset with secondary and subordinate bus 0 and its windows closed, so nothing behind it can be reached. Fixed by the connection manager numbering the chain as the BIOS would have at POST - bus numbers, memory windows, and interrupt lines where provably routed - behind `XhciCmBridgeNumbering` (on by default, Windows 98 SE and ME only).

## Whether it applies here

- Yes: the numbering is rdc-usb-core's `src/usb4/tbt_brnum.c` (`brBus`, `brWindows`, `brNeed`, `brPlace`, `brLines`, `brIrq`, `brUndo`, `brWinUndo`, `brLinesUndo`, `brJournal`, `brBars`, `brCmdPut`) and its caller rdc-usb-windows' `src/wdm/cm/rdcu_cm_cfgwk.c` (`cmWkNumber`).
- Held here by rdc-usb-core's `tests/xhci98/test_tbt_brnum.c` (`test_p14s_orico`, `test_ranges`, `test_windows`, `test_windows_more`, `test_irq`, `test_reopen`). Not reproduced in a guest.

## Controller types

Not a USB host controller matter: it is PCI bridge configuration behind a Thunderbolt or USB4 tunnel, which by cause hits any PCI function Windows 98 must configure, whatever USB controller the system also has. Windows 2000 to 7 are not affected (`pci.sys` numbers such a chain itself).

## Held here

The host tests named above; no guest reading.
