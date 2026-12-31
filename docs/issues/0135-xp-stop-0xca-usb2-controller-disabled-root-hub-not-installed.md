# 0135 - Windows XP: stop 0xCA when the USB 2.0 controller is disabled before its root hub is installed

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Changed in `rdcuehci.sys` and read in one guest start with the change. 0.2.3.0 has the fault; older releases were not read.

## What was observed

Windows XP SP2 in QEMU, `rdcuehci.sys` installed by Have Disk, a USB stick on the EHCI controller. Windows had not installed the driver's root hub (Device Manager's problem 1: its wizard was cancelled or not answered). The controller was then disabled. Windows stopped with "0x000000CA (0x00000002, address, 0, 0)": a call of the Plug and Play manager got a device object that is no devnode of its own.

- 0.2.3.0: 1 of 1. A later build with only the EHCI start changed: 1 of 1.
- With the change: 1 of 1 without the stop, and the controller started again when it was enabled.
- With the root hub installed, disabling the controller gave no stop.

An installation by Setup installs the root hub, so a user meets this only when that installation is cancelled or fails.

## The cause, by reading the code

The driver finds the stick before Windows installs the root hub, and keeps a device object for it whose parent is the root hub's. Usually the root hub's own function device drops these when it is removed. A root hub that was never installed has none. At the controller's removal the driver deletes the root hub's device object, and the worker's next pass still finds it as the stick's parent and hands it to `IoInvalidateDeviceRelations`.

## The change

`RootHubDrop` in `src/wdm/ehci/rdcu_ehci_pnp.c` drops the devices below the root hub before it deletes its device object.
