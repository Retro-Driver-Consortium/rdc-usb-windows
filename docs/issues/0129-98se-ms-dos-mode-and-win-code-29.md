# 0129 - Windows 98 SE: MS-DOS mode, then WIN: every USB controller Code 29

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Field report, release 0.1.9.0, Panasonic CF-31. Reproduced in guests with 0.1.9.0 and 0.2.3.0, caused by this package's drivers, and changed for 0.2.4.0. Not read on the reporter's PC. The report gives no problem code.

## What was reported

After "Restart in MS-DOS mode", `WIN` starts Windows again and every USB controller has an exclamation mark in Device Manager.

## What was read

QEMU, TCG, Windows 98 SE without ACPI. Two EHCI controllers without companions (8086:1C2D at 00:1a.0, 8086:1C26 at 00:1d.0) and one xHCI. Each function has the PCI power management capability with D0 and D3hot. **An altered model:** a function that goes from D3hot to D0 is reset, its addresses, its Command register and its interrupt line included. That a real controller does this is an assumption: no datasheet was opened for it, and no PC was read. One run for each cell.

| Driver | At the DOS prompt | After WIN | After EXIT |
|---|---|---|---|
| release 0.1.9.0 | D3, addresses 0, decoding and bus mastering off | all Code 29 | all Code 29 |
| release 0.2.3.0, with `RDCUPFW.VXD` | the same | all Code 29 | all Code 29 |
| Windows' own UHCD on a UHCI, nothing else installed | D0, all unchanged | no problem | no problem |
| NUSB 3.3, an EHCI and three UHCI (another 98 SE disk) | D0, all unchanged | no problem | no problem |

A plain Restart from the Windows with the fault brought all three controllers back (0.2.3.0, once), and so did a cold start (0.1.9.0, once).

## Cause

At the shutdown both drivers stopped the controller, gave it back to the firmware, and asked Windows for the device power state D3 with `PoRequestPowerIrp`. When that request completes, Windows' PCI driver writes 0100h to the Command register, 0 to all address registers and D3hot. That the writes come from `PCI.VXD` is taken from its strings around the writing code in memory. They came inside the driver's own `IoCompleteRequest`, with the request not passed down at all, in a test driver made for that. So the request itself is the cause, not its path.

MS-DOS mode and the Windows start after it come without a pass of the firmware. Windows finds no address and wakes the function; one that is reset by that has no interrupt line either, and Windows disables it: Code 29. `RDCUPFW.VXD` cannot help, since the address register holds nothing.

**Which PCs.** Only a controller that has the power management capability, and the Code 29 only one that loses its registers from D3hot to D0. A controller that keeps them was not read; it too has lost its address at the prompt.

## The change

On Windows 95, 98 and ME `rdcuxhci.sys` and `rdcuehci.sys` ask for no device D3 at the shutdown (`RdcuS5NoDevice`, `RdcuEhciShutNoDevice`). They stop the controller and give it back as before, and the function stays in D0, as Windows' own drivers leave theirs. An xHCI whose halt is not proved has its bus mastering switched off by the driver, which is all that the D3 did for it. Windows 2000 and later, and NT 3.1 to 4.0, are unchanged.

On Windows 95 the PCI function's device object is rdc-winwdm's, which writes nothing to the function at a D3 (from its source), so this fault is not expected there. The change applies all the same, so that the three systems have one path (design record 0060, section 18.8).

**Considered and not taken.** Completing the D3 in the driver without passing it down: read, does not help. `RDCUPFW.VXD` keeping the addresses for the next start: it would write back values from an earlier session, and is not needed.

## Read with the change

98 SE (two EHCI and an xHCI; an EHCI with three UHCI; the xHCI alone), 98 first edition and 95 OSR2: WIN and EXIT leave no problem code, and at the prompt every function is in D0 with its addresses. 98 SE and ME also restart, switch off and start again, 98 first edition restarts and switches off, and 95 OSR2 restarts. The rows, the rig and what could not be read are in [ms-dos-mode-return.md](../testing/ms-dos-mode-return.md).

## Windows ME

ME has no MS-DOS mode, so it does not need the change, and it has a price there: over xHCI98 the power-off right after Setup stands more often than with 0.2.3.0 (counts in issue [0074](0074-me-post-install-power-off-hang.md)). A later release is to leave ME out of the change.

## Workaround for earlier releases

Leave MS-DOS mode with a restart (Ctrl+Alt+Del) or by switching the PC off and on, not with `WIN` or `EXIT`. If the fault is there, restart Windows.

## Seen beside it

- Typing `WIN` a second time, in the MS-DOS mode entered from a Windows that was itself started with `WIN`, is refused: "Windows is still running one or more MSDOS-based programs." Windows does the same without this package (read once). `EXIT` works there.
- In the guests `WIN` at the prompt stopped in a floating-point instruction with the processor's task-switched flag set, also without this package. A four-byte program that clears the flag was run first in every reading.
