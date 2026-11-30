# What WINUSB 1.4-pre's installer writes on Windows 95

Design record 0061, section 10, step 3 asks first what WINUSB 1.4-pre's own installer writes on Windows 95, so that the installer can tell an installed WINUSB by its marks (question 1434, the record's section 5). This file is that reading: the installer's source, its INF and the manual read as text, every fact cited by file and line and every file by its SHA-256. Nothing was run, and no installed Windows 95 with WINUSB was read; where a fact is a source fact and not a reading, it says so. The fixtures cut from the facts are in `tests/host/fixtures/winusb95/`.

WINUSB 1.4-pre is the maintainers' copy named in `docs/references/README.md`, "Source copies": the snapshot after WINUSB 1.3, whose README still calls the tree 1.3. It is not a git checkout, so each file is named by its SHA-256, not by a commit.

## Sources

| File of WINUSB 1.4-pre | SHA-256 | Where the SHA-256 is recorded |
|---|---|---|
| `README.md` | `8be4c026026eeb32be7c44d58d5f4db827def10fb4a27c261360996d4fd72ac0` | `docs/references/README.md` |
| `MANUAL.md` | `906096e1b62d1b85173a3848491272240eb3367efcfc82df72b1ef86e123c12f` | `docs/references/README.md` |
| `src/tools/winsetup.c` | `5142f5350298ef278b8cec40f81f4c6489b04e37fd897794334097da791d1d57` | rdc-usb-dos's design record 0013, section 8, and its `docs/legal-provenance.md`, for the same copy |
| `src/inf/WINUSB.INF` | `fd852b71c2d7d35c6dcf191e390047cd5e6446acf18b5d9b1b1ae5a72e00847c` | rdc-usb-dos's design record 0013, section 8, for the same copy |
| `src/vxd/pnpusb.c` | `40f96cd924be7f3a6fc9a52f8057248d3677dcee527fe35a79f9c40bf5a0ddc2` | design record 0021, section 8 |

`src/tools/winsetup.c` is one source for four installers and four uninstallers: `INSTDISK`/`UNINDISK`, `INSTUSB`/`UNINUSB` (`-DWIN_USB`), `INSTAUD`/`UNINAUD` and `INSTUDF`/`UNINUDF`; the uninstallers are built with `-DUNINST` (lines 1 to 9). The `WIN_USB` build's names are `WINUSB`, `WINUSB.SYS`, `WNU` for the backups of edited files, `INSTUSB.EXE` and `UNINUSB.EXE` (lines 32 to 38).

## 1. Where INSTUSB runs, and where it installs

- **A DOS box of Windows 95 is allowed.** The installer refuses Windows 3.x, Windows in standard mode and a task switcher (line 20; lines 4534 to 4541), but for a DOS box of Windows 95, 98 or ME it sets a flag and goes on: only the files are copied and the drivers are installed later from Device Manager (lines 305 to 317; `MANUAL.md`, lines 304 to 305).
- **The package is copied to the chosen install directory.** Every file of the package is copied there (lines 4608 to 4618); `OEMSETUP.INF` is left out when that directory is a Windows directory (line 4611). On a machine whose newest Windows is 9x the default is not the Windows directory but `C:\WINDRV` (lines 4578 to 4587); `INSTUSB <dir> /W:<windir>` chooses another. `WINUSB.SYS` and `UNINUSB.EXE` are among the files copied, so both sit in that directory (the package list, lines 89 to 128).
- **The Windows directory gets its own copies** by the Windows 95 install below, from the package directory.
- **Files Windows has open** are copied beside themselves and renamed at the next start through `WININIT.INI` (lines 3471 to 3495).
- **The INF files copied to `WINDOWS\INF` have their `CopyFiles` lines taken out**, with a first line saying so (lines 3498 to 3529), because the files are already in place.

## 2. The files it puts in the Windows directory

`w9x_install` copies the files of the table below from the package directory (lines 3562 to 3592; the table at lines 1060 to 1085, destinations at lines 1087 to 1091). A file the package does not carry is skipped. A file that cannot be replaced while Windows runs goes to `WININIT.INI` (line 3585).

| File | Destination | Basis |
|---|---|---|
| `WINUSB.VXD` | `WINDOWS\SYSTEM` | line 1066 (11 = SYSTEM) |
| `WINUSB.PDR` | `WINDOWS\SYSTEM\IOSUBSYS` | line 1066 (12) |
| `WINMOUSE.DRV`, `WINSOUND.DRV`, `WINWHEEL.EXE`, `USBTREE.EXE`, `WINCAM.EXE`, `WINMIX.EXE`, `WINDRVCI.DLL`, `WINUCOM.VXD`, `WIN4G.VXD` | `WINDOWS\SYSTEM` | lines 1066 to 1070, 1082 |
| `WINUSB.INF`, `WINUSBD.INF`, `WINUSBH.INF`, `WINUSBA.INF`, `WINUSBV.INF`, `WINUSBS.INF`, `WINUSBP.INF`, `WINKBD.INF`, `WINMOU.INF` | `WINDOWS\INF` | lines 1068 to 1071; `inf_copy`, lines 3498 to 3529 |
| `WINUSBW.SYS` | `WINDOWS\SYSTEM32\DRIVERS` | line 1071 (13); the folder is made first (lines 3572 to 3577). `MANUAL.md`, lines 307 to 308, says Windows 98 and ME; the code copies it on every 9x |
| `USBD.SYS` | `WINDOWS\SYSTEM32\DRIVERS`, only where not there yet, never removed | line 1071 (14); `MANUAL.md`, lines 307 to 308 |

The same files are in the INF's list, so a Have Disk install gives the same names (lines 43 to 64). The INF's controller models match the PCI class code `PCI\CC_0C03` and its four qualified forms (lines 71 to 83).

## 3. SYSTEM.INI, WIN.INI and IOS.INI

All edits are made by the Windows 95 install (`w9x_install`, lines 3562 to 3623), except where a line says otherwise. Every edited file is written through `t_save`, which keeps its first copy as `<name>.WNU` (lines 762 to 779): `CONFIG.WNU`, `SYSTEM.WNU`, `WIN.WNU`, `IOS.WNU` (`MANUAL.md`, lines 240 to 242).

| File | Section and entry | What it says | Basis |
|---|---|---|---|
| `WINDOWS\SYSTEM.INI` | `[386Enh]` | `device=win4g.vxd` | line 3635; `dev_install`, lines 3388 to 3405 |
| `WINDOWS\SYSTEM.INI` | `[386Enh]` | `device=winusb.vxd` | line 3644; `WUV` at line 3385; `dev_install`, lines 3388 to 3405 |
| `WINDOWS\SYSTEM.INI` | `[WINUSB]` | `Old386Mouse=` the previous `[386Enh] mouse=` when it names `msmouse` | `vmouse_save`, lines 3534 to 3543 |
| `WINDOWS\SYSTEM.INI` | `[boot]` | `mouse.drv=winmouse.drv` | `sys_install`, lines 3003 to 3019 (called at line 3617) |
| `WINDOWS\SYSTEM.INI` | `[boot.description]` | `mouse.drv=WINDRV USB + PS/2 mouse with wheel` | lines 63 and 3017 |
| `WINDOWS\SYSTEM.INI` | `[WINUSB]` | `OldMouse=`, `OldMouseDesc=` the values the two lines above replace | lines 3009 to 3015 |
| `WINDOWS\SYSTEM.INI` | `[drivers]` | `wave=`, `midi=` and `mixer=` = `winsound.drv`; a value already there is kept in `[WINSOUND]` under the same key | `drv9x_install`, lines 3453 to 3468; skipped with `/NOSOUND` (line 3622) |
| `WINDOWS\SYSTEM.INI` | `[drivers.desc]` | `winsound.drv=WINSOUND HD Audio, AC'97 and USB Audio` | line 3466; the text at line 2313 |
| `WIN.INI` | `[windows]` | `load=` gets `<install dir>\WINWHEEL.EXE` added (the rest of the list kept) | `win_install`, lines 3035 to 3054; the path passed at lines 3619 to 3620 |
| `WIN.INI` | `[WinWheel]` | `Lines=3`, `Invert=0` where not there | lines 3050 to 3053 |
| `WINDOWS\IOS.INI` | `[SafeList]` | a line `winusb.sys` with the comment `WINDRV: WINUSB.VXD serves the USB disks in Windows`; the section is made first if absent | `ios_install`, lines 3545 to 3557, called at line 3613 |

The installer does not touch `MIDIMAP.CFG` on Windows 95: the Windows 95 path calls `drv9x_install` (line 3622), not the 3.x `sound_install` that sets the MIDI Mapper (lines 2552 to 2574). It does not write `AUTOEXEC.BAT` for WINUSB; that belongs to the WINDISK, WINAUDIO and WINUDF builds of the same source (lines 3919 to 4410).

## 4. CONFIG.SYS, only with /DOS

Without `/DOS` a Windows 95 install gets no CONFIG.SYS line: the program prints that Windows has the Plug and Play driver and only `/DOS` adds the DOS driver (lines 4637 to 4640; `MANUAL.md`, lines 398 to 399). With `/DOS` it writes one line for the driver into every block of a menu CONFIG.SYS that loads a memory manager:

```
DEVICE=<install dir>\WINUSB.SYS <options>
```

- The line is built at line 933 from the install directory, `WINUSB.SYS` and the options given after `/O`.
- It goes after the last `HIMEM.SYS`, `HIMEMX.EXE`, `EMM386.EXE`, `JEMM386.EXE`, `JEMMEX.EXE`, `QEMM386.SYS`, `386MAX.SYS` or `WINDISK.SYS` line, and after the last other `DEVICE` line but for `WINAUDIO.SYS` and `WINUCD.SYS`, so the USB drives get their letters after the other block devices (lines 879 to 897, 937 to 972). Where no block has such a line, it goes after `HIMEM.SYS`, which is written first where MS-DOS 7 leaves it implicit, and at the end where HIMEM.SYS is not found (lines 973 to 991).
- An existing `WINUSB.SYS` line is replaced and its options kept unless `/O` is given (lines 914 to 921).
- A missing CONFIG.SYS is not an error to the installer (line 1027 says a missing file is fine); a CONFIG.SYS it cannot read is (lines 1022 to 1029).
- The line is read by `dev_line`, which accepts `DEVICE=` and `DEVICEHIGH=`, a `DEVICE?=` key, and skips a `/L:` or `SIZE=` token before the driver's path (lines 818 to 867). `README.md`, line 258, says `WINUSB.SYS` can be loaded with `DEVICEHIGH`.

`MANUAL.md`, line 244, says the uninstaller removes "the CONFIG.SYS line"; the code removes every line that loads `WINUSB.SYS` (`cfg_remove`, lines 1019 to 1054, called at line 4794).

## 5. The registry

**INSTUSB itself writes no registry key.** It is a DOS program (16-bit, the files above only); its registry work is the one restore path of the uninstaller in section 6.

**A controller's driver key is written later, when the controller is installed from the INF.** `WINUSB.INF`'s controller install section writes three values of the controller's software key (lines 85 to 94):

| Value | Type | Data | Basis |
|---|---|---|---|
| `DevLoader` | `REG_SZ` | `WINUSB.VXD` | line 92 |
| `Options` | `REG_SZ` | empty | line 93 |
| `DriverDesc` | `REG_SZ` | `WINDRV WINUSB 1.3` (`%Provider%` is `WINDRV`, lines 161 and 94) | lines 94, 161 |

The key is the controller devnode's software key, `HKLM\System\CurrentControlSet\Services\Class\USB\<nnnn>`: the manual gives that path for the `Options` value the same section writes (`MANUAL.md`, lines 391 to 396), and the detection record read the same key for a 9x controller (`docs/testing/usb-stack-detection-facts.md`, table 2: the driver key is `System\CurrentControlSet\Services\Class\<Driver>`, where `<Driver>` is the controller's `Enum` key's `Driver` value). `DevLoader` is exactly the value a driver is loaded from: CONFIGMG calls `WINUSB.VXD` for every controller with `DevLoader=WINUSB.VXD` (`MANUAL.md`, lines 351 to 358).

The INF also writes `DevLoader=WINUSB.VXD` for the hubs and other devices it enumerates (lines 143 to 147), and `DevLoader=*ntkern` with `NTMPDriver=WINUSBW.SYS` for the WDM bridge (lines 152 to 158); neither is a controller's key.

**The same INF install edits SYSTEM.INI and WIN.INI** through `[WINUSB.Inis]` (lines 132 to 139): `device=win4g.vxd`, `device=winusb.vxd`, `mouse.drv=winmouse.drv`, `[drivers] wave=`, `midi=` and `mixer=winsound.drv`, and `WIN.INI [windows] load=winwheel.exe`. So a controller installed from the INF alone, with INSTUSB never run, still gets the two `device=` lines.

**Why the whole machine is stopped, not one controller.** `WINUSB.VXD` loaded at boot takes only the controllers whose installed driver is WINUSB (`README.md`, line 260; `MANUAL.md`, lines 406 to 408); but `WINUSB.SYS` in CONFIG.SYS holds the controllers before Windows starts, whatever their devnodes say (`README.md`, line 149), so a controller left to Windows' driver would be touched by WINUSB's DOS driver too. That is the record's reason for stopping on the whole machine (design record 0061, section 5).

## 6. UNINUSB

`UNINUSB.EXE` is the `-DUNINST` build of the same source. On Windows 95 it reverses the writes above (`w9x_remove`, lines 3758 to 3815):

| What | Action | Basis |
|---|---|---|
| `[386Enh] mouse=` | set back to `[WINUSB] Old386Mouse`, or `*vmouse, msmouse.vxd` when no value was kept | `vmouse_remove`, lines 3697 to 3707 |
| `[boot] mouse.drv=`, `[boot.description] mouse.drv=` | set back to `[WINUSB] OldMouse` and `OldMouseDesc`, or `mouse.drv` and its default description; then the whole `[WINUSB]` section is deleted | `sys_remove`, lines 3279 to 3314 |
| `[windows] load=` | `WINWHEEL` taken out; `[WinWheel]` section deleted | `win_remove`, lines 3316 to 3325 |
| `IOS.INI [SafeList]` | the `winusb.sys` line taken out | `ios_remove`, lines 3435 to 3447 |
| `[drivers] wave=`, `midi=`, `mixer=` | set back from `[WINSOUND]`, unless WINAUDIO is installed and shares WINSOUND.DRV | `drv9x_remove`, lines 3665 to 3691; the check at lines 3778 to 3785 |
| `[386Enh] device=winusb.vxd` | removed | line 3795 |
| `[386Enh] device=win4g.vxd` | removed only when no other WINDRV package's VxD is installed | lines 3786 to 3790 |
| the files of section 2 | deleted, except `USBD.SYS` and the files shared with another WINDRV package; the files of the directory it was started from are kept unless CONFIG.SYS loads the driver from that directory | lines 3798 to 3813, 4764 to 4782, 4820 to 4855; `MANUAL.md`, lines 249 to 252 |
| CONFIG.SYS | every `WINUSB.SYS` line removed (`/K` keeps the files) | lines 4663 to 4690; `cfg_remove`, lines 1019 to 1054 |

Its one registry work: Windows' own values on the PS/2 mouse devnode that `WINUSB.VXD` took over are kept in the software key as `WinusbOldDevLoader`, `WinusbOldDriverDesc`, `WinusbOldInfPath`, `WinusbOldInfSection` and `WinusbOldDeviceDesc`, and written to `WINDOWS\SYSTEM\WINUSBPS.REG` as a `REGEDIT4` file for the uninstaller (`src/vxd/pnpusb.c`, lines 287 to 292, 390 to 445; the values read and put back at lines 447 to 463). In a DOS box the uninstaller asks the running `WINUSB.VXD` to put them back through V86 API function 3; in MS-DOS mode it runs the real-mode `REGEDIT.EXE` with `/L:<win>\SYSTEM.DAT /R:<win>\USER.DAT <win>\SYSTEM\WINUSBPS.REG` (`winsetup.c`, lines 3709 to 3755). A failed restore only warns that the PS/2 mouse may need its driver chosen again (lines 3753 to 3754).

## 7. The marks the detection reads (question 1434)

The record's three marks, with the exact value each is compared against:

1. **`SYSTEM.INI` names `winusb.vxd` on a `[386Enh] device=` line.** The line INSTUSB writes is `device=winusb.vxd` (lower case, lines 3385 and 3401, 3644), and the INF writes the same (line 134). The installer's own test of such a line compares the key `device` without case, allows space around `=`, and compares the value with the file name taken as a whole or as a base name without its path, without case (`device_is`, lines 3361 to 3375). `device=win4g.vxd` is not this mark: it is written for every WINDRV package (line 3635) and `WIN4G.VXD` is WINDISK's too (lines 1082, 117).
2. **`CONFIG.SYS` names `WINUSB.SYS` on a `DEVICE=` or `DEVICEHIGH=` line.** Only `/DOS` writes it (lines 4637 to 4648), and the path is the install directory, not necessarily the Windows directory. The installer's `dev_line` comparison is without case, on the base name, with the path and options ignored (lines 818 to 867). So `DEVICEHIGH=C:\WINDRV\WINUSB.SYS /D` counts.
3. **A controller's driver key names WINUSB's VxD.** The value is `DevLoader`, `REG_SZ`, data `WINUSB.VXD` (INF line 92); compare without case, as the INF's own reader does (`src/vxd/pnpusb.c`, lines 298 to 303). The key is `HKLM\System\CurrentControlSet\Services\Class\<class>\<nnnn>` under the class and instance the controller's `Enum` key names (`MANUAL.md`, lines 391 to 396; `docs/testing/usb-stack-detection-facts.md`, table 2). `DriverDesc` is `WINDRV WINUSB 1.3` (INF lines 94, 161) and can be read as a second value of the same key, but `DevLoader` is the driver.

What is **not** one of the three marks:

- `device=win4g.vxd` alone (shared with WINDISK).
- `WINUSB.SYS` as a file without a `DEVICE`/`DEVICEHIGH` line, or `WINUSB.VXD` as a file without a load line or `DevLoader`: the installer copies the files whether or not they are loaded.
- `IOS.INI [SafeList]`'s `winusb.sys` line and a `[WINUSB]` section of `SYSTEM.INI`: WINUSB's own leftovers, but the record's marks are the three above. A reader may use them as clues; they cannot make an absence.
- A controller no driver is installed for has no `Driver` value: that is the 9x rule read on 98 SE and ME (`docs/testing/usb-stack-detection-facts.md`, table 2), and the fixture keeps that shape; a controller with no driver key is a controller nothing serves, not a failed read. The Windows 95 key of such a controller was not itself read.

Which absences are absences rather than failed reads, for step 3's code: a missing CONFIG.SYS is valid (the installer itself treats it so, line 1027); a Windows is recognized by a directory holding both `SYSTEM.INI` and `WIN.COM` (lines 1205 to 1230), so a `SYSTEM.INI` that cannot be read in a directory known to be Windows is a read that failed; and a controller key named by `Driver` that cannot be opened is a read that failed, not an absence. The record says only that a read which fails stops the run (design record 0061, section 5); this is the fact it is applied to.

## 8. The fixtures

`tests/host/fixtures/winusb95/` holds sample `SYSTEM.INI`, `CONFIG.SYS` and `REGEDIT4` registry exports for the marks, for the absence of each, and for the shapes that must not count, each named and expected in its `README.md`. They are samples cut from these facts, not exports from an installed Windows 95.

## Not read

- **An installed Windows 95 with WINUSB.** None was read; WINUSB's own README lists Windows 95 among its QEMU tests only (line 146), and the marks above are source facts. What an installed system's files and keys look like is a reading for the release round, or named untested.
- **`WINUSB.VXD`'s own writes to the controller devnode.** The INF says the VxD writes the precise controller name into the devnode at start (lines 69 to 70); the values read here are the INF's, not the VxD's.
- **The program group and desktop shortcuts** of Windows 95 (the manual, lines 223 to 229): files and `WIN.INI` entries outside the driver's marks, not followed here.
- **A Windows 95 with no USB driver at all**: its controller's `Enum\PCI` key and the absence of a `Class\USB` key are the shape `registry-no-driver.reg` keeps, from the 9x rule read on 98 SE and ME, not an export from Windows 95.
- **Windows 95 with the OSR 2.1 USB supplement**: its own `uhcd.sys` and `openhci.sys` are facts F1 and design record 0061, section 3; what WINUSB does beside them is not part of this reading.
