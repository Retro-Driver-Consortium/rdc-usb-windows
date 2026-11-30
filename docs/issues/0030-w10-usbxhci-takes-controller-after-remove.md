# 0030 - Windows 10: after a remove of the controller, Windows' own `USBXHCI` takes it back

**State:** open. Observed on Windows 10 x86 in QEMU (emulator readings, two, `docs/testing/platform-stage1.md`, the rows "10 x86, final set"); on 8 and 8.1 not read: that it happens there too is inferred from the same inbox driver and the same ranking (below). Not a defect of the driver's code as far as these readings go: it is Windows' choice of driver package, made again when the controller is installed again.

## What was observed

The exit matrix (`tests/guests/matrix`), the release flavour, installed by `RDCUINST.EXE /yes /xhci` (on 10 Windows' own `USBXHCI` is bound before the install, and the installer leaves it alone unless `/xhci` is given). In both readings the controller ran on `rdcuxhci` through the root ports, the cut copy, and the configuration manager's disable and enable. Then `E0CM.EXE` removed it through the class installer (`DIF_REMOVE`, `DI_REMOVEDEVICE_GLOBAL`, as Device Manager's remove makes it) and asked for a rescan from the root:

- First reading: the remove answered "done, restart needed" (exit 3) with the stick's drive still there. From the next start on, the controller was "USB xHCI Compliant Host Controller", service `USBXHCI`, problem 10, in every tree and listing; no `USB\RDCUXHCI_ROOT_HUB` device was present, and everything behind the hub and at the cold start failed.
- Second reading: the remove answered exit 0 (the stick's drive gone, no Kernel-PnP event in the dump after it), and the rescan, in the same start, found the controller again on `USBXHCI`, problem 10; the stick and keyboard after the rescan failed. At the next start it was still on `USBXHCI`. `RDCUINST.EXE /yes /xhci` run again answered exit 3 with no unsigned-driver question, and 60 s later the controller was on `rdcuxhci`, where it stayed through the hub, the moved stick and the cold start.

The problem 10 is `USBXHCI` on a `qemu-xhci` with no USB 3 ports, as design record 0002, section 8.4 records it; on hardware Windows' own driver would be expected to run the controller instead (not read).

## Why, as far as it is known

The remove deletes the controller's device instance with its driver key; the rescan, or the next start, finds the controller as a new device and installs a driver for it. That install ranks every matching package (`docs/design/notes-driver-ranking.md`, sections 1 and 2): Windows' inbox `usbxhci.inf` outranks this project's package, which is not signed, so `USBXHCI` is chosen. Nothing of this project runs at that point. 7 does not do this: it has no inbox xHCI driver, and after the rescan there the controller stayed on `rdcuxhci`, waiting for a restart (problem 1). Windows 8 and 8.1 carry the same inbox driver, so the same is expected there (inferred, not read).

The installer's uninstall relies on the same choice: on 10, after it and its restart, the controller is back on `USBXHCI` (design record 0002, the uninstall's readings).

## What a user does

Run the installer again with the USB drivers ticked (`/xhci` on its command line): it puts this project's driver back on the controller. A Device Manager remove followed by "Scan for hardware changes" or a restart is, on 10, a way back to Windows' own driver.

## What would close it

A decision on whether anything should keep this project's driver on a controller across a remove on 8 to 10 (for instance a ranking this package wins, which only a signature gives, or a step that installs it again), recorded with its design record; or the maintainers' word that the behaviour stands and is documented for users. Neither is proposed here.
