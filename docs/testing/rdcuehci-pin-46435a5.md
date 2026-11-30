# rdcuehci.sys on rdc-usb-core 46435a5: what else changed

Branch `wt/ehcipin` moves `src/wdm/ehci/core.commit` from rdc-usb-core `86e0fd7` to `46435a5`, which brings the core's records 0052 (the start masked whatever the interrupt setting, the interrupt switch the image does not call), 0054 and 0055 (a control data stage in several qTDs; `control-transfer-lengths.md`, "On record 0055"). This record reads what the move could change beside control transfers: a stick written and read, a keyboard and a mouse, a hub, unplug and plug, standby, shut down. Every reading is an emulator reading, in QEMU under TCG, single; one guest at a time.

## Answer

**Nothing read differed from the image before the move.** On 2000 SP4, XP SP3, ME and 98 SE the stick, keyboard, mouse and hub worked through the device layer, and the moves to other ports worked. Two things went wrong, and both went the same way with the image before the move, or with no driver at all:

- **ME, a shut down after a standby that ME refused:** "VMM(01) + 00013DF9 Error: 0E : 0028 : C0014DF9", read four times on one overlay: twice with the new image, once with the old one, and once with the driver not loaded (issue 0025). A shut down with no standby before it ended QEMU with either image. So it is not the move's, and it comes without `rdcuehci.sys` loaded; whether its installation or the INF's binding plays a part is not read (no run with the controller unbound).
- **98 SE with NUSB 3.3, the stick:** the device layer presented it, and NUSB's storage stack did not start on it (problem 2; `USBSTOR.SYS` with the filter `USBNTMAP.SYS`), with no drive letter. The same with the old image on the same overlay. Not a regression; why NUSB's stack does not start over this driver's device was not looked into.

## What was read

| | 2000 SP4 | XP SP3 | ME | 98 SE (no NUSB) |
|---|---|---|---|---|
| Install | `RDCUDEV havedisk`, no restart | `RDCUDEV havedisk`, the unsigned box answered; root hub and hub devnodes by `RDCUDEV update` | wizard, `D:\RDCU`, restart | wizard, `D:\RDCU`, restart |
| Stick (high speed), written and read | 4 times PASS, equal on the host | 4 PASS (3 in one start, 1 after a cold start), equal on the host | 4 PASS in the first start, then 2 more in each of four later starts, equal | no class driver there (as recorded before) |
| Keyboard, high speed | typed | typed | typed | typed |
| Mouse, high speed | moved | moved | moved | moved |
| Hub (`usb-hub`, multiple TTs) at port 5 | a full-speed keyboard behind it typed; the stick behind it PASS | the same | the same | the full-speed keyboard typed |
| Unplugged, plugged into other ports | stick to 4 PASS, keyboard to 6 typed | the same | the same | keyboard to 1 typed |
| Standby | not offered: the base runs with ACPI off | greyed in XP's box, the same on a new overlay with no driver installed | ME sent S3; the driver suspended the controller (3 ports suspended) and resumed it, ME then refused the standby, as in `rdcuehci-suspend-resume.md`; the keyboard, mouse and stick worked after | not offered; `SetSuspendState` faulted in `RUNDLL32` itself |
| Shut down | S5, the controller stopped, QEMU ended | S5, the controller stopped, QEMU ended | ended, but after a standby attempt: the fault above | not read |

Not read: a disable and enable on any of them (the 2000 command did not reach the guest); 98 SE's shut down; ME and 98 SE on `usb-ehci` alone; the release flavour (only the qemu flavour); a real machine.

## How each run's driver was established

Replacing or renaming a driver's file does not change the driver loaded at that moment; each change below was followed by a shut down that ended QEMU (`-action reboot=shutdown`), and the run read after it was a cold start, at which Windows loads the file then on the disk.

| Run | Driver | How it was established |
|---|---|---|
| ME, the first start with the driver and the run `n1` | New image | Installed from the medium by the wizard, then a restart that ended QEMU, a cold start; the driver's log at that start (its load and its controller's start). The qemu flavour logs no version, so the log names neither image |
| ME, `o1` and `o2` | Old image | The old file copied over `SYSTEM32\DRIVERS\RDCUEHCI.SYS` in the start before (`sw`), `fc /b` with the medium's copy on COM1 "no differences", then a shut down that ended QEMU; `o1` a cold start after it, `o2` after `o1`. The driver's log at each start shows a driver loaded; it does not show which image |
| ME, `n2` | New image | The overlay as it stood before the copy (saved and put back), a cold start |
| ME, `x1` | Not loaded | The file renamed (`RDCUEHCI.SAV`) in the start before (`rn`), a shut down that ended QEMU, a cold start; the driver's log of that start is empty (the qemu flavour writes its load line first), where every start with it loaded wrote one |
| 98 SE with NUSB, `a4` | Old image | Copied as on ME, `fc /b` "no differences", a shut down that ended QEMU, a cold start; the log as above |
| 2000 SP4, XP SP3, 98 SE | New image | Installed, its log at each start; no old image on these |

The renamed file leaves its INF binding in place; a run with the driver unbound from the controller was not made.

## What was run

| | |
|---|---|
| The new image | `wt/ehcipin`, rdc-usb-core `46435a5b746504b6a86edb1f8444900bfd0ddb0e`, qemu flavour, `902c07a1a572c1e5b98d8b533f6d0e765709bea4bb23142fb80bc3c5d63a4ba7` |
| The old image, for the comparison | `dev` `5469860` (`86e0fd7`'s pin), rdc-usb-core `86e0fd7e8b15f0a006f8fc1913b2141853daa9ff`, qemu flavour, `dd3765100326506b70156b38cfe68f92ddbaee1a51a416506da0c480ea54fada`, copied over the installed file from the medium |
| QEMU | The build of `control-transfer-lengths.md` (build 3), the ICH9 set (`ich9-usb-ehci1` with three UHCI companions) but 98 SE with NUSB, on `usb-ehci` alone; with `--sleep` (S3 offered) on XP, ME and 98 SE |
| Tools | `tests/guests/rdcu-9x/vm9x.py` and its guest scripts, `tests/guests/rdcu-nt`'s `RDCUDEV.EXE`; the machine of `rdcu-nt` for 2000 and XP |
| Images, only read, through overlays deleted after | 98 SE `w98se-nonusb.qcow2`; 98 SE with NUSB, ME, 2000 SP4 and XP SP3 as in `control-transfer-lengths.md` |
