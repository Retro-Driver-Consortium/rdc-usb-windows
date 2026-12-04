# Release notes for 0.1.3.0

**Draft wording.** These notes list only what 0.1.3.0 changes since 0.1.2.0; the rest of the package is described in the [0.1.2.0 notes](release-notes-0.1.2.0.md). Other 0.1.3.0 items join this list as they are merged.

## New systems

- **Windows 98 first edition.** Setup now installs on Windows 98 first edition (4.10.1998) for ordinary USB and EHCI: the RDC xHCI driver, the RDC EHCI driver, the RDC Bulk-Only and UAS storage drivers, and the class drivers that the edition's frameworks can carry. The edition has no EHCI driver, no storage driver and no NUSB of its own to rule the offers out. Its limits are listed in the [installation guide](install.md#windows-98-first-edition). Booting it from a USB system disk is planned for release 2.

## Fixes

### Storage

- **Windows 98 SE and ME, UAS freeze under heavy load.** A UAS drive could freeze the whole system under write-heavy benchmarks such as CrystalDiskMark, ending in a "Disk Write Error" screen. The cause was the storage unit's worker thread no longer being scheduled on Windows 98 SE and ME, so a queued request was never launched. 0.1.3.0 submits and completes UAS reads and writes from the calldown DPC instead (function-drivers design record 0089). CrystalDiskMark finished without a freeze on a real laptop with a Windows 98 SE install and an SM2320 drive, and in the emulator. Windows ME has not yet been read with CrystalDiskMark; Windows XP and later are unchanged. See [issue 0075](../issues/0075-w98me-uas-crystaldiskmark-freeze.md).
- UAS speed on Windows 98 SE and ME is about 80 MB/s, with one request in flight and at most 63 KiB per request. See [issue 0079](../issues/0079-w98me-uas-throughput.md).

### USB controllers

- **A USB 2 device that reconnects over and over no longer keeps Windows or Setup from settling.** On a Windows 7 laptop (Intel 400 Series LP xHCI) a full-speed device on a root port, probably a Bluetooth radio with no Windows 7 driver, disconnected and connected about three times a second, and Setup stopped at its first check with "The devices kept changing, or could not be read, for a minute". The driver now leaves a root port alone for a minute after six connects within ten seconds, each after less than a second of disconnection, logs it once, and the USB Tree shows the port "on hold". Unplugging the device and plugging it in again, or the end of the minute, ends the hold. `RdcUsbUsb2FlapGuard` `0` restores the earlier behaviour; the count, the window and the pause are `RdcUsbUsb2FlapCount`, `RdcUsbUsb2FlapWindowMs` and `RdcUsbUsb2FlapBackoffMs` ([settings](settings.md)). Hub ports are not covered. Read in emulator guests only, with a device that reconnects every 0.3 seconds. See [issue 0050](../issues/0050-win7-first-settle-unsteady.md).
- **Disable in Device Manager.** Windows does not offer Disable for a USB controller or its root hub while a keyboard device is attached below it; this is Windows' rule, the same with Windows' own driver, and not something the driver can change. With no keyboard attached Disable and Enable work and the devices return.

### Setup and uninstall

- Setup also accepts a boot with driver signature enforcement disabled for the test-signed host and connection manager drivers. If Windows makes the connection manager a boot driver again, the next start must also allow it to load.

- A Windows 7 x64 install without test-signing mode no longer stops on the Thunderbolt connection manager when no Thunderbolt / USB4 controller is present. See [issue 0083](../issues/0083-win7-setup-connection-manager-blocks-welcome.md).

- **Upgrade from 0.1.2.0 on Windows XP.** Setup no longer ends with "Not everything is done" (exit 4) after an upgrade in which every step worked: the old gamepad package is retired once the device is bound to the new one. A device still bound to the old package keeps its package and the message. See [issue 0084](../issues/0084-xp-upgrade-exit-4-stale-binding.md).

- **Windows 2000, uninstall leftovers.** The uninstall now removes the staged `oem*.inf` and the not-present UAS disk entry, so the leftovers listed as a known limitation of 0.1.2.0 no longer remain. Read in guests on Windows 2000, XP and 98 SE. A single-run uninstall on 2000 and XP is not in this release. See [issue 0078](../issues/0078-w2k-uninstall-leaves-staged-inf-and-entries.md).
- Uninstall removes the UAS settings the driver writes under `Services\RdcUsb` and removes the key when nothing else is left in it.

- **Windows 98 SE, uninstall.** Setup uninstall now removes the UAS and storage bridge INF copies that Windows Setup keeps in `INF\OTHER`. See [issue 0086](../issues/0086-98se-uninstall-leaves-uas-oem-inf.md).
- **Class drivers page.** USB audio and USB MIDI are one box, "USB Audio and MIDI (UAC 1.0, 2.0 and 3.0)", which stages both drivers; before, MIDI had a box of its own. An earlier install with only one of the two staged starts with the box ticked and gets both on the next run. The `/drv:rdcumidi` and `/drv:rdcuaud` switches now name the same choice. The USB Audio 1.0 test entry (rdcuuac1) no longer appears on the Class drivers page or the Summary: on 98 SE it is only copied to the USBDRV\test folder, never staged.
- **USB audio, USB Audio 3.0.** The USB audio driver, `rdcuaud`, now covers USB Audio 3.0 as well as 1.0 and 2.0, and it is on by default. The Class drivers box says so: "USB Audio and MIDI (UAC 1.0, 2.0 and 3.0)".

## Known issues

- **Windows ME, UAS under long write load with the 16 KiB piece setting.** With `RdcUsbUasMaxPieceKB=16`, a Windows 9x fatal exception has been seen on the emulator under long UAS write load, on Windows ME with the release code. No fault was seen in runs at the default piece size. The cause is not known and it is not fixed; diagnosis continues for the next release. See issue 0001 of the function drivers (`0001-9x-piece16-ring3-fault.md`).

- **Windows 98 SE, unplugging a USB MIDI device while a program has its MIDI input open can hang the system.** Unplugging with output only is clean. Close MIDI programs before unplugging. Windows ME is not affected. A native input path for Windows 9x is planned for the next release.

- **Windows ME, pulling a USB stick out during a large copy can hang the system after the "Unsafe Removal" message.** Recorded as Windows ME's own behaviour: the readings point to its removal path, and the hang also happens with Microsoft's own `USBSTOR`. No fix is planned. Use Safely Remove Hardware, or wait for copies to finish, before unplugging. Windows 98 SE is not affected in the same way. See [issue 0076](../issues/0076-me-unsafe-removal-hang-pull-during-copy.md).

- **Windows 95 (outside this release; the retained route).** OSR2 no longer asks for the driver disk after the restart: the class INFs of the Windows 95 route copy nothing, as the installer has already placed the drivers (design record 0238, issue 0082). OSR2 still opens the Update Device Driver Wizard for a device Windows matches by compatible id, such as a USB stick or keyboard; answer it with Next and Finish. On the first release of Windows 95 the restart shows a four-choice New Hardware Found box for the USB 3 root hub and no driver is installed for the hub; this is not cured. Emulator readings, single.

## Thunderbolt and USB4

- Thunderbolt/USB4 NVMe on 98 SE/ME needs RDC NVMe driver 3.5 or later. Version 3.4 cannot start the drive (Code 10). With 3.5 the drive started on a real laptop, hot-plugged and attached at power-on. On some setups 3.5 can fall back to a polled mode, with a constantly lit enclosure LED and lower speed; a fix is in progress in `rdc-nvmewin`. See [issue 0077](../issues/0077-w98me-thunderbolt-nvme-code-10.md).
