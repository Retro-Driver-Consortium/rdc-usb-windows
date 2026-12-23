# 0091 - Windows 95 OSR2 does not power off after using an xHCI firmware disk

**State.** Open. Seen in QEMU on Windows 95 OSR2 with a USB disk connected at power-on. The cause is undetermined.

## What was read

The task 18.7 storage layout test kit used the 0.1.5.0 x86 `rdcuxhci.sys` (SHA-256 prefix `613fd9e5`), rdc-winwdm 1.2 and QEMU's xHCI model with a StoreJet UAS device attached from power-on. SeaBIOS accessed the drive before Windows started.

- OSR2 did not power off during the 600-second shutdown wait with the disk still attached (`s4r`, `ctl3`), after unplugging it (`s3r`, `l12`), or with Bulk-Only selected (`b1r`). WINWDM finished notifying its stacks and reported its exception segment freed. The screen went black. In `g1r`, processor samples during the stop were in the range `A000:AE4B` to `A000:AEB2`, with interrupts disabled.
- In the single control with no disk, `fd160-uas-95osr2-nd4`, the xHCI driver and root hub started and the guest powered off at both later shutdowns.
- In the single `nm2` control, the disk remained attached at power-on and the function storage driver could not load. The later shutdown still stopped after WINWDM finished.

The stop does not require a running RDC storage driver. The readings did not distinguish firmware behavior from the controller driver's shutdown hand-back (design record 0060, section 18).

## Read again with later kits

The function drivers' UAS rig, rdc-winwdm 1.5, the same QEMU StoreJet device attached from power-on. Each run is a single reading. The rig waited 400 seconds, and its row "a clean shutdown after the unplug" failed in each.

| Run | Kit's `RDCUINST.EXE` (SHA-256 prefix) | Drive before the shutdown | Shutdown |
|---|---|---|---|
| `uwr-ctl018-uas-95osr2` | 0.1.8.0 release (`b91ebfbe`) | UAS, unplugged | not reached |
| `uwr-uas-95osr2-nopull-r3` | 0.2.0.0 kit (`6de03297`) | UAS, left attached | not reached |
| `uwr-uas-95osr2-r5` | 0.2.0.0 kit (`6de03297`) | UAS, unplugged | not reached |
| `uwr-bulk-95osr2-r5` | 0.2.0.0 kit (`6de03297`) | Bulk-Only, unplugged | not reached |
| `u95-uas-95osr2-a1` | 0.2.0.0 kit with a test Setup (`6016d1d3`) | UAS, unplugged | not reached |
| `u95-bulk-95osr2-a1` | 0.2.0.0 kit with a test Setup (`6016d1d3`) | Bulk-Only, unplugged | not reached |

In every one of these runs the start before, with the controller's driver not yet running, powered off. In the two `u95` runs WINWDM's shutdown pass ended with both stacks told and none passed over.

So the stop does not need the unplug, and the 0.1.8.0 kit already has it. These runs add no control without a drive and with the controller's driver running; `nd4` above is still the only one. The cause is still undetermined.
