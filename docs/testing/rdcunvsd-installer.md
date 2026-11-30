# The installer's placement of `RDCUNVSD.VXD`: host tests and checks

**Status: Historical.** The driver and its installer code were removed by question 2020. This record is kept as history.

Design record 0029, section 8 (roadmap tasks 9.11 and 9.13; question 1609): the 98 SE and ME package carries `RDCUNVSD.VXD` in `98-me\nvsd\`, and the installer places it in `SYSTEM\IOSUBSYS` where NVMENT's miniport `nvment9x.mpd` is already installed, and since question 1610 also where it is not when the Components page's box or `/nvsd` asks for it; the uninstall removes it either way. Built with MSVC 6.0, WDK 7.1 and Open Watcom 2. **The installer was built and host-tested, but was not run in a guest.** The Windows 95 readings below, and 98 SE's again with the `0400h` images, tested the layer placed by hand; they are single emulator readings.

## What was run, questions 1611 and 1612 (Windows 95)

| What | Result |
|---|---|
| `tests/host/test_nvsd.c`, gcc under WSL, `-std=gnu89` | `test_nvsd: 344 checks, 0 failures`; the 16 added are each note's and the refusal's lines held to the console's width, which the note for a miniport not read failed at 81 columns before it was broken |
| The same suite against 49 altered copies of questions 1610 to 1612's parts: the 40 of question 1610 as they apply now (the 95 note's two left out, NT's refusal given to 95 added), each branch of `inst_nvsd_alone95` (the uninstall with nothing recorded, the miniport or `/nvsd` left out, a miniport not read or an earlier layer counted, the uninstall as the install), the package row without its `winwdm\` path or with it in a folder, and the unread note and the refusal each made one word too wide | all 49 fail the suite |
| The code reading of `ISP_INSERT_CALLDOWN` in 95's first release, OSR2 and 98 SE (design record 0029, section 8.7) | as that section says, offsets and hashes there; read, not run |
| `scripts/build-installer.ps1`, `tests/run-host-tests.ps1 -Rebuild`, `scripts/build-vsd.ps1`, `scripts/check-imports.ps1` | exit 0 each: ten programs; 102 suites, 167,340 checks, 0 failures, `test_nvsd: 344 checks, 0 failures`, `test_cls: 187 checks, 0 failures`; both images of `RDCUNVSD.VXD` as before (the same SHA-256 values); 16 binaries within their lists |
| `scripts/make-packages.ps1 -NoFloppy`, with only the installer's and `RDCUNVSD.VXD`'s builds made | the `nvsd\` check passes in each flavour with the row's `winwdm\` path ("one row, nvsd\RDCUNVSD.VXD for 98 SE and ME, RDCUNVSD.VXD in winwdm\ for Windows 95, none for 2000 to 10"); the 118 faults of the parts not built, as before. The `winwdm\` folder is not made without `src\wdm`'s build (its INFs' date), so its copy of the layer and the check of its bytes were not run |

## The readings on Windows 95

**Emulator readings, single, each run once.** The rig is a test program of this reading, not tracked: QEMU 11.1's `qemu-system-i386` as rdc-usb-dos's `tests/guests/dosvm.py` starts Windows 95 (the `pc` machine, a Pentium, 32 MB, `-icount shift=2`), with QEMU's NVMe controller in PCI slot 5 (`mdts=9`, 2 MiB) over a 128 MB FAT16 disk made for each reading (D: in the guest), `C:\RT\CHK.BAT` started by `WIN.INI`'s `run=`, markers on COM1, the debug console (port `E9h`) and QEMU's `pci_nvme_read` and `pci_nvme_write` trace events to files. The load is `RDSZ95`, the 98 SE reading's `RDSZ` (section 7 of design record 0029) without a C runtime: 18 files of 4 MiB, six request sizes from 64 KiB to 2 MiB at buffer offsets 0, 512 and 3,584 bytes, written and read back unbuffered and compared in the guest; after the run the files are read from the disk image and compared on the host. The layer was put in `SYSTEM\IOSUBSYS` by hand, not by the installer.

| Base | NVMENT 3.3 (`NVMENT9X.INF` in `WINDOWS\INF`, `NVMENT9X.MPD` in `C:\WIN95`) |
|---|---|
| 95 OSR2, 4.00.1111, base SHA-256 `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50` | installed at the first start, no question; `IOSUBSYS\NVMENT9X.MPD` SHA-256 `e9e9c83b0d0398870e3e03c1dd9a66fcb54ce5e4d59c0ac8bce6d090df2bf729` |
| 95 first release, 4.00.950, base SHA-256 `bde84ebf320c6aa289fda5997825e0f5d661740f63b20419cdae5f04639f6712` | not installed: in two runs (NVMENT's files on a floppy image, then in the INF folder) "New Hardware Found: PCI Card" with an hourglass that did not end in 50 minutes; nothing further read |

| On OSR2 | No layer | Test image, `040Ah` (`b8c65875...`) | Test image, `0400h` (`d9a378fb...`, the bytes the build now makes) |
|---|---|---|---|
| The layer | none | in `IOSUBSYS`; the debug console silent: not loaded | `registered 00000001`; NVMENT's DCB claimed, demand `0609h`; five logical DCBs and two of the IDE port driver left; no `phys_sgd still demanded` |
| 64 KiB to 512 KiB | whole (64 of 64 KiB ... 8 of 512 KiB) | the same | the same |
| 1 MiB, per 4 MiB file | 64 of 63 KiB and 4 of 16 KiB | the same | 4 of 1 MiB |
| 2 MiB | 64 of 63 KiB and 2 of 32 KiB | the same | 2 of 2 MiB |
| Compared | 0 dwords differ in the guest; 18 files, 0 dwords differ on the host | the same | the same |

The commands are those of the first of the reading's runs, the same at each of the three buffer offsets. The guest started again after each shut down and the load ran at each start (in the `0400h` reading 23 times in 77 minutes); the host's compare is of the files the last run left, each whole. The rig now runs the load once.

The release image of `0400h` (`f71db594...`), read on OSR2 after, with the load run once: the same commands as the test image's (whole from 64 KiB to 2 MiB, 4 of 1 MiB, 2 of 2 MiB), 0 dwords differ in the guest, 18 files and 0 dwords differ on the host; it writes nothing to the debug console.

## The 98 SE reading again, with the `0400h` images

**Emulator readings, single, each run once** (question 1611: 98 SE read again after the version changed). The machine of design record 0029's section 7 reading (`rdcunvsd-arrival.md`, "The reading on 98 SE"): the same `qemu-system-x86_64.exe` (SHA-256 `4959a9ab...`), q35, TCG, a Pentium III, 512 MB, a raw copy of xHCI98's q35 base of 98 SE (`ab1d4d65...`), QEMU's `nvme` on the root bus (`mdts=9`) over a 128 MB FAT16 disk made for each reading. NVMENT 3.3 was installed from the INF folder (`NVMENT9X.MPD` in `C:\WIN98`) by the Add New Hardware wizard at the first start (`IOSUBSYS\NVMENT9X.MPD` SHA-256 `e9e9c83b...`), the restart ending the emulator. The load is this section's `RDSZ95`, run once, the layer put in `SYSTEM\IOSUBSYS` by hand.

| On 98 SE | Test image, `0400h` (`d9a378fb...`) | Release image, `0400h` (`f71db594...`) |
|---|---|---|
| The layer | `registered 00000001`; NVMENT's DCB claimed, demand `0609h`; four logical DCBs left; no `phys_sgd still demanded`; the most runs in one request 510, for 2 MiB | nothing on the debug console (the release build) |
| 64 KiB to 512 KiB | whole (64 of 64 KiB, 32 of 128 KiB, 16 of 256 KiB, 8 of 512 KiB) | the same |
| 1 MiB, per 4 MiB file | 4 of 1 MiB | the same |
| 2 MiB | 2 of 2 MiB | the same |
| Compared | 0 dwords differ in the guest; 18 files, 0 dwords differ on the host | the same |

The commands are the section 7 reading's with the layer; the buffers here came in many more runs (510 at most against section 7's 4; why is not read), and the layer passed them through whole.

## What was run, question 1610

| What | Result |
|---|---|
| `tests/host/test_nvsd.c` with `rdcu_inst_nvsd.c` and `rdcu_inst_core.c`, in the runner's stage layout, gcc under WSL, `-std=gnu89`, with `/nvsd` refused on NT | `test_nvsd: 296 checks, 0 failures` |
| The same suite against 40 altered copies of question 1610's parts of `rdcu_inst_nvsd.c` and `rdcu_inst_nvsd.h`: each branch of `inst_nvsd_want` (the miniport, the box, the switch, the earlier layer), of `inst_nvsd_box` (shown, open, first state), of `inst_nvsd_mode` (the want, the package, the reading, the uninstall's place), of `inst_nvsd_switch_note` (NT's refusal moved to 95 or to any other value, made a note, 95 left out of it, its two lines made one; 95's note on 98 SE and ME, made a refusal), the new notes, each branch of `inst_nvsd_plan_text`, and the box's words | all 40 fail the suite; one earlier copy, the pending bytes taken as up to date, passed the suite at 295 checks, and the check it lacked was added before this count |
| `scripts/build-installer.ps1` (MSVC 6.0, WDK 7.1, Open Watcom 2) | exit 0: all ten programs built, each unit compiling on its own, with the script's flags (warnings are errors) |
| `tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0, and WDK 7.1 for the amd64 suites), with `/nvsd` refused on NT | exit 0: 102 suites, 167,290 checks, 0 failures; `test_nvsd: 296 checks, 0 failures`, `test_help: 256 checks, 0 failures` |
| `scripts/check-imports.ps1` over what the builds made | exit 0: 16 binaries within their lists |
| `scripts/arrival-installer/arrival.py regions --merge` (change set 0029) over the changes to `rdcu_inst_core.c`, `rdcu_inst_core.h`, `rdcu_inst_eng.c`, `rdcu_inst_eng.h`, `rdcu_inst_help.c`, `rdcuwiz.c`, `rdcuwiz.rc`, `rdcuwiz_res.h` and `README.TXT`, `scripts/refresh-arrival-sha.ps1 -Lane nvsdpkg`, then `arrival.py check` | 9 rows refreshed (in the lane's fragment); 126 files, 1,664 permitted regions, 3 line rules, 0 differences; the guard table 0 differences |

The plan's table in `test_nvsd.c` (`plans`) walks each combination of the system (98 SE and ME, NT, 95), NVMENT's miniport (present, absent), the front end (the window with the box ticked or not, the console) and `/nvsd` (given or not) from a clean system, through the box, the want, the mode, the Summary's line and the VxD steps, and holds that the layer is placed exactly on 98 SE and ME with the miniport or asked for (the window by its box, `/nvsd` only ticking it first; the console by `/nvsd`), with the Summary's line where it is placed, and that `/nvsd` refuses the run on NT and, on 95, is said in a note and changes nothing. 95's route is modelled as the engine has it: it never reaches the layer's code (question 1611's step changes that).

## What was run, the first form (question 1609)

| What | Result |
|---|---|
| `tests/host/test_nvsd.c` with `rdcu_inst_nvsd.c` and `rdcu_inst_core.c`, in the runner's stage layout (the test folder with `installer` beside it), gcc under WSL, `-std=gnu89` | `test_nvsd: 87 checks, 0 failures` |
| The same suite, at 86 checks, against 29 altered copies of `rdcu_inst_nvsd.c`, `rdcu_inst_nvsd.h` and the `RDCUNVSD.VXD` row of `rdcu_inst_core.c` (the trailing backslash, the capacity bounds, each of the three answers of the reading, each branch of the mode table, the notes, the names, the row's families and path) | 28 fail the suite; one passes, and changes nothing a caller can see (the empty-directory test, which the `n == 0` test beside it also makes) |
| `scripts/arrival-installer/arrival.py check` after `arrival.py regions --merge` recorded the engine's, the header's, the core's and the window's changes (change set 0029; five regions joined with earlier ones, the others new) | 126 files, 1,646 permitted regions, 3 line rules, 0 differences; the guard table 0 differences |
| `scripts/refresh-arrival-sha.ps1 -Lane nvsdpkg`, then `scripts/check-arrival-sha.ps1` | 4 rows refreshed (in the lane's fragment); 16 manifests, 324 rows, each SHA-256 its file's |
| `scripts/check-text.ps1`, `scripts/check-lists.ps1`, `scripts/check-settings.ps1`, `scripts/gather-fragments.py check` | each passes |
| `scripts/build-installer.ps1`: the x86 programs with MSVC 6.0, the amd64 programs with WDK 7.1, `RDCUDI.EXE` with Open Watcom 2 | exit 0: all ten programs built (`RDCUINST.EXE`, `RDCUSCR.EXE`, `RDCUFIN.EXE`, `RDCUWIZ.EXE`, `SETUP.EXE`, `RDCUIN64.EXE`, `RDCUSC64.EXE`, `RDCUFN64.EXE`, `RDCUWZ64.EXE`, `RDCUDI.EXE`), each unit compiling on its own, `rdcu_inst_nvsd.c` among them, with the script's flags (warnings are errors) |
| `tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0, and WDK 7.1 for the amd64 suites) | exit 0: 102 suites, 167,081 checks, 0 failures; `test_nvsd: 87 checks, 0 failures` |
| `scripts/build-vsd.ps1` | exit 0: `RDCUNVSD.VXD`, release 6,870 bytes, SHA-256 `67e91fdbd7b6983bbd983f49bea935fea7d92f4cc80a0ce55f558628caea51cf`; test build 7,874 bytes, SHA-256 `b8c65875b54f8c9bae1f36d8924a60a303923309e1b5cfb5fb058a5e6f9e2798`; every link check passes |
| `scripts/make-packages.ps1 -NoFloppy`, with only the installer's and `RDCUNVSD.VXD`'s builds made | In each flavour `98-me\nvsd\RDCUNVSD.VXD` is copied (the bytes and SHA-256 of that flavour's image above) and the check passes: "98-me\nvsd\ held to instPkgFiles: one row, nvsd\RDCUNVSD.VXD for 98 SE and ME alone". The run ends with 118 faults, each a part this run did not build (`src\wdm`, `src\wdm\ehci`, the connection manager, `RDCUPFW`, the network driver, the mark service, `rdcuqual`, the class drivers), which the whole build makes. Its first run stopped at a parse error in the new block (a variable followed by a colon in two messages), corrected before this run |
| `scripts/check-imports.ps1` over what these builds made | exit 0: 16 binaries within their lists, `RDCUNVSD.VXD` (2 service calls) and the ten installer programs among them |

The suite's model of the VxD steps (`apply` in `test_nvsd.c`) repeats what `vsd_do` does in `rdcu_inst_eng.c` for each operation of `inst_vsd_next`, over the file in `IOSUBSYS`, its `.TMP`, the `WININIT.INI` lines and the record; the decisions it holds are the placement with the miniport and none without it, none on a reading that proves nothing, the removal when the miniport is gone and by the uninstall, another program's file, `.TMP` and rename line left, and an earlier release updated by a queued rename.

## Not run

- On Windows 95: the first release (NVMENT's install did not finish), OSR 2.5, and the installer itself (the readings placed the layer by hand).
- On 98 SE with the `0400h` images, the reading without the layer (phase 1), which the version does not touch, and the installer placing the layer.
- The engine's Windows 95 part (`nvsd95_read`, the layer's run alone, the steps after 95's install and uninstall, their exit code with a step left or a failure of the layer's, and the run alone with no controller planned held to `inst_nvsd_alone95`) and the 98 SE and ME run of the tools alone reaching the layer: compiled, not run by a host suite.
- The window's and the console's self-tests (`RDCUWIZ.EXE /selftest`, `RDCUINST.EXE /selftest`), which lay out the Components page with the new box in two added variants and measure its words: both images ask Windows for an administrator's approval, and the host run was refused ("Permission denied"); not run.
- The engine's and the window's parts of question 1610: the record read for a layer placed earlier (`nvsd_earlier`), the box shown and handed over (`rdcuwiz.c`), and the switch's refusal on NT and note on 95 printed (`inst_eng_begin`) are compiled, not run by a host suite.
- The whole build, `scripts/build.ps1`, and so a complete package: `scripts/make-packages.ps1` was run without the other parts' builds.
- The engine's gates: whether `nvsd_run` is reached (`run_install_9x`, also with an other USB driver set ticked and this package's drivers not), and the Summary's line held to the same gate (`inst_eng_nvsd_plan`), are engine code no host suite models; they are compiled, not run.
- Any guest reading. Two deferred jobs are named, `win-nvsdpkg.win-nvsdpkg.nvsd-98se-nvment` and `win-nvsdpkg.win-nvsdpkg.nvsd-98se-none` (98 SE, NVMENT 3.3 installed and not installed), and their wrapper is a placeholder that exits 3: the rig is not written. Since question 1610 the second is to install the layer with `/nvsd` on 98 SE without NVMENT and read a clean start with it (design record 0029, section 8.5).

The layer was written for NVMENT 3.3 and is not known to work with another release (`docs/using/thunderbolt-usb4.md` names the release).
