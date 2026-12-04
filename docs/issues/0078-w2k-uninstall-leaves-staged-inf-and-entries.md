# 0078 - Windows 2000, uninstall leaves a staged driver file and two device entries

**State:** Fixed in 0.1.3.0 (maintainers); guest-proven on Windows 2000, XP and 98 SE. Known issue of 0.1.2.0; the leftovers were harmless.

## What was seen

Post-release upgrade readings of the 0.1.2.0 download on Windows 2000 SP4 (upgrade from xHCI98 3.6.0.0, with the xHCI98 drivers present and with a late UAS disk, emulator): both rows passed setup, rebinding, UAS and the tree-eject check, and failed the uninstall check. After the uninstall, its restarts and a retry, these remained:

- `C:\WINNT\INF\oem5.inf` (the staged copy of `rdcuvdu`'s INF), and
- the registry entries `Enum\RDCUUAS` and `Enum\Root\LEGACY_RDCUHLPR`.

The late row also showed `LEGACY_RDCUFIN` in intermediate readings but not in the last. Windows 2000 does not offer `SetupUninstallOEMInfA`, which is consistent with the staged file remaining (not proven). The entries load nothing; Device Manager (with hidden devices shown) can list them as unused.

## xHCI98

xHCI98 removes such a staged INF on Windows 2000 by hand in its installer (`s98_un_inf_nt`); 0.1.3.0 does the same.

## Fix

Fixed in 0.1.3.0 (maintainers), in two merges into the 0.1.3.0 branch:

- `02f076cba`: on Windows 2000, uninstall removes the staged `oemNN.inf` by hand, since `SetupUninstallOEMInfA` is missing there. Guest-proven: the `oem5.inf` residue is gone on Windows 2000 (drivers present), Windows 98 SE (late UAS disk) and Windows XP (drivers present).
- `578f9085d`: uninstall on Windows 2000 and later removes the not-present `RDCUUAS` disk child. Guest-proven on Windows 2000, XP and 98 SE: no `RDCUUAS` unit remains.

Left as Windows' own (maintainers, on a second opinion): the empty parent keys `Enum\RDCUUAS`, `LEGACY_RDCUHLPR` and `RDCUFIN`. A single-run uninstall on 2000 and XP, so the uninstall need not be repeated, is parked with a design; it is not in 0.1.3.0 yet.
