# Shared changes in the 98-up programs, emulator readings

Single emulator readings (question 2152, record 0232) of the 98-up programs built from branch `wt/fe95nt` (the 0.1.2.0 zip with the five programs below replaced): `SETUP.EXE`, `RDCUINST.EXE`, `RDCUSCR.EXE`, `RDCUWIZ.EXE` and `RDCUFIN.EXE`. Old and new SHA-256 of each replaced file are in the scratch note `replaced-hashes.txt` (new `SETUP.EXE` `6667a756...`, `RDCUINST.EXE` `14e2897f...`, `RDCUSCR.EXE` `cabe6f9e...`, `RDCUWIZ.EXE` `8e4f7b56...`, `RDCUFIN.EXE` `a537973c...`).

## What was read

On each system, one boot on a qcow2 overlay of a read-only xHCI98 base, QEMU's `qemu-xhci` (four USB 2.0 ports, no device plugged), the package on a vvfat medium:

1. `RDCUINST /console /list /nopause`, then `RDCUSCR /list`, each with its exit code and text sent to COM1.
2. `SETUP.EXE` through Start, Run: the wizard pages by Alt+N (Welcome, Components, Basic drivers, Class drivers, Manufacturer drivers, Summary), the Settings sheet by Alt+S on the Components page, then closed. Install was never pressed; nothing was changed in the guest.

Windows 98 SE and ME first showed the Add New Hardware Wizard for the xHCI controller; it was cancelled before the readings.

## Readings

| System | Base | Console `RDCUINST` | `RDCUSCR /list` | `SETUP.EXE` pages and Settings sheet |
| --- | --- | --- | --- | --- |
| Windows XP SP3 | `t28pre/winxp-base` | exit 0 | exit 0 | PASS, all six pages, Settings "RDC USB Settings" (page 1 of 2, More, Advanced) |
| Windows 98 SE (4.10.2222 A) | `t26/win98-clean` | exit 0 | exit 0 | PASS, all six pages, Settings opens (single page) |
| Windows 2000 SP4 | `t26/win2k-clean` | exit 0 | exit 0 | PASS, all six pages, Settings (page 1 of 2, More, Advanced) |
| Windows ME (4.90.3000) | `t37me/winme-stock-base` | exit 0 | exit 0 | PASS, all six pages, Settings opens (single page) |

Each: single emulator reading, PASS. In all four the console and `/list` text ends "No changes were made." with "Exit code 0. The log is (none).", and the Summary page opens with "Nothing has been changed yet."

Observed per system (not failures):

- XP and 2000 find the xHCI controller and list it (2000: "Universal Serial Bus (USB) Controller", action Install, Device Manager name "USB 3 Controller (Red Hat QEMU xHCI) (RDC)"). 98 SE and ME list "No supported device found. drivers stored for later", since Windows had no installed USB 3 controller after the wizard was cancelled; the text explains the wizard returns after restart.
- Components page: 98 SE shows the USB Mass Storage line "NUSB storage found. Setup keeps it"; on 98 SE `rdcumsc` is "left out: a driver already serves this", on ME "left out: not carried in this package".
- Class drivers differ by system as designed (98 SE copies `rdcuflp9`, ME copies `rdcuflpm`, `rdcuprnm`, `rdcuptpm`).
- The Settings sheet on 98 SE and ME shows the Windows 2000-to-7 setting greyed and no page counter.
- A Windows 98 and 2000 guest clock jumps, so screen timestamps are unreliable. Esc on a wizard page cancels the wizard.

## Evidence

Scratch folder `E:/rdc-usb-scratch/fe95nt/q2152/results/`, kept until the merge is confirmed: `xp-setup`, `xp-wiz` (the direct wizard on XP), `98se-setup`, `2k-setup`, `me-setup`, each with `serial-*.log` (console lists), `screens/` (every page and the Settings sheet), `cmdline-*.txt`, `debugcon-*.log`, `host.log` or `qemu-*.out`; `NOTES.txt` and the `*.out` rig logs. Aborted tries kept beside them: `xp-setup-try1`, `-try2`, `-try3` (wrong drive letter, stale Esc), `98se-setup-try1` (first boot only), `2k-setup-try1-wrongdrive-E` (medium letter E, not accessible), `me-setup-try1-paused-cpu` (stopped at boot for the CPU gate). The run disk overlays were deleted at the end.

Rig: `q2152/rig/q2152_nt.py` (XP, 2000; imports the rig bundle `ec1681c95-7b6acbe4`, no rig file changed), `q2152/rig/QRUN9.BAT` and `v9.sh` with the bundle's `vm9x.py` (98 SE, ME). Windows 2000's medium letter was D, XP's E, 98 SE's and ME's D.

## Not read

Install (never pressed); Windows 98 first edition; the RDC USB Tree program (not rebuilt at the tip); a plugged USB 3 device. Emulator readings only, no real hardware.
