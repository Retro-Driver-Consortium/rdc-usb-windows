# PCI xHCI hotplug

The retired rdc-usb-core `pcihp-xhci` rig (design record 0059, step 3)
ran a freestanding host for the core's PCI hotplug contract. The guest
placed and started an xHCI below a q35 root port, read a key from a USB
keyboard on it, then stopped and removed the controller through the
slot's attention button and tried the cycle again. The recorded single
emulator run failed 15 of 23 checks with q35 ACPI bridge hotplug enabled.
The old host expected native slot changes. The harness was removed in
rdc-usb-core commit `785d2d94`.

The Windows [guest rig](../../tests/guests/pcihp/README.md) uses
Windows Plug and Play and the q35 ACPI slot. The probe sees the present
devnodes and loaded driver image. The host checks QEMU's PCI tree, the
USB-only keyboard token and the ejection of the PCI function. A second
cycle checks that the slot can be reused after teardown.

The host self-tests cover the cold and empty boot configurations,
including the IDE disk and medium, the guest drive search, the 240-second
CLI boot-wait default, and the order from cold boot through shutdown.
They check the guest batch redirect and the host response to a PnPUtil
refusal marker. A mocked socket
exercises QMP screendump serialization for screen settling and capture.
A simulated clock checks command retry through late acknowledgement or
timeout. The tests also check the probe's state format, PCI tree lookup,
QMP operation order, refusal of a failed add, the USB input route and
rejection of stale removal evidence. The Windows emulator reading is
owed.
