# wdm/pfw

`RDCUPFW.SYS`, x86 only: the step of `RDCUPFW.VXD` (`src/vxd/pfw`) on Windows 2000, XP, and the 32-bit Vista to 10. It closes every PCI-to-PCI bridge's prefetchable window lying wholly above 4 GB before the PCI driver reads the bridges, on 2000 to 7 at `DriverEntry` as a boot-start driver (service `rdcupfw`), on 8, 8.1 and 10 as an upper filter of each PCI root bus at its first start (service `rdcupff`). It arrived from the xHCI98 3.6.0.0 snapshot, its `src/pfw` and `src/pfw/nt` (`XHCIPFW.SYS`), by `scripts/arrival-wdm` (design record 0017, section 3.5; roadmap task 9.9). `ARRIVAL.tsv` holds one row for each file.

| File | What it is |
|---|---|
| `rdcu_pfw_nt.c` | The driver: both roles, the hold, the log |
| `rdcu_pfw_ntdec.c`, `rdcu_pfw_ntdec.h` | The decision whether and how to run the step, and the filter role's account; plain C |
| `sources`, `makefile`, `rdcupfw.rc` | The DDK build's files; the strings are approved (roadmap question 30) |

The step itself is `src/vxd/pfw`'s `rdcu_pfw_scan.c` and `.h`, read from there by path (question 285). `scripts\build-pfwsys.ps1`, run by `build-wdm.ps1` or alone, builds it with MSVC 6.0 and the Windows 2000 DDK, takes nothing of rdc-usb-core, and puts the images in `out\wdm\x86\<flavour>\pfw\rdcupfw.sys` once `scripts\pfw\check-pfwsys.ps1` passes them; its imports are `scripts\imports\rdcupfw.sys-x86.allow`. The host suite is `tests/host/test_pfw.c`.

No INF installs it: the installer does, and no package carries it before steps 9 and 10 of design record 0017, section 12. Its values are in `docs/using/settings.md`.

## What it uses that is not documented, and why

- **`InitSafeBootMode`**, a data export of every kernel from Windows 2000 on that no header of the Windows 2000 DDK declares: a boot-start driver loads in Safe Mode whatever `SafeBoot` lists, and the step must do nothing then, so that Safe Mode is a way back from it. No documented routine tells a driver of a Safe Mode start at that time on these systems (xHCI98's record 32, section 11.2).
- **`KeIpiGenericCall`**, looked up by `MmGetSystemRoutineAddress` and never imported: it holds every other processor while the step uses the ports CF8h and CFCh, which a second processor's access would redirect. 2000's and XP's kernels lack it, and an import would keep the one image from loading there; where it is not found and more than one processor runs, the step does nothing.
- **The ports CF8h and CFCh** written directly: the HAL's `HalSetBusDataByOffset` does not write a bridge's base and limit registers.

What was built, compared and read is in `docs/testing/rdcupfw-sys-arrival.md`.
