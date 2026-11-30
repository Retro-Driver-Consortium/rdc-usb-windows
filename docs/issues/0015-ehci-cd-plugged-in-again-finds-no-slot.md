# 0015 - A CD plugged in again on EHCI finds no disk slot

**State:** open, diagnosed from the code (not reproduced): not EHCI's. The CD plugged in again was a new device to the storage class, its identity changed by the port it was plugged into, and a CD that took its slot before the slot table was frozen leaves that slot with its type not fixed, which a device that is not a disk is then refused (below, "Diagnosed from the code"). The fix belongs to rdc-usb-class-drivers' slot layer; not fixed.

## What was observed

`docs/testing/rdcu-nt-cd-refusals.md`: on NT 4.0 SP1 with EHCI, the USB CD was pulled (`device_del`) and a new device on the same ISO plugged in on root port 4 (it had been on root port 3), with the image before and the one after rdc-usb-class-drivers `a5592e7`. The driver logged "msc 2 lun 0: no free disk slot (RdcUsbStorageMaxDisks=4)" and the CD got no slot and no letter. The same step on UHCI (hub port 2, the port it had) gave the CD its slot again, on NT 4.0 SP1 and NT 3.51. The difference between UHCI and EHCI is unexplained.

## Hypothesis

Probably slot eligibility or identity, not a leak. In rdc-usb-class-drivers `a5592e7`, `src/storage/rdcumsco.c` (lines 2404 to 2499): a new unit is first matched to a slot by identity; failing that, once the slot table is frozen, the allocation skips a slot whose fixed type differs from the device's and a slot whose type is not yet fixed when the device is not a disk (lines 2417, 2420, 2445). The replacement device here has a different QEMU backend id (`cdhot`, not `stick`, `cdread.py` line 130) and a different port, so it may not match the slot the first one left, and that slot, or every slot, may then be unavailable to a non-disk device (its type fixed as something else, or not fixed). The three placeholder slots are disks.

## Diagnosed from the code

Read in rdc-usb-class-drivers at `c7a00876` (where the allocation now lives, `src/basic/storage/rdcumssl.c`, `RdcuMsUnitArrived`, lines 1009 to 1057, and `UsbScsiFreeze`, lines 860 to 866), in this repository's `tests/guests/nt/helper/cdread.py` and in QEMU 11.1.0's `hw/usb/desc.c` (a copy kept under the scratch of an earlier reading, SHA-256 `f5a5824f3dbe7de7c30a1042fcb423f93c687aab2dd75b0b838d69100d26e7cc`). Nothing was run.

- **The identity changed with the port.** A unit's identity is its device descriptor's vendor, product and release numbers and its serial number string (`rdcumsco.c`, `ReadIdentity`, lines 2190 to 2203). QEMU's `usb-storage` given no `serial` property makes its serial number from the controller's device path and the port's path (`usb_desc_create_serial`, `desc.c` lines 554 to 576). `cdread.py` plugs the new CD in with no `serial` (lines 149 and 150) at `cd_port`: port 4 on EHCI, where the first CD was on port 3, and hub port 2.2 on UHCI, where it had been (lines 70 and 71, and the testing record's "on root port 3 on EHCI"). So on UHCI the new CD had the old one's identity and took its slot by it; on EHCI it did not.
- **No other slot takes a CD.** Without a match by identity, once the table is frozen a slot whose type is not fixed is refused to a unit that is not a disk (line 1033), and a slot's type is fixed only when a unit is placed in it after the freeze (lines 1051 to 1055); the freeze itself fixes nothing (lines 860 to 866). The first CD was present from the start and so, by this reading, was placed before the freeze: its slot kept the CD's type, not fixed, and the three placeholder slots had no type fixed either. Every slot was then refused to the new CD: "no free disk slot".
- **So the difference is the port, not the controller.** On EHCI with the new CD on port 3, or with the same `serial` given each time, it would be expected to find the old slot; on UHCI on another port it would be expected to fail as EHCI did. Neither was read.

What the slot layer should do is that repository's decision. A candidate: the freeze fixes the type of every slot a unit already holds, as the system's own class drivers saw it at their scan, so that a later unit of the same kind may take it. Not written here: the code is rdc-usb-class-drivers'.

## What to log next time

At the allocation, for each of the four slots: its identity, whether it is present (`Present`), whether its type is fixed (`TypeFixed`) and what the type is, whether the table is frozen, and the detach state after the removal; and the identity the new unit offered. Then the same step on EHCI with the new device on the port the first had and with the backend id the first had, and on UHCI on a different port, to see which of the two differences decides it.
