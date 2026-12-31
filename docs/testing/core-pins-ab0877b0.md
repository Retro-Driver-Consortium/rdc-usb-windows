# Windows core pins at ab0877b0

Both Windows core pins select rdc-usb-core commit
`ab0877b0b7f7fbc1d6bc427bc82669e53bcb8aa2` (rdc-usb-core 0.2.7.0), host
contract 0.51. The Own storage VxD uses the xHCI WDM pin. The preceding
pin was [`8695a4d6`](core-pins-8695a4d6.md) (rdc-usb-core 0.2.6.0, contract
0.50). The settings table goes from version 6 to 7: one row more,
`RdcUsbIsoBeforeInterrupt`.

## What changes for Windows

- EHCI, sound behind a USB 2 hub. An isochronous pipe of a full speed device
  takes a microframe in which its hub's transaction translator has room
  (core design record 0126), and one that records may stand beside the
  interrupt pipes of the same translator (record 0129). The queue heads of
  one node of the periodic tree stand in the order of their start-splits
  (record 0130).
- EHCI, a cancel or a close of an isochronous pipe waits only for what it
  took off the schedule (record 0128). A refused isochronous submit takes
  back its own descriptors alone (record 0126).
- EHCI, the start. The memory of the schedules is made before the reset, and
  the ports are taken from the companion controllers right after it, so
  that another driver's hub does not start on them. A start that fails or is
  cancelled gives the ports back, and bus mastering stays off for a
  controller whose reset does not end (record 0040).
- A host can ask for a device's address on its bus to show it (record 0127).

## What the Windows hosts had to change

- `rdcuehci.sys`: design record
  [0294](../design/0294-usb2-hub-audio-host-side.md).
