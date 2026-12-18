# 0104 - A guest reading of the retained suspend and resume of UHCI and OHCI is owed

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open: owed reading, no known defect.

## What is not read

Issue 0097's standby readings (Windows XP on QEMU with S3, the stick on a PIIX3 UHCI and on a PCI OHCI served by `rdcuehci.sys`) ended in the restart path: at the wake the core answered that the controller's state was lost, so the driver started the controller again and enumerated the stick again. The cores' retained suspend and resume, where the controller keeps its registers and the devices are kept, is read in the host suites of rdc-usb-core and rdc-usb-windows only.

## Ways to read it

- An aborted standby: a test filter that fails the system power IRP after the device has gone to D3, so that Windows returns the device to D0 without the platform having removed power.
- A debug request in the qemu flavour that takes the controller from D2 to D0 through the driver's power path, with no system sleep.

Either reading runs on the XP standby rig (`tests/guests/ehci/run_sleep.py`) and checks that the E9 log shows the core's resume answering success with no restart, and that the stick's files read back equal.
