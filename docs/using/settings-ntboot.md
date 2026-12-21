# Settings of the driver disk's boot piece for Windows NT

The `noboot` download carries no `BOOT` folder, no installed-system converter and no driver disk for Windows NT 3.1 to 4.0. The driver-disk settings in the first section apply to Windows NT 3.1 to 4.0 under rdc-winwdm in builds that carry `BOOT`.

The download includes `txtsetup.oem` in `nt-x86` and `nt-x64` for [the F6 floppy for Windows 2000, XP and Server 2003](integration.md#the-f6-floppy).

The driver disk for Windows NT's Setup under rdc-winwdm (`install-winwdm.md`, "Installing Windows NT from the driver disk") installs a small driver of its own, `rdcuboot.sys`, as the service `rdcuboot`. It reads two settings and keeps one record, all under `HKLM\SYSTEM\CurrentControlSet\Services\rdcuboot\Parameters`. Setup writes the settings from the disk. When the Parameters key is present on NT, the Tree offers both controls in Settings and /set. Both reports include the pending marker.

| Value | What it sets | Default when absent |
|---|---|---|
| `RdcUsbLendKeyboard` | `1` lets a USB keyboard type during the text-mode part of Windows NT's Setup, through the PS/2 keyboard's connection to Windows; `0` never does | `1` |
| `RdcUsbBootLateWaitS` | Seconds after the initial host step at a boot start to wait for system files and the host before asking it once more to load drivers; `0` disables this request; Tree accepts `0` through `3600`. Larger stored DWORDs use `3600`. Polls are 500 ms apart; synchronous system calls can take longer. Wrong-type and wrong-size values use the default | `300` |
| `RdcUsbBootKeysPending` | Not a setting: written by `rdcuboot.sys` while it writes the hosted drivers' keys at a system's start, and removed once all of them are written, so that a start that stopped part way is finished at the next start; the installer removes it too. Do not write it by hand | none |

## How the boot piece detects a late start

The boot piece recognizes text-mode Setup on NT 3.5 through 4.0 by
the Windows-owned `Services\Setupdd` key under the current control
set. If the key is absent, an available system driver directory or
a published keyboard mapping also identifies a late start. The
mapping covers NT 3.1 Setup when a keyboard port has connected.

The keyboard class driver publishes the volatile mapping as the
`\Device\KeyboardClass0` value under
`HKLM\HARDWARE\DEVICEMAP\KEYBOARDCLASS`. A late start with the
mapping can lend the keyboard connection. A late start identified
by Setupdd or the directory can write the hosted keys and load
WDMHOST.SYS even if the mapping is absent.

When all three signals are absent, the piece takes its boot path
and allows the host's own boot service to start. An unexpected
Setupdd lookup failure, or a directory or mapping failure when
Setupdd is absent and neither probe establishes a late start,
leaves the start unknown. The piece then skips the hosted key
write, loading an absent host and keyboard lending.

## Native NT 3.1 to 4.0 boot services

The installed-system converter refuses NT 3.1, 3.5, 3.51 and 4.0.
It checks the Windows disk identity and explains where the
controller or storage-port check stops. The supplied WDMHOST does
not provide the controller inventory. The USB-system upgrade
guard still applies when the controller and storage port can be
verified.

The settings below describe the hosted planner's recipe. The driver
disk described above is a separate Windows Setup route.

Paths in the recipe are relative to each selected
`HKLM\SYSTEM\ControlSetNNN`. The converter reads `HKLM\SYSTEM\Select`
and resolves `Current` and `Default` to concrete control sets.
It preserves other sets, including a separate LastKnownGood set, and
refuses ambiguous choices.

| Key | Values in the hosted boot plan |
|---|---|
| `Services\WDMHOST` and `Services\rdcuboot` | `Type=1`, `Start=0`, `ErrorControl=1` (DWORDs), `Group` = `SCSI miniport` and `ImagePath` naming each native image under `System32\drivers` |
| `Services\WDMHOST` | `BootQuietMs=4000` for the quiet period, `BootWaitMs=10000` for the total initial wait, and `BootDiskWaitMs=25000` for the hosted USB storage start. All are DWORDs in milliseconds |
| `Services\WDMHOST\Drivers` | Hosted driver keys, `ImagePath`, `HardwareIds` and driver parameters from the verified provider's generated inventory and its input INFs. WDMHOST loads them |
| `Services\rdcuboot\Parameters` | `RdcUsbLendKeyboard=1` and `RdcUsbBootLateWaitS=300` (DWORDs). The pending marker described above is cleared only after the hosted keys are durable |
| `Services\Kbdclass\Parameters` and `Services\Mouclass\Parameters` | `ConnectMultiplePorts=1` (DWORD) so the class driver can connect to multiple ports |

The hosted plan gives native boot-start services to WDMHOST and
rdcuboot alone. It stages the exact provider-carried hosted images for
later file-backed loading by WDMHOST and uses no CriticalDeviceDatabase.

## Native 2000, XP and Server 2003

For 2000, XP and Server 2003 x86, the converter sets `Start=0` and
`Type=1` (DWORDs) for `rdcuxhci`, `rdcuhlpr` and `USBSTOR` in each
selected control set. It uses the matching INF, OEM and installed
service templates for `ImagePath`, `ErrorControl`, `Group` and
`DependOnService` as applicable. The converter uses the installed
Windows hub and storage files and leaves the startup settings of
external Windows hub services and unrelated disk and partition
services alone. Keep USBSTOR at boot start across later device
reconfiguration, including graphical Setup. The xHCI driver retains
that start setting when it can identify the system disk behind its
own USBSTOR path.

Under `Control\CriticalDeviceDatabase` the converter writes `Service`
and `ClassGUID` (strings) for the selected PCI controller's hardware
IDs, the RDC xHCI root and hub IDs, and compatible IDs from the
installed USBSTOR INF. Backslashes in the IDs become number signs.
A matching entry owned by another stack causes refusal.

On XP x64 and Server 2003 x64, the native worker uses the xHCI and
USBSTOR services. It checks the installed amd64 boot dependencies
and USBSTOR INF. The effective USBSTOR template must agree in the
Current and Default control sets. When USBSTOR is installed, the
converter preserves its load-order group. A missing service uses
the checked INF template. An RDC helper service or driver file causes
refusal.

## Windows 98 SE and ME

The installed-system converter refuses 98 SE and ME. The following
describes the Own VxD planner's recipe.

The plan puts `StaticVxD` (the string `RDCUMSBV.VXD`) and `Start`
(a binary value of 1 byte, set to 0) under
`HKLM\System\CurrentControlSet\Services\VxD\RDCUMSBV` and stages the
image in `%windir%\SYSTEM`. The plan can replace a single owned `device=`
line in the `[386Enh]` section of `SYSTEM.INI` with the static
registry load. Unowned or duplicate loading entries cause refusal.
For each function that changes hands, the plan records the prior
`Driver` binding, `ConfigFlags` and the INF material needed to give
it back. The selected controller and its companion group move together.
The boot INF stays in the boot folder.

## The converter undo record

`%windir%\RDCUBAK\BOOT.RST` holds the versioned, checksummed
undo record. `RDCUBAK\FILES` holds the numbered file backups.
`HKLM\Software\RdcUsb\Boot` holds the `Record` value
(`REG_BINARY`), a full registry copy of the undo record. Keep these
records intact. The record includes the format version, volume
identity, transaction ID, plan hash, restore checksum and progress.
Every operation records its concrete path, old and new registry types
and bytes or absence, created-key ownership, or the file hashes,
attributes and backup names as applicable. It also records the Boot
key's initial absence.

The converter flushes and reads back intent and progress around each
change. Recovery restores whole values, including lists and malformed
old data, where the current state matches the recorded operation. It
keeps the material needed to resume interrupted work and preserves
later foreign changes. On completion it removes the mirror last and
keeps the closed restore file. See
[the recovery steps](boot-usb.md#recover-or-undo).
