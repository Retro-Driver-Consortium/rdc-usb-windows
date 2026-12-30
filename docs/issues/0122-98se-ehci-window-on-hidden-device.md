# 0122 - Windows 98 SE: both EHCI controllers at another device's address, Code 33

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Field report (GitHub issue 13), release 0.2.2.0, HP EliteBook 8460p. The check is tightened and the firmware's address is kept (design record 0290), both read in guests. The report from the reporter's PC with 0.2.3.0 decides.

## What was observed

Windows 98 SE without ACPI (the PCI bus is `ROOT\*PNP0A03`). The EHCI controllers 8086:1C2D at 00:1a.0 and 8086:1C26 at 00:1d.0 both show Code 33. The xHCI controller 1033:0194, behind a PCI bridge, works at D4400000.

- The first EHCI controller was given BFA00000. Its registers passed the check of the capability length and version, then read HCSPARAMS 00003A2B and USBSTS 81002000. The core cleared the interrupt enable and wrote USBCMD to halt it, saw no halt, and stopped there: no reset, no run, no list address was written.
- The second was given BFA00400, which read 00000000. The check refused it and nothing was written.

## Cause

Windows moved both controllers onto registers of the chipset that no PCI function shows.

- **The address is not the firmware's.** Five public Linux boot logs of the same model were read: firmware F.22, F.27, F.61 and, twice, F.67. In all five the two controllers are between D4527000 and D4829000; F.27, F.61 and one F.67 have D4829000 and D4828000. These three also show no RAM at the reporter's address: the memory map's reserved range ends at BF9FFFFF, and the firmware's PCI window begins at BFA00000.
- **The address is another device's.** In the same three logs ACPI's motherboard resources (PNP0C02) hold BFA00000 to BFA00FFF. The value 3A2B at offset 4 is what Intel's datasheet asks the firmware to write to the trip points of the chipset's thermal sensor (Intel 6 Series datasheet, 324645, section 22.2.5: hot 3Ah, catastrophic 2Bh). The firmware gives this 4 KB block its address in a register of its own (TBARB, section 22.1.19), and the logs show no PCI function 00:1f.6, so without ACPI nothing tells Windows that the range is used.

- **Why Windows moves them.** The firmware sets the address and leaves the PCI Command register's Memory Space Enable off. The logs with F.22 and F.27 say "enabling device (0000 -> 0002)" for both controllers. The logs with F.61 and F.67 do not. That does not clear those versions: the reporter's PC has F.67 and shows the fault, and it does not do so at every start (below). So this firmware leaves the bit in different states from one start to the next, or something else decides. The report with 0.2.3.0 tells which.

One thing is not explained: by the datasheet, the byte at offset 0 reads 00h or 01h, which the released check refuses.

## The reporter's PC at three starts

Firmware F.67, 8 GB of RAM of which Windows uses 3015 MB, Windows 98 SE as installed by Windows 9x QuickInstall, with a changed `PCI.VXD` (4.10.2228) and patches to VMM and for RAM. Release 0.2.2.0, without `RDCUPFW.VXD`. How often each start happens is the reporter's estimate.

| Start | 00:1a.0 | 00:1d.0 | Result |
|---|---|---|---|
| the usual one | BFA00000, status 81002000 | BFA00400 | both refused or failed, Code 33 |
| about 1 in 10 | BFA00000, status 00000000, then "halted" | BFA00400 | 00:1a.0 "started" with 11 ports and 3 companions, then "host system error"; 00:1d.0 failed |
| about 1 in 50 | D4829000, 3 ports | D4828000, 3 ports | both started; the camera, the Bluetooth module and the fingerprint reader behind them found |

- **The firmware's addresses work.** They are those of the Linux logs, and every other memory range of the PC is too. In the usual start Windows still lists D4829000 and D4828000 as each controller's basic configuration, so it read them before it moved the controllers. No forced configuration is there.
- **In the working start** the firmware held 00:1a.0 when the driver came ("BIOS handoff done"), which the other starts do not show. That fits a firmware that had used the controller and left it on. It is no proof.
- **The second start is the same fault.** 11 ports and 3 companions are 3A2B again, read as a port register. The released driver took the block for a controller and wrote the whole start sequence into it. The new check refuses 3A2B by its reserved bit 5 before it reads the status, whatever that says (host suite).

**The firmware's addresses forced by hand.** The reporter then set D4829000 and D4828000 for the two controllers in Device Manager, still with release 0.2.2.0: "and now all ports are detected and work reliably". So both addresses are good at every start, and Windows' choice of another one is the fault. Why it chooses another one is what the next report tells. This is also the workaround for a PC where Setup's `RDCUPFW.VXD` leaves a controller off.

A forced configuration is Windows' own, kept under the device's key, and it has limits:

- It holds the address and the interrupt of that day. After a change of firmware, of a firmware setting or of the memory, the firmware can put another device there. A clash with a device Windows knows is refused with a problem code. Where Windows does not know the owner, the driver's check refuses the address without a write.
- `RDCUPFW.VXD` works on the firmware's address before Windows reads the forced one, and does not read or change it.
- Setup's update and removal do not touch it. It goes when "Use automatic settings" is ticked again, or when the device is removed in Device Manager.

**What the report shows with `RDCUPFW.VXD`.** Whether this cures the reporter's PC is decided by its report with 0.2.3.0; the table says how to read it, by the lines of the pass ("USB controller at") and each controller's memory range:

| USB Tree, Diagnostics | Address in the report | Meaning |
|---|---|---|
| "turned on" for both, at D4829000 and D4828000 | the same | cured |
| "turned on" for both | BFA00000 | Windows moves them with the bit on: the cause is another one |
| no line for a controller | BFA00000 | the bit was on already: the cause is another one |
| "left:" and a reason | BFA00000 | a rule of the pass is too strict for this PC |

In each case but the first the driver refuses the address, the start record names step 15, and nothing is written.

## What the released driver may have changed there

By the datasheet and the core's code. X is the byte the driver read at offset 0, at least 0Ch; the report does not give it.

| Write | Value |
|---|---|
| X + 8, 32 bits | 0 |
| X, 32 bits, at the start and at the stop | the value read, with bits 0, 4 and 5 cleared |

The trip points (04h) and their lock (08h) are below every address written, and the power-off at the catastrophic temperature (0Eh, bit 6) can only be written back as it was. Depending on X, a write can turn off the sensor's temperature reporting, an alert, or the chipset's throttling if the firmware left it unlocked. These are volatile registers that the firmware sets when the PC starts.

In the start where the driver took the block for a running controller it also wrote its list addresses, the configure flag and the port registers, from X + 10h upward. What stands there depends on X, which the report does not give.

## Read in guests

**Windows 98 SE** in QEMU (TCG), the ICH9 EHCI controller at 00:1d.7, which the emulator's firmware places at FEBF1000. "Bit off": the test turned Memory Space Enable off while DOS was starting, at every start. "Hidden block": a 4 KB register block at 10010000 that no PCI function shows, with 3A2B at offset 4, a first dword that passes the released check, and USBSTS 81002000. One run each unless said.

| Start | Driver | Window | Result |
|---|---|---|---|
| bit on (2 runs) | released check | FEBF1000 | started |
| bit off, 256 MB (2 starts) | released check | 10010000, just above RAM | started, nothing else there |
| bit off, 512 MB (2 starts) | released check | 20010000 | started, nothing else there |
| bit off, hidden block (2 runs) | released check | 10010000 | the report's lines: "running as found (status 81002000), did not halt"; the block took three writes: 0 at X + 8, then X twice |
| bit off, hidden block that shows HCHalted | released check | 10010000 | the reset bit written, "reset failed"; six writes |
| bit off, hidden block, with and without HCHalted | new check | 10010000 | refused, no write |
| bit off, hidden block, after a start that failed so | released check, `RDCUPFW.VXD` with the decode pass added | FEBF1000 | the pass recorded outcome 1; started, 6 ports, no write to the block |
| bit on | new check, `RDCUPFW.VXD` with the pass | FEBF1000 | the pass wrote nothing; started |

So a PC that already has the wrong address takes the firmware's again at the next start: nothing in the registry holds it.

**Windows Me**, its release gates' base, one run with the bit off at every start and the hidden block at 10010000. Before `RDCUPFW.VXD` was added, Windows put the controller at 10010000 and the new check refused it without a write. At the next start, with the VxD, the pass recorded outcome 1, the window was FEBF1000, and the controller started with 6 ports; a USB keyboard typed, and 1 MB was written to a stick and read back. A run with the bit on and without the VxD passed the same readings.

**Windows 95 OSR2** with rdc-winwdm 1.8 and 64 MB of RAM, Setup's USB 2 driver, the bit off, two guests, one start each after Setup. With `/nordcupfw`, so without the VxD, Windows moved the window to 04000000, just above RAM. With the VxD as Setup places it, the pass recorded outcome 1 and the window was FEBF1000. The controller started with 6 ports in both, since nothing else is at 04000000 in the emulator. Setup's uninstall then removed the VxD and its key.

**Windows 98 first edition**, one start with the bit off and the VxD loaded by a `device=` line in SYSTEM.INI, no driver on the controller. The pass recorded outcome 1, and the window was FEBF1000 with the bit on at each of three readings over 8 minutes. This shows only that the VxD works there. The fault was not shown: with no driver Windows left the address alone, as Windows 95 did too.

**Setup, Windows 98 SE**, the upgrade gate's row `98se-upg` with a package of this change at 0.2.3.0, run again with the package of the last source: release 0.2.2.0, which had left `RDCUPFW.VXD` out, updated; the bit on, a USB 3 controller. Setup placed the VxD and its key without the Thunderbolt support, the devices worked at the next start, and the uninstall removed the file, its key and its record. All of the row's checks passed.

**Setup's choice between the pass alone and every step, Windows 98 SE**, the bit off, one guest:

| Run of Setup | `RdcUsbPfwDecodeOnly` | At the next start |
|---|---|---|
| USB drivers alone | 1 | the pass alone, outcome 1, FEBF1000, started |
| then with `/thunderbolt` | gone | every step ran. The test turned the bit off only after the pass, so nothing was recorded and Windows moved the window to 10000000 |
| then without it again | stays absent, the support is still there | every step and the pass, outcome 1, FEBF1000, started |
| uninstall | | the file and its key removed |

**The same choices on Windows 95 OSR2** with rdc-winwdm 1.8, the bit off, one guest: with the USB drivers alone the value was 1 and the pass ran alone; with `/thunderbolt`, and then without it again, the value was gone and every step ran. At all three starts the pass recorded outcome 1 and the controller had FEBF1000.

**The stricter pass** (design record 0290: the whole range shown to be free, and for the USB controllers alone no other step), the bit off at every start. SeaBIOS puts the display's 4 KB at FEBF0000, right below the controller's FEBF1000, so the display was moved at the start of the boot sector where the table says so.

| Guest | Around the controller | Outcome | Window | Result |
|---|---|---|---|---|
| 98 SE, hidden block at 10010000 | display at FEBE8000 | 1 | FEBF1000 | started, 6 ports, a USB keyboard typed, no write to the block |
| 98 SE without the VxD, hidden block at 10000000 | display at FEBE8000 | no pass | 10000000, Windows' choice, just above RAM | the driver refused at both starts, Code 33. At every start, also the one before the driver was there, something wrote the block's first register once with its own value |
| 98 SE | display at FEBF0000, which may reach the controller by its alignment | 7 | 10010000, Windows' choice | started, nothing else there |
| 98 SE | display at FEBF1000, the controller's own address | 5 | 10010000 | started, nothing else there |
| 98 SE with a Thunderbolt controller, no support installed | display at FEBE8000 | 7 | 10010000 | that controller's interrupt line stayed 11 |
| the same, every step on | the same | 7 | 10010000 | its line was set to 255 |
| Me, hidden block at 10010000 | display at FEBE8000 | 1 | FEBF1000 | before the VxD the driver refused 10010000 without a write; with it started, 6 ports, 1 MB written to a stick and read back |

One run each. In one run on a 98 SE disk that already had another USB 2.0 driver (`USB2.INF`), that driver wrote 00000002 to 20h of the hidden block when it was started, and Windows stopped with a fatal exception. No driver of this package was running then.

The 98 SE and Me guests have ACPI, and Windows moves the window there too. A UHCI controller with its I/O bit off is moved in the same way, from C000h to 1000h.

**Windows XP and 2000 do not keep the address either.** Read in guests, the bit off at the start of the boot sector, Windows' own EHCI driver, no driver for the xHCI, one guest each (XP and 2000 without ACPI started twice so, with the same result):

| System | The firmware's address | Windows' choice | With a hidden block there |
|---|---|---|---|
| XP, ACPI | FEBF5000 | FEBFF000, the controller on | the same address; `usbehci.sys` wrote 00000002 (the controller reset) to 20h of the block and left the controller off |
| 2000 Professional, no ACPI | FEBF5000 | FFEFF000, the controller on | the same |
| 2000 SP4, no ACPI supposed (its power button did nothing) | FEBF5000 | FFEFF000, the controller on | the address alone was looked at |

Nothing in the guest names the hidden block, as ACPI does on the reporter's PC. The write is Windows' own driver's. Setup does not put `rdcuehci.sys` in the place of Windows' own EHCI driver on XP (read on SP3: it says so and changes nothing). Where `rdcuehci.sys` does run on these systems, it makes the check below before any write. `RDCUPFW.SYS` has no decode pass and is unchanged.

**The same picture as on the reporter's PC, and the forced address.** Windows 98 SE, 256 MB, the bit off at every start, a hidden block at 10000000, one guest carried through all steps. Read from Windows' configuration manager:

| Step | Basic | Given | Forced | Result |
|---|---|---|---|---|
| release 0.2.2.0 | FEBF1000 | 10000000 asked for | none | Code 33, device status 199866C6: both as in the reporter's report |
| FEBF1000 set in Device Manager | FEBF1000 | FEBF1000 | FEBF1000 | started at once, and again after a restart |
| updated to 0.2.3.0, restarted | FEBF1000 | FEBF1000 | FEBF1000, kept by Setup | started |
| "Use automatic settings" ticked again, restarted | FEBF1000 | FEBF1000 | none | started; the pass recorded outcome 1 |

There is no boot configuration in any step, also where the bit was on, so its absence in `msinfo32` says nothing.

## The check

Design record 0052, section 5.8, "Register-window probe". The driver now reads the whole capability block, the reserved bits of HCSPARAMS and FRINDEX, CONFIGFLAG, and the capability block again, and writes nothing until all agree. HCHalted does not count for the range. Values such as the report's 3A2B are refused.

The driver does not turn the function's memory decode off to see whether the range still answers: the firmware may be serving a keyboard through the controller, or a debug port may be in use.

OHCI is checked by its whole revision register and its port count, as before. The xHCI core checks its capability block, the port, slot and interrupter counts and the runtime and doorbell offsets before it writes. A UHCI has port registers and cannot be placed over a memory range.

## Other devices with the same trap

From the code. Any PCI function that the firmware leaves with its decode bit off is moved the same way.

| Device | What protects it |
|---|---|
| xHCI on bus 0 | The decode pass covers it, and the core checks the register block before its first write. The reporter's controller is behind a bridge, where the bridge's window limits what Windows can choose |
| OHCI | The decode pass covers it, and the whole revision register is checked |
| USB DOS, and other hosts of the EHCI core | The core itself refuses only a register that reads all ones. DOS does not move a controller's address, so the firmware's holds there. A host of the core under Windows 95, 98 SE or ME needs a check of its own before it calls the core, as `rdcuehci.sys` has |
| WinHID, I2C controllers (memory BAR) | Outside the decode pass, which looks at USB controllers only. The driver reads the controller's type at FCh. On the known Intel parts it writes the reset register before that, and on some a clock or an address-remap register too. Such a write could land in another device's registers |
| WinHID, SMBus controllers | I/O ports, so they cannot be placed over a memory range. The ports could be moved, as a UHCI's are |
