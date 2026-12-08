# Release notes for 0.1.6.0

These notes cover what changed since 0.1.5.0. The [0.1.5.0 release notes](release-notes-0.1.5.0.md) cover the previous release.

## Scope

The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0. Install rdc-winwdm first and restart. Booting Windows from a USB disk is outside this release. [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)

## Changes

- **RDC USB Settings for USB 2.0 and 1.1 controllers.** The USB Tree's Settings window has a "USB 2.0 and 1.1" tab when it finds a controller run by `rdcuehci.sys` with a readable driver key. The tab shows the Bulk-Only choices and the driver's own settings for each controller. The current value falls back to the machine-wide setting if the controller key has no usable value. Use the Logging level window for logging. The tab is unavailable on Windows NT 3.5 to 4.0, where the Tree does not read the driver keys. [Design record 0255](../design/0255-tree-ehci-settings.md)
- **xHCI version in the USB Tree.** A controller run by `rdcuxhci.sys` shows its xHCI specification version, such as `xHCI 1.00` or `xHCI 1.10`, in its details and in Save Report. The version is unknown for controllers run by another driver. [Design record 0256](../design/0256-tree-xhci-version.md)
- **UHCI and OHCI on the first release of Windows 95.** When the INF names none of the controller's IDs, Setup reads the controller type from PCI configuration space and selects the matching class-code model if the INF has one. This fixes the skip in 0.1.5.0. [Design record 0257](../design/0257-w95-class-route.md)
- **Upgrading an existing xHCI98 installation.** Setup removes xHCI98's Tree startup entries, including disabled copies it can identify. If a controller rollback fails, Setup leaves the old Tree and uninstall registrations removed. If a UAS drive fails to move to the new driver, Setup asks Windows to reinstall the drive and reports the result or asks you to reconnect it. A UAS drive problem leaves the controller upgrade in place. [Issue 0089](../issues/0089-x98-tree-still-starts-after-upgrade.md)
- **Kernel shared data on older Windows.** `rdcuxhci.sys` and `rdcucm.sys` read the kernel shared data page only on Windows 2000 and later. This fixes an xHCI startup crash on Windows 95 OSR2 with rdc-winwdm's WDM 6.00 option. [Issue 0088](../issues/0088-w95-wdm600-shared-page-fault.md)
- **`usbd.sys` exports for Windows 95 and NT 3.1 to 4.0.** The package's `rdcuusbd.sys` adds `USBD_QueryBusTime`, `USBD_GetRegistryKeyValue`, `USBD_GetPdoRegistryParameter` and `USBD_ValidateConfigurationDescriptor`, following the behavior recorded for Windows 7's `usbd.sys`. [Design record 0024, section 3.4](../design/0024-usbd-sys.md#34-windows-7s-four-rdc-usb-windows-release-0160)
- **Function drivers.** This release bundles the function drivers of rdc-usb-function-drivers 0.1.5.0 (pin `70f45ec2`), unchanged.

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
