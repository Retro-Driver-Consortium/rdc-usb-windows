# QEMU's WHPX accelerator: boot times and which guests run under it

Readings of the accelerator `start_qemu` chooses (`docs/build-and-test.md`, "QEMU's accelerator"; design record 0030): each guest base started from a new overlay once under WHPX and once under TCG, the time to a settled screen taken, and whether the guest answered a key; then three starts with `RDCU_QEMU_ACCEL` unset, to read the default. Every reading is an emulator reading, and each is single: one start per system and setting, on a host shared with other guests and builds, so a time is one sample under that host's load, not a mean. Nothing was read in any guest beyond its screen: no driver of this project, no device on the controller, no guest log.

## Answer

1. **Under WHPX, with `qemu-xhci` as in the main comparison, XP, Vista x86, 7, 7 x64, 10 x86 and 10 x64 reached their desktops and opened the Start menu.** Their times to a settled screen were 45.6 s, 55.8 s, 75.8 s, 64.4 s, 55.7 s and 70.8 s; under TCG 95.9 s, 95.9 s, 90.8 s, 94.5 s, 231.3 s and 221.3 s.
2. **98 SE and ME did not run under WHPX with `qemu-xhci`.** QEMU ended 10.6 s (98 SE) and 5.5 s (ME) after its start with exit code 3, its error output `WHPX: failed to unmap GPA range`. The same with the controller's MSI and MSI-X off (`msi=off,msix=off`): 10.5 s and 5.5 s, the same line. Without `qemu-xhci`, under WHPX, ME reached its desktop and opened its Start menu; 98 SE showed "Explorer: This program has performed an illegal operation and will be shut down", and the key changed nothing on the screen.
3. **2000 did not boot under WHPX.** With its profile's `-cpu pentium3,-apic`, QEMU ended before its QMP socket answered, with nothing in its error output; started again by hand with the same machine, processor and `-accel whpx -accel tcg`, paused (`-S`), it ended with a segmentation fault (exit status 139 in the shell), and with `-accel whpx,kernel-irqchip=off` it was still running when ended 20 s later. Started for a reading with `whpx,kernel-irqchip=off`, it showed the Windows 2000 start-up screen with "Starting up..." and an empty bar for the reading's 900 s.
4. **XP x64 and Vista x64 did not boot under WHPX.** XP x64's screen stayed black for the reading's 1,500 s; QEMU's `info registers`, read twice 2 s apart once during it, gave the same `RIP=fffff8000081dbe2` both times. Vista x64 passed its Advanced Boot Options and stopped on a blue screen, `*** STOP: 0x0000005C (0x000000000000010B,0x0000000000000003,0x0000000000000000,0x0000000000000000)`; QEMU was ended by hand through QMP at 264 s. With `whpx,kernel-irqchip=off` QEMU ended by itself with exit code 0 after 20.6 s (XP x64) and 38.6 s (Vista x64, after its Advanced Boot Options); with `-action reboot=shutdown`, which every start had, a guest's restart ends QEMU with exit code 0. A guest restart could explain these exits, but their cause was not established: no screen was taken just before either end. Under TCG both reached their desktops and opened the Start menu.
5. **Under TCG the other nine systems reached their desktops; 98 SE and ME showed the Add New Hardware Wizard for the controller**, and the key changed nothing on their screens. On 10 x86 and 10 x64 the Start menu was not open 4 s after the key (50 and 0 pixels).
6. **No fallback was observed.** No start shows QEMU taking the `-accel` after `-accel whpx`; a guest that fails once WHPX has started is not caught by it. The `accel-<start>.txt` of every WHPX start but 2000's first read `whpx`; the accelerator of 2000's first failure was not read, as it ended before QMP answered.

7. **The default, with `RDCU_QEMU_ACCEL` unset, chose as `ACCEL_VETTED` says.** The profile key passed to `start_qemu` as `guest`: `xp` and `1064pc` got `-accel whpx` before `-accel tcg,thread=multi`, and their `accel-<start>.txt` read `whpx (RDCU_QEMU_ACCEL: vetted default (xp))` and `whpx (RDCU_QEMU_ACCEL: vetted default (1064pc))`; both reached their desktops and opened the Start menu, in 65.7 s and 55.7 s. `98se` got no `-accel`, its file read `tcg (RDCU_QEMU_ACCEL: not set, 98se not vetted)`, and it showed the Add New Hardware Wizard at 20.6 s.

So WHPX serves the XP, Vista x86, 7, 7 x64, 10 x86 and 10 x64 guests of these readings, which are the profiles of `ACCEL_VETTED` (`xp`, `vista`, `7`, `764`, `10pc`, `1064pc`); 98 SE, ME, 2000, XP x64 and Vista x64 are read under TCG, as before. Vista x86's reading was made on the base `vista.img`; the profile `vista`'s earlier readings used `t28pre/vista-base.qcow2`, which was not read under WHPX.

## Table

Time: seconds from QEMU's start to the first of four screen dumps, taken 5 s apart, that were the same, with 8 or more colours among 4,000 sampled pixels, the last of the four after 20 s; for 7 x64 and Vista x64 it includes the Advanced Boot Options, walked to "Start Windows Normally" as `run_rdcu.py`'s `boot_menu` does. Start menu: Ctrl+Esc sent after that, and the pixels that differed 4 s later. Load: the host's processor use, the mean of two 2 s samples of `\Processor(_Total)\% Processor Time` taken just before the start; a start waited while it was 75% or more.

| System | WHPX | TCG | Load (WHPX / TCG) |
|---|---|---|---|
| 98 SE | QEMU ended at 10.6 s: `WHPX: failed to unmap GPA range` | 25.6 s; wizard in front, 0 pixels | 52 / 60 |
| ME | QEMU ended at 5.5 s: the same line | 35.6 s; wizard in front, 0 pixels | 64 / 57 |
| 2000 SP4 | QEMU ended before QMP answered; no output | 30.6 s; Start menu, 85,708 pixels | 60 / 57 |
| XP SP3 | 45.6 s; Start menu, 208,522 pixels | 95.9 s; Start menu, 208,526 pixels | 67 / 62 |
| Vista x86 | 55.8 s; Start menu, 201,216 pixels | 95.9 s; Start menu, 206,040 pixels | 45 / 45 |
| 7 SP1 | 75.8 s; Start menu, 211,773 pixels | 90.8 s; Start menu, 211,773 pixels | 57 / 68 |
| 7 SP1 x64 | 64.4 s; Start menu, 211,773 pixels | 94.5 s; Start menu, 211,773 pixels | 58 / 60 |
| XP x64 SP2 | No settled screen in 1,500 s; black | 25.6 s; Start menu, 208,937 pixels | 70 / 52 |
| Vista x64 | STOP 0x5C; ended by hand at 264 s | 103.8 s; Start menu, 217,454 pixels | 62 / 61 |
| 10 x86 22H2 | 55.7 s; Start menu, 444,826 pixels | 231.3 s; 50 pixels | 65 / 74 |
| 10 x64 22H2 | 70.8 s; Start menu, 444,826 pixels | 221.3 s; 0 pixels | 52 / 46 |

With `RDCU_QEMU_ACCEL` unset, one start each:

| System | Profile key | Accelerator (`accel-<start>.txt`) | What was seen | Load |
|---|---|---|---|---|
| XP SP3 | `xp` | `whpx (RDCU_QEMU_ACCEL: vetted default (xp))` | 65.7 s; Start menu, 208,889 pixels | 44 |
| 10 x64 22H2 | `1064pc` | `whpx (RDCU_QEMU_ACCEL: vetted default (1064pc))` | 55.7 s; Start menu, 444,898 pixels | 51 |
| 98 SE | `98se` | `tcg (RDCU_QEMU_ACCEL: not set, 98se not vetted)` | 20.6 s; wizard in front, 0 pixels | 42 |

Further WHPX starts, one each:

| System | Setting | What was seen | Load |
|---|---|---|---|
| 98 SE | No `qemu-xhci` | 30.6 s; the Explorer fault box, 0 pixels | 54 |
| ME | No `qemu-xhci` | 30.6 s; Start menu, 16,976 pixels | 55 |
| 98 SE | `qemu-xhci,...,msi=off,msix=off` | QEMU ended at 10.5 s: `WHPX: failed to unmap GPA range` | 62 |
| ME | `qemu-xhci,...,msi=off,msix=off` | QEMU ended at 5.5 s: the same line | 54 |
| 2000 SP4 | `whpx,kernel-irqchip=off` | No settled screen in 900 s; the start-up screen, its bar empty | 50 |
| XP x64 SP2 | `whpx,kernel-irqchip=off` | QEMU ended at 20.6 s, exit code 0 | 50 |
| Vista x64 | `whpx,kernel-irqchip=off` | QEMU ended at 38.6 s, exit code 0, after the Advanced Boot Options | 53 |

## What was read

| | |
|---|---|
| QEMU | 11.1.0 (`qemu-system-x86_64 --version`: "QEMU emulator version 11.1.0 (v11.1.0-12130-ge470268ff4)"); `qemu-system-x86_64 -accel help`: `tcg`, `whpx`; `qemu-system-i386 -accel help`: `tcg` |
| Code | `tests/guests/qemuguest.py`'s `start_qemu` and `accel_args` as committed with this record. Each WHPX start's `cmdline-<start>.txt` ended `-accel whpx -accel tcg` (98 SE, ME, 2000) or had `-accel whpx` before `-accel tcg,thread=multi`, with `,kernel-irqchip=off` after `whpx` in the three starts of "Further WHPX starts"; its `accel-<start>.txt` read `whpx (RDCU_QEMU_ACCEL: applied)`, but for 2000's first, which ended before it was written. Each TCG start's read `tcg (RDCU_QEMU_ACCEL: not set)` in the first readings, before the default was made, and `tcg (RDCU_QEMU_ACCEL: tcg forced)` in Vista x86's and 10 x86's, run with `RDCU_QEMU_ACCEL=tcg`. The starts with the variable unset: the second table above. The first readings ran with `start_qemu` as it was before the default; Vista x86's, 10 x86's and the default's with the default in |
| Bases | Each only read, through a new qcow2 overlay per start, deleted after. From xHCI98's `vm` folder: 98 SE `t26/win98-clean.qcow2`, ME `t37me/winme-stock-base.qcow2`, 2000 `t26/win2k-clean.qcow2`, XP `t28pre/winxp-base.qcow2`, 7 `t28pre/win7-base.qcow2`, 7 x64 `t28pre/win7-x64-base.qcow2`, XP x64 `t27/winxp64-base.qcow2`, Vista x64 `t28pre/vista-x64-base.qcow2`, Vista x86 `vista.img` (a qcow2 file). 10 x64 and 10 x86: the i440FX bases kept beside this project's guests, `installer-first-installs-more-systems.md`'s and `installer-list-first-reading.md`'s (10.0.19045.2965, their READMEs). Not hashed for these readings |
| Machine | Each base's profile, as `run_e0.py`, `run_rdcu.py` and `installer/inst_run.py` give it: 98 SE and ME `-machine pc -cpu pentium3 -m 256`; 2000 `-machine pc,acpi=off -cpu pentium3,-apic -m 512`; XP `-machine pc -cpu pentium3 -smp 2 -m 1024`; Vista x86, 7, 7 x64, XP x64 and Vista x64 `-machine pc -cpu qemu64 -smp 2 -m 2048`; 10 `-machine pc -cpu qemu64 -smp 2 -m 3072`; 10 x64 `-machine pc -cpu qemu64 -smp 2 -m 4096`; from XP on `-accel tcg,thread=multi`; from 2000 on `-rtc base=localtime`. Every start: std VGA at 00:02.0 (Cirrus on 2000), `-nic none`, the overlay as the first IDE disk, `qemu-xhci` with `p2=4,p3=0` and nothing on it but where the table says otherwise, `-action reboot=shutdown`, `-display none`, QMP on TCP |
| How | A timing script, not kept in the repository (so the figures below cannot be reproduced from it; the per-start command-line, accelerator and screen files named above were likewise not committed), that calls `qemuguest.start_qemu`, `grab`, `send_chord` and `stop_qemu`; one start at a time. Before every start the host's load was read as above |
| Not read | Windows 8.1, x86 and x64: both disks are empty and the maintainers chose to skip 8.1 (the bases' README: Setup stops at the product key, no key was used); the one start made on the x64 disk, under WHPX, got SeaBIOS's "No bootable device". Whether WHPX changes what a driver reading sees was not read |
