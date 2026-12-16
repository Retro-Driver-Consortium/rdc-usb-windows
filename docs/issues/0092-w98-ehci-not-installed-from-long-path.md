# 0092 - Windows 98 SE, the RDC EHCI driver not installed when Setup runs from a long path

**State.** Fixed in the branch for 0.1.8.0; read on Windows 98 SE in an emulator: an initial pair of runs (unfixed Setup, then fixed Setup), a second unfixed run, and two later runs of the fixed Setup on later implementations of the same change, and a last one on the final implementation (below), each run once. The cause is established from the user's Setup log and the unfixed Setup reproduced it.

## What was seen

A user report, Windows 98 SE, 0.1.7.0, on an IGEL M330C with a VIA EHCI controller (1106:3104) and an ASMedia ASM1042 xHCI controller, a fresh install with no earlier RDC USB or xHCI98 driver and no NUSB. The package was unpacked under `C:\My Documents\My Drivers\` and Setup run from there with the EHCI box ticked. The xHCI driver installed on the ASM1042; the RDC EHCI driver did not, and Setup said the helper's verdict was 0. Setup run again from the package copied to `C:\RDC017` installed the RDC EHCI driver. The user's `RDCUINST.LOG` holds both runs.

## The user's Setup log

- First run, package `C:\MY DOCUMENTS\MY DRIVERS\RDC-USB-WINDOWS-0.1.7.0\RDC-USB-WINDOWS-0.1.7.0`. The helper's probe and the ASM1042's install job ran: that job named `C:\RDCUSB\rdcuxhci.inf`, Setup's own copy, and the helper itself by its 8.3 path. The EHCI install then logged `helper: the job cannot be written (... C:\MY DOCUMENTS\MY DRIVERS\RDC-USB-WINDOWS-0.1.7.0\RDC-USB-WINDOWS-0.1.7.0\98-me\rdcuehci.inf, ...)`, verdict 0, outcome 3: no job file was written and the helper was not started for it.
- Second run, package `C:\RDC017`. The EHCI job named `C:\RDC017\98-me\rdcuehci.inf`; the helper installed `Ehci.Dev` and the controller came up on `rdcuehci`.

## Cause

The helper's job file names every path in its 8.3 form (`inst_di_jobfile` in `src/installer/rdcu_inst_core.c`, which refuses a part that is not 8.3). On 98 SE and ME the EHCI part (`ehci_run_9x`) takes `rdcuehci.inf` from the package where Setup runs (`ehci_inf_path`), not from Setup's copy under `C:\RDCUSB` as the controllers' INFs are, and passed that path as it was. Under a folder with long names the job was refused before the helper started. The other jobs that name an INF in the package or elsewhere took the same path through the same writer.

## Fix

`helper_job_section`, the one place every helper job is written, names an INF whose path is not 8.3 by its 8.3 form (`GetShortPathNameA`) when that form is 8.3 in every part, and logs both (`helper: INF <path> named <8.3 path>`). It covers every install job, the Windows 95 class job included, since all pass through it. A path with no 8.3 form is logged (`helper: INF <path> has no usable 8.3 form`). The helper's answer is read against the same name. A path with no 8.3 form is passed as before and the job is refused as before.

## Reading

Emulator readings: the initial pair, one run of each Setup, and the two repeat runs named below. Windows 98 SE on the `w98se-nonusb` base of `docs/testing/ehci-base-images.md` (no USB 2.0 stack), QEMU with a `usb-ehci` controller (8086:24CD, no companions) and a `qemu-xhci` controller, the guest's CD attached. Each start had both controllers' Add New Hardware wizards walked to the end by Enter, so that Windows lists them with no driver (a cancelled wizard leaves no device for Setup to list). The package of release 0.1.7.0 was copied with `xcopy` to `C:\My Documents\My Drivers\RDC-USB-WINDOWS-0.1.8.0\RDC-USB-WINDOWS-0.1.8.0`, and `SETUP.EXE` was started from there through Start, Run and walked by the keys Next to the Summary page and Install (the Components page showing the EHCI box offered and ticked: "this Windows has no EHCI driver"). The two runs differ in the Setup programs alone: the first used the package's own (unfixed) programs, the second the programs built from this branch put in its `tools\rdcuinst` and root. Both ran through the guest queue as jobs `issue6-r3-old` and `issue6-r3-new`; the driver script and wrapper are in the maintainers' scratch folder, not tracked.

- Unfixed Setup: the helper's probe and the xHCI install ran, then `helper: the job cannot be written (PCI\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10\BUS_00&DEV_07&FUNC_00 C:\MY DOCUMENTS\MY DRIVERS\RDC-USB-WINDOWS-0.1.8.0\RDC-USB-WINDOWS-0.1.8.0\98-me\rdcuehci.inf, result C:\RDCUSB\RDCUDI.RES, job file C:\RDCUSB\DIJOB.TXT)`, `helper verdict 0, outcome 3`: the user's failure. A second unfixed run (`issue6-r2-old`) logged the same.
- Fixed Setup: `helper: INF C:\MY DOCUMENTS\MY DRIVERS\RDC-USB-WINDOWS-0.1.8.0\RDC-USB-WINDOWS-0.1.8.0\98-me\rdcuehci.inf named C:\MYDOCU~1\MYDRIV~1\RDC-US~1.0\RDC-US~1.0\98-ME\RDCUEHCI.INF`, the job's `INF` line the 8.3 name, `RESULT installed-restart`, `helper verdict 2, outcome 1` ("done, restart needed"), and the Setup log's device list then shows the EHCI controller's devnode on `rdcuehci` with the class key `USB\0001`, whose `DeviceDesc` is `USB 2.0 Enhanced Host Controller (RDC)` (read in the same start by `RDSNAP.BAT`).
- The fixed Setup was read once more (job `issue6-r4-new`) on the implementation in which `inst_di_prepare_job` wrote the generic job and the engine itself checked the reply against the name it returned: the same lines, the same alias, `helper verdict 2, outcome 1` and the devnode on `rdcuehci`. The initial fixed run (`issue6-r3-new`) was on the first implementation, which did the naming inside `helper_job_section`.
- A last run of the fixed Setup (job `issue6-r5-new`) was on the engine of this branch's final implementation, in which `inst_di_prepare_job` writes both the generic and the Windows 95 class job and `inst_di_parse_prepared` checks the reply against the name the job carried: the same lines, the same alias, `helper verdict 2, outcome 1` and the devnode on `rdcuehci`.
- Not read: the cold start after the restart, and a device behind the controller. The binding was read in the start Setup ran in, before the restart it asks for.

The build used for the second run is this branch's installer (`scripts/build-installer.ps1`, x86 and win16). The host suite `test_dijob` checks the naming decision (`inst_di_inf_name`), with altered copies of it that it catches; the engine's `GetShortPathNameA` call itself is read by this guest reading alone.
