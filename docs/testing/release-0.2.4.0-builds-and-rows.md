# Release 0.2.4.0: builds, host suites and guest rows

Function drivers rdc-usb-function-drivers 0.2.4.0 at `83db611a54bd160e4b14c36ecee82da6d407c5e7`, core rdc-usb-core 0.2.7.0 at `ab0877b0b7f7fbc1d6bc427bc82669e53bcb8aa2`, msi4nt 1.1.2 at `f7643a89c69e0505fec7b9307c9ae0fc3065a545`. QEMU guests, one run for each reading unless said otherwise.

## The builds

| Build | Differs from the release in | Full package build, import check, host suites |
|---|---|---|
| first package | the msi4nt header 1.1.1; no check of a controller address above what Windows can reach; no driver boxes on Windows 95 and NT 3.1 to 4.0 | pass |
| candidate | the text of Setup's storage box and its help on Windows 95 and NT 3.1 to 4.0; x64 files unsigned | pass |
| last build | x64 files unsigned | pass |

Candidate and last build, 174 files: 159 are equal byte for byte, among them every `.sys` file. The other 15 are Setup's programs, the USB Tree and the safe removal mark's service, which hold the changed text or are linked with it, and `RDCUQUAL.EXE` (its build time). So a reading of a driver on one of the two stands for the other. In the tables "C" is the candidate, "L" the last build and "F" the first package.

## Setup's driver boxes on Windows 95 and NT 3.1 to 4.0

"New" is: a first install with the storage box unticked (serial adapter and printer served, the stick not), an install again (the box still unticked, nothing brought back), an install with storage ticked and the other two unticked, and the uninstall. "Update" is 0.2.3.0 and then this release: every box ticked, everything served, uninstall.

| System | New | Update from 0.2.3.0 |
|---|---|---|
| Windows 95 RTM | pass (C, L) | pass (C) |
| Windows 95 OSR2 | pass (C, L) | pass (C) |
| NT 3.1 | pass (C, L) | pass (C) |
| NT 3.5 | pass (C) | pass (C) |
| NT 3.51 | pass (C) | pass (C) |
| NT 4.0 | pass (C, L) | pass (C) |

## Release gates

| Suite | Legs | Result |
|---|---|---|
| stress (C) | 98se-xhci, 98se-ehci, me-uas-surprise, xp-xhci | 4 PASS |
| upgrade over 0.2.3.0 (C) | 98se-upg, me-upg, xp-upg | 3 PASS; me-upg in the second run, see below |
| install (C) | 2000sp4, vista-x86, 10-x86 (Windows' own USB 3 driver kept) | 3 pass |
| install (C) | me | see below |
| stress (F) | 12 legs, as for 0.2.3.0 | 12 PASS; xp-ehci-inbox in the second run and 4 more, see below |
| upgrade (F) | 98se-upg, 98se-uas, me-upg, xp-upg | 4 PASS |

- **me.** The candidate's first run passed every check but one. After Disable and Enable of the USB 3 controller, Win+R did not open the Run window: the R reached the desktop alone. The rig sends both keys in the same instant. It did not come back: with the last build, 8 of 8 rounds of Disable, Enable, Win+R, a text and Shift, Ctrl and Win alone were good, and so were 107 of 107 Win+R sent that way without a Disable; 0.2.3.0 beside it, 8 of 8 and 108 of 108. A small program in the guest logged each key; no key stayed down. The cause of the one loss is not known. A second run stood still at the first start after Setup, issue [0074](../issues/0074-me-post-install-power-off-hang.md). The runs on the signed download are in [its record](release-install-0.2.4.0.md).
- **me-upg.** The first run stopped at a shutdown with Windows' "Error 0E", the known limit of the release notes; 0.2.3.0 did the same earlier in that run.
- **xp-ehci-inbox.** Windows once asked for a restart after a stick was plugged in. With 0.2.3.0 it came in 1 of 5 runs, with this release in 1 of 6. Windows' `setupapi.log` names its own `volume.inf`: the query for the removal of the volume was refused.

## Starts with a USB keyboard

| System | Read | Result |
|---|---|---|
| 98 SE | the controller, a keyboard and a mouse on it, in each start (C) | 11 of 11 |
| ME | the first start after Setup, a new disk each time (C) | 5 of 5 |
| ME | the same (F) | 26 of 30; 4 blue screens, exception 0E in Windows' own code |
| ME | the same, 0.2.3.0 | 24 of 30; 5 of these blue screens, 1 start stood still |

## USB sound

98 SE, `usb-audio` on the xHCI controller (C): installed without a question, no problem code. Windows named no sound device until it was restarted; then its start sound and a wave file came out of the device.

## USB4 host (Alpine Ridge model)

| System | Read | Result |
|---|---|---|
| XP SP3 | Setup with the Thunderbolt box ticked: connection manager started, a USB4 device plugged in is accepted, all device rows on the xHCI controller beside it (C) | pass; one keyboard check after the cold start was not made |
| XP SP3 | the box unticked: all device rows (C) | pass |
| 98 SE | the box ticked (C) | pass: connection manager started, a USB4 device plugged in is seen, keyboard, mouse and stick beside it work, also after Disable and Enable; the row ends at the pull of the stick during a copy, exception 0E at 0028:C003C316, the known limit |

## Elsewhere

- `RdcUsbInterruptMode` 4 and `RdcUsbCmRingInterrupt` 2: [msi4nt-final-header.md](msi4nt-final-header.md).
- A controller above 4 GB, on 7, 8.1 and 10 x64, XP, XP x64 and the 32-bit systems: [host-controller-start-refusals-guests.md](host-controller-start-refusals-guests.md).
- MS-DOS mode on Windows 95, 98 and ME: [ms-dos-mode-return.md](ms-dos-mode-return.md).
- The signed download: [release-install-0.2.4.0.md](release-install-0.2.4.0.md).
