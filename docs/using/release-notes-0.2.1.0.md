# Release notes for 0.2.1.0

These notes cover what changed since 0.2.0.0. The [0.2.0.0 release notes](release-notes-0.2.0.0.md) cover the previous release.

## Scope

The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm 1.5 or later first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

## Changes

- Windows NT 3.1 to 4.0: a USB CD or DVD drive gets a drive letter when the USB driver starts after Windows, also when the PC has no other CD drive.
- **64-bit Windows, USB serial adapters.** They now also work on Windows XP x64 and 64-bit Windows Vista and 7. The files are in `USBDRV\serial\nt-x64\`. Vista and 7 need Test Mode.
- **Windows NT 3.1 to 4.0 (with rdc-winwdm), USB serial ports keep their COM numbers.** An adapter that is unplugged and plugged in again gets the same COM number, and the number stays reserved for it while it is away.
- **USB serial ports use less memory.** CDC-ACM ports, and on Windows 95, 98 and ME all ports except FTDI ones, now set aside only one USB packet for each read. `RdcUsbSerialRxSize` has no effect on them.
- **Setup and a power cut.** If the power goes off while Setup is copying files, run Setup again: it mends or replaces what was left and finishes.
- **Windows 98 and Me, a stopped first installation.** Running Setup again keeps the choices of the stopped run, so the USB storage driver is not left out.
- **Cancelled transfers.** In rare cases a USB 1.1 or 2.0 driver could hang when a transfer was cancelled, for example when a device was unplugged. This is fixed.
- **Renesas uPD720201 and uPD720202 USB 3 controllers.** Two new settings, `RdcUsbXhciPacketAlign` and `RdcUsbXhciDoorbellReadback`, are on for these controllers by default and off for all others.
- **Windows 95 first release.** Setup now says how to answer the New Hardware Found box for the root hub after the restart.
- **Text-mode Setup (F6), 64-bit floppy image.** The 64-bit floppy image is renamed from `rdc-usb-f6-2kxp-x64-<version>.img` to `rdc-usb-f6-xp-x64-<version>.img`, because Windows 2000 has no 64-bit version. The 32-bit image keeps its name, `rdc-usb-f6-2kxp-x86-<version>.img`.
- **Core.** The drivers build against rdc-usb-core 0.2.2.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.1.0.

## Known limits

- **Windows 98 SE and Me, a copy an earlier Setup left unfinished.** If the power went off while Setup 0.2.0.0 or earlier was copying files, a later Setup can stop with "... is in the install folder, and Setup did not put it there: cannot continue." Move the file it names out of the install folder (`C:\RDCUSB` unless you chose another) and run Setup again; it can name another file each time. Or choose another folder in Setup.
- **USB4 networking.** USB4 and Thunderbolt networking does not work on Windows 95 yet. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again.
- **Windows Me, blue screen at a start with USB4 networking installed.** Some starts of Windows Me can stop before the desktop at a blue screen that says "An error has occurred" and "Error: 0E". Switch the computer off and on again. Windows Me then usually starts in Safe mode. Restart from there. If the blue screen comes again, repeat these steps. [Issue 0112](../issues/0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md)
- **USB4 networking, connected but no traffic.** On Windows 98 to Me, NT 3.1 to 4.0, 2000, XP and Server 2003, two computers joined by a Thunderbolt 3 cable can in rare cases choose the same network address; both then show a connection but exchange nothing. Try restarting one of the two. This mostly concerns two copies of one virtual machine started at the same moment.
- **Windows 95, 98 SE and Me, sleep before the take-over.** If the computer goes to sleep before the USB 2 controller's take-over has run, the take-over is cancelled. After wake, disable and enable the controller in Device Manager, or restart Windows.
- After the USB4 network adapter is disabled and enabled again on Windows 98 first edition, no traffic passes, and network programs on the other computer can stop responding. This is not fixed yet. ([issue 0114](../issues/0114-98fe-usb4-net-no-traffic-after-disable-enable.md))
- **Windows NT 3.1 to 3.51, USB disk at startup.** On Windows NT 3.1 to 3.51, a USB disk that is attached while Windows starts gets no drive letter when rdc-winwdm's host starts with Windows: plug the disk in after Windows has started.
- **Windows 98 SE, unplugging a USB disk during a write.** With RDC USB storage (`rdcumsc.sys`), unplugging a USB disk while Windows is still writing to it, as during a large copy, can end in a fatal exception 0E in the I/O Supervisor and lose data on the disk. Let copies finish, then select the disk in the USB Tree window and choose Action > Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id from `RDCUTR32 /devices`, and unplug once its drive letter is gone. A fix is planned for a later function-driver release. It is a known issue of rdc-usb-function-drivers.
- **Windows 95 after restart.** On OSR2, choose Next and Finish if the Update Device Driver Wizard opens for a USB stick or keyboard. On the first release, answer the New Hardware Found box for the root hub, or no USB device behind the controller works: [the steps](install-winwdm.md#first-release-the-new-hardware-found-boxes). [Issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md), [class-route record](../testing/w95-class-route-readings.md)
- **Windows 95 OSR2, UAS drive attached from power-on.** Windows may hang at shutdown. The cause is open. It is described in the function drivers' test record of the UAS path, in rdc-usb-function-drivers.
- **Windows 95 OSR2, disks on xHCI.** A disk behind a SuperSpeed hub may fail to appear as a drive. The same symptom can occur at a root port. [Hub and storage record](../testing/w95-osr2-hubs-and-network.md)
- **Windows 2000, CDC ACM board with an interface association.** On Windows 2000, a single-configuration CDC ACM board with an interface association (device class EF) is named composite by `rdcuehci.sys`, while Windows' own hub keeps it whole. This is a recorded difference, not changed in this release ([record 0251](../design/0251-whole-device-compatible-ids.md)).
- **Windows Me, standby does not wake (field report).** A user reports a laptop with rdc-winwdm and these drivers that goes into standby and does not wake. The cause is not known. [Issue 0094](../issues/0094-me-standby-does-not-wake-field-report.md)
- **Windows 2000 SP4 standby.** S3 suspend and resume with the RDC USB drivers remains unverified. [Standby test record](../testing/power-standby-2000.md)
- The [limits that rdc-winwdm lists](install-winwdm.md#limits-inherited-from-rdc-winwdm) for Windows 95 and NT 3.1 to 4.0 are this package's too.
