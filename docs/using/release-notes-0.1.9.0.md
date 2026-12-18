# Release notes for 0.1.9.0

These notes cover what changed since 0.1.8.0. The [0.1.8.0 release notes](release-notes-0.1.8.0.md) cover the previous release.

## Scope

The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm 1.5 or later first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

## Changes

- **Text-mode Setup (F6).** On Windows 2000, XP and Server 2003, `nt-x86\` and `nt-x64\` hold `txtsetup.oem`, and two ready floppy images, `rdc-usb-f6-2kxp-x86-0.1.9.0.img` and `rdc-usb-f6-2kxp-x64-0.1.9.0.img`, are published beside the download with their `.sha256` files. On the 32-bit image, add four files of your Windows CD; `INTEGRATE.TXT`, "TEXT-MODE SETUP (F6)", has the steps. Installing Windows onto a USB disk is not in this release.
- **USB4 networking on Windows 95.** USB4 and Thunderbolt networking does not work on Windows 95 yet; it is not supported in this release. On Windows 95, `RDCUPFW.VXD` leaves the Thunderbolt or USB4 controller's IRQ as the BIOS gave it, and it publishes the network adapter's mailbox address at startup ([design record 0275](../design/0275-rdcupfw-windows-95-line-pass-and-mailbox.md), [issue 0106](../issues/0106-w95-usb4-nhi-line-and-mailbox.md)). The adapter's INF (`95\cm\tbnet\rdcun95.inf`) no longer copies its driver file, because Setup already places `rdcun95.sys` where Windows loads it, so Windows 95 OSR2 no longer asks for the "RDC USB Driver Disk" during the adapter's install (design record 0276).
- **AMD chipsets and processors.** Where the USB 3 controller reports more than four port groups, such as AMD X570, the driver no longer refuses the controller at its start with Code 10 ([issue 0105](../issues/0105-amd-matisse-xhci-five-protocol-groups-code-10.md)).
- **USB4 networking on Windows 98 first edition.** USB4 and Thunderbolt networking is offered on Windows 98 first edition through its own NDIS. [Setup steps](install.md#thunderbolt-and-usb4)
- **USB 3 controller driver, interrupt line.** In automatic mode, when Windows grants an interrupt line that cannot be connected, the driver polls the controller on every Windows, where it failed to start before except on 2000 and XP. `RdcUsbInterruptMode=1` makes the start fail instead.
- **USB 3 controller driver, Bus Master Enable.** On Windows 95, 98 SE, Me and NT 3.1 to 4.0, a controller that the firmware left without Bus Master Enable now starts. If a PCI bridge above it has Bus Master Enable off, the driver turns it on, except on NT 3.1 to 4.0 with more than one processor.
- **Registers above 4 GB.** On Windows 95, 98 SE and Me, a controller whose registers lie above 4 GB is refused before the driver touches it, and, for a USB 3 controller, USB Tree says to turn off Above 4G Decoding in the firmware setup.
- **USB 2.0 and 1.1 controller driver (`rdcuehci.sys`).** A controller whose initialisation fails is now shown with a problem code in Device Manager. It was shown as working before.
- **USB 1.1 controllers.** On Windows 95 and NT 3.1 to 4.0, USB 1.1 controllers use their interrupt line by default where Windows grants one, as USB 2.0 controllers already did.
- USB 1.1 controllers (OHCI): a transfer slot of an audio or video stream could be reused too early. This is fixed.
- **USB Tree.** When the initialisation of a USB 3 controller fails, the start-failure record also holds the controller registers read at that point.
- **Setup, Windows 98 SE and Me.** An update also replaces the previous release's INF of serial, MIDI and gamepad devices ([issue 0100](../issues/0100-w98me-upgrade-keeps-previous-owned-inf.md)).
- **Setup, Windows 2000 and XP.** An update moves a device that was bound by hand to the previous release's package onto the new one. On Windows XP, Setup could end with exit 4 before ([issue 0102](../issues/0102-xp-upgrade-midi-bound-by-hand-exit-4.md)).
- **Setup, Windows 2000.** Uninstalling could leave the `LEGACY_RDCUFIN` registry key. This is fixed ([issue 0101](../issues/0101-legacy-rdcufin-residue-after-uninstall.md)).
- **Setup, Components page.** The page says more clearly what the USB 3 box does when another USB 3 driver is installed.
- **SETTINGS.TXT.** At the top of the download, it lists every registry setting the drivers read. `otherpkgs.txt` is no longer in the download.
- **Core.** The drivers build against rdc-usb-core 0.1.7.0.
- **Windows 98 SE and Me, USB storage.** A disk under load could stop after a cache flush with "Error Reading Disk". The cause is fixed in rdc-usb-function-drivers 0.1.9.0 ([issue 0103](../issues/0103-w98se-bulk-only-load-error-reading-disk-at-flush.md)). A file-system read that Windows 98 runs inside one of the driver's own transfers could still wait about 20 seconds.
- **Windows NT 3.1, replugged disk.** `rdcumsc.sys` reads the disk geometry before the partition layout on NT 3.1, so a replugged disk gets its drive letter back (function drivers 0.1.9.0).

## Known limits

- **USB4 networking.** USB4 and Thunderbolt networking does not work on Windows 95 yet. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again.
- **Windows Me, blue screen at a start with USB4 networking installed.** Some starts of Windows Me can stop before the desktop at a blue screen that says "An error has occurred" and "Error: 0E". Switch the computer off and on again. Windows Me then usually starts in Safe mode. Restart from there. If the blue screen comes again, repeat these steps. [Issue 0112](../issues/0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md)
- **USB4 networking, connected but no traffic.** On Windows 98 to Me, NT 3.1 to 4.0, 2000, XP and Server 2003, two computers joined by a Thunderbolt 3 cable can in rare cases choose the same network address; both then show a connection but exchange nothing. Try restarting one of the two. This mostly concerns two copies of one virtual machine started at the same moment.
- **Windows 95, 98 SE and Me, sleep before the take-over.** If the computer goes to sleep before the USB 2 controller's take-over has run, the take-over is cancelled. After wake, disable and enable the controller in Device Manager, or restart Windows.
- After the USB4 network adapter is disabled and enabled again on Windows 98 first edition, no traffic passes, and network programs on the other computer can stop responding. This is not fixed yet. ([issue 0114](../issues/0114-98fe-usb4-net-no-traffic-after-disable-enable.md))
- **Windows NT 3.1 to 3.51, USB disk at startup.** On Windows NT 3.1 to 3.51, a USB disk that is attached while Windows starts gets no drive letter when rdc-winwdm's host starts with Windows: plug the disk in after Windows has started.
- **Windows 98 SE, unplugging a USB disk during a write.** With RDC USB storage (`rdcumsc.sys`), unplugging a USB disk while Windows is still writing to it, as during a large copy, can end in a fatal exception 0E in the I/O Supervisor and lose data on the disk. Let copies finish, then select the disk in the USB Tree window and choose Action > Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id from `RDCUTR32 /devices`, and unplug once its drive letter is gone. A fix is planned for a later function-driver release. It is a known issue of rdc-usb-function-drivers.
- **Windows 95 after restart.** On OSR2, choose Next and Finish if the Update Device Driver Wizard opens for a USB stick or keyboard. On Windows 95 retail, the New Hardware Found box can leave the USB 3 root hub without a driver. [Issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md), [class-route record](../testing/w95-class-route-readings.md)
- **Windows 95 OSR2, UAS drive attached from power-on.** Windows may hang at shutdown. The cause is open. It is described in the function drivers' test record of the UAS path, in rdc-usb-function-drivers.
- **Windows 95 OSR2, disks on xHCI.** A disk behind a SuperSpeed hub may fail to appear as a drive. The same symptom can occur at a root port. [Hub and storage record](../testing/w95-osr2-hubs-and-network.md)
- **Windows 2000, CDC ACM board with an interface association.** On Windows 2000, a single-configuration CDC ACM board with an interface association (device class EF) is named composite by `rdcuehci.sys`, while Windows' own hub keeps it whole. This is a recorded difference, not changed in this release ([record 0251](../design/0251-whole-device-compatible-ids.md)).
- **Windows Me, standby does not wake (field report).** A user reports a laptop with rdc-winwdm and these drivers that goes into standby and does not wake. The cause is not known. [Issue 0094](../issues/0094-me-standby-does-not-wake-field-report.md)
- **Windows 2000 SP4 standby.** S3 suspend and resume with the RDC USB drivers remains unverified. [Standby test record](../testing/power-standby-2000.md)
- The [limits that rdc-winwdm lists](install-winwdm.md#limits-inherited-from-rdc-winwdm) for Windows 95 and NT 3.1 to 4.0 are this package's too.
