# 0290 - Windows 95, 98 SE and ME: keep the address the firmware gave a USB controller

**State.** Agreed, its texts approved. Changes `RDCUPFW.VXD` (`src/vxd/pfw`), Setup's rule for installing it, the start-failure record (`src/include/rdcu_sfr.h`) and the USB Tree's text for both. Related: [issue 0122](../issues/0122-98se-ehci-window-on-hidden-device.md), [design record 0017](0017-connection-manager-arrival.md) section 3.5, [design record 0052](0052-uhci-ohci-wdm-older-systems.md) section 5.8.

## 1. Why

Some firmware gives a USB controller an address and leaves Memory Space Enable, bit 1 of the PCI Command register, off. Windows 98 SE then drops the address at every start and gives the controller the lowest one it believes free, just above RAM. With the bit on it keeps the firmware's address. Both were read in guests with ACPI (issue 0122). On a PC whose chipset has registers there that only ACPI names, the controller cannot work.

The driver cannot repair this at its start: the firmware's address is overwritten by then. Before the PCI enumerator runs, it is still in the BAR.

Considered and not taken:

- **Another address chosen by the driver**, or a narrower request to the configuration manager. The driver would have to guess what is free, which is what went wrong.
- **A forced configuration written by Setup.** It would hold an address that a firmware setting or a memory change makes wrong.
- **The driver refusing alone.** It is safe, and done (record 0052), but the controller does not work.

## 2. The decode pass

`RDCUPFW.VXD` runs at `Sys_Critical_Init`, before the configuration manager and the PCI enumerator, with interrupts disabled. After its window step it looks at every OHCI, EHCI and xHCI controller (class 0C0310h, 0C0320h, 0C0330h) whose Memory Space Enable is off. It sets that bit where every memory BAR of the function passes every rule below, reads Command and every BAR back, and undoes the write if they do not hold. A BAR that moved is put back once the decode reads as off. It does nothing where the bit is on.

**The size.** Each memory BAR is written with ones, read, and put back (PCI Local Bus 3.0, section 6.2.5.1), as Windows' own enumerator does moments later. No address is changed. The conditions: only the controller's own BARs, only with Memory Space Enable and Bus Master both off, both halves of a 64-bit BAR, interrupts off. An old value that does not read back is written once more and the controller is left (outcome 2). Port BARs are not touched, since the bit does not turn them on.

| Rule, for each memory BAR | Outcome where it fails |
|---|---|
| An address from 16 MB to below 4 GB, whose range does not reach FEC00000h to FEEFFFFFh (the interrupt controllers) or the last 64 KB (the BIOS, and where a BAR left at its size probe reads). A BAR that is there but has no address fails | 3 |
| At or above the lowest register or bridge window that decodes now and that an access from bus 0 gets to | 4 |
| Every bridge between the controller and bus 0 decodes and forwards the whole range: through its memory window, or for a prefetchable BAR through the prefetchable one. A bus with no such bridge is another host bridge's and is left | 6 |
| No register window that decodes now starts in the range, at its base included, and no live bridge window on any bus overlaps it, by the window's exact limits. Only the bridges on the controller's own way are apart from this. A 64-bit prefetchable window whose upper limit alone is above 4 GB counts to 4 GB. The function's own BARs do not overlap | 5 |
| The nearest register window below the range ends below it | 7 |
| Bus Master is off, and the size reads as a power of two to which the address is aligned | 7 |

**The nearest window below.** Its size is not read, since that would mean writing to a device in use. A window is always aligned to its size, so it cannot pass its address plus its alignment. One further down is not asked: if it came as far, it would lie over the nearest, or over a bridge window that ends below the range, all of them in use. That holds only for a window an access from bus 0 gets to. One behind a bridge that is closed or does not forward it stops nothing, shows nothing of where RAM ends, and is in nobody's way. A window on the controller's own way whose first address does not get there, and one on another host bridge's bus, still count where their alignment reaches the range, whatever lies between (7). A window outside the controller's own bridge and below that bridge's window is stopped by it in the same way. A controller this pass turned on counts by the size read. That is its first BAR's; a second one counts by its alignment, which can leave a later controller off. Asking every window below for its alignment instead would leave the controllers off in all four public start logs of the notebooks in issue 0122, for 4 to 6 windows each that end far below; asking the nearest leaves 1 of the 8 controllers off: the second one of the fourth log, where the management engine's 16 bytes at D4524000h cannot be shown to end below D4527000h. The logs' addresses are the host suite's cases. The first log's are also those of the PC in issue 0122, range for range, and there the pass accepts both controllers: the nearest register window below them, the disk controller's at D4827000h, ends below D4828000h.

The VxD is static and runs at `Sys_Critical_Init`. `PCI.VXD` is loaded by the configuration manager later, so a changed one, as on that PC, does not come before the pass. The pass hooks nothing. A changed enumerator may move an address whose bit is on; the report then shows it (issue 0122).

Outcome 1 is "turned on" and 2 is "did not hold, undone"; the first rule that fails is the one recorded.

**RAM.** The second rule stands in for the BIOS memory map, which a VxD cannot ask for at `Sys_Critical_Init`. RAM below 4 GB ends where the PCI windows begin, so what lies above a window in use is not RAM. This also holds for RAM that Windows was told not to use. The display adapter decodes at every start and normally supplies the window. With no window to compare with, the controller is left as it is.

**A controller that will not be undone.** Command and the BARs are each written back with a second try. A controller that moved its own address when its decode was turned on, and then keeps it on through both tries, stays so, and is recorded as outcome 2. No such controller is known.

**What it cannot see.** RAM above a PCI window below 4 GB: PCs of this kind have one end of RAM below 4 GB, and the PCI windows follow it. Fixed ranges of the chipset with no PCI function, as the one in issue 0122; a CardBus bridge's windows; an expansion ROM. The firmware assigned the controller's address knowing these, and the bit is what the firmware itself, or another system, would set. `rdcuehci.sys` checks the registers again before it writes (record 0052).

**Time.** Each memory BAR of a controller looked at costs one scan of all buses, and one more for each bridge above a bus with a device in use, with interrupts disabled. Estimated at some tens of milliseconds for each scan, so some hundred for a notebook with five bridges. A PC with every bit on costs one scan.

**Firmware that serves a USB keyboard.** It uses the controller's registers, so the bit is on and nothing is written. If it turns the bit on only for its own moments, a write that adds this bit alone does not disturb it.

UHCI has port registers and is not touched. Windows moves its ports in the same way (from C000h to 1000h in a guest). Windows' own driver serves it, and no report of a clash is known.

Each controller looked at with the bit off is recorded in `RdcUsbPfwDecode`, 8 bytes each: bus, device and function, outcome, log2 of the size (0: not read), the BAR. `RdcUsbPfwResult` gains bit 1000h where one was turned on, and bit 2000h where the pass ran alone (section 3).

The pass is in a file of its own, `rdcu_pfw_dec.c`, which `RDCUPFW.SYS` does not link. Windows 2000 and later are unchanged.

## 3. Setup

- **When.** On Windows 95, 98 SE and ME Setup installs `RDCUPFW.VXD` whenever a USB controller driver of the package is in the run, also without the Thunderbolt / USB4 support (`inst_pfw_usb_mode`). An update of an earlier release puts it in the same way. ACPI is not asked for: with ACPI the address is moved too.
- **What stays.** Its box, question and Summary line remain the Thunderbolt support's, and nothing is added to a page. With that support ticked and the box unticked, the VxD is removed as before. `/nordcupfw` leaves it out, and removes Setup's own copy in a run that includes a USB controller driver or the Thunderbolt support; in any other run, and in one that finds nothing to do, the VxD is not touched.
- **What the run says.** The console no longer says that the VxD is left out with the Thunderbolt support where this rule installs it. `/list` names it, and what `/nordcupfw` would do.
- **The decode pass alone.** Where this rule installs the VxD and no Thunderbolt / USB4 support is in the run or on the PC, Setup writes `RdcUsbPfwDecodeOnly` 1 in its key. The VxD reads it first and then runs neither the window step nor the interrupt-line pass, so a PC's other parts keep what the BIOS gave them. The support counts as there with a device that has its driver or with `rdcucm.sys` in the driver folder, since its controller can be absent while nothing is plugged in. Every run puts the value right in both directions; absent or unreadable, every pass runs, as in earlier releases.
- **A USB driver that did not go in.** A run whose installs of its USB drivers all failed does not install the VxD. Where the helper that installs them cannot run, or the user stops it, the run says which steps remain, and the VxD is there for them.
- **The key.** `RdcUsbPfwDecodeOnly` is written first, then `StaticVxD` and `Start`. If one fails, each value is put back as it was, and a key the run made is removed. A run that cannot change the value in a key that already loads the VxD leaves the VxD as it was, says so and ends as failed.
- **Uninstall** removes the file and the static VxD key by Setup's own record, as before.
- **A file of that name that is not Setup's** is left unchanged and no key is written, as before. A static VxD key that names it is left too, since it is another program's. The pass is then missing and the run says so.

## 4. What the user is told

A start refused because the registers are not the controller's has a step of its own, `RDCU_SFR_STEP_WINDOW` (15), in place of "the controller's capabilities or version were refused". The USB Tree shows it, the pass's record and the names of result bits 7 to 13.

## 5. How it is tested

Host suites, each new case failing without its rule: `test_pfw` (the pass), `test_n3mbox` (which passes a start runs), `test_ext_w95w` and `test_ehcistage` (Setup's rule, through the install runs of Windows 95 and of 98 SE and ME), `test_pfwkey` (the key and the value, both ways and with writes that fail), `test_trlgx` (the step), `test_trdiag` (the Tree's rows).

Guest readings, in QEMU, with the bit turned off while DOS starts and a 4 KB register block, which no PCI function shows, where Windows puts the window: in issue 0122.
