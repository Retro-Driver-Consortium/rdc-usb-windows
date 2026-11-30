# Windows 95 FTDI start faults in the host

State: open; the cause is not established. The Windows 98 FTDI stack remains
outside the older installer's Windows 95 offer.

Single emulator reading on Windows 95 OSR2, qemu-xhci and usb-serial
0403:6001, under rdc-winwdm. The unchanged ftserial.sys 1.9.6.1 image maps
with 86 imports and zero missing. DriverEntry and AddDevice return success.
During start, after URB function 0000000B, the host reports an unhandled
access fault and KeBugCheckEx 0000001E C0000005 00000000 00000000 00000000.
The desktop stops responding before the application runs; the USB serial
sink is empty. This is not evidence of a missing import or a working port.

The host and driver image hashes, original INF dependencies, reproduction
and the separate incomplete wizard attempt are in
[the test record](../testing/older-external-drivers.md). Record 0083 bounds
what the installer offers. No host implementation is changed here.
