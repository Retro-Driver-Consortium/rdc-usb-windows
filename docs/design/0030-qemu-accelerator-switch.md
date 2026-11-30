# 0030 - The guest harness's accelerator switch, `RDCU_QEMU_ACCEL`

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it; written after its code. The switch's code, its documentation and its readings came first, on the same branch; this record was asked for by an independent review, which found that `AGENTS.md`'s "Design before code" covers a change to the test harness as well. No question is opened.

**Decision (the maintainers):** asked why some systems had not been read under WHPX, the maintainers said: "For systems vetted with whpx, those should be default for performance." Section 1's default (WHPX on the profiles in `ACCEL_VETTED`, TCG elsewhere, the variable overriding both) carries that out; the vetted list and the choice of the profile key as what is vetted were the work's, with an independent review agreeing.

**Roadmap:** none; the guest readings of every phase may use it. Code: `tests/guests/qemuguest.py` (`ACCEL_VETTED`, `accel_args`, `accelerator`, `start_qemu`, `_self_test`) and its copy `tests/guests/rdcu-nt/qemuguest.py`, the same file; `tests/guests/run_e0.py` and `tests/guests/rdcu-nt/run_rdcu.py`, which pass their profile key. Documentation: `docs/build-and-test.md`, "QEMU's accelerator". Readings: `docs/testing/whpx-boot-times.md`.

## 1. What changes

The guest readings started QEMU under TCG. Under WHPX, Windows' hypervisor platform, some guests boot in less time and others do not boot (the testing record's tables). `start_qemu` now uses WHPX by default on the profiles whose guests were read booting under it, and an environment variable overrides the choice:

- Where WHPX is used, `-accel whpx` (or the variable's value) is put before the run's first `-accel`; the run's own `-accel` options stay after it, and a run that gave none gets `-accel tcg` after it. QEMU tries accelerators in the order given and takes the first that starts (QEMU's manual, option `-accel`); a guest that fails once WHPX has started is not caught by that.
- `RDCU_QEMU_ACCEL` unset or empty: WHPX when the caller's profile key is in `ACCEL_VETTED` (`xp`, `vista`, `7`, `764`, `10pc`, `1064pc`), TCG otherwise. A caller names its profile with `start_qemu`'s argument `guest`; `run_e0.py` and `rdcu-nt/run_rdcu.py` pass their `--guest`, and every reading built on them (detect, installer, matrix, tree, urb32) inherits it. A caller that passes none gets TCG.
- `RDCU_QEMU_ACCEL=tcg`: TCG on every run; the command line is the run's own.
- `RDCU_QEMU_ACCEL=whpx`, optionally with QEMU's options for it after a comma (`whpx,kernel-irqchip=off`): WHPX on any run, vetted or not.
- Any other value: `ValueError` before QEMU starts.
- Never changed, whatever the profile or the variable (but for a refused value): a run whose emulator is not `qemu-system-x86_64` (the only one of the installed QEMU with WHPX; `qemu-system-i386 -accel help` lists `tcg` alone), and a run with `-icount`, which counts instructions under TCG alone.
- Once QMP answers, `start_qemu` writes `accel-<start>.txt` beside `cmdline-<start>.txt`: the accelerator QEMU names in QMP's `query-accelerators` (`not read` when the query fails), and why: `applied`, `vetted default (<profile>)`, `tcg forced`, or the reason WHPX was not used. If that write fails, QEMU is stopped and the error raised, so no QEMU is left without a handle. A start that ends before QMP answers writes none.

### 1.1 Why the profile key

The system is known by the profile key the caller already holds, passed as an argument. The other things a caller passes were read and set aside: QEMU's `-name` carries the key in `run_e0.py` (`e0-<guest>`) but in `run_rdcu.py` and its readings `--name` can replace it, and `run_matrix.py` and `run_tree.py` rewrite it; the disk on the command line is a new overlay, whose base is a path of the user's choosing, and the two Windows 10 bases are both named `base.qcow2`; the machine lines cannot tell 7 x64, which boots under WHPX, from Vista x64, which does not (the same `-machine pc -cpu qemu64 -smp 2 -m 2048`). A profile is the machine its base was installed under, so the key names the system as the readings do; a profile run on another base gets the same choice.

## 2. What stays

- Every profile, machine, processor and device line of every script; with `RDCU_QEMU_ACCEL=tcg`, every command line is the same as before. A profile outside `ACCEL_VETTED`, with the variable unset, runs as before.
- Scripts that start QEMU themselves, not through `start_qemu`, are not changed and do not follow the variable: `rdcu-9x/vm9x.py` (and `rdcu-vxd` through it), `ntwdm`, `nt/ntvm.py`, `bases/baseimg.py`.
- `ctllen/ctl.py`, `detect/detect_9x.py` and `w2k-stick/run_stick.py` call `start_qemu` without a profile key: no default, the variable as above.
- A record of a reading says which accelerator it ran under (`docs/build-and-test.md`).

## 3. How it is tested

- `python -I tests/guests/qemuguest.py --self-test`: unset and blank with no profile, `whpx`, `WHPX`, a run with no `-accel`, `qemu-system-i386`, `-icount`, an option after the name; the default on each vetted profile with the variable unset, and on `xp` with it empty; unvetted profiles (`98se`, `2000`, `vista64`, `1064`) on TCG, and `98se` on WHPX when asked; `tcg` and `TCG` forced on vetted and unvetted profiles; `qemu-system-i386` and `-icount` on vetted profiles; three values refused (`tcg` with an option after it among them); 28 cases, 0 failed, exit status 0 when last run. The build does not run it.
- The failed write of `accel-<start>.txt`, read by hand once: with that name made a folder, `start_qemu` raised `PermissionError` and QMP no longer answered; no log of this was kept, so it rests on that one reading by hand (single, not reproduced).
- The readings of `docs/testing/whpx-boot-times.md`: the eleven systems in its main table were each started once under each accelerator; the record states the systems not read and the additional settings tried. Three starts with the variable unset read the default: XP and 10 x64 under WHPX, 98 SE under TCG; the timing script and the per-start files are not in the repository, so these readings are single and not reproducible from it.
