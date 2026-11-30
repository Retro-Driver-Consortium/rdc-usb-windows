# Windows ME EHCI standby in QEMU

Task 24.6-R. One emulator reading, `sf-g7-standby-me-ehci-rf9`, used a
copy-on-write overlay of the stock Windows ME image
`winme-stock-base.qcow2` (SHA-256
`4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2`).
The fixture used QEMU under TCG with PIIX4 S3 enabled. The USB
topology was an ICH9 EHCI controller (PCI 8086:293A, 00:1d.7) and three
ICH9 UHCI companions (00:1d.0 through 00:1d.2).

The staged package was built from rdc-usb-windows
`e9b0ad520ba8095ea02e5dbe81867367a6e58d47`. The rig ran
`RDCUINST.EXE /ehci /yes` and recorded exit 3 (restart required).
After restart, the controller on `rdcuehci.sys`, its root hub and USB
storage all reported problem 0. The rig verified stick I/O before
requesting standby with PSLEEP and a file held open on the stick.

`SetSystemPowerState(TRUE, FALSE)` returned FALSE with Win32 error
1140 (a system power change vetoed by an application or driver).
PSLEEP tried `SetSuspendState(FALSE, FALSE, FALSE)` and the retained
read passed. QMP stayed in running state and the rig sent no wake.
The successful I/O was while the guest was awake. The Windows Power
Management dialog said that Windows might be configuring a device.
The source of the veto remains unidentified.

The native control (`sf-g7-standby-me-preflight-rf9`) entered S3 and
resumed. It used a byte-identical copy of the base on a different host,
with EHCI and its companions removed, without the package's drivers
installed and without the retained stick. That comparison cannot
attribute the veto to the EHCI driver. An
[earlier reading](rdcuehci-suspend-resume.md) reproduced the same dialog
with the controller disabled and the driver unloaded.
[Issue 0025](../issues/0025-me-fault-at-shut-down-after-refused-standby.md)
records a related shutdown fault.

A diagnostic reading follows after release 1.
