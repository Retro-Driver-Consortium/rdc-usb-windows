# Windows 95, 98 and ME: MS-DOS mode and back

Issue [0129](../issues/0129-98se-ms-dos-mode-and-win-code-29.md), design record [0060](../design/0060-rdcuxhci-onto-the-contract.md), section 18.8. Emulator readings, each cell read once unless it says otherwise.

## The rig

QEMU 11.1.2, TCG, `pentium3` without a local APIC, 98 SE and ME with ACPI in some guests and without in others. **An altered model:** the EHCI and xHCI functions have the PCI power management capability with D0 and D3hot, and a function that goes from D3hot to D0 is reset: address registers, Command and interrupt line become 0. No datasheet was opened for this and no PC was read, so it stands for the worst case. The PCI configuration writes are logged.

- `WIN` at the prompt stopped in a floating-point instruction with the processor's task-switched flag set, also without this package. A four-byte program that clears the flag (`CLTS`) was run first each time.
- PCI registers were read from outside the guest, problem codes with `E0CM.EXE tree` in the guest. On Windows 95, which has no `CFGMGR32.DLL` that `E0CM` can use, Device Manager was looked at.
- Controllers: **2E+X** two EHCI without companions (8086:1C2D, 8086:1C26) and one xHCI; **E+3U** an ICH9 EHCI and its three UHCI (Windows' own driver on those); **X** the xHCI alone.

## Before the change

| Driver | Controllers | At the prompt | After WIN | After EXIT |
|---|---|---|---|---|
| release 0.1.9.0, 98 SE | 2E+X | D3, addresses 0 | all Code 29 | all Code 29 |
| release 0.2.3.0, 98 SE | 2E+X | D3, addresses 0 | all Code 29 | all Code 29 |
| Windows' UHCD, 98 SE, no RDC driver | one UHCI | D0, unchanged | no problem | no problem |
| NUSB 3.3, another 98 SE disk | E+3U | D0, unchanged | no problem | no problem |

With the fault present, a plain Restart brought every controller back (0.2.3.0), and so did a cold start (0.1.9.0).

A test driver that completed the device D3 itself, with nothing passed down, did not cure it. The configuration writes came inside its `IoCompleteRequest`.

## With the change

"Good" is: at the prompt the function in D0 with its addresses and Command register, and after the return no problem code on any controller or root hub.

| System | Controllers | WIN | EXIT | Restart | Power-off, next start |
|---|---|---|---|---|---|
| 98 SE | 2E+X | good | good, twice | good | good |
| 98 SE | E+3U | good | good, twice | good | good |
| 98 SE, a second disk | X | good | good, twice | good | good |
| 98 first edition | 2E+X | good | good | good | switches off, 4 of 4 (see below) |
| ME | 2E+X | no such command | no such command | good | good |
| 95 OSR2, rdc-winwdm 1.9 | 2E+X | good, 4 of 4 | good, 4 of 4 | good, 4 of 4 | not read |

The rows of 98 SE with 2E+X, 98 first edition and 95 OSR2 are read on a test build of the 0.2.4.0 package (`rdcuxhci.sys` SHA-256 `d0d90c94852ebd292c375b7a183c96582895b6459665e61f328ee7607a4f8fbd`, `rdcuehci.sys` `35220e3e9312cbb3c46ea5641edb5064c73856ab7ee929649ba046b1373b1d8f`); 98 SE with E+3U and ME on the final drivers before that build, and 98 SE with X on the build before the last change to the xHCI path below, which it does not take.

The drivers changed after those builds (the msi4nt 1.1.2 header and the check of a controller address above what Windows can reach). These rows were therefore read again on the driver files of the last build before the release:

| System | Controllers | WIN | EXIT | Restart | Power-off, next start |
|---|---|---|---|---|---|
| 98 SE, a first install | 2E+X | good | good, twice | good | good |
| 95 OSR2, rdc-winwdm 1.9, a first install | 2E+X | good | good | good | not read |
| 98 first edition | 2E+X | good | good | good | not read |

On Windows 95 one EXIT with an earlier build restarted the PC, after a complete shutdown of the USB drivers. It did not come back in 4 rounds of WIN, EXIT and Restart, nor in the same 4 rounds with release 0.2.3.0. Not explained. Release 0.2.3.0 on Windows 95 also keeps the addresses at the prompt and starts every controller, as expected from rdc-winwdm's source.

**98 first edition, power-off.** On the emulated PC without ACPI the power-off ends in a fatal exception 0D at F000:B95A, without this package too (5 of 5): the BIOS writes the power-off value to a port that does nothing there and then executes HLT, which Windows does not allow it. On the same PC with ACPI it switches off: 4 of 4 without the package and 4 of 4 with it.

**An xHCI whose halt is not proved.** No emulated controller does that, so a driver altered to take the path every time was used. The first form of the change asked for the device D3 from the work item: on ME the request never came, and the restart never ended (black screen for more than ten minutes). Now the driver switches the bus mastering off itself: ME restarts, switches off and starts again.

**Firmware hand-back.** With an EHCI model whose semaphore answers as a firmware's, the ownership was back with the firmware at the prompt (USBLEGSUP 00010001) and with the driver after the return (01000001). SeaBIOS does not start the controllers again there, so a USB keyboard at the prompt was not read.

**A USB stick**, 98 SE, on the first EHCI: left in, it was there after WIN with no problem code. Pulled two seconds after OK in the Shut Down window and put back at the prompt, it was there after EXIT, with its drive letter and files (Windows' wizard asked for it once, since it was in another port).

**Standby** cannot be read on this rig: ME says that it is still configuring a device, and on 98 SE `SetSuspendState` fails with error 183.

**A second WIN.** In the MS-DOS mode of a Windows that was itself started with `WIN`, the next `WIN` is refused: "Windows is still running one or more MSDOS-based programs." The same without this package. `EXIT` works.

## Host tests

`test_s5dev` runs the drivers' own functions, 41 checks; 10 altered copies each fail. `test_s5hb` and `test_ehci` hold the two rules.
