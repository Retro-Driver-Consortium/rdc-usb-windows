# Release notes for 0.2.0.0

These notes cover what changed since 0.1.9.0. The [0.1.9.0 release notes](release-notes-0.1.9.0.md) cover the previous release.

## Scope

The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm 1.5 or later first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

## Changes

- **Windows 95, Windows 98 first edition, Windows 98 SE and Me, USB serial ports.** Each port is a port of Windows' own kind: listed under Ports (COM & LPT) in Device Manager, with a COM number that avoids the computer's own COM ports and stays with the adapter, and open to 16-bit programs. Setup installs the port driver `rdcusrpd.vxd` with `rdcuser.sys`, and uninstall removes it when its bytes match the trusted install record or release inventory. [USB serial ports](serial-ports.md), [design record 0280](../design/0280-serial-port-driver-vxd-packaging.md)
- **Windows 2000 and 32-bit Windows XP, USB serial ports.** The adapter now appears under Multi-port serial adapters, and each COM port under Ports (COM & LPT). Setup moves adapters from 0.1.9.0 over; a restart may be needed. Windows may then ask to install each COM port: answer its wizard. A new adapter needs Have Disk. A port usually keeps its COM number, but check it in Device Manager after the upgrade. For Have Disk, keep `rdcuser2.inf`, `rdcuserc.inf` and `rdcuser.sys` in one folder. [USB serial ports](serial-ports.md)
- **Windows 95 and NT 3.1 to 4.0 (with rdc-winwdm), Windows 98 first edition, Windows 98 SE and Me, more USB serial chips.** MCT U232, Belkin and Peracom, ARK3116, OTi6858, Fintek F81232, MosChip, Exar and CH340/CH341 adapters, and more FTDI, Prolific and Silicon Labs ids.
- USB 3 controllers show the RDC name in Device Manager after an in-place upgrade from xHCI98, including upgrades through 0.1.9.0.
- **USB 1.1 and 2.0 controllers, cancelled transfers.** A sound or video transfer that was cancelled, or on USB 2.0 controllers a device request that timed out, is no longer reported as completed.
- **USB 3 controller driver, isochronous transfers.** Packets above one page are carried on SuperSpeed and SuperSpeedPlus links.
- **USB 3 controller driver, start waits.** The start register polls, the firmware-settle wait and the port-power wait end after a finite count where Windows' clock stands still.
- **AMD chipsets.** A USB 3 controller no longer fails after a device error that the controller reports on a stalled endpoint.
- **`RdcUsbInterruptMode` 4.** It is a message-signalled interrupt using MSI4NT, on 2000, XP and XP x64 and on NT 3.1 to 4.0 through rdc-winwdm. The limits are as before: no fallback, and automatic never chooses it. [Settings](settings.md)
- On Windows 95, USB serial ports need rdc-winwdm 1.6 or later. With an earlier version, Setup installs the rest and leaves USB serial as it is.
- **Core.** The drivers build against rdc-usb-core 0.2.1.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.0.0.

## Known limits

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
