# 0113 - rdcuehci.sys and rdcucm.sys do not check the bridges above their controllers

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, for a later release. Found by reading the code; no field report names it.

## What is wrong

A PCI-to-PCI bridge whose Bus Master Enable is clear does not pass the memory requests of the devices behind it. Windows 95's first release leaves the bit as the firmware left it, and Windows NT 3.1 to 4.0 are expected to (design record [0271](../design/0271-host-controller-start-refusals.md), section 4.1). `rdcuxhci.sys` checks the bridges above its controller there and sets the bit, except on NT where it cannot prove processor 0 alone runs, where it notes the bridge and starts anyway. These two drivers neither check nor set it:

- `rdcuehci.sys`, for USB 2.0 and 1.1 controllers;
- `rdcucm.sys`, for the Thunderbolt or USB4 controller. It sets the bit only in its own controller's Command register.

On a real machine such a controller behind such a bridge may start, and then move no data. The driver names no cause. QEMU does not enforce the bit on a bridge, so its readings cannot show this, and no real machine has been read.

## What would fix it

The rule of record 0271, section 4.1. The write of one bridge is a function of a few lines of its own, with no state of the xHCI driver. Around it each driver needs its controller's bus, the walk, its own controller unable to master until the write is done, and a start-failure record or a log line for a bridge that cannot be set. That is more than a few lines in each, so the shared part would be a source file both build, with the walk in it.
