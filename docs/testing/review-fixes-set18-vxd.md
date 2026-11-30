# The fixes of a code review of two dev merges: installer set 18 and the VxD's table and stick buffers

Code removed: the Windows 95 host covered by this record, `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read of the fixes design record 0002, section 8.10, item 6 and section 9.2 (installer change set 18), and design record 0003, section 14.12 (the VxD) describe. **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, and **each is single**.

## Answer

1. **The uninstall's give-back on XP SP3** (`inst_run.py --take`): the controller bound to `rdtother` (the test service whose image is `null.sys`; "not working (Code 38)", status `01806500`), the install with `/xhci /takeover` ("Replaced rdtother with xHCI98 on USB 3 Controller (Red Hat QEMU xHCI) (RDC).", exit code 3) wrote the record `done;rdtother;oem0.inf;0`, which was still there after the restart. The uninstall read it whole (no "not read whole" line in its log), logged "takeover: ... back 0 (recorded rdtother, oem0.inf; now rdtother, problem 38)", said "USB 3 Controller (RDC) (Red Hat QEMU xHCI): given back to rdtother." and ended with exit code 3. The record's value was deleted, the key then held nothing and was deleted ("unable to find the specified registry key" in the same start and after the restart). After the restart the controller ran on `rdtother`, started (status `0180700A`, problem 0). Windows' own install put `rdtother` back, so the restoration (`take_restore`, the path with `DI_FLAGSEX_ALLOWEXCLUDEDDRVS`) was not needed and **was not read**; nor were the key kept with a value left in it or a record of more than 16 values (the host checks below cover those rules).
2. **The VxD on Windows 95 OSR2 in the normal case** (`vmvxd.py --hc ich9`): the walk read 37 devnodes, the ICH9 EHCI and its three UHCI companions each "driver (none): may be taken", "0 PCI functions left alone"; no "table is full" line and no line of section 14.12; `RdcUsbDisableControllers` answered 0 from the registry, no bit forced. The three UHCI and the EHCI started ("6 ports, 3 companion controller(s)"), a full-speed keyboard enumerated on a companion ("UHCI port 1") and a stick at high speed on the EHCI ("EHCI port 2"); `System_Exit` stopped the controllers. As before the change (`rdcuhcd-ehci-ohci.md`). The table-full case and the stick test's buffers were not read on a guest (record 0003, section 14.12).

## What was read

| | |
|---|---|
| Source | `wt/review-fix` at its commit "Installer set 18 ...", built in its own worktree with `scripts/build.ps1 -CoreDir` naming a detached rdc-usb-core checkout at the commit `src/wdm/core.commit` names (its `candidate/xhci98`), and a detached rdc-usb-class-drivers checkout at the commit `src/nt/class.commit` names |
| Build | `build.ps1` passed: the checks' self-tests, the text check (570 files), the settings check (128 settings), every folder's build, the import check of 16 binaries in each flavour (`RDCUHCD.VXD` 18 service calls, each in its list) |
| VxD | `RDCUHCD.VXD` 72,473 bytes, SHA-256 `ad33c2c741430b08d917754e9d3f9f1f1791aad036b90d5a65c45d5a5161bfec` |
| Package | `make_pkg.py` from that build, without `nt-x64` and with nothing signed: `RDCUINST.EXE` `e65504633540989c679d4d4193ea6324559b500020e08e37f84db3294c565cac` |
| Host checks | `tests/run-host-tests.ps1`: every suite 0 failures; `test_stk` 299 checks (290 before, 9 new: the record read whole or not, and its key kept with a value or a subkey left, values beyond the 16 read at once, or unread) |
| Arrival | `scripts/arrival-installer/arrival.py check`: 100 files, 819 permitted regions, 0 differences; guard table 0 differences. `scripts/arrival-vxd/vxdranges.py check`: 0 failures |
| Scripts | `tests/guests/installer/inst_run.py --take` with `guest/XLEG.CMD` and `RDCUDEV.EXE` built from `tests/guests/rdcu-nt/guest/rdcudev.c`; `tests/guests/rdcu-vxd/vmvxd.py` with `guest/RDVXD.BAT` |
| Machines | XP: the profile of `tests/guests/rdcu-nt/run_rdcu.py` with one `qemu-xhci` at 00:0a.0, `p2=4,p3=2`. Windows 95: `vmvxd.py --win95 --hc ich9`, `ich9-usb-ehci1` at 00:1D.7 with `ich9-usb-uhci1` to `uhci3` at 00:1D.0 to 1D.2 as its companions |
| Guests | XP SP3: xHCI98's `t28pre/winxp-base.qcow2`, as `installer-decisions-68-76.md`. Windows 95 OSR2 (4.00.1111), the base `rdcuhcd-ehci-ohci.md` names (`osr2`). Each only read; a new qcow2 overlay per reading |

## Table: the readings

| System | What was done | Read |
|---|---|---|
| XP SP3 | `--take`: the controller bound to `rdtother`; `/list /xhci /takeover`; the install with `/xhci /takeover`; a restart; the uninstall `/uninstall /yes`; a restart; the record and the controller read at each step | Answer 1 |
| Windows 95 OSR2 | A start with Windows' wizards for the four controllers cancelled, `RDVXD.BAT D inst` (the file, the settings at their defaults), shut down; a start with the VxD; a keyboard (`--usb1`) and a stick plugged on the EHCI's ports; Start, Shut Down | Answer 2 |

## Notes

1. **Windows 95's wizards came back** at the start with the VxD, as in the earlier readings: Windows still has no driver of its own for the four functions, and offers one each start. They were cancelled with Escape before the shut down.
2. **The give-back's path through the restoration** (`take_restore`) needs a controller Windows does not put back on its recorded driver by itself; on this guest Windows did. No guest of the rig makes that happen yet.

## Not read

- The restoration with `DI_FLAGSEX_ALLOWEXCLUDEDDRVS`, and a recorded driver whose INF marks it `ExcludeFromSelect`.
- The record's key kept with values left in it, and a record of more than 16 values, on a guest (host checks alone).
- `inst_priv_copy`'s deletion of a copy that differs (no guest makes the copy differ).
- The VxD with a full table of kept functions (more than 32 USB functions with drivers), and the stick test with a second buffer refused.
- Windows 95's first release, a real machine, and each reading more than once.
