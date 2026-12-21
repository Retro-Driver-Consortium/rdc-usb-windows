# Booting Windows from a USB disk

The `noboot` download carries no `BOOT` folder, no installed-system
converter and no driver disk for Windows NT 3.1 to 4.0. The steps
below apply to builds that carry `BOOT`.

The download carries `txtsetup.oem` in `nt-x86` and `nt-x64` for
[the F6 floppy](integration.md#the-f6-floppy) for Windows 2000, XP and
Server 2003.

Extract the package that carries `BOOT`, including `SHA256.TXT`. The
`BOOT` folder contains the packaged `README.TXT`, the Setup drivers
in `SETUP-NT`, ready floppy images in `IMAGES` and the NT converter in
`CONVERT`. Use the ordinary driver folders for a normal installation.

Windows Setup driver media and conversion of a running Windows are
separate operations. In the installer, use the Boot from USB choices on
Components, or on the Boot from USB page after ticking
**Show advanced settings**.

For Setup media, choose **Create a Setup driver
disk** and select the target system. For an eligible
running Windows, choose the conversion operation. You can also use
the packaged media, the media scripts or the direct converter described
below.

The download carries no USB system-disk boot components for Windows 98
first edition, 98 SE or ME.

## Prepare Setup media

| Target Windows | Folder under `BOOT\SETUP-NT` | Ready image under `BOOT\IMAGES` |
|---|---|---|
| NT 3.1 | `NT31` | `RDCUNT31.IMG` |
| NT 3.5 and 3.51 | `NT35` | `RDCUNT35.IMG` |
| NT 4.0 | `NT4` | `RDCUNT4.IMG` |
| NT 3.1 (xHCI) | `NT31X` | `RDCUN31X.IMG` |
| NT 3.5 and 3.51 (xHCI) | `NT35X` | `RDCUN35X.IMG` |
| NT 4.0 (xHCI) | `NT4X` | `RDCUNT4X.IMG` |
| 2000 x86 | `X86` | `RDCU2K.IMG` |
| XP x86 | `X86` | `RDCUXP.IMG` |
| Server 2003 x86 | `X86` | `RDCU2003.IMG` |
| XP x64 and Server 2003 x64 | `X64` | `RDCUX64.IMG` |

Each NT Setup set includes mass storage and USB keyboard and mouse
support. Look in `BOOT\IMAGES\NTSETUP.TXT` for image availability.

Each ready image is 1.44 MB (1,474,560 bytes). Use a physical floppy or mount the ready image as a virtual floppy
when Windows Setup needs drive A:. Keep `TXTSETUP.OEM` at the root of
the medium Windows Setup reads. A stick folder can carry the files to
another machine or an integration tool.

- **2000, XP and Server 2003 x86.** After F6 and S, the ready disk
  offers **RDC USB 3 Controller (32-bit Windows 2000/XP)** for
  controller-only Setup. For a USB system install, use the repository's
  media script with the exact target CD's `I386` folder, then choose
  **RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)**.
  Keep USBSTOR at boot start through graphical Setup and later device
  reconfiguration. See [F6 and integrated media](integration.md#setup-media-in-builds-that-carry-boot)
  for the script command and Setup steps.
- **XP x64 and Server 2003 x64.** Use the X64 disk and choose
  **RDC USB 3 Controller (Windows XP x64)** after F6 and S. Windows
  determines whether it accepts the driver under its signature policy.
- **98 SE and ME.** These systems have no F6 media.

For Windows NT 3.1 to 4.0 under rdc-winwdm, see the [older NT driver disk instructions](install-winwdm.md#installing-windows-nt-from-the-driver-disk).

The X86 catalog is unsigned. A locally assembled full
X86 folder has an unsigned catalog for the exact local files, including
the CD inputs. X64 Setup media are unsigned unless built with explicit
test signing. Catalog membership and Windows signature trust are
separate checks.

## Prepare the installed system

The converter can prepare an installed Windows 2000, XP or
Server 2003 x86 system, or an XP x64 or Server 2003 x64 system, with
an eligible xHCI controller.

| Installed Windows | Conversion availability |
|---|---|
| 2000, XP and Server 2003 x86 | Direct converter, subject to its preflight checks |
| XP x64 and Server 2003 x64 | Native amd64 worker, started directly or through the launcher |
| 98 SE and ME | Conversion and preview are refused |

On x64 the worker checks the installed amd64 boot dependencies, the
USBSTOR INF and the effective USBSTOR settings in both selected control
sets. It also checks the xHCI package's boot recipe and USBSTOR retention
support.

Windows 3.x, Itanium,
other NT architectures and Vista through Windows 10 have no conversion
route in this package.

1. Start the Windows you want to convert by its current path and run
   as an administrator. Keep a separate way to start this Windows and
   separate media for its recovery files. You supply the firmware boot
   path, disk layout and boot loader. The converter leaves the
   partition table, MBR, boot sector, `BOOT.INI` and drive letters alone.
2. From the extracted package that carries `BOOT`, run `BOOT\CONVERT\RDCUBOOT.EXE /list`.
   If several controllers qualify, specify one by PCI
   bus:device.function, for example `/controller:00:1d.0`. The disk
   shown is the disk containing the running Windows volume. The
   controller shown is the selected present PCI controller. The
   converter does not inspect a destination USB disk or trace its USB
   connection. Review the sources, hashes, file copies and registry
   changes. The converter checks the family manifest, download sums,
   NT catalog membership and installed Windows dependencies.
3. Run the same command with `/convert` in place of `/list`.
   Windows may stop before logon if the USB boot path fails. Check the
   plan again before consenting. The interactive answer defaults to No.
   A changed plan requires fresh consent, and the unattended run
   refuses it. Copy the complete `%windir%\RDCUBAK` directory to
   separate recovery media before moving the disk. Restart yourself
   when ready. Connect the USB disk before starting Windows from it.

Native conversion requires xHCI and the installed Windows hub and
storage files. It sets the xHCI and USBSTOR services to boot start on
both architectures. On x86 it also sets the helper to boot start.
It leaves external Windows hub service startup settings alone. See [boot registry settings](settings-ntboot.md#native-2000-xp-and-server-2003).

Ambiguous controllers, missing or changed sources, unreadable keys,
insufficient backup space and foreign driver, service or filter ownership
can cause refusal. An identical completed conversion requires no changes.
A changed conversion needs inspection with `/list` and recovery with
`/restore` where applicable. Ordinary driver installation, updating and
uninstall are separate operations.

## Recover or undo

These steps apply to conversions that created a restore record on
Windows 2000, XP or Server 2003 x86, or XP x64 or Server 2003 x64.

1. Start the same Windows using the saved non-USB path before
   withdrawing any USB boot driver. If Windows cannot start, use
   that version's recovery facilities to regain the saved boot path.
   The converter operates on the running Windows.
2. Use `BOOT\CONVERT\RDCUBOOT.EXE` on x86 or
   `BOOT\CONVERT\X64\RDCUBOOT.EXE` on x64. Run `/restore /list` to
   see the reverse plan and `/restore` to confirm it. Keep the executable
   with the restore record and backups. Restore reads these records
   without the conversion source files, family manifest or download
   sums. Resume an interrupted conversion or restore with `/restore`.
3. Keep `BOOT.RST` and its `FILES` directory together. The tool
   checks the file and registry copies against the Windows volume and
   transaction. If one is unreadable it can use the other verified
   copy and reports which it chose. Conflicting records cause refusal.
4. Restore reverses changes in dependency order, preserving needed boot
   files until service and binding restoration is durable. It checks
   current values and files against the recorded conversion before
   restoring old bytes, attributes, types, data and absence. It removes
   only objects the transaction created and leaves later edits in place.
   If undo is incomplete, keep all recovery material and address the
   reported conflict before resuming. A completed restore leaves the
   closed `BOOT.RST` and removes the registry mirror last. If a later
   conversion archives the closed record, it reports the new recovery
   directory under `%windir%\RDCBnnnn`.

See [switches and exit codes](install-unattended.md#boot-from-usb-switches)
and [the boot registry and undo record](settings-ntboot.md#the-converter-undo-record).
