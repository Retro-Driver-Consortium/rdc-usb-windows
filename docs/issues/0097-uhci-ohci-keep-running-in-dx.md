# 0097 - UHCI and OHCI controllers keep running in lower device power states

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: closed, fixed on the branch (core 0.42, record 0110). Limit: the retained resume (registers kept) is read in the host suites only; the standby readings are the lost-state restart. The guest reading of the retained path is issue 0104.

## Known limit (earlier releases)

With rdc-usb-core 0.1.6.0 and earlier, UHCI and OHCI controllers under `rdcuehci.sys`
could continue controller execution, DMA and polling while Windows put the
device in a lower power state. The core's suspend entry for these types
returned `RDCU_E_NOT_SUPPLIED`. This was core request R8.

## What changed

The cores' `RdcuCtlSuspend` stops the schedules, proves the controller's own interrupt mask and the PCI-level mask, suspends the bus and keeps the devices: UHCI by Enter Global Suspend, with no per-port writes, and OHCI by the USBSUSPEND state with PortSuspendStatus set per port. `RdcuCtlResume` restores the registers, resumes the bus (UHCI by Force Global Resume, OHCI through USBRESUME), restarts the schedules and leaves delivery masked for the host to restore at D0. On a UHCI older than PCI 2.3, where PCI Interrupt Disable does not exist, the mask is the controller's own USBINTR and the PCI LEGSUP interrupt route. On successful suspend, the host closes the ISR gate under interrupt exclusion and retains the interrupt object through Dx. At D0 it validates the saved PCI header before core resume and reapplies the line policy after resume succeeds (design record 0023, section 13.11). A controller that the watchdog moved to polling stays polled.

With this, UHCI and OHCI use the interrupt line by default, as EHCI does (design record 0023, section 13.11).

## How it was read

The core's host suites read suspend and resume of both cores against register models. They cover interrupt masking, a failed mask, lost state, controller removal and requests held through sleep. The Windows host suite `test_ehci` reads automatic line selection and drives the host suspend and wake paths with the successful core contract mocked.

Earlier emulator readings observed OHCI line enable and successful USB
stick reads and write/read-back on NT 4.0. A single Windows 95 UHCI
reading also exercised USB stick unplug and replug. See the
[guest test record](../testing/rdcuehci-uhci-ohci-line.md).
Stick removal exercises device removal. These readings did not exercise
removal of the controller with its line live or establish independent
routing on a shared vector.

The shipped INF binds EHCI alone on Windows 98 SE, ME, 2000 and XP.
The Windows 95 and NT 3.1 to 4.0 guest rigs did not exercise a device
power transition on these controllers.

## The standby reading

Emulator reading, Windows XP SP3 on QEMU's pc machine with S3 enabled, the
qemu flavour bound by a test INF to the PIIX3 UHCI (8086:7020) and, in a
second run, to a PCI OHCI (106B:003F). The stick is written and read, the
guest enters standby, the host wakes it with QMP `system_wakeup`, and the
stick's earlier file is read back, a second file is written and read, and
the host compares both files with the stick image. The controller and the
stick are started with problem 0 before and after, and the line is live.
Both runs passed. At the wake the core answered that it had lost the
controller's state, so the driver started the controller again and
enumerated the stick again; this reading is therefore the restart path of
a standby, and the retained suspend and resume of the cores (the controller
resumed with its registers kept) is read in the host suites only. On UHCI
an audio stream (QEMU `usb-audio`, played through Windows' `usbaudio.sys`
and stopped before the standby) ran in a separate run. See the
[guest test record](../testing/rdcuehci-uhci-ohci-line.md).
