# NUSB 3.3 and 3.6 on Windows 98 first edition

Two QEMU emulator readings for roadmap task 14.3-R (question 600), one
per installer, each from a clean overlay of the same Windows 98 first
edition base (4.10.1998). The QEMU PC used PIIX IDE and a Pentium III CPU.
No EHCI controller or USB mass storage device was attached.

## What was read

The pristine English installers, `nusb33e.exe` and `nusb36e.exe`, were
run separately from an IDE disk. The packages' SHA-256 values match
[design record 0002, section 7.5](../design/0002-installer-and-tree-adaptation.md#75-the-classifier-as-written-change-set-7).
The rig captured the installer dialog, dismissed it, and started Windows
a second time. The second boot reached the desktop in each run. The rig
then read back the guest disk.

| Installer | Dialog (first boot) | Disk readback after the second boot |
|---|---|---|
| NUSB 3.3 | "The 'Native USB disk driver for Windows 98SE ver.3.3' package is not compatible with the version of Windows you are running." | No `USBSTOR.SYS`, `USBPORT.SYS` or `USBEHCI.SYS` under `WINDOWS/SYSTEM32/DRIVERS`. |
| NUSB 3.6 | "The 'Native USB disk driver for Windows 98SE ver.3.6' package is not compatible with the version of Windows you are running." | The same three files were absent. |

## Result

NUSB 3.3 and 3.6 do not install on Windows 98 first edition. Both
installers refuse the Windows version. The disk readback checked the
three named USB files. No binding inventory, USB stack start or USB
disk access was read.
