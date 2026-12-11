# 0091 - Windows 95 OSR2 does not power off after using an xHCI firmware disk

**State.** Open. Seen in QEMU on Windows 95 OSR2 with a USB disk connected at power-on. The cause is undetermined.

## What was read

The task 18.7 storage layout test kit used the 0.1.5.0 x86 `rdcuxhci.sys` (SHA-256 prefix `613fd9e5`), rdc-winwdm 1.2 and QEMU's xHCI model with a StoreJet UAS device attached from power-on. SeaBIOS accessed the drive before Windows started.

- OSR2 did not power off during the 600-second shutdown wait with the disk still attached (`s4r`, `ctl3`), after unplugging it (`s3r`, `l12`), or with Bulk-Only selected (`b1r`). WINWDM finished notifying its stacks and reported its exception segment freed. The screen went black. In `g1r`, processor samples during the stop were in the range `A000:AE4B` to `A000:AEB2`, with interrupts disabled.
- In the single control with no disk, `fd160-uas-95osr2-nd4`, the xHCI driver and root hub started and the guest powered off at both later shutdowns.
- In the single `nm2` control, the disk remained attached at power-on and the function storage driver could not load. The later shutdown still stopped after WINWDM finished.

The stop does not require a running RDC storage driver. The readings did not distinguish firmware behavior from the controller driver's shutdown hand-back (design record 0060, section 18).
