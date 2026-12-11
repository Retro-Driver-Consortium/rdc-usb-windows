# Release notes for 0.1.4.0

**Draft wording.** These notes list only what 0.1.4.0 changes since 0.1.3.0; the rest of the package is described in the [0.1.3.0 notes](release-notes-0.1.3.0.md) and the [0.1.2.0 notes](release-notes-0.1.2.0.md).

## New systems

- **Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0.** The package's WDM drivers run on these systems on rdc-winwdm 1.2, which you install first (this package neither bundles nor installs it), and on each only what rdc-winwdm supports there. Setup no longer stops on these systems where rdc-winwdm is installed; where it is missing Setup stops before any change, installs nothing, and names rdc-winwdm and where it is found. With the OSR 2.1 USB supplement on Windows 95 Setup still stops before any change. The package has two new folders for them, `95` and `nt3-4`, in place of `winwdm`. See [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md).
- **Correction.** The 0.1.4.0 download did not carry the `95` and `nt3-4` folders; Windows 95 and NT 3.1 to 4.0 are supported from 0.1.5.0.
- The limits rdc-winwdm 1.2 lists for these systems are this package's too ([the list](install-winwdm.md#limits-inherited-from-rdc-winwdm-12)). Do not install this package beside WINUSB (USBNT, USBWIN) on them: both drive the USB controllers directly; uninstall it first. Setup no longer checks for WINUSB there.

## Changes

### USB Tree

- **Safely Remove of a USB disk on NT 3.1 to 4.0.** The USB Tree offers Safely Remove for a stick's disk under rdc-winwdm. The removal flushes, locks and dismounts the disk's volumes, and is refused while a file on it is open; access denied is shown as such (design record 0246).

### Storage and networking

- **Networking on Windows 95 and NT 3.1 to 4.0.** The package includes the Thunderbolt and USB4 networking driver. USB Ethernet adapters require a separate driver.
- **USB disks on NT 3.5 and 3.51.** A fresh install avoids the startup failure caused by the older USB disk driver. If that driver has already run, see the recovery instructions in the [install guide](install-winwdm.md).
- **UAS on Windows 98 SE and ME.** `RdcUsbUasMaxRequestKB` sets the disk request ceiling to 64, 128, 256, 512 or 1024 KiB. The default is 64 KiB. The driver copies each deferred piece once and skips routine I/O Supervisor callback and submit messages.
- **Write-protected drives.** The mass-storage driver treats a write-protection response to a cache flush as success only if no write to the drive has succeeded since the previous flush.

### USB controllers

- **Performance counters.** Set `RdcUsbUasPerf` before starting the controller to include xHCI counters in the USB Tree report. On Windows 98 SE and ME, the same setting enables registry snapshots for the RDC UAS and mass-storage drivers. The counters are off by default.
- **Interrupt diagnostics.** The xHCI log now records the result of each startup when the experimental interrupt mode 4 is selected.
- **USB printers.** The printer driver rejects read responses that report more bytes than requested.

### Versions

- The function drivers are those of rdc-usb-function-drivers 0.1.4.0 (pin 40dff0cd). rdc-usb-core is at its `main` (pin d3d0edf6); it changes none of the files this package builds.

## Known issues

- **Windows 98 SE and ME, UAS throughput.** UAS throughput remains a known limit in 0.1.4.0. Earlier Windows 98 SE runs reached about 80 to 90 MB/s. xHCI98 reached about 200 MB/s on the same laptop and drive. See [issue 0079](../issues/0079-w98me-uas-throughput.md).
- **Windows 98 and Me, uninstall can leave the RDC USB printer monitor.** On Windows 98 first edition and SE, uninstall leaves the "USB Printer Port (RDC)" registration and `rdcuprmn.dll` in the SYSTEM folder if the RDC monitor was installed. On Me, Setup uses Windows' USB printing driver and leaves any pre-existing RDC monitor in place. Windows 95 Setup removes both RDC items when it verifies ownership. For manual cleanup, follow the checks in [issue 0087](../issues/0087-w98me-uninstall-leaves-printer-monitor.md), then delete the RDC key, restart Windows, and delete the DLL from SYSTEM. A fix is planned for the next release.
- **Windows 95 after restart.** On OSR2, choose Next and Finish if the Update Device Driver Wizard opens for a USB stick or keyboard. On Windows 95 retail, the New Hardware Found box can leave the USB 3 root hub without a driver. See [issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md).
- Windows 2000 SP4 standby with the RDC USB drivers remains unverified. See the [standby test record](../testing/power-standby-2000.md).

- The [known issues of 0.1.3.0](release-notes-0.1.3.0.md#known-issues) stand, except its Windows 95 item, which belongs to the systems above.
- The limits inherited from rdc-winwdm 1.2 (the link above).
