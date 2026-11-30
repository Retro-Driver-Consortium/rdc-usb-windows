# WINUSB on Windows 95: fixtures for the installer's marks

Samples for the detection design record 0061, section 10, step 3, and question 1434: the three marks of an installed WINUSB on Windows 95, the shapes that must not count, and the absences. They are cut from `docs/gap-analysis/winusb-95-install.md`, which cites WINUSB 1.4-pre's `src/tools/winsetup.c`, `src/inf/WINUSB.INF`, `MANUAL.md` and `README.md` by line and SHA-256. They are not exports from an installed Windows 95; no such system was read.

A detection reader takes three sources. **Present** when any one of them shows its mark; **absent** when all three were read and none does; a read that fails stops the run (design record 0061, section 5). The expected answer below is the answer for that file's mark alone.

| Fixture | Mark | Expected | What it is |
|---|---|---|---|
| `system-ini-winusb.ini` | `SYSTEM.INI [386Enh] device=winusb.vxd` | present | INSTUSB's own lines, with the `[WINUSB]`, `[boot]` and `[drivers]` entries it writes beside them |
| `system-ini-winusb-path.ini` | the same, value with a path and other case | present | `device=C:\WINDOWS\SYSTEM\WINUSB.VXD`: `device_is` compares the base name without case (winsetup.c, lines 3361 to 3375) |
| `system-ini-win4g-only.ini` | the same | not present | `device=win4g.vxd` is written for every WINDRV package and `WIN4G.VXD` is WINDISK's too (winsetup.c, lines 3635 and 117) |
| `system-ini-winusb-commented.ini` | the same | not present | the `winusb.vxd` line is commented out |
| `system-ini-winusb-other-section.ini` | the same | not present | `device=winusb.vxd` outside `[386Enh]` is not the mark |
| `system-ini-empty.ini` | the same | not present | an empty file |
| `config-sys-winusb.txt` | `CONFIG.SYS DEVICE=...\WINUSB.SYS` | present | as `/DOS` writes it, after HIMEM and EMM386 |
| `config-sys-winusb-high.txt` | the same, `DEVICEHIGH=` and an option | present | `dev_line` accepts `DEVICEHIGH` and ignores the options (winsetup.c, lines 818 to 867) |
| `config-sys-no-winusb.txt` | the same | not present | `WINUCD.SYS` is not `WINUSB.SYS` |
| `config-sys-winusb-commented.txt` | the same | not present | `REM` and `;` lines are not CONFIG.SYS lines |
| `registry-class-usb-winusb.reg` | a controller's driver key `DevLoader=WINUSB.VXD` | present | the `Enum` key names `Driver=USB\0000`; the class key has `DevLoader` `WINUSB.VXD`, `Options` empty and `DriverDesc` `WINDRV WINUSB 1.3`, as `WINUSB.INF`'s `[WINUSB.HC.AddReg]` writes them |
| `registry-class-usb-winusb-lower.reg` | the same, data in lower case | present | the value is compared without case (pnpusb.c, lines 298 to 303) |
| `registry-class-usb-uhcd.reg` | the same | not present | a controller on Windows' own UHCI driver: `DevLoader=*NTKERN`, `NTMPDriver=UHCD.SYS` |
| `registry-no-driver.reg` | the same | not present | a controller no driver serves: no `Driver` value, so no class key to read |

The read that fails is not a fixture file: the suite gives the reader a path that exists as a directory, or a registry export it cannot open, and expects "cannot be read", which stops the run. A path that does not exist is the absent `CONFIG.SYS`, which is valid (winsetup.c, line 1027); for `SYSTEM.INI` in a directory known to be Windows, a file that cannot be read is the failed read.

These are text files: ASCII with CRLF, like every source file here. The registry exports are in `REGEDIT4` form because that is what Windows 95's `REGEDIT.EXE` reads.
