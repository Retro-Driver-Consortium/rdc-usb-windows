# The installer's and the Tree's hardening (change set 17): the uninstall from the installed copy on XP and 7 x64, the Tree's Properties command on 10 and 98 SE

Readings of design record 0002's change set 17 (section 9.2): the uninstall run from the installed copy, which hands the uninstall to a copy of itself in a folder of its own under TEMP, on Windows XP SP3 and Windows 7 SP1 x64; and the USB Tree's Properties command on Windows 10 x86 and Windows 98 SE. Every reading here is an emulator reading, in QEMU under TCG, each made once (single). Nothing was read on a real machine.

## Answer

1. **The uninstall from the installed copy now ends with its copy's exit code.** On XP (`C:\RDCUSB\RDCUINST.EXE /uninstall /yes /nopause`) and on 7 x64 (`C:\RDCUSB\RDCUIN64.EXE`, the same switches) the program started its copy, waited for it, and ended with exit code 3, the copy's own ("relaunch: the copy ended, exit code 3 (read 1)" in the log; the batch file read `%ERRORLEVEL%` 3). Before set 17 the same run returned 0 at once.
2. **The copy's folder was a new one of its own name, given to the Administrators and SYSTEM alone, and removed after the copy ended.** XP: a folder named `RDCUE898.CF5` under the user's TEMP folder; 7 x64: one named `RDCU0A85.759` under it. While the copy ran, `cacls` read the folder and the copy each as `BUILTIN\Administrators:F` and `NT AUTHORITY\SYSTEM:F`, nothing else. After the run, no `RDCU*` folder was under TEMP on either system ("relaunch folder ... removed" in the log); there was none before the run either.
3. **The installed program, in use while its run waited, went at the restart with the install folder.** After the uninstall `C:\RDCUSB` held only `RDCUINST.DEL` (XP) or `RDCUIN64.DEL` (7 x64), and the registry's list of files for the next start named that file (twice: the uninstall schedules a program's `.DEL` once when it renames it and once more when it passes over that name; the second line is harmless) and then `C:\RDCUSB` ("C:\RDCUSB will be removed at the restart."). After the restart `C:\RDCUSB` was gone and the list was empty on both systems. The controller was back without a driver (problem 1 on XP, 28 on 7 x64), the driver files and the folder of the local copies gone, as an uninstall leaves them (`installer-first-installs.md`).
4. **The Tree's Properties command opens the device's properties on Windows 10.** With Windows' own xHCI controller selected, Enter (the command's key) opened Device Manager's property sheet of "Standard USB 3.0 eXtensible Host Controller - 1.0 (Microsoft)", General tab, "This device is working properly." That is `rundll32.exe` started by its full path with `devmgr.dll` by its full path.
5. **On Windows 98 SE the Tree starts and the Properties command is greyed, as it arrived.** The command is offered on NT-family systems alone (`envNt`): the Action menu showed Properties greyed with the "USB" item selected, and Enter opened nothing. The Tree started and drew its tree, so its libraries load by their full paths there and it imports nothing 98 SE lacks. That the command still opens properties on 98 SE cannot be read: it never did there.

## What was read

| | |
|---|---|
| Source | `wt/inst-harden` at `7ca02a4`, built in its own worktree with `scripts/build-installer.ps1`, `build-tree.ps1` and `build-wdm.ps1` (release) against rdc-usb-core at `fdc97bdcba3fe4500d354361dd5d56aad4db9045`. The programs read were built before the last edit of `f8ace76`, which moved two `#include` lines of `rdcu_inst_eng.c` (no code changes; the images differ by their link stamps) |
| Package | `tests/guests/installer/make_pkg.py` with `--signed` from `tests/guests/rdcu-nt/make-package.ps1` (the amd64 image and catalog signed with a throwaway self-signed certificate made for the package and deleted with its key; no real key used). By SHA-256: `RDCUINST.EXE` `9ea324d8f95f059cb7a0d4d2c7534a4161d9201a6dcef4a715905c1f0363a04f`, `RDCUWIZ.EXE` `0239e0bddc6cde5785f05fc9772705994c9d7e4e9dabb9dfe0b6e863d344ff88`, `RDCUIN64.EXE` `8ee6e71b97240c0c3cec56e6fe6ffc7f2396f740e1f35ffb71fa35244143eabe`, `RDCUWZ64.EXE` `2ee61caf861888202727c0e57518f8de7ab176ca449b98ccac562e995cdc44b0`, `RDCUTREE.EXE` `0ef6d74ee5c773527bcb15e2292f9e0fc723b368167e0eff84b4601a3a62a804`, `RDCUTR64.EXE` `5d32c6be6f8c40b360bc2f9160147fa525803f549f08d784e397ea4b2678e3bf`; `nt-x86/rdcuxhci.sys` `52b9f4ab170a0d987eea4be02a9eb794f9ca191c58e8f45d7d30c18bab98dbb6`, `nt-x86/rdcuhlpr.sys` `a22d2222ad2f7d0e4ff18f322a2bfd5dcd69a1e1684a50e7b9f220397ec377b9`, `rdcuxhci.inf` `c3cd1a59f546c910dcac867f1e5fcb2f7d72ffc7a64740539661d919887c7da3`, `nt-x64/rdcuxhci.sys` `26c33f11294faa210a08649a83d2068cb6fb1d93d208dc1136356556bb9b0965`, `nt-x64/rdcuxhci.inf` `e0791879dc04f2f6fbef1a233f06d102490058871114b5b0c0379958242ca498`, `nt-x64/rdcuxhci.cat` `d5ea805e13ca97fa5f3be5e080d8cd31b01ab2f5530e452f5c31d380a96cf3b6`. No `RDCUDI.EXE` (no Open Watcom among the build's kits; the 98 SE and ME helper is not used by these readings) |
| Scripts | `tests/guests/installer/inst_run.py --installed-uninstall` with `guest/ULEG.CMD` and `guest/UWATCH.CMD` (XP, 7 x64); `tree_nt.py --keep` and then steps by hand through `tests/guests/rdcu-9x/vm9x.py --port N keys`, `shot` and `hmp` (10); `vm9x.py new` and `start`, the Tree copied onto the medium, steps by hand (98 SE). The device tool `RDCUDEV.EXE` built from `tests/guests/rdcu-nt/guest/rdcudev.c` as it stands |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, on a host whose processor was fully loaded by other work |
| Machines | XP and 7 x64: the profile of each system (`tests/guests/rdcu-nt/run_rdcu.py`), one `qemu-xhci` at 00:0a.0 (`p2=4,p3=2`), nothing plugged. 10: the `10pc` profile, the same controller. 98 SE: `vm9x.py`'s machine, `qemu-xhci` with no driver (the Add New Hardware wizard for "PCI Universal Serial Bus" cancelled) |
| Guests | XP SP3: `t28pre/winxp-base.qcow2`. 7 SP1 x64: `t28pre/win7-x64-base.qcow2`, test-signing mode set at the set-up start. 10 x86 22H2 (10.0.19045): the base of `installer-list-first-reading.md`. 98 SE 4.10.2222 A with NUSB 3.3: xHCI98's `t26/win98-clean.qcow2`. Each only read; a new qcow2 overlay per reading |

## The uninstall from the installed copy

The install (`RDCUINST.EXE` or `RDCUIN64.EXE /yes /nopause /notray`, from the package on the medium) ended with exit code 3 on both systems; the guest was switched off and started cold; then the installed copy's console program was run from the batch file with `/uninstall /yes /nopause /log`, `UWATCH.CMD` reading TEMP once a second beside it.

| | XP SP3 | 7 SP1 x64 |
|---|---|---|
| Program run | `C:\RDCUSB\RDCUINST.EXE` | `C:\RDCUSB\RDCUIN64.EXE` |
| What it printed (the copy's full path, which the program prints, shortened here to its folder under TEMP) | "The uninstall continues in a copy of this program in the folder [RDCUE898.CF5 under TEMP], so this one in C:\RDCUSB can be removed." then "The uninstall ran in the window that opened; its exit code is this one's." and "Exit code 3." | The same, with the folder `RDCU0A85.759` under TEMP |
| Exit code read by the batch file | 3 | 3 |
| The copy's run (its log) | The root hub and the controller removed, the driver's files, the local copies, `RDCUTREE.EXE`, the Add/Remove Programs entry; "C:\RDCUSB\RDCUINST.EXE is in use: renamed C:\RDCUSB\RDCUINST.DEL, deleted at the restart"; "C:\RDCUSB will be removed at the restart."; exit 3 | The same with `RDCUIN64.EXE`; exit 3 |
| The starter's log after it | "relaunch: the copy ended, exit code 3 (read 1)", "relaunch folder ... removed", exit 3 | The same |
| The folder while the copy ran (`cacls`) | Folder and `RDCUINST.EXE`: `BUILTIN\Administrators:F`, `NT AUTHORITY\SYSTEM:F` | Folder and `RDCUIN64.EXE`: the same |
| `RDCU*` under TEMP before, after the run, after the restart | None, none, none | None, none, none |
| `C:\RDCUSB` after the run | `RDCUINST.DEL` | `RDCUIN64.DEL` |
| Files for the next start (`PendingFileRenameOperations`) | `C:\RDCUSB\RDCUINST.DEL` (twice), `C:\RDCUSB` | `C:\RDCUSB\RDCUIN64.DEL` (twice), `C:\RDCUSB` |
| After the restart | `C:\RDCUSB` gone, the list empty, no `rdcu*` driver file, `%windir%\RDCUSB` gone; the controller without a driver, problem 1 | The same; problem 28 |

Not read: the window's uninstall from the installed copy (`RDCUWIZ.EXE`, and on 64-bit Windows the 32-bit window starting the x64 one), the uninstall from the installed copy on 98 SE and ME (unchanged but for the folder's name), and whether a program run without elevation is refused access to the folder (the access list was read, not tried).

## The Tree's Properties command

| | Windows 10 x86 | Windows 98 SE |
|---|---|---|
| The Tree started | From the medium through Start, Run; its first reading of the system took several minutes under the loaded host ("Not Responding" in the title meanwhile), then the tree drew: "USB xHCI Compliant Host Controller (Windows)", its root hub and six ports | From the medium through Start, Run; drew at once: "Thunderbolt and USB4", "USB" (no controller with a driver: "0 USB host controllers, 0 USB devices"), "PCI and bridge diagnostics" |
| Selection | The keyboard did not reach the tree control, so a USB tablet was plugged into the controller through the monitor (`device_add usb-tablet`) and the controller's item clicked with it; the detail pane showed "Driver: USBXHCI", "Status: 0x0180600A (started)" | "USB" selected by Down |
| Enter | Device Manager's property sheet for "Standard USB 3.0 eXtensible Host Controller - 1.0 (Microsoft)": General, Driver, Details, Events; "This device is working properly." | Nothing opened |
| Action menu | Read with "My Computer" selected, before the controller was clicked: Properties greyed (no device), as it arrived | Safely Remove, Restart Controller and Properties greyed |

The screens are read by eye.
