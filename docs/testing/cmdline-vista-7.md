# The command-line leg on Vista and 7

Roadmap tasks 11.14 and 12.7 (design record 0036; design record 0002, section 9.3). Emulator readings in QEMU, single. The leg is `tests/guests/cmdline` (its `README.md` says what each step does and what each item holds); this record is the leg's first reading on Vista and 7, with the rig's changes for those systems (`tests/guests/README.md`, "Vista and 7"; `tests/guests/tree/README.md`, "The boxes").

## The build

This repository at `3f90bea6` (branch `wt/uacrig`; `src` as at `dev` `19f90f99`, the branch changing only `tests/guests`), `src/wdm/core.commit` rdc-usb-core `6e960adf`, `src/wdm/class.commit` rdc-usb-class-drivers `334f1052`; `scripts/build-wdm.ps1 -Arch x86 -Flavour release`, `build-installer.ps1`, `build-tree.ps1 -Arch x86` and `build-class.ps1`, each exit 0, and the package made by `tests/guests/installer/make_pkg.py`. From its `PACKAGE.TXT`:

| File | SHA-256 |
|---|---|
| `tools/rdcuinst/RDCUINST.EXE` | `c837321947cc3765e501e601541cea5b0d1ca15b75fa2250c8c68311d31ce40f` |
| `tools/rdcuinst/RDCUSCR.EXE` | `f2ac0ae884dc399390998594bdcfe9b2e0895d5eff495202b2715ec337a6cb0e` |
| `tools/rdcutree/RDCUTREE.EXE` | `52c4acd70510f8932b8edb7d290dd708fcf7b9acde9fffdc9434c14727c09455` |
| `nt-x86/rdcuxhci.sys` | `31bb4c3c5e49c5f71ba982b3955dd561ccad0a3f14c2735c6fe314e4d0501ddb` |

The rig was that of `bbcfed1d` (the box and out disk changes) on 7 and of `269ab92e` on Vista, with the same rig code. The 7 guest ran under TCG on the second build machine (its command line, `-accel tcg,thread=multi`), on the base image `win7-base.qcow2` (Windows 7 SP1, 6.1.7601, x86), only read. The Vista guest was started with `-accel whpx` first and `tcg` after it (the rig's accelerator for Vista; its `accel-setup.txt` says whpx), on `vista-base.qcow2` (Windows Vista SP2, 6.0.6002, x86), only read; which of the two ran was not read.

The package's `src` is earlier than design record 0036's change: its Tree has no `/devices` and its script installer gives the earlier refusal of `/devices` and `/eject`. The leg's `README.md` says what follows: the Tree's list items and `s-dev`, `s-ej` fail with what was printed.

## What was observed

Windows 7, one run, reaching `E0 END` in 1397 s; `check.txt`: 18 items, 11 PASS, 6 FAIL, 1 NOT READ.

- Elevation: every start said `E0 NOTE elevation high`. `RDCUINST.EXE /yes` (phase 1) exited 3 and every `RDCUSCR.EXE` run exited with its code on COM1, with no consent prompt answered (the host answers none after the set-up start).
- The out disk: none found at first; `CLEG.CMD` brought the disk diskpart listed as offline online ("DiskPart successfully onlined the selected disk.", "Disk attributes cleared successfully.") and found the out disk at `D:` 11 s later.
- The boxes: `t-devbox` one box, answered with Enter, 19 s from the request to the end of the step; `t-eject` one box, 13 s. The screen dumps show each box with the focus. In the runs before the rig's changes, on 7 and on Vista, the same box was not answered in over 600 s: two screen readings taken seconds apart differed in 105 points of the host's 4-pixel grid, all within 80 by 16 pixels at the box's OK button (its pulse while the box has the focus), so the screen was never taken as still; and on 7 the box's first screen dump shows it without the focus while a "Windows is not genuine" notice was up, and the Enter sent then did not close it.
- PASS: `s-show` (97 settings), `s-find`, `s-none`, `s-list` (the value absent before and after), `s-bad`, `s-unk`, `s-set` (exit 3, the value 1 after it), `s-show1`, `s-back` (exit 3, the value 0 after it), `t-ejx` (exit 1, "No USB device, and no device behind a Thunderbolt port, has the instance ID"), `stick-back` (written and read).
- FAIL, as the package predicts (7 and Vista alike): `t-dev1`, `t-devx`, `t-dev2` (exit 1, "Unknown switch /devices."), `t-devbox` (exit 1, the same text in the box), `s-dev`, `s-ej` (exit 1, the text before design record 0036). NOT READ: `t-eject`, no id from the list; its box said no device has the instance ID `(none)`, and `E0 CHECK eject-gone` failed (the stick was not ejected), as follows from that.

Windows Vista, one run, reaching `E0 END` in 1247 s; `check.txt`: 18 items, 11 PASS, 6 FAIL, 1 NOT READ, the same items in each verdict as on 7.

- Elevation: every start said `E0 NOTE elevation high`; `RDCUINST.EXE /yes` exited 3, with no consent prompt answered.
- The out disk: found at `D:` at once (Vista did not keep it offline).
- The boxes: `t-devbox` one box, 19 s; `t-eject` one box, 10 s. `E0 CHECK eject-gone` failed as on 7 (no id from the list).

## What was not read

- The Tree's list and eject items with a package that has design record 0036's change.
- The Tree's own leg (`tests/guests/tree`) on 7 with `TLEG.CMD`'s offline out disk step.
- Windows 7 and Vista: one emulator reading each.
