# 0085 - Setup uninstall leaves the machine-wide UAS settings key

**State.** Fixed in this branch for 0.1.3.0.

## What was seen

After Setup uninstall on the xHCI98 upgrade legs for Windows 98 SE,
Me, 2000, XP and 7 x64, the key
`HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb` remained. The 0.1.2.0
logs reported that the empty key was removed.

## Cause

The pinned 0.1.3.0 UAS INF writes `RdcUsbUasMaxCommands`,
`RdcUsbUasFixedTag` and `RdcUsbUasMaxPieceKB` there. Setup's uninstall
did not name these values, so the key was still occupied when Setup
checked whether it was empty.

## What changed

Setup removes the three UAS values by name on uninstall and lists
each saved value it would remove in `/list` mode. It removes the key
when empty. See [design record 0240](../design/0240-setup-uninstall-uas-settings.md).
