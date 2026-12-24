# Release notes for 0.2.2.0

These notes cover what changed since 0.2.1.0. The [0.2.1.0 release notes](release-notes-0.2.1.0.md) cover the previous release.

## Scope

The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm 1.5 or later first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

## Changes

- **Windows NT 3.1 to 4.0, USB sound and MIDI.** With the USB audio and MIDI row selected (it starts unchecked), Setup now connects hosted USB audio and MIDI to Windows programs by itself; restart Windows afterwards. This needs rdc-winwdm 1.7 or later on Windows NT 4.0, and rdc-winwdm 1.8 or later on Windows NT 3.1 to 3.51. With an earlier rdc-winwdm, or where Setup says that sound is not connected, run `HOSTCTL wave install` and `HOSTCTL midi install` as before; on NT 3.1, `HOSTCTL wave install` replaces the primary wave driver and `HOSTCTL wave remove` puts it back. On NT 3.1, Setup leaves the driver of another sound card in place and says so. Uninstall takes back what Setup connected; it leaves it where another hosted sound driver uses it, or where Setup cannot tell or cannot remove it.
- **Windows NT 3.1 to 3.51 with rdc-winwdm 1.7 or earlier.** Where rdc-winwdm's host service is not registered, Setup now says so and names the command, `HOSTCTL host register`.
- **Drivers from earlier downloads.** When it updates or uninstalls, Setup now knows the unchanged class driver INF files of every release from 0.1.8.0 on as its own.
- **Windows 95, USB keyboards, mice and other HID devices.** Setup now puts hidclass.sys in rdc-winwdm's folder instead of SYSTEM32\DRIVERS. An update removes the old copy where it is unchanged.
- **Windows 95 and NT 3.1 to 4.0, USB touch pads and touch screens.** The HID driver now records which device is a touch pad or a touch screen, so that the Setup of RDC WinHID can find it.
- **Core.** The drivers build against rdc-usb-core 0.2.3.0.
- **Function drivers.** The download carries rdc-usb-function-drivers 0.2.2.0.

## Known limits

- Windows 95: after a tap on a USB touch pad, mostly a right tap (two fingers), the button can stay pressed until the next click or movement; a right-click menu then opens only at that moment.
- Windows 98 SE, USB 3 controller: once in testing, the system stopped just after the first USB stick was plugged in, and the screen and the clock stood still. The cause is not known. Switch the computer off and on again.
- Windows 98 SE: at shutdown, Windows can stay on its shutting-down screen. Earlier releases do this too. Switch the computer off.
- **Windows 95 OSR2 with a USB serial adapter plugged in.** A start can stop at the desktop background with a busy pointer. It was read in an emulator with rdc-winwdm 1.6. Switch the computer off and on again; if it stops again, start Windows without the adapter and plug it in afterwards. [Issue 0115](../issues/0115-w95-osr2-start-stops-serial-adapter-plugged.md)
- **Windows Me, pulling a USB stick during a large copy.** The system can hang after the "Unsafe Removal" message, or end in a blue screen (a hang is also seen with Microsoft's USBSTOR). Use Safely Remove Hardware. [Issue 0076](../issues/0076-me-unsafe-removal-hang-pull-during-copy.md)
- **Windows 98 SE and Me, a copy an earlier Setup left unfinished.** If the power went off while Setup 0.2.0.0 or earlier was copying files, a later Setup can stop with "... is in the install folder, and Setup did not put it there: cannot continue." Move the file it names out of the install folder (`C:\RDCUSB` unless you chose another) and run Setup again; it can name another file each time. Or choose another folder in Setup.
- **USB4 networking.** USB4 and Thunderbolt networking does not work on Windows 95 yet. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again.
- **Windows Me, blue screen at a start with USB4 networking installed.** Some starts of Windows Me can stop before the desktop at a blue screen that says "An error has occurred" and "Error: 0E". Switch the computer off and on again. Windows Me then usually starts in Safe mode. Restart from there. If the blue screen comes again, repeat these steps. [Issue 0112](../issues/0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md)
- **USB4 networking, connected but no traffic.** On Windows 98 to Me, NT 3.1 to 4.0, 2000, XP and Server 2003, two computers joined by a Thunderbolt 3 cable can in rare cases choose the same network address; both then show a connection but exchange nothing. Try restarting one of the two. This mostly concerns two copies of one virtual machine started at the same moment.
- **Windows 95, 98 SE and Me, sleep before the take-over.** If the computer goes to sleep before the USB 2 controller's take-over has run, the take-over is cancelled. After wake, disable and enable the controller in Device Manager, or restart Windows.
- After the USB4 network adapter is disabled and enabled again on Windows 98 first edition, no traffic passes, and network programs on the other computer can stop responding. This is not fixed yet. ([issue 0114](../issues/0114-98fe-usb4-net-no-traffic-after-disable-enable.md))
- **Windows NT 3.51, USB disk at startup.** A USB disk attached while Windows starts gets a drive letter, but it can be missing from the list of drives, for example in File Manager. Open it by its letter, for example `dir F:` at a command prompt.
- **Windows 98 SE, unplugging a USB disk during a write.** With RDC USB storage (`rdcumsc.sys`), unplugging a USB disk while Windows is still writing to it, as during a large copy, can end in a fatal exception 0E in the I/O Supervisor and lose data on the disk. Let copies finish, then select the disk in the USB Tree window and choose Action > Safely Remove, or run `RDCUTR32 /eject "id=<instance id>"` with the id from `RDCUTR32 /devices`, and unplug once its drive letter is gone. A fix is planned for a later function-driver release. It is a known issue of rdc-usb-function-drivers.
- **Windows 95 after restart.** On OSR2, choose Next and Finish if the Update Device Driver Wizard opens for a USB stick or keyboard. On the first release, answer the New Hardware Found box for the root hub, or no USB device behind the controller works: [the steps](install-winwdm.md#first-release-the-new-hardware-found-boxes). [Issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md), [class-route record](../testing/w95-class-route-readings.md)
- **Windows 95 OSR2, UAS drive attached from power-on.** Windows may hang at shutdown. The cause is open. It is described in the function drivers' test record of the UAS path, in rdc-usb-function-drivers.
- **Windows 95 OSR2, disks on xHCI.** A disk behind a SuperSpeed hub may fail to appear as a drive. The same symptom can occur at a root port. [Hub and storage record](../testing/w95-osr2-hubs-and-network.md)
- **Windows 2000, CDC ACM board with an interface association.** On Windows 2000, a single-configuration CDC ACM board with an interface association (device class EF) is named composite by `rdcuehci.sys`, while Windows' own hub keeps it whole. This is a recorded difference, not changed in this release ([record 0251](../design/0251-whole-device-compatible-ids.md)).
- **Windows Me, standby does not wake (field report).** A user reports a laptop with rdc-winwdm and these drivers that goes into standby and does not wake. The cause is not known. [Issue 0094](../issues/0094-me-standby-does-not-wake-field-report.md)
- **Windows 2000 SP4 standby.** S3 suspend and resume with the RDC USB drivers remains unverified. [Standby test record](../testing/power-standby-2000.md)
- The [limits that rdc-winwdm lists](install-winwdm.md#limits-inherited-from-rdc-winwdm) for Windows 95 and NT 3.1 to 4.0 are this package's too.
