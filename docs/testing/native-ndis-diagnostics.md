# Native NDIS startup diagnostics

These registry outputs are described in [design record 0267](../design/0267-native-ndis-usb4-networking.md).

The native NT 3.50, 3.51 and 4.0 QEMU image records the last completed
Initialize call as DWORDs under
`SYSTEM\CurrentControlSet\Services\rdcunet\Parameters`. The service key is
shared across adapter instances. The release image omits this recording.

| Value | What it records |
|---|---|
| `RdcUsbQemuSvcLastInitStatus` | Returned NDIS status |
| `RdcUsbQemuSvcLastInitExit` | 1 media, 2 adapter allocation, 3 core or lookup creation, 4 attach timeout, 5 success |
| `RdcUsbQemuSvcLastInitStartMs` | Kernel uptime in milliseconds at Initialize entry |
| `RdcUsbQemuSvcLastInitEndMs` | Kernel uptime in milliseconds after cleanup and before registry writes |
| `RdcUsbQemuSvcLastInitWaitSec` | Effective attach wait in seconds, or the default (10 seconds) if Initialize exits before reading the wait setting |
| `RdcUsbQemuSvcLastInitCount` | Initialize call sequence since the driver image loaded |
| `RdcUsbQemuSvcLastInitTableMs` | Milliseconds from entry to the first usable table, zero if not reached |
| `RdcUsbQemuSvcLastInitMacMs` | Milliseconds from entry to the first nonzero station address, zero if not reached |
| `RdcUsbQemuSvcLastInitOpen` | Last published CM Open status during the attach wait, zero for success or before any result |
| `RdcUsbQemuDrvEntryCount` | DriverEntry call count since the driver image loaded |
| `RdcUsbQemuDrvWrapperNull` | 1 if wrapper initialization returned a null handle, 0 otherwise |
| `RdcUsbQemuDrvRegStatus` | Status returned by NdisMRegisterMiniport when called |
| `RdcUsbQemuInitEnterCount` | Initialize call count on entry since the driver image loaded |

The rig's `DRVMARK.TXT` already reads the service-key values, including
`RdcUsbQemuSvcLastInit*`. The former per-instance `RdcUsbQemuLastInit*`
values queried for `INITREC.TXT` and the service-key
`RdcUsbQemuLastInitWriteStatus` value have been retired. Clear old
diagnostic values before a diagnostic boot to distinguish fresh records
from surviving values.
