# 0097 - UHCI and OHCI controllers keep running in lower device power states

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, for after release 0.1.8.0. The controller keeps running as in earlier releases.

## Known limit

With the current rdc-usb-core, UHCI and OHCI controllers under `rdcuehci.sys`
can continue controller execution, DMA and polling while Windows puts the
device in a lower power state. The core's suspend entry for these types
returns `RDCU_E_NOT_SUPPLIED`. This is the limit tracked by core request R8.

If a handler is connected, the host requests delivery NONE while the
handler is eligible. Under contract 0.41, `RDCU_OK` proves the mask and
`RDCU_E_GONE` means the core marked the controller gone or retired.
Either permits the host to disconnect and drain the handler. An
unproven mask leaves the handler connected while the device power
request goes down. Draining a disconnected handler only establishes
that the host handler has returned. At D0, the host checks the saved
PCI BAR and Command before restoring delivery to a retained controller.

On a UHCI controller older than PCI 2.3, if the driver cannot mask its interrupt before low power, the driver logs it and the controller's interrupt line may fire with no handler until the device returns to full power.

## What is needed

Core request R8 calls for UHCI and OHCI implementations of
`RdcuCtlSuspend` and `RdcuCtlResume`.
