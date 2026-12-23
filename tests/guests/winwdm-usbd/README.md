# tests/guests/winwdm-usbd

Readings of where rdc-winwdm finds `usbd.sys` for a hosted WDM driver, on Windows NT 3.1 to 4.0 (its driver host, `WDMHOST.SYS`) and Windows 95 (its VxD, `WINWDM.386`), with this project's `rdcuxhci.sys` started beside it on the same guest. What each reading shows is rdc-winwdm's design record 0024 (on its branch `wt/wwgap25`): on NT, `usbd.sys` from a module already known, else the file in `System32\Drivers`, then beside the importing image, the host's own table only where neither holds a file; on Windows 95, `usbd.sys` from `SYSTEM32\DRIVERS`, `SYSTEM`, then WINWDM's own folder; and a dependency not found logged with each of its names. This project's side is design record 0024 here, this project's `usbd.sys` (`src/wdm/usbd`, built as `rdcuusbd.sys`; roadmap task 25.3), and roadmap task 25.2, under which rdc-winwdm's record was written. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). Nothing of rdc-winwdm is tracked here: its images are given to the rig as files, as are the guests' disks, the boot floppy and the builds.

No driver of this repository imports `usbd.sys` (design record 0024, section 1: `rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` do not). So the rig carries a test driver that does, `rdcuusbt.sys`, and `rdcuxhci.sys` is installed beside it to read the controller started on the same boot.

## Files

| File | What it does |
|---|---|
| `rdcuusbt.c` | The test driver. A WDM function driver with nothing to drive, for QEMU's `pci-testdev` (`PCI\VEN_1B36&DEV_0005`): in `DriverEntry` it calls `USBD_ParseConfigurationDescriptorEx` on a configuration descriptor of its own and `USBD_CalculateUsbBandwidth` for an 8-byte full-speed interrupt endpoint, the second a routine the NT host's own table does not give (rdc-winwdm `src/host/hksusb.c`, `WhUsbdExports`), and writes each answer to I/O port 0xE9; its Plug and Play requests are passed down, `START_DEVICE` logged. Built with `RDCU_UT_ABSENT` it is `rdcuabst.sys`, which also imports `RdcuAbsent` of `absent.sys`, a module no system has. Built with `RDCU_UT_FOUR` it is `rdcuusb4.sys`, which also calls Windows 7's four names (design record 0024, section 3.4) and writes a PASS or FAIL line for each; for NT's leg `four` only |
| `absent.def` | The exports of `absent.sys`, from which the build makes the import library `rdcuabst.sys` links with |
| `build-rdcuusbt.cmd` | Builds both images with Visual C++ 6.0 and the Windows 2000 DDK (`wdm.h`, `usbdlib.h`, `ntoskrnl.lib`, `hal.lib`, `usbd.lib`); given WDK 7.1 as a fourth argument, `rdcuusb4.sys` as well, through that kit's `win7` `usbd.lib` |
| `run_wwusbd.py` | One reading on one guest (below); `check` evaluates a run folder again; `selftest` checks the rig on the host with no guest |
| `oldinf.py` | The older systems' INF reading and the checks of what a guest showed (the section after the legs). It repeats in Python what rdc-winwdm's `HOSTCTL` makes of an INF on NT (`src/qa/hostctl.c`: `infIds`, `infModels`, `infInstall`, `infValue`, `infAddReg`, `infFunction`, `importId`), and parses the registry exports the two systems write |
| `run_msi.py`, `legs.json` | Hosted mode 4 with explicit strategy 1 on NT 4.0 under `WDMHOST.SYS` (task 25.3-R, design record 0009 section 13.1): `--leg nt40-pic` (one processor, Standard PC HAL base `nt40std`; the vector must be 30h plus the IRQ) and `--leg nt40-apicup` (one processor, the APIC uniprocessor HAL of `nt40`; the vector must be 50h or above and equal the line) read the strategy 1 connection, the delivery, the teardown and the publication, and pass only when each of the two controller starts (the first and the restart) shows its own strategy, mode 4 read and delivery to its end, non-zero kernel diagnostic with the version and the three resolver names, connection and interrupt entries, each teardown (the restart's and the eject's) shows its own clean disconnect, the host log holds the eject's steps in order and ends with the controller's removal, and the state read after the restart is a complete observer result newer than the first (docs/testing/older-nt-0140-readings.md, sixth and seventh passes); `nt40-apic` (two processors, the MPS multiprocessor HAL and kernel) runs on the base that `mkmpsbase.py` writes from the NT 4.0 base and the CD's I386 files, on the host with mtools under WSL, no guest. `--pkg` is a folder `s1pkg` with `common` (`rdcuxhci.sys` of the qemu flavour, `rdcuhlpr.sys`, `MSIOBS.EXE`, `rdcuxhcw.inf`) and `new` (`WDMHOST.SYS`, `HOSTCTL.EXE`) |
| `msiobs.c`, `build-msiobs.cmd` | The registry and load observer `MSIOBS.EXE` that `run_msi.py` runs in the guest; built with Visual C++ 6.0 |
| `make_m4pkgs.py` | Makes `s1pkg` and the strategy 0 package folder (INF variants for modes 0 and 4 and the legacy line claimed for ISA IRQ 4, 6 and 14) from a `scripts\build-wdm.ps1` build and a host build |
| `run_oldinf.py` | One reading of a package's INF on NT or Windows 95 (the section after the legs); `check` evaluates a run folder again; `selftest` runs the host test |
| `test_oldinf.py` | The host test: the INF reading against the repository's own INFs, the checks over made-up readings, each altered copy to fail them, and the media. `python test_oldinf.py`, no guest |

`run_wwusbd.py` takes `tests/guests/nt/ntvm.py` (the NT machines, QMP, keys) and `tests/guests/nt/floppy.py` (a FAT12 floppy) from the folder beside it, and starts QEMU itself, as its own child, with QMP on the port it is given (`--port`, else the environment's `GUESTQ_PORTBASE`).

## The package

`--pkg` names a folder holding `WDMHOST.SYS`, `HOSTCTL.EXE` and `WINWDM.386` (an rdc-winwdm build), `rdcuxhci.sys` and `rdcuxhci.inf` (this project's qemu flavour, `out\wdm\x86\qemu`), `rdcuusbd.sys` (`out\usbd\x86`) and `rdcuusbt.sys` and `rdcuabst.sys` (`build-rdcuusbt.cmd`). `result.json` records the SHA-256 of each.

## The legs

**NT** (`run_wwusbd.py nt --system nt40|nt351|nt35|nt31 --leg file|none|absent|four`; `four` runs `rdcuusb4.sys` over the file, its package holding that image too, and adds to `file`'s checks each of the driver's six `PASS` lines, its write of the driver key's value, no `FAIL` line of it, and `fc /b` of the installed `usbd.sys` against the package's, `FCMP.TXT` on the floppy, finding no difference). The self-test wants `rdcuusb4.sys` in the package and holds its imports too. The machine is `ntvm.py`'s for the system, with `qemu-xhci` at 00:05.0 and `pci-testdev` at 00:07.0, the debug console on port 0xE9 written to `debugcon.log`. A copy-on-write overlay is made over the installed disk (`--base`, only read). The floppy holds the host, `HOSTCTL.EXE`, the drivers and `RUN.CMD`. The rig logs on as Administrator, opens a command prompt and types `A:\RUN`, the steps of rdc-winwdm's own readings of the host (its `docs/testing/wdmhost-bus-drivers.md`): `HOSTCTL install rdcuxhci` with its INF, `HOSTCTL install` of the test driver for `PCI\VEN_1B36&DEV_0005`, `usbd.sys` copied into `System32\Drivers` (legs `file` and `absent`: `rdcuusbd.sys` under that name), `HOSTCTL start`, 20 seconds, `HOSTCTL tree` and `HOSTCTL log` to the floppy. When `DONE.TXT` is on the floppy the guest is shut down from the logon box. The checks, on the debug console:

- every leg: `host: node N rdcuxhci start device -> 0`; `host: loading` of the test driver;
- `file`: `host: mapped usbd.sys at`, no name of `usbd.sys` unresolved, no table answer, both routines answered (the bandwidth 0xC4, as `rdcuusbd.sys` computes it), `host: node N rdcuusbt start device -> 0`;
- `none`: `host: rdcuusbt.sys: no usbd.sys file; the host's own routines answer`, then `unresolved usbd.sys!USBD_CalculateUsbBandwidth`; no `usbd.sys` mapped; the test driver's code not run and its device not started;
- `absent`: `host: rdcuabst.sys: dependency absent.sys not found`, then `host: rdcuabst.sys: unresolved absent.sys!RdcuAbsent`; `usbd.sys` mapped from its file; the driver's code not run.

**Windows 95** (`run_wwusbd.py w95 --leg drivers|none|system --boot <floppy>`). Two starts on one overlay of the installed disk, both under `-icount shift=2` (`-machine pc,usb=off -cpu pentium -m 64`), as rdc-winwdm's readings of Windows 95 run. The set-up start boots an MS-DOS 7.1 boot floppy (`--boot`, only read; the copy has this rig's `AUTOEXEC.BAT` and `CONFIG.SYS` and no `JO.SYS`) with a second floppy as `B:`: `WINWDM.386` to `C:\WINDOWS\WINWDM` and registered as rdc-winwdm's installer registers it (`StaticVxD` of `HKLM\System\CurrentControlSet\Services\VxD\WDMKIT`; its `src/installer/desktop.nsi`), `rdcuxhci.sys` and `rdcuusbt.sys` to `C:\WINDOWS\SYSTEM32\DRIVERS`, on leg `drivers` `rdcuusbd.sys` there as `USBD.SYS`, and a registry file imported by the real-mode `REGEDIT` that gives the `qemu-xhci` devnode `rdcuxhci.sys` and the `pci-testdev` devnode `rdcuusbt.sys` (`DevLoader` `*WDMKIT`, `NTMPDriver`). Which of the three folders then hold a `USBD.SYS` is said on COM1. The second start runs Windows with `qemu-xhci` at 00:05.0 and `pci-testdev` at 00:07.0 until both devnodes' outcome is in the debug console (`START_DEVICE` or `not started`) and 30 seconds more, at most `--seconds` (900). The checks:

- every leg: `WINWDM: stage 2 started`; `Init_Complete`; the controller's `START_DEVICE 00000000`;
- `drivers`: `WINWDM loader: library usbd.sys read from C:\WINDOWS\SYSTEM32\DRIVERS\usbd.sys`; both routines answered (0xC4); the test device's `START_DEVICE 00000000`;
- `none`: `library usbd.sys not found in any of its folders: refused`; `missing import usbd.sys!...`; the test device not started;
- `system` (a guest with the OSR 2.1 USB supplement, whose `USBD.SYS` is in `SYSTEM`): `library usbd.sys read from C:\WINDOWS\SYSTEM\usbd.sys`, and an outcome: the test device started with both routines answered (any bandwidth), or, after that line, `usbd.sys` refused with its reason and the test device not started.

Names are matched without regard to case: the import names the module as the Windows 2000 DDK's `usbd.lib` does, `USBD.SYS`.

## The older systems' INFs

Readings of design record 0053, section 11 (roadmap tasks 21.1, 25.3 and 19.2; design record 0052, section 9.2; design record 0057, step 3): the package's INF for Windows 95 and NT 3.1 to 4.0 (the folders `out\pkg\<flavour>\95\` and `nt3-4\`; `rdcuxhcw.inf` and `rdcuxhci.sys`, or `rdcuehcw.inf` and `rdcuehci.sys`) installed on NT by rdc-winwdm's `HOSTCTL /inf` and on Windows 95 by its Add New Hardware wizard, the controllers started under rdc-winwdm, and every reading held to what the INF says (`oldinf.py`). Before this rig no script drove `HOSTCTL /inf` or the Windows 95 wizard and judged what came back.

`--pkg` is the folder of the Windows 95 and NT INFs and the images they install, together with `WDMHOST.SYS`, `HOSTCTL.EXE` and `WINWDM.386` (an rdc-winwdm build). For Windows 95 it also holds every source file its Windows 95 install sections copy, including `rdcupg.dll` for the xHCI and EHCI INFs. It is read only: the INF's text is parsed for the reading, nothing is written to it. `result.json` records SHA-256 hashes for the selected INF, its image, the host files and, on Windows 95, the INF's Windows 95 copy sources.

**NT** (`run_oldinf.py nt --system nt40|nt351|nt35|nt31 --leg xhci|ich9|ohci|uhci --inf NAME`). The machine is `tests/guests/nt/ntvm.py`'s for the system with the leg's controllers and devices (QEMU's `qemu-xhci` with a keyboard on its port 1 and a Bulk-Only stick on its port 2; the ICH9 set, `ich9-usb-ehci1` with its three UHCI companions, a high-speed Bulk-Only stick and a full-speed keyboard on the EHCI bus's ports 1 and 2; `pci-ohci` with a keyboard; `piix3-usb-uhci` with a keyboard), the debug console on port 0xE9 written to `debugcon.log`. A copy-on-write overlay is made over the installed disk (`--base`, only read). The floppy holds the host, `HOSTCTL.EXE`, the INF, its image and `RUN.CMD`: `HOSTCTL install <service> <image> /inf <INF>`; on NT 4.0 `REGEDIT /E` of the host's key of each distinct controller class id the leg uses (and, on the `ohci` leg, a registry file that sets `RdcUsbOhciOutPackets` to 32, then a second export; NT 3.51, 3.5 and 3.1, whose REGEDIT imports no registry file, get the budget from the floppy's copy of the INF, whose `RdcUsbOhciOutPackets` line writes 32 in place of 0, so that QEMU's OHCI is not stopped by the first write of more than 33 packets, rdc-usb-core record 0009; the package's own INF is not changed. A value a run gives with `--inf-value RdcUsbOhciOutPackets=N` is kept as given, and a run whose value is not 32 then fails the leg's budget check below, as it should. The INF's text is checked line by line before the floppy is made: a second row of the setting, an indented row, a row with other spacing or case, or a Windows 95 binary row in a section whose name does not contain 95 refuses the floppy. Known limit: the check reads the literal text, not the sections HOSTCTL resolves, so a hand-written INF that defines the setting another way (a quoted or partly quoted name, or an NT AddReg list naming a section whose name contains 95) is not refused; no INF of this project has such a row, and the budget check on the debug console still fails a start without the budget. `result.json` records the name and SHA-256 of the INF read back from the built floppy (`floppy_inf`), or "unavailable" when no floppy was built or the image has no such file); `HOSTCTL start`, 20 seconds, `HOSTCTL tree` and `HOSTCTL log` to the floppy; then `HOSTCTL restart 0` and `HOSTCTL eject 0`, a stop and a remove of the first controller the host matched, and a second tree; `DONE.TXT`. The guest is shut down from the logon box as `NtRun` does. The checks, over the floppy's texts and the debug console:

- the INF names a service and an image; the service is the leg's (`rdcuxhci`, `rdcuehci`) and the image is the one it installs;
- the INF's models list every id the leg needs, taken from the rig's own table of controllers (`required_ids` in `oldinf.py`) and not from the INF: each controller's class id (`PCI\CC_0C0330`, `PCI\CC_0C0320`, `PCI\CC_0C0300`, `PCI\CC_0C0310`) and each root hub id, and the install section of each names the leg's service in an `AddService` line with flag 0x2 (`model_checks`); an INF that lost a controller's or a root hub's models line fails here, though the counts below come from the INF;
- `HOSTCTL` printed one `INF settings:` line whose counts the INF's models and `AddReg` lines give, with Function 1 for every id (its `.NT.Services` `AddService` has flag 0x2), and `installed <service>: \SystemRoot\System32\drivers\<image>`;
- the `hardware ID` lines are the raw scan's ids (comments included) then the models' among them (`hostctl_id_list`), and no id is listed that no models line has;
- NT 4.0: the host's key `Services\WDMHOST\Drivers\<service>\AddReg\<id#>\Driver` of each distinct controller class id the leg uses holds exactly the `.NT` install section's values (for `rdcuxhci`, `RdcUsbLogVerbosity` 1 and `RdcUsbResumeKeepBot` 1; for `rdcuehci`, `RdcUsbOhciOutPackets` 0, and 32 after the registry file on the `ohci` leg; these named values are held whether or not the INF has them); NT 3.51, NT 3.5 and NT 3.1 have no `REGEDIT /E` and the check is NOT READ with that reason;
- the stop and the remove: the host's log says `host: node 0 stop -> 0` and `host: node 0 remove -> 0`, each once, with the remove after the stop;
- the tree: each of the leg's controllers started under the INF's service, its root hub (`USB\RDCUXHCI_ROOT_HUB`, `USB\RDCUEHCI_ROOT_HUB`, `USB\RDCUUHCI_ROOT_HUB` or `USB\RDCUOHCI_ROOT_HUB`) started by the same image, and each of the leg's devices behind it given a node of its own (on the `xhci` leg the keyboard and the stick: two nodes);
- the debug console: the service's `DriverEntry -> 0`, a `matches PCI` line for each controller, and no node's `AddDevice` or `start device` other than 0;
- the `ohci` leg, on every system: each successful start of the OHCI controller node the host logs (`host: node N ... start device -> 0`: the first start and `HOSTCTL restart 0`'s) has, since that node's previous `AddDevice`, `stop` or start line, the core's banner (`ohci: N ports, revision`) and as many lines `ohci: OUT transfers in parts of at most 32 packets` as banners, the budget in force at every start.

**Windows 95** (`run_oldinf.py w95 --system osr2|rtm --leg xhci|ich9|uhci|ohci --inf NAME --boot <MS-DOS 7.1 boot floppy> --keys SECONDS:KEY,...`). Under `-icount shift=2` as rdc-winwdm's Windows 95 readings run. The set-up start (the boot floppy's MS-DOS 7.1) copies `WINWDM.386` to `C:\WINDOWS\WINWDM`, and `SETUP.REG` and a `C:\AUTOEXEC.BAT` to `C:`: the release's real-mode `REGEDIT` refuses the floppy's MS-DOS ("Incorrect MS-DOS version"), so the import is made by the disk's own DOS at the first start from the disk, before Windows loads, as `tests/guests/installer/inst_w95.py` makes it. That `AUTOEXEC.BAT` imports `SETUP.REG` (`StaticVxD` of `Services\VxD\WDMKIT` as the installer registers it, and the Run value `RdcuCollect` for `A:\COLLECT.BAT`) and sends the read-back of WDMKIT's key on COM1; a reading whose COM1 text has no such read-back (or has the version refusal) ends as not finished, and the Windows 95 checks hold it (`import_evidence`). Every machine has the standard VGA with the id `rdvga` and each USB keyboard is bound to it (`display=rdvga`), so the harness's keys reach the PS/2 keyboard and not a USB keyboard that has no driver before the install. The next start boots into the Add New Hardware wizard, which `--keys` drives: the INF on the floppy (`A:` is the INF's disk: the INF, the source files its Windows 95 install sections copy, and `COLLECT.BAT`), the device installed, and Windows restarted; that start ends once every key is sent and the debug console shows `START_DEVICE` for every controller of the leg and for each of its root hub ids (a controller found before the wizard copied its image says `not started (no image)` and does not end it; a root hub starts while its own wizard is still on the screen, and a start ended then leaves that root hub's devnode with no class key, so the keys run to their end). On OSR2 the wizard is the Update Device Driver Wizard, once per controller; it finds the INF on `A:`, and its copy then asks for the source (it offers `C:\WIN95`): the keys that drive it are `a:\` typed and Enter, every 40 seconds from 200 seconds into the start. `COLLECT.BAT` runs at every logon; once the image is in `SYSTEM32\DRIVERS` it exports (with `REGEDIT /E`, each branch named, none that holds a product key) `Services\Class\USB`, `Enum\USB` and `Enum\PCI`, writes the listing of `SYSTEM32\DRIVERS` and `DONE.TXT`, and the rig reads them back from the floppy. One more start always runs it again after the wizard start (every file the collector writes is taken off the floppy first, `DONE.TXT` included, so a recollection whose later export fails is read as not read, not as the wizard start's export), so that the exports come from a start in which every wizard, the root hubs' included, has ended; that start answers the real-mode ScanDisk offer the wizard start's end leaves (QEMU quit, not a shutdown) with Enter. The checks:

- the INF's service is the leg's, and its models list every id the leg needs, each installed with that service as its function (`model_checks`, as on NT);
- the INF copies the image as Windows 95 runs it (`w95_copy_checks`): each controller class id's undecorated install section has a `CopyFiles` section with a line whose destination file is the image, whose `[DestinationDirs]` line (else `DefaultDestDir`) is 10 with `System32\Drivers`, and whose source file (its second field, else the destination's name) is the image as the INF disk holds it: in `[SourceDisksFiles]`, on a disk `[SourceDisksNames]` lists, with no subfolder on either;
- `WINWDM.386` loaded (`WINWDM: stage 2 started`) and each of the leg's controllers started (`START_DEVICE 00000000`);
- the INF's image was read from `C:\WINDOWS\SYSTEM32\DRIVERS` (`WINWDM loader: library <image> read from ...`) and is in the folder's listing;
- the USB class key `Services\Class\USB` is there, and on Windows 95's first release (RTM), whose system has none, it is the INF's `%ClassName%` (`[ClassInstall]`);
- each controller's devnode (`Enum\PCI\<id>\<instance>`) names a software key in the class whose `DevLoader` is `*WDMKIT` and whose `NTMPDriver` is the image, and each one also holds the INF's undecorated `AddReg` values of its class id (the ones Windows 95 reads); for `rdcuxhci`, `RdcUsbLogVerbosity` 1 is held whether or not the INF has it;
- each controller's root hub is a devnode (`Enum\USB\<root hub id>\<instance>`) with the same `*WDMKIT` software key and image: the children's sections copy nothing, so no media is asked for.

These readings end where rdc-winwdm's host or VxD takes them over: nothing here reads the driver's own behaviour, only what the INF, `HOSTCTL` and the wizard made of the driver.

## The Tree on the older systems

`run_oldtree.py` adds design record 0065's Tree legs to the INF rig. It
uses `run_oldinf.py` by import, installs `rdcuehcw.inf` and `rdcuehci.sys`
with the same host or wizard, and leaves the controllers running for the
Tree. `--leg ich9` is EHCI with its three UHCI companions; `--leg ohci`
is OHCI. Both carry a QEMU Bulk-Only stick on that controller. The OHCI
stick is on port 2, beside the keyboard on port 1.

`--pkg` holds the older-system INF, its driver, `WDMHOST.SYS`,
`HOSTCTL.EXE`, `WINWDM.386` and `RDCUTR32.EXE`. For Windows 95 it also
holds the INF's Windows 95 copy sources, including `rdcupg.dll`.
The Tree is `RDCUTR32.EXE`; on NT 3.1 and 3.5 it is the early image `RDCUTR31.EXE` (record 0232, question 2150), which shows the window there. `--tree FILE` takes the Tree from another file. `--runner FILE` is `RDCUTRUN.EXE`, built from this
folder's `oldtree.c`; it has no C runtime imports. Nothing is written to
the package. The existing 1.44 MB floppy must hold the payload; a payload
that does not fit ends as not finished. The guest's `RUN.CMD` copies the Tree to the
disposable system overlay and deletes its floppy copy, after a byte comparison of the copy, before the host's first answer is written (a failed copy writes a DONE.TXT that says so and runs nothing else): with the Tree on the medium the host's start, tree and log answers were cut short on NT 3.51 and 4.0. The runner ends with `DONE <n>` (n exit records written) only when every write and flush succeeded; the checks compare n with EXITS.TXT and the steps each system needs. Captions are written as UTF-16LE after a byte order mark; only the main window's title (`RDC USB Tree <version>`) is evidence for the window, a message box's bare title is not.

```
tests\guests\winwdm-usbd\build-oldtree.cmd <MSVC 6.0 folder> <output folder>
python tests\guests\winwdm-usbd\run_oldtree.py selftest
python tests\guests\winwdm-usbd\run_oldtree.py nt --system nt40 --leg ich9 --base <disk> --pkg <package> --runner <output folder>\RDCUTRUN.EXE --run <empty folder>
python tests\guests\winwdm-usbd\run_oldtree.py nt --system nt40 --leg ich9 --settings --base <disk> --pkg <package> --runner <output folder>\RDCUTRUN.EXE --run <empty folder>
python tests\guests\winwdm-usbd\run_oldtree.py nt --system nt351 --leg ohci --base <disk> --pkg <package> --runner <output folder>\RDCUTRUN.EXE --run <empty folder>
python tests\guests\winwdm-usbd\run_oldtree.py nt --system nt35-report --leg ich9 --base <disk> --pkg <package> --runner <output folder>\RDCUTRUN.EXE --run <empty folder>
python tests\guests\winwdm-usbd\run_oldtree.py nt --system nt31-report --leg ohci --base <disk> --pkg <package> --runner <output folder>\RDCUTRUN.EXE --run <empty folder>
python tests\guests\winwdm-usbd\run_oldtree.py w95 --system osr2 --leg ich9 --base <disk> --boot <boot floppy> --keys <seconds:key,...> --pkg <package> --runner <output folder>\RDCUTRUN.EXE --run <empty folder>
```

The NT 4.0, NT 3.51 and OSR2 legs run `/report A:\REPORT.TXT`,
`/devices` and `/set /show`, saving their text and exit codes. On NT
the list holds the machine-wide rows and rdcuehci's (design record
0278), each by the key the Tree prints for it (`ehci:` and `cm:` for a
twin of a USB tab row); the check "settings list" holds it to that form
and wants at least one row. On OSR2

the runner then sets two of `rdcuehci`'s values with
`/set RdcUsbVendorConfig=0 RdcUsbForceBulkOnly=1` (`SETEHCI.TXT`), lists
the settings again (`TSET2.TXT`), puts both back (`SETBACK.TXT`)
and lists them a third time (`TSET3.TXT`); the check "rdcuehci
settings tab" asks for the "USB 2.0 and 1.1 (rdcuehci)" tab with its
seven listed rows in each list, the two values as numbers (1 and 0 as
the INF wrote them, 0 and 1 as set, 1 and 0 again), and exits of 0, 3 or
4 from the set and the put-back; and "rdcuehci settings in the driver
keys" reads the two values from each rdcuehci controller's driver key
apart from the Tree (`REG1.TXT` to `REG3.TXT`, written by the runner
before the set, after it and after the put-back) and asks for the same
numbers, a `DWORD` after each write, and the machine-wide key as the
runner seeded it (`REG0.TXT`). Then the fallback phase (`REGF.TXT`):
`RdcUsbVendorConfig` deleted from the controller keys and set to 0
machine-wide (`REG4.TXT`); the list (`TSET4.TXT`) must show 0; `/set
RdcUsbVendorConfig=0` (`SETFB.TXT`) must write 0 into each controller
key (`REG5.TXT`) (design record
0255, task 18.9). On OSR2,
the runner selects only the stick's entry, identified by QEMU's
`VID_46F4&PID_0001`, and only if that entry says it can be stopped now;
it then runs `/eject "id=<that entry's id>"` and `/devices` again. Otherwise
the list's removal reason is retained. The host independently parses the
list with `cmdline/cl_check.py` and checks the selected id. It retains the
eject confirmation screen after 40 seconds and sends Enter (the USB
confirmation's default is OK). NT installs
no disk class driver here, so the expected stick reason is "no disk on
it". `/setlevel` is never run. The report must identify each controller
as `rdcuehci` with its root hub. NT's "Driver key: not read on this
version of Windows." is expected (record 0065, section 4); a controller
whose service is "driver not read" fails that controller's check.

The plain window is started on NT 4.0, NT 3.51 and OSR2, and a second
start on NT 3.51 uses `/tray`. The host keeps a screen at least 40 seconds
after observing each window's phase, then sends Alt+F4. If the taskbar
icon keeps the process alive after the visible window closes, the runner
closes the process's hidden windows. On NT 3.5 and NT 3.1 the report leg
runs `/report` and a plain start with the early image `RDCUTR31.EXE` (design record 0232, question 2150: the window works there); it captures the
window captions (narrowed from the UTF-16 bytes those systems return across processes), keeps the screen for 40 seconds, sends Enter (it dismisses NT 3.5's start-up box from the Service Control Manager, retained as `tree-gui1-40s-after-enter.png`) and then Alt+F4. `nt35` and `nt31` are aliases of those report legs. The user guide's
NT 3.1 start limitation remains applicable: a load failure is evidence of
that failure, never a successful report or refusal reading.

On Windows 95 the wizard's collector exports only the original INF
evidence. After that start ends, recollection clears every earlier Tree
answer and adds `TREEGO.TXT`; only that later start runs the Tree. The
ScanDisk Enter keys stop once a Tree phase is seen, so they cannot dismiss
its window. The medium is edited on the host only while QEMU is stopped.

`result.json` contains the package and runner hashes, each verdict, and
the exit: 0 no check failed, 1 a check failed, 2 not finished, 3 guest
stopped. `floppy/` retains the reports, command text, exit codes, captured
window text and selected eject id. Screens are `tree-<phase>-start.png`
and `tree-gui<N>-40s.png`. Missing evidence is NOT READ. The window's
contents require a visual reading of those screens, and remain NOT READ
in the automatic verdict. These legs do not close the other readings of
record 0065 section 8: identical devices, the driver's log, icon removal
and a driver refusing removal. Roadmap task 19.3-R remains a reading task.

Only `run_oldinf.py` needs extension hooks: media creation, extra QEMU
devices, recollection, and a poll during the collection start (whose
answer suppresses the ScanDisk keys while the Tree runs). Without these
optional attributes its original paths are unchanged. `run_wwusbd.py`
and the other engines need no changes.

**Disk mode** (`run_oldtree.py nt ... --mode disk [--sticks 2 | --readonly]`, task 19.3-R step d). The Tree (774 KB) and the hosted disk class driver do not fit one 1.44 MB medium, so the run uses two floppies and the harness changes the medium by QMP. The first medium (`floppy1.img`, `TREEDISK`) holds the Tree, the guest runner, `HOSTCTL.EXE` and a two-line `RUN.CMD` that copies `TREEGO.CMD` to `C:` and runs it there (a batch file that waits for the medium to change must not be read from that medium); `TREEGO.CMD` copies the Tree, the runner and `HOSTCTL.EXE` to `C:`, compares each byte for byte, writes `SWAP.TXT` and waits for `RUN2.CMD`. The harness sees `SWAP.TXT` (or a `DONE.TXT` that says the copy failed), puts the data floppy (`floppy.img`, `OLDINF`) in the drive and the guest calls its `RUN2.CMD`: `HOSTCTL install rdcuehci ... /inf`, then `HOSTCTL install rdcumsc a:\rdcumsc.sys /inf a:\rdcumscw.inf` before the host starts (so the stick has a hosted disk class driver), the host's start, tree and log, then the runner from `C:` with the `disk` argument. The stick is a 40 MB disk image with one FAT16 partition holding `STICK.TAG` (record 0246). The runner then also runs, where the list offers the stick:
- `/eject` with a file created on the stick, written and held open with no sharing (on the letter of `D:` to `H:` whose root holds `STICK.TAG`; `HANDLES.TXT`). A driver may refuse; the boxes the Tree shows are read at 5 s and 55 s into `VETOCAP.TXT`.
- The list after it, the file read back through its handle (`HOLD.TXT`), then closed and deleted.
- The removal with nothing open, the list after it, and whether the stick's volume is gone (`GONE.TXT`).
- A second report.
- After a removal that ended 0 with the volume gone, the replug: the runner writes `PHASE.TXT` "unplug". The harness takes the stick out, adds `REPLUG.TAG` with a nonce to the image while it is out, puts it back on the same port and keeps `replug.txt`. The runner reads `REPLUG.TAG` (`REPLUGF.TXT`) and lists the devices again (`REPLUG.TXT`).

Drive probes run with the system's error boxes off. With two sticks of one make no removal is asked. `--sticks 2` gives the OHCI machine a second stick of the same make (one VID:PID, no serial number of its own). The checks (`oldtree.py`, `disk=True`) read the stick as hosted by `rdcumsc` in the host's tree, the disk it made in the debug console, its report block (the driver key the Tree read, the driver, and the `Safely Remove` line with its reason), the driver log lines under each controller, the second report, the offer itself (a finished run that does not offer the stick fails), and then the refusal, the removal, the list after it and the replug.

`--readonly` (one stick, OHCI) attaches the stick write-protected (QEMU `readonly=on`, also when it is put back) and gives the runner `disk ro`: the runner tries to create its file on the stick and keeps the error (`WPROT` in `HANDLES.TXT`, 19 = write-protected), then holds the stick's own `STICK.TAG` open for reading with no sharing for the refusal and reads it back after it. The checks (`readonly=True`) also want that error, the stick put back write-protected and one stick in the list. The removal's open may be the write-access one (NT 4.0's FAT grants it on a write-protected stick) or, after one refused with `c00000a2` or `c0000022`, the read-only open of the same partition (FD record 0097, section 3.2); the row's detail says which.

**The settings leg** (`run_oldtree.py nt --system nt40 --leg ich9 --settings ...`, task 12.12, design record 0278) reads what the Tree's `/set` and its Settings window write on NT 4.0 under rdc-winwdm, from the registry apart from the Tree. The Tree (about 860 KB) with rdc-winwdm 1.5's host and `rdcuehci.sys` (about 1 MB) do not fit one 1.44 MB medium, so the leg uses disk mode's two media and swap, with no disk class driver: `RUN2.CMD` installs `rdcuehci` alone and gives the runner the `ntset` argument. `--timeout` is 3000 s by default there. After the list (`SETTINGS.TXT`) the runner reads the registry (`NTREG1.TXT`): the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb` and every subkey of the host's `HKLM\SYSTEM\CurrentControlSet\Services\WDMHOST\Devices`, each with `RdcUsbDmaStaging`, `RdcUsbCmApprove`, `RdcUsbInterruptMode`, `RdcUsbLogVerbosity`, `RdcUsbCmLogVerbosity`, `RdcUsbVendorConfig` and `RdcUsbForceBulkOnly` as type and number, `absent`, or `nokey` for a key that is not there. The rdcuehci controller keys are the `Devices` subkeys that hold the INF's `RdcUsbVendorConfig`. The steps, each with its exit in `EXITS.TXT` and its text:
- `/set RdcUsbDmaStaging=1` (`NSDMA.TXT`), an xHCI machine row: exit 3, `DWORD` 1 in `Services\RdcUsb`, the key created if absent.
- `/set cm:RdcUsbInterruptMode=1` (`NSCMIRQ.TXT`), the CM machine input, offered on NT 3.1 to 4.0 without a hosted NHI: exit 3, `DWORD` 1 in `Services\RdcUsb`.
- `/set RdcUsbCmApprove=0` (`NSCMAP.TXT`), a CM row the legacy machine route takes: exit 3, `DWORD` 0 in `Services\RdcUsb`.
- `/set ehci:RdcUsbVendorConfig=0` (`NSVEND.TXT`): exit 1, either of the Tree's two route limits for an ordinary rdcuehci row with hosted controllers present, the row named `RdcUsbVendorConfig` (it has no USB tab twin); the check says which.
- `/setlevel rdcuxhci=2 rdcuehci=2` (`NSLEVEL.TXT`): exit 0, the shared `RdcUsbLogVerbosity` `DWORD` 2 in `Services\RdcUsb` with or without a hosted device, one "... machine-wide (Services\RdcUsb)." line for each driver asked.
- A registry reading (`NTREG2.TXT`) and the list (`NSSHOW.TXT`). The list must show the two written driver rows as `... (machine-wide)` and `cm:RdcUsbInterruptMode` as 1, and must not list `ehci:RdcUsbLogVerbosity`, which `/set` does not change.
- The window route: the plain window. The runner posts `IDM_SETTINGS` to the main window after selecting the tree's first item. It narrows the list with Find (`WM_SETTEXT` on the Find box) to `RdcUsbDmaStaging`, which the list then selects, and reads the note that names the selected row. It picks the choice whose item data is 0 (`CB_SETCURSEL`, then `CBN_SELCHANGE` to the dialog) and presses Apply. It answers the restart question No and closes the window, then the main window. `NSW1.TXT` to `NSW5.TXT` hold the window's captions at each stage, `NSWLOG.TXT` what the runner found, and the step is `ntwin`. The runner holds each stage 15 s under the `PHASE.TXT` names `ntwin-open`, `ntwin-found`, `ntwin-picked`, `ntwin-box` and `ntwin-after`, and the harness keeps the screen at each of them. Before closing the Settings window the runner presses its Logging level button, checks rdcucm's level 2 (`BM_SETCHECK`, read back), presses Set, answers the restart question No and closes that window (`NSW6.TXT`, `NSW7.TXT`, phases `ntwin-level` and `ntwin-levelbox`). Then a registry reading (`NTREG3.TXT`), which must hold `RdcUsbDmaStaging` `DWORD` 0 and `RdcUsbCmLogVerbosity` `DWORD` 2.
- `/set RdcUsbDmaStaging=default RdcUsbCmApprove=default cm:RdcUsbInterruptMode=default` (`NSBACK.TXT`): exit 3. A default is the row's installation value, written, never deleted: `RdcUsbDmaStaging` stays 0, `RdcUsbCmApprove` is written back as 1 and `cm:RdcUsbInterruptMode` as 0.
- `/setlevel rdcuxhci=1 rdcuehci=1` (`NSLVBACK.TXT`): exit 0, `RdcUsbLogVerbosity` `DWORD` 1 machine-wide.
- `/setlevel rdcucm=1` (`NSCMRST.TXT`), a reading (`NTREG4.TXT`), `/setlevel rdcucm=2` (`NSCMLV.TXT`), a reading (`NTREG5.TXT`), `/setlevel rdcucm=1` (`NSCMLVB.TXT`) and a last reading (`NTREG6.TXT`): each exit 0, `RdcUsbCmLogVerbosity` machine-wide 1, 2 and 1.

The checks (`oldtree.py`, `settings=True`) hold each exit and the whole text of each step (white space folded). They hold each registry reading to the values above. `RdcUsbVendorConfig` and `RdcUsbForceBulkOnly`, which no step writes, must stay as before the first step in the machine-wide key. Every `Devices` subkey must be unchanged in all six readings, a value the runner could not read (`errN`) fails them, and the leg's controller count of rdcuehci keys must hold the INF's `DWORD`. They also hold the lists and each window stage's captions and screen. A reading that is not whole fails.

The host-only self-test uses synthetic readings and media, with each
controller omitted, wrong services and root hubs, wrong exits, broken
device lists, different eject ids, missing refusal text, stale collection
answers and the window timer held against their expected verdicts. It
starts no guest and does not claim a guest reading.

## Running it

```
tests\guests\winwdm-usbd\build-rdcuusbt.cmd <MSVC 6.0 folder> <Windows 2000 DDK folder> <output folder> <WDK 7.1 folder>
python tests\guests\winwdm-usbd\run_wwusbd.py selftest --pkg <package> --boot <boot floppy> --work <folder>
python tests\guests\winwdm-usbd\run_wwusbd.py nt --system nt40 --leg file --base <disk> --pkg <package> --run <folder> --qemu <qemu-system-i386>
python tests\guests\winwdm-usbd\run_wwusbd.py w95 --leg drivers --base <disk> --boot <boot floppy> --pkg <package> --run <folder> --qemu <qemu-system-i386>
python tests\guests\winwdm-usbd\run_oldinf.py nt --system nt40 --leg xhci --inf rdcuxhcw.inf --base <disk> --pkg <package> --run <folder> --qemu <qemu-system-i386>
python tests\guests\winwdm-usbd\run_oldinf.py w95 --system osr2 --leg xhci --inf rdcuxhcw.inf --keys <seconds:key,...> --base <disk> --boot <boot floppy> --pkg <package> --run <folder> --qemu <qemu-system-i386>
python tests\guests\winwdm-usbd\run_oldinf.py selftest --pkg <package>
```

A run writes into `--run` (which must be empty): `host.log`, `cmdline-*.txt`, `pids.txt`, `qemu-*.log`, the debug console and serial logs, the screens, on NT the `.TXT` files `RUN.CMD` wrote to the floppy (`floppy\`), and `result.json` with each check, the lines of the debug console the checks read, the package's hashes and the exit code: 0 every check passed, 1 a check failed, 2 the run did not finish, 3 the guest stopped. The overlay is deleted at the end. Nothing of it is tracked. `run_oldinf.py` writes the same, and in `floppy\` the texts its checks read: on NT what `RUN.CMD` wrote, on Windows 95 what the collector left (`CLS.REG`, `ENUMPCI.REG`, `ENUMUSB.REG`, `DRIVERS.TXT`, `DONE.TXT`, `COLLECT.BAT`); its `result.json` says which checks were NOT READ and why.

`selftest` starts no guest: it reads the test drivers' import tables and holds each to its whole list (eleven kernel names, `WRITE_PORT_UCHAR` of the HAL and the two routines of `usbd.sys`; `rdcuabst.sys` also `absent.sys!RdcuAbsent`; `UT_KERNEL` in the script), and checks that neither `rdcuxhci.sys` nor `rdcuusbd.sys` imports `usbd.sys`, makes each leg's floppies and reads them back, checks each NT system's QEMU arguments, and runs the checks over logs made up for each leg's expected outcome, each line taken away in turn and a contrary line added, each of which must fail.

`run_oldinf.py selftest` starts no guest either: it checks that the package holds each INF, its image, the host files and every Windows 95 copy source (and that a copy missing the INF, the image or any host file is refused), runs each leg's NT and Windows 95 checks over the package's own INF against a made-up good reading (so the INF's service, its required models lines and their `AddService` flags are held: a package INF without a root hub's models line fails; the made-up Windows 95 reading's software keys hold only what the INF's undecorated install sections write, `DevLoader` and `NTMPDriver` included, so an INF that does not register the loader for a controller or a root hub fails too, as does one that does not copy the image to `SYSTEM32\DRIVERS`; the other values are each INF's own, which `scripts/check-wwinf.ps1` holds to the Windows 98 INF beside it in the tree), makes each leg's NT floppies and, with `--boot`, its Windows 95 INF disk from the package's files and reads them back, and runs `test_oldinf.py`, whose cases take away, rename or re-point each required id's models line in turn, take away each loader line and the root hub's `AddReg` reference, take away or re-point what copies the image, and take away each named value.
