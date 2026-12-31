# wdm/mark

The safe-removal mark service, `rdcumark`, on Windows 2000 to 10: `RDCUMARK.EXE` for the 32-bit systems and `RDCUMK64.EXE` for XP x64 and the 64-bit Vista to 10. A Win32 service, not a driver. It keeps the connection manager's child filter on a device behind a Thunderbolt or USB4 tunnel port across a rebuild of that device's driver stack, by writing a device `LowerFilters` value naming `rdcucm` on the unit's devnode and recording what it wrote under its own service key. It arrived from the xHCI98 3.6.0.0 snapshot, its `xhcimark` folder, by `scripts/arrival-installer` (design record 0017, sections 3.6 and 3.9; roadmap task 9.7). `ARRIVAL.tsv` holds one row for each file.

| File | What it is |
|---|---|
| `rdcumark.c` | The service: the poll, the marks and their records, the restart of a first plug, the eject confirmation, the log, `-selftest` |
| `rdcumark.rc`, `rdcumark.manifest` | Its resources: the manifest, which runs it as the invoker, and the version |

Its pure half, the rules it shares with the installer and the USB Tree, is `src/wdm/rdcu_mark_core.c` and `.h`, at the top of `src/wdm` where those two read it (question 287); its host suite is `tests/host/test_mark.c`. It also links the installer's `rdcu_inst_core.c`, `rdcu_inst_bootp.c`, `rdcu_inst_safe.c` and `rdcu_inst_safew.c`.

xHCI98's fallback that gave Stor98 to a tunnelled NVMe drive is not carried: its block and its four callers' calls are removed by regions of `scripts/arrival-installer/permitted-differences.json`, each with its reason (question 703). The pure half's Stor98 rules stay, unused (question 704).

`scripts\build-mark.ps1`, run by `build-wdm.ps1` or alone, builds it with MSVC 6.0 (`RDCUMARK.EXE`) and WDK 7.1's amd64 compiler (`RDCUMK64.EXE`), the C runtime linked statically, and runs xHCI98's `selftest.cmd` cases on each image the build host can run, into `out\wdm\mark\<arch>\`. Its imports are `scripts\imports\rdcumark.exe-x86.allow` and `rdcumk64.exe-amd64.allow`, `KERNEL32` and `ADVAPI32` alone; every SetupAPI and configuration manager routine is looked up at run time.

`scripts\make-packages.ps1` puts both images in each package's `tools\rdcumark\` with `README.TXT`, adapted from xHCI98's `xhcimark/README.TXT` without its Stor98 section, the names of design record 0017, section 5 applied: wording approved by the maintainers (roadmap questions 30 and 707; design record 0017, step 10). The installer registers and starts it. Its two values, `RdcUsbMarkRestart` and `RdcUsbMarkLogBytes`, are in `docs/using/settings.md`.

What was built, compared and read is in `docs/testing/rdcumark-arrival.md`.
