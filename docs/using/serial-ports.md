# USB serial ports

The Windows 95 route described here runs on rdc-winwdm 1.6 or later and the Windows NT 3.1 to 4.0 route on 1.5 or later, with the limits listed in [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md#limits-inherited-from-rdc-winwdm).

On Windows 95 and Windows NT 3.1 to 4.0, rdc-winwdm loads `rdcuser.sys` (through `WINWDM.386` on Windows 95, `WDMHOST.SYS` on NT). It gives COM ports to CDC-ACM devices and to FTDI, Prolific PL2303, Silicon Labs CP210x, CH340/CH341, MCT U232, Belkin and Peracom, ARK3116, OTi6858, Fintek F81232, MosChip and Exar bridges.

On Windows 95, USB serial ports need rdc-winwdm 1.6 or later.
With an earlier version, Setup installs the rest and leaves USB serial as it is.
To update an adapter of an earlier release, install rdc-winwdm 1.6 or later,
restart, and run Setup again.

On Windows 95, the set in `USBDRV\serial\95` contains `rdcuserw.inf`,
`rdcuser.sys` and `rdcusrpd.vxd`. Install it with Setup, which puts the two
drivers in place before Windows finds the adapter.
On the first release of Windows 95, answer the
[New Hardware Found boxes](install-winwdm.md#first-release-the-new-hardware-found-boxes).

On Windows NT 3.1 to 4.0, the set in `USBDRV\serial\nt3-4` contains
`rdcuserw.inf` and `rdcuser.sys`.

On Windows 98 first edition, Windows 98 Second Edition and ME, Setup
offers the serial driver as a Class driver. The Have Disk set in
`USBDRV\serial\98-me` contains `rdcuser9.inf`, `rdcuser.sys` and
`rdcusrpd.vxd`. Windows copies the VxD to its SYSTEM folder.

On Windows 95, 98 and ME, Windows installs each serial port under
**Ports (COM & LPT)** in Device Manager. VCOMM loads the VxD when a program opens
the port. Win32 and Win16 programs open the port by its COM name through
VCOMM.

A port keeps its assigned COM number when that number is still free for
it. For a new assignment the driver uses the lowest available number from
`RdcUsbSerialMinPort`, skipping names already assigned to the computer's
own ports and other devices.

On Windows NT 3.1 to 4.0 the driver keeps each adapter's COM number in
the registry key
`HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\WDMHOST\RdcUsbSerialPorts`.
Setup's uninstall removes the key with the serial driver. It keeps the
key when its install record is missing, and on a system installed from
the RDC USB driver disk. On Windows 2000 and later Windows keeps the
numbers with the ports. When Setup withdraws the serial driver it installed, at
uninstall or after you untick USB serial ports, it also removes the key
`Services\rdcuser\RdcUsbSerialPorts`, if there is one. The
key stays while a device is still installed with the serial driver, while
Setup keeps its record of the driver, and where Setup did not install the
driver.

On Windows NT 3.1 to 4.0 an adapter the driver can recognize again keeps its COM number while that number is free. Any other port gets the lowest free COM number starting at `RdcUsbSerialMinPort`; a number kept for an absent adapter is not free. The port is the device `\Device\RdcuSerial<n>` named `COM<m>`. It has a value under `HKEY_LOCAL_MACHINE\HARDWARE\DEVICEMAP\SERIALCOMM`, where terminal programs look for ports.

On Windows 95, with `RdcUsbSerialVcomm` 1, each port is a COM port of VCOMM, `COM<m>`, opened by name. With any other value or with the setting absent, nothing is given to the system and the ports are named in the debugger's log alone.

One program can open a port at a time.

On Windows 98 and Me, uninstall keeps the serial INF copy and its .PNF in
`INF\OTHER` when Setup cannot prove it placed the copy. This includes a
0.1.9.0 Have Disk install and any copy with the stand-alone kit's bytes.
Setup keeps `rdcuser.sys` when no install record or Have Disk list proves
it placed the file. On Windows 95, a by-name uninstall keeps
`rdcuser.sys` while the stand-alone port driver is present. Delete these
files by hand only if the stand-alone serial kit is not installed.

## Windows 2000 and 32-bit Windows XP

In Device Manager, the adapter appears under **Multi-port serial adapters**
and each port appears under **Ports (COM & LPT)**. The Have Disk folder is
`USBDRV\serial\nt-x86`. Keep `rdcuser2.inf`, `rdcuserc.inf` and
`rdcuser.sys` together in that folder.

Setup stages `rdcuserc.inf` when USB serial ports is ticked on the function
drivers page (a Class driver, ticked on a first install) or `/drv:rdcuser`
is given. A new adapter needs Have Disk.

To install an adapter:

1. Use Have Disk with `rdcuser2.inf` for the adapter. Choose the listed model
   for a matching MosChip-family adapter (USB IDs 9710:7843, 0557:2011,
   0557:7820 or 110A:2210). For other bridges, choose **USB serial bridge
   (manual selection) (RDC)**.
2. Windows can then open the **Found New Hardware Wizard** for each COM port,
   **USB Serial Port (RDC)**. If it opens, the port works after you finish
   its wizard.
   On Windows XP, choose **No, not this time** and click **Next**.
3. Leave **Install the software automatically** selected and click **Next**.
   If you did not use Setup, choose **Install from a list or specific
   location** and give the same folder, for `rdcuserc.inf`.
4. At the Windows Logo message, click **Continue Anyway**.
5. Click **Finish**.

When upgrading from 0.1.9.0, Setup moves a recognised adapter to the new
class. A restart may be needed. Windows can then open the same wizard for
each COM port, during Setup, after it or after the restart. Setup does not
wait for it. Answer it from step 2. At the upgrade, each port takes the lowest
free COM number starting at `RdcUsbSerialMinPort`, usually the one it had,
and saves it for the adapter. Check the COM number in Device Manager.

CDC-ACM devices use Windows' own `usbser.sys` through `rdcucdc.inf`.

## Windows XP x64 and 64-bit Windows Vista and 7

The Have Disk folder is `USBDRV\serial\nt-x64`. Keep `rdcuser2.inf`,
`rdcuserc.inf`, `rdcuser.sys` and `rdcuser.cat` together in that folder.
Setup offers and stages the set as on 32-bit Windows XP, and the steps to
install an adapter are the same. On 64-bit Windows Vista and 7 the driver
needs Test Mode, and Setup trusts its certificate as for the other signed
drivers (see [Installing](install.md#secure-boot)). If the Windows Security
message appears, choose **Install this driver software anyway**.

## Settings

`rdcuserw.inf` writes them at their defaults, never over a value already there, and writes `RdcUsbSerialVcomm` 1 on Windows 95. On Windows 98 first edition, Windows 98 Second Edition and ME, `rdcuser9.inf` writes the same defaults and sets `RdcUsbSerialVcomm` to 1; a value that is not there reads as its default. Each is read from the adapter's driver key when the device starts. A value is a `REG_DWORD`, or its four bytes as a binary value; a value outside its range reads as its default.

On Windows 2000 and later, `rdcuser2.inf` writes the three port number and
receive settings, preserving existing values.

| Value | Default | Range | What it does |
|---|---|---|---|
| `RdcUsbSerialMinPort` | 3 | 1 to 255 | The lowest COM number a port is given |
| `RdcUsbSerialRxTransfers` | 8 | 1 to 16 | Reads from the adapter kept in flight for each port. OTi6858 and MCT U232 adapters always have one read of one USB packet and ignore this value. |
| `RdcUsbSerialRxSize` | 4096 | 64 to 16384 | The bytes of each, and the memory set aside for each, rounded down to whole USB packets and at least one. A CDC-ACM device's reads are always one USB packet long, and on Windows 95, 98 and ME so are those of every adapter except an FTDI one; those ports set aside one USB packet a read and ignore this value. OTi6858 and MCT U232 adapters always have one read of one USB packet and ignore this value. |
| `RdcUsbSerialVcomm` | none | 1 | On Windows 95, Windows 98 first edition, Windows 98 Second Edition and ME, 1 gives the ports to VCOMM as COM ports; absent or any other value, they are not. Windows NT ignores it, whatever it holds |
