# vxd/pfw

`RDCUPFW.VXD`, a static VxD of Windows 95, 98 SE and ME: at `Sys_Critical_Init`, before the configuration manager reads the PCI bridges, it closes every PCI-to-PCI bridge's prefetchable window lying wholly above 4 GB, logs any xHCI controller whose register BAR lies above 4 GB, turns on a USB controller's register window that the firmware placed but left off (design record 0290: its size is read by writing ones to the address register, which is put back), and, on 98 SE and ME where `RdcUsbPfwNhiLine` is on, frees the IRQ of the Thunderbolt or USB4 controller and of its PCI port. At start it writes the mailbox address into its device block on all three systems and skips the interrupt-line pass on Windows 95. It arrived from the xHCI98 3.6.0.0 snapshot, its `src/pfw` (`XHCIPFW.VXD`), by `scripts/arrival-wdm` (design record 0017, section 3.5; roadmap task 9.9). `ARRIVAL.tsv` records the source files carried from xHCI98.

| File | What it is |
|---|---|
| `rdcu_pfw.c`, `rdcu_pfw.h` | The control procedure, the switch's read, the log and mailbox initialization |
| `rdcu_pfw_scan.c`, `rdcu_pfw_scan.h` | The step itself, plain C: the scan, the close with every write verified and undone when it is not taken. `RDCUPFW.SYS` (2000 to 10, `src/wdm/pfw`) runs the same step, read from here by path (question 285) |
| `rdcu_pfw_line.c`, `rdcu_pfw_ids.c` | The interrupt-line pass, plain C, and the host interfaces it selects by id, those of `rdcucm.inf` |
| `rdcu_pfw_dec.c` | The decode pass, plain C (design record 0290) |
| `rdcu_pfw_io.c` | The configuration ports, CF8h and CFCh |
| `rdcu_pfw_data.c`, `rdcu_pfw_vmm.h` | The device block, the result and the stamp; the device block points to the mailbox in `rdcu_pfw_mbox.c`. The DDK's layouts and values, cited |
| `rdcu_pfw_mbox.c`, `rdcu_pfw_mbox.h`, `rdcu_pfw_stubs.h` | The locked mailbox and resident callback forwarding table for the Windows 95 network miniport (record 0267). The table follows the mailbox in the same allocation. Clearing attachment and draining forwarding calls lets the miniport finish Halt when Close has no reply. |
| `rdcupfw.def` | The link's definition file |
| `rdcupfw.rc` | The version resource, attached after the link by `scripts\vxd-version.py` |

It takes nothing of rdc-usb-core. `scripts\build-pfw.ps1`, run by `build-vxd.ps1` or alone, builds it with Open Watcom 2 and the Windows 98 SE DDK's `LINK.EXE` 5.12, as xHCI98 does, into `out\vxd\x86\RDCUPFW.VXD`, and the test build's, which writes to port `E9h`, into `out\vxd\x86\qemu\RDCUPFW.VXD`; the checks of the link are in `scripts\pfw`, its services in `scripts\imports\rdcupfw.vxd-x86.allow`.

Setup installs it as a static VxD from the connection manager package on Windows 98 SE and ME (record 0017, section 12), or from 95\ on Windows 95 (record 0077, section 2.9), and on all three with any USB controller driver of the package (record 0290). Without the Thunderbolt / USB4 support Setup writes `RdcUsbPfwDecodeOnly`, and the decode pass is all that runs. Its setting and the values it writes are in `docs/using/settings.md`.

What was built, compared and read is in `docs/testing/rdcupfw-vxd-arrival.md`.

Watcom emits COFF directly. LINK writes the image as RDCUPFW.VXD in the
build stage, with preloaded, nondiscardable code and data objects. The
data object holds the DDB exported at ordinal 1. The build checks the map,
object flags, calls, fixups and port instructions before publication.
See [design record 0135](../../../docs/design/0135-rdcupfw-vxd-warning-free-link.md)
for the VMM loading risk and the checks for the separate guest reading.
