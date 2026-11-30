# The older systems' INFs of this repository's images, and the package folder winwdm

Readings of design record 0053, section 11 (roadmap tasks 21.1, 25.3, 25.7 and 19.2; design record 0052, step 4; design record 0057, step 3; questions 1258 to 1263): `src/wdm/rdcuxhcw.inf`, `src/wdm/ehci/rdcuehcw.inf` and `src/wdm/cm/rdcucmw.inf`, the INFs of `rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` for Windows 95 and NT 3.1 to 4.0 under rdc-winwdm; `scripts/check-wwinf.ps1`, which holds them to question 1108's form and to their Windows 98 INFs; and `scripts/make-packages.ps1`'s folder `out\pkg\<flavour>\winwdm\`. Build-host readings only; host-only, not visible in a guest until an install takes the folder. What `HOSTCTL` and Windows 95's setup do with the INFs are guest readings, listed as jobs of the shared guest queue and not run.

## What was run

- **This repository:** branch `wt/ntinf` at `0ff378bf` (the INFs, the checks and their cases), and a tree of `d4880e88`, the branch before them, with `0ff378bf`'s `tests/test-checks.ps1` and the three INFs put in, for the cases against the scripts as they were.
- **Where:** the build host, each script as its own run.

## The INF check

`scripts/check-wwinf.ps1` on the build host at `0863d8f8`, exit 0: `OK: older systems' INF check: 4 INF(s): rdcuhdu.inf (rdcuhdu.sys), rdcuxhcw.inf (rdcuxhci.sys; ids and values as rdcuxhci.inf's), rdcuehcw.inf (rdcuehci.sys; ids and values as rdcuehci.inf's), rdcucmw.inf (rdcucm.sys; ids and values as rdcucm.inf's)`.

## The checks' self-tests

`tests/test-checks.ps1` at `0ff378bf`, exit 0: `All 433 cases passed`. On the tree of `d4880e88`: `37 of 433 cases FAILED`: the 37 cases listed below, all added here, fail on the scripts before this branch:

- the older systems' INF check (23): for every INF, a USB class id in a comment, a PCI vendor id in another section, a USB vendor id in a models line's comment, and two `AddReg` lines in a Windows 95 form; for this repository's images' INFs, a Windows 98 INF without its older INF, an older INF without its Windows 98 INF, an older INF of the form passing, a child's section that copies the image, a controller's section that does not, an id of the Windows 98 INF left out, an id it does not have, a value other than its own on Windows 95, a value of its Windows 2000 path missing on NT, a value it does not write, a USB class id, a section bound by a controller's id and a child's, an id bound to a second install section; `rdcuehcw.inf`'s fixture passing, and each of its four added lines (`PCI\CC_0C0300`, `PCI\CC_0C0310`, `USB\RDCUUHCI_ROOT_HUB`, `USB\RDCUOHCI_ROOT_HUB`) left out; the repository's own four INFs passing.
- the package folder (14): `winwdm\` made with the two INFs, dated, and the two images, the minidriver and the stand-in said not carried; the INF's date written and no placeholder left; the image the same bytes as `98-me\`'s; `rdcuusbd.sys` missing from its build, and carried; an image whose import list `systems-winwdm.list` does not name; a file an INF names missing from the folder; an INF without the date's placeholder; a build's `rdcuxhci.inf` with no date; the HID minidriver carried, its stand-in carried, and its INF without its image; and, in the connection manager's clean fixture, `rdcucmw.inf` and `rdcucm.sys` carried, the image the same bytes as `98-me\cm\`'s.

Every other case passes on both trees: the earlier ones, and of the new ones those that hold the fixtures themselves (that the text each change alters is in its fixture) and that no older INF lies in another family's folder. Two cases of `src\wdm\ehci`'s build (a core whose change is in no file it builds from, a core whose `src/common` differs from the pin's) are brought to `scripts/build-ehci.ps1` as merged from `wt/w211`, which stages `src/uhci` and `src/ohci` before `src/ehci` (their expected text and the folder the fixture's core lacks first), and pass on both trees above.

## The settings check

`scripts/check-settings.ps1` on the build host at `0863d8f8`, exit 0: `214 settings, each written by its driver's installation file or listed as written by the driver itself, and documented`. It reads the older INFs with their drivers' Windows 98 INFs (the nearest folder's installation files), so it holds that each value read is written by one of a driver's INFs on each target, not each INF alone. An altered copy, `rdcuehcw.inf` without its `RdcUsbOhciOutPackets` line, put in the working tree and taken out again: the settings check still passed it (exit 0, the same line), and `scripts/check-wwinf.ps1` failed it, exit 1: `[ehci.dev] on Windows 95 does not write \rdcusbohcioutpackets, which rdcuehci.inf's [ehci.dev] writes on Windows 98`, the same for `[ehci.dev.nt]` on NT against `[ehci.dev.ntx86]` on Windows 2000, and `1 of 4 INF(s) not in the form`. The INF check passed again on the restored file, the line above. A single run of each; the outputs are kept with the lane's scratch, not tracked.

## The whole build

Not run for this branch: the whole build runs once in the batch that takes it, and makes `winwdm\` there with the built images (`scripts/build.ps1`'s package step). One earlier run on the second build host, at `ad985144`, stopped at the checks' self-tests on a fault of a new case's fixture, fixed since, before any folder was built; nothing of it is cited here.

## Not read

- Any guest: `HOSTCTL install` with each INF on NT 4.0 and NT 3.51, Windows 95's setup with them on OSR2 and the first release, the controllers of design record 0052, section 9.2 (the branch's `GUESTJOBS.txt`, seven jobs). NT 3.1 and 3.5 wait for rdc-winwdm's names; Windows 95 with the USB supplement for question 1109's reading.
- Whether Windows 95's setup writes `0x00010003` values as `REG_DWORD` (not read; a wrong type leaves the driver's default, the value written).
- `rdcucmw.inf` on any system: QEMU has no Thunderbolt or USB4 host for these systems.
- The installer's table of package files names nothing of `winwdm\` (question 1263); the installs of design record 0057, steps 4 and 5, are not written.
