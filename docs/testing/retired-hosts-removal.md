# The retired hosts and the NT shim taken out of the tree (task 25.9)

What was removed, and what was run on the tree after it. Host-only: neither retired host, nor the shim, was in any package, so nothing of the removal is visible in a guest, and no guest was started for it (maintainers' rule: no guest reading for a change a guest cannot show).

## What was removed, and why

`src/nt` (`rdcuusb.sys` for NT 3.1 to 4.0, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`) and the Windows 95 host in `src/vxd` (`RDCUHCD.VXD`, its INF, `core.commit`, assembly and C files) were taken out of the tree, with their builds, import lists, range maps, host suites, guest scripts and settings pages. Roadmap question 493 retired both hosts; the maintainers decided to take them out now, for release 1, without waiting for rdc-winwdm's readings. Kept: `src/vxd/pfw` and `src/vxd/vsd`, built by `scripts/build-vxd.ps1` (which now takes no core); `scripts/arrival-nt`, which arrives `src/wdm/ehci/usbdi.c`; `tests/guests/nt/firstimage`, imported by `tests/guests/detect/detect_ntold.py`; the design records and test records of the two hosts, each with a line saying the code was removed.

The NT 3.1 to 4.0 WDM shim, `src/ntwdm` (`rdcuwdm.sys`), was taken out in a second set of commits: question 492 had kept it as history until a later decision, and that decision is the maintainers': it goes, rdc-winwdm's WDMHOST now hosting this project's drivers on NT 3.1 to 4.0. Removed with it: its import list, its host suite `test_ntwdm`, the `test_ntwdm` staging in `scripts/build-programs.psm1`, the shim's guest rig (`wdmnt.py`, `wtpechk.c`, its build file and `wn.cmd`), `lifecycle.py` (only that rig imported it), `tests/ntwdm/rdcuwtst.reg` (the shim's match table) and `docs/using/settings-ntwdm.md`. Kept, because task 25.4 reads them on rdc-winwdm: `tests/ntwdm`, the test driver `rdcuwtst.sys` and its program `rdcuwctl.exe` (with `rdcuwioc.h`, moved there from `src/ntwdm`), and the Windows 98 reference rigs in `tests/guests/ntwdm` (`wtbad.py` included, which `wdm98fe.py` uses). `scripts/build-ntwdm.ps1` keeps its name and builds only those two images; `build.ps1` runs it where `tests/ntwdm/rdcuwtst.c` exists, and `scripts/gap/winwdm.py` reads the shim's `calls.tsv` only where a tree still holds it. Three cases of `tests/test-checks.ps1` that held the `src/ntwdm` folder step now hold that step.

One check changed: `scripts/check-settings.ps1` lets a `self-written` or `program-written` row of `scripts/settings/exemptions.allow` name a folder that holds no installation file, which then is a driver whose every read value needs a row. `RDCUPFW.VXD` (`src/vxd/pfw`) has no INF, and the INF its folder's parent held, `rdcuhcd.inf`, was the file its exemption rows relied on; the rows now name `src/vxd/pfw`. Three cases in `tests/test-checks.ps1` hold it: a folder with no installation file and no row belongs to no driver; a `self-written` row makes it the driver of its values; a value read there that no row names fails.

## What was run

On the branch at its head (`wt/retire`), on this machine, one heavy slot, all emulator-free host runs:

| Run | Result |
|---|---|
| `scripts/check-text.ps1` | OK, 1385 files, ASCII with CRLF |
| `scripts/check-lists.ps1` | OK, 37 ticked tasks, every summary sentence agrees (task 25.9 added to the ticked list) |
| `scripts/check-settings.ps1` | OK, 190 settings, each written by its driver's installation file or listed as written by the driver itself, and documented |
| `scripts/check-suites.py` (inside `build.ps1`) | OK, 29 self-test cases; 89 suite files, 90 rows |
| arrival manifest check (inside `build.ps1`) | OK, 15 manifests, 308 rows |
| platform check (inside `build.ps1`) | OK, 315 C files |
| `python scripts/arrival-nt/arrival.py check` | 1 file, 130 permitted regions, 27 rename rows, 0 differences |
| `scripts/build-vxd.ps1` | `RDCUPFW.VXD` and `RDCUNVSD.VXD`, release and qemu, each linked and held by its link checks; callcheck, omfcheck and check-pfw or check-vsd 0 mismatches |
| `scripts/build-ntwdm.ps1` | `rdcuwtst.sys` and `rdcuwctl.exe` built (the first run, before the shim went, also built `rdcuwdm.sys` release and qemu) |
| `scripts/check-imports.ps1`, flavour release and qemu | OK: 4 and 6 binaries within their lists (the two VxDs, the test driver and program; before the shim went: 5 and 7) |
| `tests/run-host-tests.ps1 -Rebuild` | 98 suite runs, 167,121 checks, 0 failures (before the shim went: 99 runs, 167,175 checks; the first run of that set met `INTERNAL COMPILER ERROR` building `test_names`, a suite this change does not touch; the second run built it and passed) |
| `tests/test-checks.ps1` | All 521 cases passed (522 before the shim went) |

## What was not run

The whole `scripts/build.ps1` was not run to its end on this machine: its step of rdc-usb-core's host tests needs the kits named by environment variables (NASM, MSVC 6.0, Open Watcom), and a local run cannot set them. So `src/wdm`, `src/wdm/ehci`, `src/wdm/usbd`, `src/installer`, `src/tree`, the class images, the packages, and the names, path and key checks (which read their outputs) were not built or run here. Nothing the branch changed is read by them: a search of `scripts/make-packages.ps1`, the names and path checks' lists, `src/installer`, `src/tree` and `src/wdm` for the removed paths, names, scripts and settings pages found only comments: references to the retired NT host's `ntos.c` in `src/wdm/ehci/README.md` and in two comments of `src/wdm/ehci/rdcu_ehci_os.c`. The unrun builds and the packaging do read the comment-only changes this branch made in `src/installer/rdcu_inst_stk.h`, `src/wdm/class.commit`, `src/wdm/ehci/core.commit` and `src/wdm/ehci/rdcu_ehci_os.c`. The full build and the checks after it remain unrun on this branch; the batch's whole build is the run that covers them.
