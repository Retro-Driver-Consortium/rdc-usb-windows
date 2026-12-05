# Release notes for 0.1.2.0

**Draft wording.**

## This release

RDC USB for Windows supplies USB host controller drivers, Thunderbolt
and USB4 support, USB function drivers, Setup and RDC USB Tree. This is
the first public download. Use it for a fresh install or to replace
xHCI98 3.6.0.0.

The one download, `rdc-usb-windows-0.1.2.0.zip`, includes the controller
drivers and tools. Extract the ZIP into its own folder. It includes
`readme.txt`, both licences and `SHA256.TXT`. The controller
drivers are under `98-me\`, `nt-x86\` and `nt-x64\`. The connection
manager and networking drivers are under `cm\` and `cm\tbnet\` in each
family folder. The download carries no `EXTDRV\` folder. See
[design record 0137](../design/0137-single-release-download.md).

[PENDING-1] Any basic drivers and function-driver Have Disk sets included
depend on the final rdc-usb-function-drivers pin and package inventory.
[PENDING-1] Look under `USBDRV\<kind>\<family>\` for any offered Have Disk
sets.
Setup shows the base package choices for your Windows version.

Setup ignores an `EXTDRV\` folder placed in the extracted download. An
upgrade keeps external drivers installed by earlier Setup, and Uninstall
removes the items Setup recorded.

## Supported systems

Windows 98 SE and ME, Windows 2000 SP4, XP SP3, XP x64 SP2 and Server
2003 (x86 and x64), Vista SP2, 7 SP1, 8, 8.1 and 10 below build 22000
(32-bit and 64-bit). Windows Server 2016, 2019 and 2022 use the Windows
10 drivers. Windows 95, Windows 98 first edition, Windows NT 3.1 to 4.0,
Windows 3.x and USB system-disk boot are outside this release.

The USB 3 driver needs an xHCI controller with its register window
below 4 GB. The [USB 2.0 driver](ehci.md) is offered on eligible systems
that lack a working EHCI stack. On Windows 8, 8.1 and 10, Setup leaves the
USB 3 driver unticked on a fresh install when Windows already runs the
xHCI controllers. Windows 8 and later use Windows' own UASPStor for UAS.
An NVMe drive behind Thunderbolt or USB4 needs a separate NVMe driver.
See [Thunderbolt and USB4 devices](thunderbolt-usb4.md).

On Windows 8, 8.1 and 10 the RDC USB 3 (xHCI) driver is offered but is not tested or supported in this release. Windows' own USB 3 driver is expected there; the supported use of this package on these systems is Thunderbolt / USB4.

## Install or upgrade from xHCI98 3.6.0.0

- For a fresh install, run `SETUP.EXE`, or start the console installer
  with `INSTALL.BAT /console`. Select the controllers and function
  drivers for your system. For Have Disk, use the matching Windows family
  folder and the exact driver INF. See [Installing](install.md).
- On Windows 98 SE, connect your USB drives and docks before running
  Setup. If Windows retains an old xHCI98 driver entry for a disk, remove
  that device in Device Manager or use Update Driver, then restart.
  Leave the device holding the Windows drive alone. For UAS, browse to
  `USBDRV\98-ME` under the install folder or `USBDRV\uas\98-me` in the
  extracted download. Install the IOS disk child from the same folder
  if Windows asks. Use the Bulk-Only driver for a `Prot_50` device and the
  UAS driver for `Prot_62`. If the disk still has no letter, check for an
  MBR with a FAT16 or FAT32 partition. See
  [issue 0064](../issues/0064-w98se-uas-driver-staging.md).
- To replace an installed xHCI98 3.6.0.0, accept the in-place upgrade
  in the wizard or console. Unattended and script installs require
  `/upgrade`. Setup stages the RDC drivers, moves the controller and
  applicable UAS devices, and verifies the result after the restart.
  If verification fails, it uses the saved bindings and settings to
  roll back. Your xHCI98 settings are saved for rollback. RDC drivers
  read their own `RdcUsb` settings and Setup reports differences from
  their defaults. See [The upgrade from xHCI98](upgrade.md).
- Windows XP's default driver signing policy can pause even unattended
  Setup. Answer **Continue Anyway** for each unsigned driver Windows
  asks about, or set the policy to **Ignore** before running Setup.
  Setup leaves that policy alone. See
  [issue 0067](../issues/0067-xp-unattended-driver-signing.md).
- On 64-bit Windows Vista through 10, trust the applicable bundled test
  certificates and enable Test Mode. On Windows 8, 8.1 and 10, turn
  Secure Boot off before selecting the USB 3 drivers or, on 32-bit
  Windows, Thunderbolt and USB4 support. Use **Restart** after Setup on
  those systems. See [test-signature instructions](integration.md#64-bit-windows-vista-to-10-the-test-signature).

The earlier scripted upgrade and successful finish have single emulator
readings on 98 SE with NUSB 3.3 and on XP SP3. XP also has a single
emulator reading of the refusal without `/upgrade`. Those readings
leave the other systems, interactive front ends, rollback,
interruptions, damaged installs and Thunderbolt/USB4 upgrades unread.
See the [upgrade readings](../testing/upgrade-readings.md) and the
[release upgrade gate](../design/0145-xhci98-upgrade-gate-evidence.md).

## Setup fixes

- On Windows Vista through 10, Setup replaces the stored copy of a core driver and reinstalls its devices when the installed image is older than the package, or is the same version with other contents, and it updates installed function-driver images by staging the new package and rebinding the devices. Plug in the devices that use a core driver first: Setup does not replace the stored copy of a core driver while a device bound to it is unplugged. One case still needs you: when a function driver has the same INF as the installed one but a different driver file, Setup cannot replace the stored copy. It prints one line telling you to use Device Manager's Update Driver with the package folder, finishes the rest of the run, and ends with exit code 4. `INSTALL.BAT /restage` remains available for an explicit replacement.

- **Shared driver folder on Windows 98 SE and ME.** Setup stages
  selected function drivers in one local `USBDRV\98-ME` folder, then
  lists it before the install root in `DevicePath` if both fit. If only
  the install root fits, Setup tells you where to browse. The Realtek
  storage offer retains its own folder. Setup accepts the local media
  paths it writes into staged INFs, avoiding the installed-image update
  error for serial, MIDI, gamepad, audio, webcam, experimental UAC1 and
  98 SE printing. See
  [issue 0062](../issues/0062-w98me-devicepath-limit-driver-folders.md) and
  [issue 0063](../issues/0063-w98me-function-driver-image-update.md).
- **USB storage staging and reporting on Windows 98 SE and ME.** Setup
  prepares the UAS parent and IOS child INFs for Windows' automatic
  driver search, including after a separate xHCI98 uninstall. It refreshes
  the staged controller INF, reports disconnected USB bindings and offers
  to clear verified stale ones after saving them. It preserves working
  vendor bindings and the Windows drive. The log identifies the storage
  transport and driver. Guest checks still need to verify the repaired
  driver index, prompt-free late attachment, startup of the UAS parent
  and IOS child, drive-letter assignment and a disk read. See
  [issue 0064](../issues/0064-w98se-uas-driver-staging.md) and the
  [binding and staging record](../testing/windows-9x-uas-storage-bindings.md).
- **xHCI98 upgrade with UAS.** Setup explicitly moves eligible
  `xhciuas` bindings, including for a connected UAS disk. On 98 SE and ME,
  Setup handles both the SetupX copy of the OEM INF with its qualified media
  path and the copy used for later arrivals. On NT, it protects live or
  unread UAS units and waits for restart when removal must be deferred.
  Rollback restores saved settings even when Windows returns the
  registry values in a different order, and restores the previous UAS
  binding and INF. Setup saves NT controller files for rollback, verifies
  removal of the legacy devices before closing the journal and retires
  the old installer and tools from verified xHCI98 folders. Ordinary
  installation waits until commit to repair verified stale bindings.
  The Windows 98 SE live-UAS reruns remain pending. The earlier rollback
  left at "rolling back" on 98 SE remains a recorded case. See
  [issue 0037](../issues/0037-w98se-upgrade-rolling-back.md),
  [issue 0068](../issues/0068-xhci98-uas-upgrade-rollback.md)
  and [design record 0146](../design/0146-xhci98-uas-upgrade.md).
- **Locked storage and interrupted Setup.** On Windows 98 SE and ME,
  a locked Bulk-Only driver can be queued for replacement on restart.
  Setup can resume deferred retirement of the Realtek storage offer.
  On NT, Setup refreshes INF-only bindings for absent devices, keeps
  receipts when the device scan is incomplete and verifies the staged
  Audio update before releasing its backup. On Vista through 10,
  follow Setup's `INSTALL.BAT /restage` or Device Manager Update Driver
  instructions for the drivers it names. Setup can still update
  eligible gamepad bindings automatically on Vista.
  See [issue 0066](../issues/0066-w98me-locked-storage-upgrade.md), [upgrade
  scope](../design/0124-installer-upgrade-scope.md) and [installer function
  drivers](../testing/installer-function-drivers.md).
- **Setup choices and messages.** Choose UAS on Function drivers.
  Components shows the Windows 98 SE USB Mass Storage choice when
  applicable. Controller names are reported even if no working driver
  is bound. Function-driver rows describe their purpose and the Summary
  and result distinguish staging from a device being ready.
  See [Installing](install.md).
- **Webcam installation.** [PENDING-1] If the release includes the
  webcam set, its INF names all three Windows layout files so the
  98 SE and ME hardware wizard can locate
  `vfwwdm.drv` and the capture filters on the Windows CD. See
  [issue 0065](../issues/0065-w98se-webcam-asks-for-vfwwdm-drv.md).

[PENDING-3] On Windows 98 SE the UAS logon check can freeze Windows
while looking for drives. [PENDING-3] If merged, the revised check will
use a bounded wait for the shell and look for a present UAS parent
before querying drive letters. [PENDING-3] The revised check still needs
a guest run.
See [design record 0126](../design/0126-windows-9x-storage-bindings.md).

## Storage

### Keep eligible drives across standby

After standby that re-initializes the USB 3 controller, eligible
Bulk-Only drives on root ports can keep their drive letters and open
files. This applies to removable and fixed drives when their serial
identity, capacity and first logical block (LBA 0) match and their keep
policy is enabled. Windows finds the device again if the medium changed,
the drive could not finish its requests before sleep, or the device was
selectively suspended or armed for wake. Windows also finds hubs and the
devices behind them again. Selective suspend does not help across standby.

Bulk-Only standby keep is in the base xHCI driver.
[PENDING-1] Standby keep for eligible fixed and removable UAS drives with
matching medium identity requires the final function-driver pin to
include the update described in [function-driver record 0078](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/design/0078-uas-removable-resume-identity.md).

When no RDC value is set, Bulk-Only keep defaults to standby on Windows
XP through 10 and to hibernation on Windows 2000. The xHCI98 upgrade
uses the RDC defaults for settings without a saved RDC value.
It defaults to off on Windows 98 SE and ME. To turn Bulk-Only keep off,
set `RdcUsbResumeKeepBot` to `0`. On Windows XP through 10,
`RDCUTR32 /set RdcUsbResumeKeepBot=2` enables standby keep for all
controllers. Use `RDCUTR64` on 64-bit Windows. Restart Windows to apply
the setting. See [controller settings](settings.md) and the [standby
storage record](../testing/power-standby-storage-grid.md).

Suspend and resume (S3) with the RDC drivers has not been verified on
Windows 2000 SP4. The native emulator controls entered S3, then reset or
timed out on wake. Windows 98 SE Bulk-Only standby also lacks verification
because the emulator fixture did not bind a storage driver. See the
[Windows 2000 standby record](../testing/power-standby-2000.md) and the
[storage grid](../testing/power-standby-storage-grid.md).

### First write and recovery on Windows 98 SE and ME

[PENDING-1] If the final function-driver pin includes the fix for
[issue 0061](../issues/0061-w98se-ehci-first-write-after-mount.md),
it will address the first-write fault on a newly mounted Bulk-Only
stick by reserving transfer buffers outside the disk calldown,
re-arming the IOS timer and retrying eligible transient failures.

The function-driver branch images with that fix completed 32 EHCI and
16 xHCI immediate first writes with matching readback in Windows 98 SE
emulator readings.
The XP inbox USBSTOR control completed 16. The two-stick paired-copy
reading is still owed after a rig fault. These runs used the reserved
buffer fix, before the later timing change.

[PENDING-1] If the final pin includes the later own-IOS timing change,
the driver will limit an accepted ordinary request to 40 seconds,
spin-up or the first unconfirmed command after wake to 75 seconds,
and cache flush to 80 seconds. [PENDING-1] Under that policy, ordinary
active work will have a 20-second maximum and a watchdog can return a
timeout while private cleanup continues. [PENDING-1] Under the same
policy, the driver can retry a write only with positive evidence it
never started and will fail an uncertain write and hold further I/O
until recovery qualifies the device. [PENDING-1] These limits will apply
per IOS request. [PENDING-1] Application-visible waits can also include
multiple requests, filesystem write-behind and error dialogs. See
[function-driver record 0079, sections 9.6 and 9.7](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/design/0079-ios-storage-recovery.md#96-boundary-and-compatibility).

The later timing policy still owes Windows 98 SE and ME own-IOS UAS
guest readings, including stalled admission, absent responses, late
completion and late transfer handback. The Bulk-Only and CD regressions,
callback context and ME timer imports, and WINWDM.386 PDR, boot and
shared-layout compatibility still need readings. Windows 98 first
edition timer exports and callback context are outside this release's
guest gate. The roughly 100-second
held UAS write remains open. The full three-run UAS load proof,
CrystalDiskMark 2.2 check and rerun of the sustained write error on the
reported physical drive are also outstanding. See the [first-write
readings](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/testing/storage-first-write-98se.md), [IOS recovery
readings](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/testing/ios-storage-recovery.md) and [UAS field
report](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/issues/storage-ios-write-error.md).

### UAS on Windows 98 SE and ME

[PENDING-4] The function-driver branch adds **Windows Map** for fixed
UAS disk groups using ME's inbox mapper or a coherent, user-installed
NUSB 3.3 or 3.6 stack on 98 SE. Plain 98 SE uses RDC's own IOS path.
The same `rdcuas.sys` serves both modes. Windows Map excludes removable
disks and optical devices, advertises 64 KiB transfers and refuses
requests over 256 KiB. Windows or NUSB supplies the mapper files.
Windows design record 0142 is merged as documentation. Setup
implementation and the mode, switching, rollback and uninstall guest
readings are required before describing this as a package feature.
See [Windows design record 0142](../design/0142-uas-windows-map-mode-selection.md)
and [function-driver record 0082](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/design/0082-uas-mapper-mode-9x.md).

UAS CD/DVD burning is outside Windows 98 SE and ME support. On the
own-IOS path, synchronous optical maintenance is refused. See
[function-driver record 0079](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/design/0079-ios-storage-recovery.md#96-boundary-and-compatibility).

The Windows ME mixed UAS and Bulk-Only emulator readings include short
Bulk-Only readbacks with earlier images. Windows 98 SE still owes guest
readings for two UAS logical units with separate drive letters, and for
UAS and Bulk-Only together. Delivery of IOS device events to both port
drivers remains unverified on both systems. See the [mixed-storage
record](https://github.com/Retro-Driver-Consortium/rdc-usb-function-drivers/blob/77914edfee8af17e9bb91f8502647b145bd1f4f6/docs/testing/uas-front-end.md#windows-me-mixed-storage-task-46-r).

[PENDING-5] Confirm UAS CD/DVD burning on Windows 2000 through 7 after
the optical timing and recovery work is merged and the applicable
readings are recorded.

## USB Tree and controller fixes

- **Safely Remove.** In USB Tree, select the USB storage device or an
  available disk or child node and choose **Action > Safely Remove**.
  The stop runs separately from the window, one at a time. If
  another device leaves before confirmation finishes, USB Tree checks the
  selected device and its stop set again. A missing target, changed stop
  set or continued changes can still cause a refusal. An identical
  serial-less device replugged into the same port while the dialog is
  open can match the confirmed identity and be stopped. Windows can
  still veto a stop if the device is in use. The command form
  `RDCUTR32 /eject "id=<instance id>"` also asks for confirmation and
  accepts the ID of a child node.
- **Busy ports and reports.** A descriptor request queued behind a busy
  xHCI controller is answered busy after 500 ms. A request that starts
  in time still has its 5-second transfer wait. USB Tree marks the port
  busy and skips further descriptor requests for it on that walk. Tree
  distinguishes the speed a device claims from its connection speed.
  Diagnostic messages give the supported logging range of 0 to 2, and
  the interrupt delivery counter distinguishes MSI from MSI-X. The
  counter still owes a candidate guest reading. See
  [Tree freeze bounds](../testing/tree-freeze-bounds.md) and
  [diagnostic checks](../testing/low-fixes-s2-q1-t3.md).
- **Single-processor progress.** xHCI submissions, deferred drains,
  detach and cancelled waits yield so the thread that owns the work can
  finish. EHCI bounds gate entry for requests that can safely fail and
  forwards hub descriptor reads across worker passes so their completions
  can be collected. Final stop and removal still need ownership to come
  back. See [design record 0125](../design/0125-single-processor-drains.md).
- **XP EHCI STOP 0xA after Safely Remove and unplug.** `rdcuehci.sys`
  keeps the device object alive until Windows has finished with it, then
  deletes it once. Native NT 5 and later wait for the final REMOVE after
  omission from the parent's device list. Windows 98 SE, ME and older
  rdc-winwdm hosts defer disposal to a later parent answer. Emulator
  readings cover XP, with a single Driver Verifier pass, and single
  readings on 98 SE and 2000 SP4. The single NT 4.0 emulator reading
  used the EHCI driver under the rdc-winwdm host, outside this release's
  supported platforms. The driver still needs a guest check on ME and
  separate rdc-winwdm checks on Windows 95 and NT 3.1 through 3.51.
  On NT 5 and later, if a device disappears after REMOVE, its retained
  PDO can remain until the parent drops its children. A bounded gate
  timeout can fail a hub or composite start. See
  [issue 0069](../issues/0069-xp-ehci-eject-unplug-stop.md),
  [design record 0147](../design/0147-ehci-pdo-deleted-once.md) and the
  [removal readings](../testing/rdcuehci-pdo-removal.md).
- **xHCI failed abort and stream errors.** If Stop Endpoint fails during
  ABORT_PIPE, the request returns an error instead of waiting for recovery
  on the same worker. An Invalid Stream Type event drains the stream
  endpoint as an Invalid Stream ID event does, avoiding a device cycle.
  On the Own VxD path, class pipe close, live-device unbind and explicit
  controller cycle can still wait indefinitely after a failed abort
  when recovery needs that same work sequence. See [design record
  0139](../design/0139-xhci-abort-failed-stop-pairing.md) and the
  [pinned-core checks](../testing/core-pins-b67d9ff9.md).

The earlier Tree selection fix has a single Windows XP SP3 emulator
reading for a Bulk-Only disk selected by its USB device. Host tests
cover the child-node selection fix, including recognition of Bulk-Only
and UAS disks on the Windows 98 SE/ME path. Both systems still need
guest checks of disk and device selection, including after the xHCI98
upgrade with UAS on 98 SE. The later worker, busy-port and confirmation
changes have host coverage. Guest checks of the changed confirmation
guard and legacy busy response are still due. See
[USB Tree guest readings](../testing/tree-guest-readings.md) and
[Tree freeze bounds](../testing/tree-freeze-bounds.md).

[PENDING-6] USB4 connection-manager network PDO early deletion.
The fix is on the branch for design record 0148. The retirement path
has host-test proof only. Windows 98 SE and ME have no guest proof of
the later-answer path: the assumption that no trailing PnP request
reaches the old PDO after the follow-up relations answer is unproven.
The XP guest stimuli removed the whole host stack and did not exercise
retirement on a living host. The record also identifies bounded leaks
of one PDO per affected host after a rundown timeout, or one reported
PDO per affected host teardown on later-answer systems.

[PENDING-7] Confirm the final core pins. Core record 0100 fixes
SuperSpeed hub recovery stopping before SS.Disabled after the last
failed reset and root ports skipping the USB 2.0 fallback when their
warm-reset budget runs out. It is merged in core after the Windows
pins. The core command-age ladder and further bounded EHCI teardown
and power work also need their release merge and pin checked.

[PENDING-8] Windows 98 SE surprise removal during a write can still
freeze or restart Windows after a Disk Write Error. Finish copies and
use Safely Remove before unplugging. Confirm the IOS removal change
and its guest proof before closing this limit. See
[issue 0002](../issues/0002-w98se-hang-after-unplug-during-write.md).

## Known limitations

See also the [open coverage list](../testing/untested-release-1.md),
[issue index](../issues/README.md) and [troubleshooting guide](troubleshooting.md).

### Windows 98 SE and ME

- Some UAS drives (seen with an ASMedia `174C:5106` bridge on an Intel 400-series controller) can freeze the system under heavy benchmark loads such as CrystalDiskMark. Workaround: set `RdcUsbForceBulkOnly` to `1` to use Bulk-Only mode for that drive. Fix planned for 0.1.3.0 (issue 0075).
- An NVMe drive in a Thunderbolt or USB4 enclosure is set up by RDC, but the NVMe driver (`rdc-nvmewin` 3.4) cannot start it (Code 10), and booting with it attached can crash. Support is planned in `rdc-nvmewin` 3.6 (issue 0077).
- After the uninstall's restart, Windows 98 SE, ME and 2000 find the USB 3 controller again and open their New Hardware wizard; click Next until Finish (Windows then leaves the controller without a driver), then run the uninstall again each time Setup asks for a restart, until it no longer does (Windows 2000 can need up to three runs and two restarts); a run refuses until that wizard is finished.
- Setup offers only RDC's own storage path for UAS on Windows 98 SE and ME
  in this release. Windows Map mode remains a manual option using Have Disk
  with lab media.
- Windows ME standby with this package's USB 3 (xHCI) driver loaded and a Bulk-Only USB disk attached can stop Windows before the computer sleeps. This was seen in emulator readings; the cause is still being narrowed and a candidate fix is under investigation. With the default setting, if the computer does wake, the disk is found again as a new device and an open drive shows "Error Reading Disk". Do not put Windows ME into standby with the USB 3 driver loaded and a Bulk-Only USB disk attached.
- Uninstall on Windows 98 SE and ME can stall while a UAS disk is attached. Before you uninstall, use Safely Remove on every USB disk or unplug it.
- A USB disk left plugged in when the computer starts can hold Windows at startup for minutes, or stop it: plug USB disks in after Windows has started.
- Rarely, a start stops with a fatal exception 0E at a `KERNEL32` address in a ring 3 segment before the desktop, and the next start works. It was seen on Windows ME and once on Windows 98 SE with the USB 2.0 driver `rdcuehci.sys` loaded; whether the driver causes it is not established (issue 0021).
- The USB Tree does not restart a controller while a USB storage device is on it, while Windows has a drive the tool cannot place (a drive in MS-DOS compatibility mode), while a network adapter on it may carry a network drive in use, or after the controller has stopped after repeated failures.
- Do not run DebugView on Windows 98 on a real machine (`RdcUsbLogDebugView`; issue 0003).

### Windows 98 SE

- The first USB audio device plugged in after a start can freeze Windows, whatever its driver, as under Windows' own USB stack: plug it in before switching on and leave it plugged in.
- With Windows' own `usbaudio.sys`, a USB audio device whose streaming endpoint is synchronous can stop Windows with a fatal exception 00 in `USBAUDIO(01) + 00002ED4` as its first sound plays; attaching the device before the start does not avoid this, and Windows' own USB stack stops sooner, so the fault is not this driver's. No workaround is carried by this project; the issue records that usb-wdm-free's `uac1wdm.sys`, installed for the device in place of `usbaudio.sys`, played through this driver (issue 0019). The same fault was seen as a USB keyboard that stops answering after the controller's disable and enable with an audio device attached (issue 0032).
- Stop playback and recording before unplugging a USB audio device; with two USB audio devices connected, close the recording program before unplugging or disabling the one it records from.
- A device that holds a shared IRQ with no working driver makes Windows crawl or freeze once this driver uses that IRQ: give the device a driver or remove it, or set `RdcUsbInterruptMode` `2` (polling).
- Finish the Add New Hardware wizard before unplugging the device it is for.
- Remove USB disks that were attached at start before Stand by.
- A keyboard's media keys other than volume and mute need the keyboard maker's software.
- With `RdcUsbDmaStaging` `1`, the computer can stop responding for minutes at the end of long copies.
- `rdcuehci.sys` can stay unstarted on an EHCI controller; the cause is not established (issue 0036).

### Windows ME

- Pulling a USB stick out during a large copy can hang the system after the "Unsafe Removal" message. Use Safely Remove before unplugging. Fix planned for 0.1.3.0 (issue 0076).
- Plugging and unplugging a USB mouse or other HID device rapidly, over and over, can stop the machine, as under ME's own USB stack.
- Do not unplug a device while Windows is installing it.
- Finish copies to a USB disk before standby or hibernation.
- Uninstall with a UAS disk attached on Windows ME can stall at the removal of the disk's device and not end, about 1 run in 7 in the emulator (issue 0072; the cause is not established; not seen on Windows 98 SE). Before uninstalling on Windows ME or 98 SE, use Safely Remove on each USB disk and unplug it; if an uninstall has stopped for several minutes, restart Windows by its button and run the uninstall again.
- Shut Down can hang with a USB disk not opened since the start, or after the controller was disabled and enabled in the same session.
- Shut Down can stop at a black text screen, with or without the USB Tree having changed a logging level before it; switch the computer off at its button (issue 0031; the cause is not established).
- Windows ME can veto standby while this package's EHCI driver is loaded. The veto's cause is unknown, and the available evidence does not attribute it to the EHCI driver. See the [standby test record](../testing/power-standby-me.md) for the evidence and [issue 0025](../issues/0025-me-fault-at-shut-down-after-refused-standby.md) for the related shutdown fault.
- A standby that Windows ME refuses can end, at the shut down after it, with a fatal exception 0E in VMM; it was seen with either image of `rdcuehci.sys` and with none of this project's drivers loaded (issue 0025).
- With the USB 2.0 driver `rdcuehci.sys`, a read from a USB disk can wait and not end, and disabling the controller in Device Manager with a USB disk mounted can stop Windows. The cause is narrowed: the disk's last request completed at the controller, and Windows ME did not run the driver's worker thread again to collect it; why ME does not is not established (issues 0016 and 0020).
- A UAS drive plugged in before any ordinary USB stick shows Code 2: plug in an ordinary stick once, then plug the UAS drive in again.
- With `RdcUsbDmaStaging` `1`, a device that was starting on a controller that stops answering at start stays at Code 10 until Windows is restarted.
- When a device keeps failing and the controller is reset several times in a row, Windows can stop responding at its "Unsafe Removal of Device" message.

### Windows 2000, XP and later

- Windows 2000, uninstall: after uninstalling, a staged driver file (`oem*.inf`) and two device entries can remain. They are harmless; Device Manager may show them as unused entries. Fix planned for 0.1.3.0 (issue 0078).
- After the uninstall's restart, Windows 98 SE, ME and 2000 find the USB 3 controller again and open their New Hardware wizard; click Next until Finish (Windows then leaves the controller without a driver), then run the uninstall again each time Setup asks for a restart, until it no longer does (Windows 2000 can need up to three runs and two restarts); a run refuses until that wizard is finished.
- Windows 2000, only after an upgrade from xHCI98 has been rolled back: a hidden legacy device entry for the upgrade's finishing step (RDCUFIN) can remain in the registry. It loads nothing.
- On Windows XP, when the driver signing policy is Warn, staging USB Audio
  (rdcuaud.inf) during Setup brings up Windows' standard unsigned-driver
  prompt. An unattended install waits at the prompt until you click
  "Continue Anyway".
- 2000, XP and XP x64: a USB 3 controller the BIOS gives no interrupt (some HP laptops with the Intel 7 Series controller) is offered the chipset's line or polled (`RdcUsbIntelNoRouteIrq`); Windows 2000 with an ACPI computer type can still stop at start there (STOP 0x000000A5).
- On an Intel 7 Series controller, a UAS drive under Windows' own UAS driver can disconnect and reconnect when a monitoring program queries it (`RdcUsbForceBulkOnly`).
- 32-bit Vista and 7: the install asks for a restart; 32-bit 2000 and XP: the finer timer (`RdcUsbPollFineTimer`) starts at the next boot after the install.
- 64-bit Windows Vista to 10 require the bundled certificate to be trusted and Test Mode enabled for these drivers. Secure Boot must be off on Windows 8, 8.1 and 10. XP x64 and Server 2003 x64 can load them without Test Mode, though Windows may prompt during installation. See [the test-signature instructions](integration.md#64-bit-windows-vista-to-10-the-test-signature).
- Windows 2000 and XP: the controller's Advanced tab is unchanged and does not list each device's bandwidth; that list is for Vista and later.
- Windows 7: after the controller is restarted without restarting Windows, a USB disk already plugged in may not get its drive letter back; unplug it and plug it in again.
- 10 (8 and 8.1 carry the same Windows driver and are expected to behave alike): in earlier Windows 10 x86 emulator runs of the first release, after the controller was removed in Device Manager, Windows' own USB 3 driver took the controller again at the next rescan or start (issue 0030); Windows 8 and 8.1 behavior was inferred. For this release use Windows' own USB 3 driver on these systems.
- 2000 to 8.1: a USB Audio 2.0 device that Windows already installed with its own USB Audio 1.0 driver keeps that driver.
- Unplugging a USB Audio 2.0 device while it plays or records can leave the program using it waiting and the device's removal unfinished on Windows 2000, also with Windows' own USB 2.0 stack; one stop 0x8E on Windows XP was seen once and not again. The audio device's driver in those readings is usb-wdm-free's `uac2wdm.sys`, which this package does not carry (issue 0026).

### Every system

- A device the controller faults on is unplugged and plugged in again by the driver: a file copy to a drive fails part way, and a drive should be checked as after any surprise removal; after three on one port the device stays gone until it is unplugged.
- If every device on one USB controller disappears, open the USB Tree: it shows the controller as stopped after repeated failures and, where the driver recorded it, the port and device involved. Unplug that device and leave it unplugged for a few seconds. The driver may try the controller again by itself; it does not when automatic retries are off (`RdcUsbFailedRetrySec` `0`), and unplugging a device behind a hub does not bring an attempt sooner. Otherwise restart the controller from the USB Tree (on 98 SE and ME it does not restart a controller that has stopped after repeated failures) or in Device Manager (disable and enable it), or restart Windows. A controller shown as closed off is never tried again and should not be restarted: save your work and restart Windows. Programs that were using a device may need to open it again. On Windows ME, a device that does not come back may need to be unplugged and plugged in again.
- After the driver closes off a controller it could not prove stopped, do not disable the controller (that hangs), and save your work: Windows may not be able to shut down or restart afterwards, so if it does not finish, switch the computer off at the power button. This is only where the controller stopped answering altogether, or a recovery could not stop it, and the driver could not prove it had stopped writing to memory: a later stop of the controller (disabling it, or updating or removing its driver) waits for ever on what the driver kept. `RdcUsbDmaStaging` `1` lets such a stop finish, and is `0` by default ([Settings](settings.md)).
- Intel 7-, 8- and 9-series with the port switchover on: a device on a shared connector is disconnected and found again when the controller starts or stops. Do not have a drive busy there at that moment.
- Intel 7 Series (`8086:1E31`): too many periodic devices at once (audio, mice, keyboards, hubs) may lose data instead of being refused: the controller accepts schedules it cannot serve, and this driver relies on the controller's own admission.
- A device with more than one configuration is split by its first one where the split rules allow it, so a manufacturer's driver that takes the whole device no longer binds.
- Selective suspend is off unless turned on (`RdcUsbSelectiveSuspend`), and hubs, the root hub and the controller are never suspended.
- A SuperSpeed device declaring more than 510 mA reads 510 mA on the Power tab.

### Thunderbolt and USB4

- Thunderbolt and USB4 on Windows 8.1 and 10 is experimental and has not been tested in a guest or on real hardware for this release.
- Standby and hibernation with a Thunderbolt or USB4 drive attached are supported on Windows 2000 and later where the drive was connected when Windows started or the computer's firmware sets up its USB4 ports again at the wake. On Windows 98 SE and ME, stop and unplug the drive first; a drive that was connected when Windows started cannot be stopped, so shut down instead. On Windows 98 SE, a drive on a dock, or in an enclosure with its own PCIe switch, that stays plugged in during standby is kept; otherwise (a daisy chain, for example) it disconnects when the computer wakes and comes back a few seconds later. Before standby, close all files on the drive: data written to a file left open is lost, and a drive that disconnects with a file open may not come back until Windows is restarted. On a computer whose firmware does not restore the Thunderbolt or USB4 connection at resume, stop the drive before standby or hibernation.
- On Windows 7 to 10, standby or hibernation disconnects a Thunderbolt or USB4 drive that was plugged in after Windows started, as if it had been unplugged, on a computer whose firmware does not set up its USB4 ports again at the wake; any file being written to it is lost. Stop the drive before sleeping, and after the wake unplug it and plug it in again.
- Windows ME (and rarely 98 SE): with a Thunderbolt dock or chain attached at power-on, the first start after the install can stop with a fatal exception 0E.
- Approval is automatic by default (`RdcUsbCmApprove`), and a tunnelled device can reach all of memory: set it to `0` where the port is within reach of people you do not trust.
- Stop a dock before unplugging it when a keyboard, mouse, tablet, network adapter or similar device is on the dock's own USB controller (on 98 SE and ME, and on 2000 to 7 under a firmware connection manager), in the USB Tree: Windows' own Safely Remove Hardware may not list such a dock. Otherwise Windows may never finish removing the dock: it is not found again when plugged back, and Windows does not shut down; on Vista and 7, plugging it in again can stop the computer responding.
- 2000 to 7: ejecting a dock, or an enclosure with its own PCIe switch, stops it safely, but its connection stays up until you physically disconnect it, where the host does not say which port leads to it, or where ACPI's bus filter stays on the ejected bridge. Unplug it.
- 98 SE and ME: close every file on a Thunderbolt or USB4 drive, and every window showing it, before you unplug it, or use Safely Remove first, which refuses while a file is open. Closing a program that still had a file open on an unplugged drive can, rarely, make Windows 98 SE's own mouse driver (`VMOUSE.VXD`) stop every timed wait in Windows: the drive does not come back, no further plug is seen, and on 98 SE the desktop can freeze. Only a restart recovers.
- 98 SE and ME: a device plugged in after the start needs an interrupt from the BIOS. If it stays at Code 29, attach it at power-on with pre-boot support on. A USB controller run by `rdcuxhci.sys` and a dock's second and further USB controllers start without one, polled (`RdcUsbCmNoIrqStart`, on by default). While a hardware wizard is left open, the Thunderbolt driver's other work on the tunnel ports (plug, removal) waits too.
- 98 SE and ME: a Thunderbolt or USB4 drive that was already connected when Windows started cannot be stopped from the USB Tree: the stop is refused. Shut down Windows before you unplug it. A drive plugged in after Windows started is stopped as usual.
- 98 SE and ME: after Safely Remove of a device with its own PCIe switch, unplug it before using it again. Scan for hardware changes without an unplug leaves the drive at Code 29 until it is unplugged and plugged in again, or Windows restarts. With the USB4 connection manager a removal leaves the tunnel up until the unplug, so a Refresh can find the device again.
- 98 SE and ME: once the controller has started, `rdcucm.sys` stays loaded until Windows restarts: a disable, update or removal takes full effect at the next start.
- Windows 98 SE: answer No to the restart when an enclosure is first plugged in. Windows asks to restart after it installs each of the enclosure's PCI bridges; if you answered Yes, Windows may skip the enclosure's bridge from then on and the drive does not appear. To undo it, run `asd` from Start, Run, tick "Enumerating a device => PCI standard PCI-to-PCI bridge", click OK and restart Windows.
- Windows 2000: the first time a Thunderbolt dock is plugged in, Windows asks to restart for each of its PCI bridges; until the restart some of the dock's devices do not start. The first install of the PCI port filter also takes the Thunderbolt switch's other devices away until the restart (its upstream port shows Code 12 meanwhile): do the restart the installer asks for before using the controller.
- 2000, XP and XP x64: the first plug of a dock or an enclosure with a switch can stop and start its devices once, a few seconds after the plug, when the safe-removal mark service restarts it after its Found New Hardware windows are answered. If a drive behind it is already in use, the restart is refused: unplug it safely and plug it in again. A device added later behind a port that has no I/O range (a network adapter behind a chained dock) is placed after the dock is unplugged and plugged in again.
- 2000 to 7: a device tunnelled before the driver started (by the BIOS's pre-boot support), or connected while the package was installed, is offered for safe removal only after a restart or a re-plug; the USB Tree stops it before that, as an administrator.
- A USB4 host that stops answering stays stopped until the controller is disabled and enabled, or Windows restarts: if the platform powers it off or resets it without telling Windows, the driver reports every device behind it gone and leaves it alone. Under a firmware connection manager it resumes when the controller answers again.
- A tunnel dropped under a transfer to a USB controller behind it, run by `rdcuxhci.sys` with `RdcUsbDmaStaging` at its default `0`, leaves the programs' requests to that controller's devices waiting and Windows not finishing its shutdown: switch the computer off at its power button. `RdcUsbDmaStaging` `1` fails those transfers back instead ([Settings](settings.md)).
- A dual-mode NVMe enclosure (Thunderbolt or USB4, and USB) may come up as a USB (UAS) disk instead. Unplug it and plug it in again to get the Thunderbolt or USB4 connection.
- 32-bit Windows 10 before version 2004, on a board that leaves the USB4 ports' memory windows above 4 GB (some do even with "Above 4G Decoding" off): the PCI port filter is not offered there, and the devices behind such ports cannot be used.
- 32-bit Windows 8 and 8.1: a PCI root bus that names the PCI port filter with its file gone stops Windows at the start. The installer takes the filter off every root bus before it removes the file; if the file was deleted or damaged by other means, System Restore may recover such a start on 8.

## Reporting a problem

Give your Windows version, the controller or device and the steps that
led to the problem. For driver problems, use File > Save Report in RDC
USB Tree. Review the tree, logs, PCI configuration and snapshot before
sharing. For Setup problems, attach RDCUINST.LOG from the path shown on
Welcome. See [The install log](install-log.md).

## Licensing

See [Licence](../../README.md#licence), [LICENSE](../../LICENSE) and
[LICENSE-docs.md](../../LICENSE-docs.md).

[Release 1 notes (0.1.1.0)](release-notes.md).
