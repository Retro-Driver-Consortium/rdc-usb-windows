# Windows 98 SE and ME from Windows 9x QuickInstall

Windows 9x QuickInstall puts Windows 98 SE or ME on a disk with updates and, if you leave its driver library on, a set of third-party drivers. This page says what this package does there. Read with QuickInstall 1.1.0 and this package from version 0.2.4.0.

## What to do

Run `SETUP.EXE` and keep the choices it offers. Restart when it asks.

## What Setup does

| USB controller | Driver library on | Driver library off |
|---|---|---|
| USB 3 (xHCI) | This package's driver | This package's driver |
| USB 2.0 (EHCI) | QuickInstall's driver stays. Setup does not offer the EHCI box | This package's driver |
| USB 1.1 (UHCI, OHCI) | Windows' driver stays | Windows' driver stays |

USB storage on Windows 98 SE:

- With the library off, or where this Windows never had a USB 2.0 controller, Setup installs this package's USB storage driver.
- Once the library's USB drivers are in use, as with a USB 2.0 controller, Setup leaves the USB Mass Storage box clear and says "NUSB storage found. Setup keeps it." or, before the first USB disk was plugged in, "Unknown USB storage files found: the RDC one is not installed." That is right: the USB storage driver from the library then serves the USB 3 controller too.

On Windows ME, Windows' own USB storage driver serves every controller.

## New devices without the wizard

QuickInstall sets Windows up so that a new flash drive, CD drive, mouse or keyboard installs without the Add New Hardware wizard. A first install of this package does the same on its USB 3 controller: Setup turns `RdcUsbSilentInstall` on, and the Summary page says so. An update does not turn it on. Set it to 1 in the USB Tree (**View > Settings > USB**) and restart.

Behind this package's USB 2.0 driver the wizard still comes for each new device. Click Next, Next, Finish. A UAS disk brings it once behind every controller.

## Good to know

- The USB Tree lists controllers on this package's drivers and on Windows' own. A USB 2.0 controller on QuickInstall's driver is not in the list, and the tray icon does not offer its devices for removal.
- With several USB disks plugged in, Windows from QuickInstall can stay at its logo for some minutes. It does so without this package too. Plug them in after the start.
- The uninstall gives devices back to the driver that was there. QuickInstall's own driver files are not changed.
