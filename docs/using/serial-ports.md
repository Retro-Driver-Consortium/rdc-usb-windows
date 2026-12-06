# USB serial ports

The Windows 95 and Windows NT 3.1 to 4.0 routes described here run on rdc-winwdm 1.2 from 0.1.4.0, with the limits listed in [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md#limits-inherited-from-rdc-winwdm-12).

`rdcuser.sys`, rdc-usb-function-drivers' serial front end, gives USB serial adapters (CDC-ACM devices, and FTDI, Prolific PL2303 and Silicon Labs CP210x bridges) as COM ports on Windows 95 and Windows NT 3.1 to 4.0, where rdc-winwdm loads it (`WINWDM.386` on Windows 95, `WDMHOST.SYS` on NT). It is installed by this package's `winwdm` folder ([Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md)); the installation file `rdcuserw.inf` binds the CDC-ACM class id and the bridges' hardware ids.

On NT each port is the device `\Device\RdcuSerial<n>` named `COM<m>`, the lowest free number from `RdcUsbSerialMinPort`, and its value under `HKEY_LOCAL_MACHINE\HARDWARE\DEVICEMAP\SERIALCOMM`, where terminal programs look for ports. On Windows 95, with `RdcUsbSerialVcomm` 1, each port is a COM port of VCOMM, `COM<m>`, opened by name; without it, nothing is given to the system and the ports are named in the debugger's log alone. A port is opened by one program at a time.

## Settings

`rdcuserw.inf` writes them at their defaults, never over a value already there, and writes `RdcUsbSerialVcomm` 1 on Windows 95 alone; a value that is not there reads as its default. Each is read from the adapter's driver key when the device starts. A value is a `REG_DWORD`, or its four bytes as a binary value; a value outside its range reads as its default.

| Value | Default | Range | What it does |
|---|---|---|---|
| `RdcUsbSerialMinPort` | 3 | 1 to 255 | The lowest COM number a port is given |
| `RdcUsbSerialRxTransfers` | 8 | 1 to 16 | Reads from the adapter kept in flight for each port |
| `RdcUsbSerialRxSize` | 4096 | 64 to 16384 | The bytes of each |
| `RdcUsbSerialVcomm` | none | 1 | Windows 95 only: 1 gives the ports to VCOMM as COM ports; absent or any other value, they are not. Windows NT ignores it, whatever it holds |

On Windows 95 the driver does not yet look at the computer's other COM ports, so a port can be given a number the computer already uses: set `RdcUsbSerialMinPort` above them. On NT the COM number is not kept for an adapter: each arrival takes the lowest free number.
