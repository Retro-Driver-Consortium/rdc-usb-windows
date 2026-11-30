# 0057 - Large Brio 100 isochronous URB refused by rdcuehci.sys

**State.** Observed once in an NT 4.0 QEMU guest with WDMHOST and a
physical Logitech Brio 100. The fix is described in
[design record 0016, section 16](../design/0016-rdcuehci-device-layer.md#16-large-isochronous-urbs).
A replay with the fixed driver is owed.

In `avs-brio-nt40-4`, the client's SELECT_INTERFACE for interface 1,
alternate 11, succeeded. IN endpoint 81h had wMaxPacketSize 13FCh and
interval 1. The pipe returned a maximum of 3,060 bytes per packet.
The next isochronous IN URB had flags 05h, 128 packets and a 391,680-byte
buffer. It returned STATUS_INVALID_PARAMETER (C000000Dh) and
USBD_STATUS_INVALID_PARAMETER (80000300h), with zero bytes and the
first packet still NOT_ACCESSED.

The saved `brio-55/runs/avs-brio-nt40-4/debugcon.log` gives the
descriptor, pipe and URB readings at lines 147, 2621-2622 and 2678-2679.
The driver's SHA-256 was
`d9abc2151c112f3813c0d3b5f1dd924341d4983673d5ab491d7b381d8275bbe7`.
The exact build revision of that binary was unrecorded.
