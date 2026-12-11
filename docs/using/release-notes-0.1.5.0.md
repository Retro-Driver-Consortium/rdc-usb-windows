# Release notes for 0.1.5.0

**Draft wording.** These notes list only what 0.1.5.0 changes since 0.1.4.0; the rest of the package is described in the [0.1.4.0 notes](release-notes-0.1.4.0.md), the [0.1.3.0 notes](release-notes-0.1.3.0.md) and the [0.1.2.0 notes](release-notes-0.1.2.0.md).

## Scope

The download is cut with the scope `noboot`. It carries `95\` and `nt3-4\` for the first time (the 0.1.4.0 download left them out by mistake, although its notes described them), and Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 are supported on rdc-winwdm 1.2 from this release. Booting Windows from a USB disk is not in this release; it comes in a later release.

## Where things are in the download

- The UAS driver is in `98-me\`, `nt-x86\` and `nt-x64\`, beside the controller drivers. There is no `USBDRV\uas` in the download; `USBDRV\uas\<family>\` is only the install folder's Have Disk copy. On Windows 98 SE and ME, for a UAS device browse to `USBDRV\98-ME` under the install folder, or to `98-me\` in the extracted download.
- `INTEGRATE.TXT` at the root says which folder is for which Windows, how to add the drivers with nLite, NTLite and DISM, and what to run after an integrated install. Test signing for 64-bit Windows is in section 2 of `readme.txt`.
- `tools\rdcuqual\QUALREP.BAT` is the field-report batch file for the RDCUQUAL probe.

## Changes

### Uninstall and settings

- **USB printer monitor.** On Windows 95, 98 first edition, 98 SE and ME, uninstall removes the "USB Printer Port (RDC)" registration and `rdcuprmn.dll` when Setup can show both are this package's, and leaves in place anything it cannot show is this package's. This fixes the 0.1.4.0 known limit (issue 0087, design record 0250).
- **RDC USB Tree settings on Windows 95.** The Windows 95 INF writes the driver settings as four-byte binary values, and Tree read only DWORD values, so its settings list was empty there. Tree now reads a four-byte binary as the number wherever every driver that reads the setting accepts it; the few settings whose readers take a DWORD only stay DWORD-only, and Tree writes those as DWORD (design record 0252). This was also so in 0.1.4.0.
- **UAS request size in RDC USB Settings.** `RdcUsbUasMaxRequestKB` is shown and set in the window on Windows 98 SE and ME. Every registry setting the drivers and tools read was audited against its INF default, type, range and Settings row.

### USB controllers

- **Compatible ids on the NT family.** A device that is one whole CDC device takes the compatible ids of its first interface, as Windows' hub names it. Windows 98, ME and systems the driver cannot identify keep the ids they had. `rdcuehci.sys` reports `USB\COMPOSITE` on the NT family only for a device of a single configuration (design record 0251).

### Reporting

- The bug report form on GitHub asks for the Windows version, download folder, install route, controller, USB Tree report, Setup log and the RDCUQUAL probe's output; downloads up to 0.1.4.0 run the plain `RDCUQUAL` command, and this one `QUALREP.BAT`.
- The release cut checks the readme and package texts against the release scope, so a text cannot name a folder or claim a system the scope leaves out (here, USB boot).

### Versions

- The function drivers are those of rdc-usb-function-drivers 0.1.5.0 (pin 70f45ec2). On Windows 98 SE and ME the UAS driver turns each finished piece inline, which removes one deferred hop per piece. In the emulator, read and write throughput rose by 0 to about 16 percent, of the order of the run-to-run spread; there are no times from hardware yet. CDC serial ports bind by the ACM protocol, so an RNDIS control interface is not given to a serial driver. The RNDIS INF is unchanged apart from its version stamp.

## Known issues

- **Windows 98 SE and ME, UAS throughput.** UAS throughput remains a known limit in 0.1.5.0. Earlier Windows 98 SE runs reached about 80 to 90 MB/s. xHCI98 reached about 200 MB/s on the same laptop and drive. The gap is not closed by this release. See [issue 0079](../issues/0079-w98me-uas-throughput.md).
- **Windows 2000, CDC ACM board with an interface association.** A single-configuration board of this kind is named composite by `rdcuehci.sys`, where Windows' own hub keeps it whole. Recorded, not changed (design record 0251).
- **Windows 95 first release with an OHCI controller.** Setup skips the controller ("its INF names none of its ids") and installs nothing for it; the generic OHCI route on the first release of Windows 95 is not there yet.
- The [known issues of 0.1.4.0](release-notes-0.1.4.0.md#known-issues) stand, except its printer monitor item, which this release fixes.
