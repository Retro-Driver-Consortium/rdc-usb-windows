# 0049 - Windows 98 SE: Sound Blaster X4 audio fails to start on EHCI

**State:** fixed in this change; the guest reading of the fix is pending.

## Seen

Windows 98 SE ran as a QEMU guest with the ich9-usb-ehci1 controller and a
real Creative Sound Blaster X4 passed through by QEMU's usb-host.
rdcuehci started. The audio function (MI_03) received the device's whole
7-interface configuration. Its driver selected every interface, and
rdcuehci refused the selection with STATUS_INVALID_PARAMETER. Device
Manager reported problem 10 for the audio function.

## Diagnosis and fix

The configuration descriptor path compared the request type with the
direction bit still set, although the callers pass direction separately.
The request therefore reached the device and returned the whole
configuration. The EHCI URB path now answers the standard device request
at index zero with the function's filtered configuration, as described in
[design record 0016](../design/0016-rdcuehci-device-layer.md).
