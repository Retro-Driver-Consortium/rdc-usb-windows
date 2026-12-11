# Release notes for 0.1.7.0

These notes cover what changed since 0.1.6.0. The [0.1.6.0 release notes](release-notes-0.1.6.0.md) cover the previous release.

## Scope


The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

## Changes

- **Core.** Both controller drivers build against rdc-usb-core 0.1.5.0 (pin `e2e4f52f`, host contract 0.40). The xHCI image carries the call sites for the core's optional port routing hook (0.39) in start, stop, resume and shutdown; Windows leaves the hook unbound and continues to use its existing Intel port routing code. It does not use the optional Bus Master Enable grant (0.40).
- **Function drivers.** This release bundles the function drivers of rdc-usb-function-drivers 0.1.6.0 (pin `254e12b4`). On Windows 98 SE and ME, the worker-thread joins of the shared host, the storage power worker and the UAS front end wait on the thread object only where the kernel is NT and reports WDM 1.10 or later, and otherwise keep their exit-event joins. This removes the controller disable and removal faults read on 98 SE and ME. The video stream's thread ends through a tail call on Windows 9x, and the HID minidriver sets its platform answer before it picks a join. No other driver changes.

## Where things are in the download

- **Storage on Windows 95 and NT 3.1 to 4.0.** Setup takes `rdcumsc.sys` and `rdcumscw.inf` from the roots of `95\` and `nt3-4\`, beside the controller drivers. `95\` also carries `rdcumsiw.inf` and `rdcumsio.pdr`. `rdcumsc.sys` already serves UAS on these systems and uses Bulk-Only where its UAS engine cannot open the drive. The set moved from the family folders under `USBDRV\storage\`. [Design record 0072, section 2.5](../design/0072-storage-and-uas-carried.md#25-the-storage-set-of-windows-95-and-nt-31-to-40-beside-the-controller-drivers-amendment)
- **Thunderbolt and USB4 on Windows 95 and NT 3.1 to 4.0.** The connection manager (`rdcucmw.inf` and `rdcucm.sys`) is in `95\cm\` and `nt3-4\cm\`. On NT 3.1 to 4.0 its `rdcucmf.inx` is there too. The networking pair (`rdcunetw.inf` and `rdcunet.sys`) is in `cm\tbnet\` under each family folder. [Package layout record](../testing/cm-layout-older-readings.md)
- `INTEGRATE.TXT` at the root explains which family folder to use and how to add the drivers to Windows installation media. [Integration guide](integration.md)

## Known limits

- **Windows 98 SE and ME, UAS throughput.** Earlier Windows 98 SE runs reached about 80 to 90 MB/s. xHCI98 reached about 200 MB/s on the same laptop and drive. [Issue 0079](../issues/0079-w98me-uas-throughput.md)
- **Windows 95 after restart.** On OSR2, choose Next and Finish if the Update Device Driver Wizard opens for a USB stick or keyboard. On the first release, the New Hardware Found box can leave the root hub without a driver even after Setup installs the controller. Devices behind that hub are then unavailable. [Issue 0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md), [class-route record](../testing/w95-class-route-readings.md)
- **Windows 95 OSR2, UAS drive attached from power-on.** Windows may hang at shutdown. The cause remains open. See rdc-usb-function-drivers, `docs/testing/storage-uas-path.md` at `21596f22`.
- **Windows 95 OSR2, disks on xHCI.** A disk behind a SuperSpeed hub may fail to appear as a drive. The same symptom can occur at a root port. [Hub and storage record](../testing/w95-osr2-hubs-and-network.md)
- **Windows 2000, CDC ACM board with an interface association.** `rdcuehci.sys` names a single-configuration board of this kind as composite. Windows' own hub keeps it whole. [Design record 0251](../design/0251-whole-device-compatible-ids.md)
- **Windows 2000 SP4 standby.** S3 suspend and resume with the RDC USB drivers remains unverified. [Standby test record](../testing/power-standby-2000.md)
- The [limits inherited from rdc-winwdm 1.2](install-winwdm.md#limits-inherited-from-rdc-winwdm-12) still apply on Windows 95 and NT 3.1 to 4.0.
