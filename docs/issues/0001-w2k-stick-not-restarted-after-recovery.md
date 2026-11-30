# 0001 - Windows 2000: a USB stick not started again after a controller recovery

**State:** open. Seen on an emulator only (QEMU); not read on a real machine.

## What was observed

On Windows 2000 SP4 in QEMU (11.1.0, TCG, `qemu-xhci` with four USB 2.0 and four USB 3 ports), with the test build (`qemu` flavour) of `rdcuxhci.sys`, a USB stick (`usb-storage`) at SuperSpeed, a keyboard, a mouse and a tablet plugged: one injected Host Controller Event (`RdcUsbQemuInject` set to `0x011C0004` under `HKLM\System\CurrentControlSet\Services\RdcUsb`) is recovered from as designed. The driver's trace shows the event, the reset request, the controller's whole start sequence again, every slot invalidated, the departed PDOs reported and every port reset and enumerated again. The keyboard, mouse and tablet come back with problem 0. The stick does not: its new device node `USB\VID_46F4&PID_0001\RDCUSTICK001` stays at problem 31 ("not started"), and no drive letter comes back in 300 s. In the trace the stick's new PDO is created and receives the PnP queries, but never a start (minor 0) or a select configuration. After a restart the stick works.

## On what, and how often

- Windows 2000 SP4, xHCI98's `vm/t26/win2k-clean.qcow2` as a read-only base, the profile `2000` of `tests/guests/rdcu-nt/run_rdcu.py` with a copy of its scripts changed to set the trigger (`docs/testing/executor-move-io-fields.md`, "The guest readings").
- The stick came back after the injected recovery in 1 run of 12. By image: the images after the executor move's third step began (rdc-usb-windows `beea84f`, rdc-usb-core `e9b02ff`) 1 of 7; the images before it (rdc-usb-windows `e8a83c2`, the reset step; `x86\rdcuxhci.sys` SHA-256 `ab4ad9db2c4b8120c9ddbcbc18fc588e93dcae7ef6c8f562a7e372b16e349f39`) 0 of 3; the images after each of that step's first three commit pairs 0 of 1, 0 of 1 and 0 of 2. With and without a stick unplugged and plugged again before the injection.
- On Windows 7 SP1 x64 with the same scripts and images, the stick came back in 4 of 4 runs.
- So it predates the executor move's third step. Whether it predates the move itself, or the arrival from xHCI98, is not read.

## Not known

Whether it is the driver's order of removal and re-creation of a device PDO on Windows 2000 or that system's own storage stack (USBSTOR, the disk class) refusing the start; whether a real controller failure behaves the same.
