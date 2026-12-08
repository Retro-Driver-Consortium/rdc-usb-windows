# wdm/usbd

`rdcuusbd.sys`, this project's `usbd.sys` for Windows NT 3.1 to 4.0 and Windows 95 without the OSR 2.1 USB supplement (roadmap task 25.3, question 498; design record 0024): the descriptor routines class drivers import from `usbd.sys`, which those systems do not have. Installed as `usbd.sys` only where the system has none. The package carries it in `95\` and `nt3-4\` (design record 0053, section 11); the installer places it as `usbd.sys` where no file of that name is, or replaces an older build of this project's own where it is, on NT 3.1 to 4.0 in `System32\drivers` (design record 0057, step 4) and on Windows 95 in `SYSTEM32\DRIVERS` (step 5; the folders made where they are not); a build of ours that is replaced is replaced in its own folder, which on Windows 95 can also be `SYSTEM`; rdc-winwdm's loaders look for it there (its design record 0024: `WDMHOST.SYS` there before beside the importer and before its own table, a module already loaded apart; `WINWDM.386` there before `SYSTEM` and its own folder). Not on Windows 95 with the OSR 2.1 USB supplement, where the installer stops before any change (question 1194) and the supplement's own `USBD.SYS` serves; not on Windows 3.x, where this repository installs nothing (task 25.10, superseded); rdc-winwdm's experimental Windows 3.x host reads a `USBD.SYS` only from `SYSTEM`, named there by hand (its `docs/using/win3x-driver-host.md`). A hosted driver loading the installed file, read on NT 4.0: `docs/testing/usbd-win7-four.md`.

| File | Holds |
|---|---|
| `rdcu_usbd.c`, `.h` | The thirteen routines and the layouts they read and build, with no kernel header; the host suite is `tests/host/test_usbd.c`, which also holds Windows 7's four (design record 0024, section 3.4) to `tests/host/usbd_w7_vectors.h`, the vector file rdc-winwdm is to carry identically, by its branch for the four, the two compared byte for byte when that branch is merged |
| `rdcu_usbd_drv.c` | The pool the routines take, the registry calls of Windows 7's four, `DriverEntry` and the unload |
| `rdcu_usbd.def` | The sixteen names: each undecorated name, and three again decorated, as clients of the Windows 98 and 2000 kits import them |
| `rdcu_usbd.rc` | The version resource; its major number stays 0 |
| `rdcu_usbd_kit.c` | No part of the image: `rdcu_usbd.h` held against the Windows 98 SE, 2000 and WDK 7.1 kits' headers |

Built by `scripts/build-usbd.ps1` (MSVC 6.0 and the NT 4.0 DDK) into `out\usbd\x86`. The mutation run is `tests/usbd/mutants.py`.
