# The rigs of three smoke legs of the final round: Windows 2000 SP3 and XP first release on EHCI, and Windows 8.1 x64 on xHCI

Three legs of the final round's smoke set had no wrapper for the shared guest queue: Windows 2000 SP3 on EHCI, Windows XP first release on EHCI, and Windows 8.1 x64 on xHCI. The rigs existed (`tests/guests/ehci` for the two EHCI legs, `tests/guests/matrix` with its `8164` profile for 8.1); what was missing was the wrapper that puts a release candidate's package, the rig, the tools and the base together and gives the queue one reading with its own end line. This record says how each leg is wired and what one short reading of each, on the older whole-build package identified below, showed about the rig. It is a rig shakedown: it proves that the rig drives the guest to its own verdict, and it is not the final round's reading of the driver.

## Answer

1. **Windows 2000 SP3 on EHCI: the rig reached its verdict and all seven checks passed.** `install`, `driver`, `ehci-log`, `companions`, `kbd`, `stick` and `ended` passed in 690 s on the second machine, with `--starts 16`; two starts were enough, and the rig sent Enter at each start's logon box or first-start message (question 235). The first attempt stopped before the guest started: the rig copied every entry of the package's `nt-x86` folder as a file, and a built package's `nt-x86` holds the connection manager's `cm` folder, so the copy ended with a permission error and exit 4. The rig now copies the family folder's files only.
2. **Windows XP first release on EHCI: the rig reached its verdict and all seven checks passed.** The same seven checks passed in 1,536 s on this machine. The install's first start restarted the guest (the rig's second start, `b1b`, made the install again), and after the read start's `EH POWEROFF` the guest stayed on XP's safe-to-turn-off screen and the host ended QEMU, as the rig's README describes.
3. **Windows 8.1 x64 on xHCI: the wrapper had to assemble the 64-bit package, and the set-up line had to be typed another way.** The matrix rig wants a package of `make_pkg.py --signed`'s shape (the installer's programs, `98-me`, `nt-x86`, the signed `nt-x64` and `rdcutest.cer` at the root, `PACKAGE.TXT`); the whole build's collection keeps the installer's programs in its `pkg-cm` folder and the signed 64-bit half in its `pkg64` folder, so the wrapper makes the shape in the run's own copy from those two. The first reading with it stopped at the set-up: `E0SETUP.CMD` said `FAIL` on COM1 and, with each step reported, its console was not elevated and `schtasks /create` said "Access is denied": Ctrl+Shift+Enter in the Run box started the line at the user's own integrity on 8.1, where Windows 10 asked for consent. The profile now opens an elevated console from the Win+X menu (A, consent Alt+Y), types the line into it and leaves it; the set-up then said `E0 SETUP OK nt`.
4. **The next reading ran to `E0 END` in 6,463 s and read the install as failed, by the rig's fault.** The guest script ran the 32-bit `RDCUINST.EXE` in every phase, and on 64-bit Windows the installer refuses its 32-bit program (exit 1, "run INSTALL.BAT, which runs RDCUIN64.EXE", no changes made), so the controller was never installed (problem 10, no root hub) and every device row failed on that. The guest script now runs `RDCUIN64.EXE`, which takes the same switches, where `PROCESSOR_ARCHITECTURE` is AMD64; the other 64-bit matrix profiles share the script and had the same fault.
5. **The fifth reading, with the 64-bit installer, ran to `E0 END` in 3,751 s and read the driver.** The install said exit 3 (a restart needed) and the controller was on `rdcuxhci` after the cold start, problem 0 with its root hub; the keyboard, the stick (written, read and compared on the host), the audio device, the cut copy's stick, the hub with its devices behind it, the stick moved to a root port, the reinstall and the cold start with everything plugged all passed, and the driver log notes were read. Rows that failed or read oddly are the reading of the driver on 8.1 and are not judged here: the disable said exit 2 (no stick 2), and the rescan after the remove found neither stick nor keyboard (`FAIL`, mouse 0 px) although the remove said exit 0. The rig drove the guest to its verdict and every row was read.

## What was wired

| Leg | Wrapper (the queue's two commands, one file for both machines) | Rig | Package beside it | Bases |
|---|---|---|---|---|
| Windows 2000 SP3, EHCI | `ehci-leg.ps1 2ksp3 ich9 [release\|qemu]` | `tests/guests/ehci/run_ehci.py one`, `--starts 16` | `pkg` (a package folder with `nt-x86\rdcuehci.inf` and `.sys`), `tool` (`RDCUDEV.EXE`) | 2000 SP3 qcow2 of both machines |
| Windows XP first release, EHCI | `ehci-leg.ps1 xprtm ich9 [release\|qemu]` | the same | the same | XP first release qcow2 of both machines |
| Windows 8.1 x64, xHCI | `x64leg.ps1 8164 [release\|qemu]` | `tests/guests/matrix/run_matrix.py one --guest 8164 --rdcudev`, then `summary` | `pkg-cm` and `pkg64` (and `pkg-cm-qemu`, `pkg64-qemu` for the qemu flavour), `tool` (x86 and amd64 `RDCUDEV.EXE`), `E0CM.EXE` | the 8.1 x64 qcow2 of both machines |

Each wrapper picks its paths from the folder it lies in (the second machine's under its own root, else this machine's), takes the port block, the id and the run folder from the queue, writes its own end line, keeps the rig's record and screens under `results`, and removes the run folder. The `x64leg.ps1` wrapper also serves the other 64-bit profiles of the matrix (`xp64`, `vista64`, `764`, `1064pc`) with their bases named in it; those were not read with it.

## What was run

| Run | Leg | Machine | Package | Result |
|---|---|---|---|---|
| first reading | 2000 SP3 EHCI | this machine | whole build's `qemu` package | exit 4 at once: the copy of the `cm` folder |
| second reading | 2000 SP3 EHCI | second machine | the same, the rig fixed | exit 0, seven checks passed, 690 s |
| one reading | XP first release EHCI | this machine | the same, the rig fixed | exit 0, seven checks passed, 1,536 s |
| first reading | 8.1 x64 | this machine | `pkg64\qemu` alone | exit 4 at once: no installer programs in it |
| second reading | 8.1 x64 | this machine | `pkg-cm` and `pkg64`, release flavour | exit 1 at the set-up: `E0 SETUP FAIL nt` |
| third reading | 8.1 x64 | this machine | the same, set-up steps reported | stopped by hand after the reason was read: not elevated, access denied |
| fourth reading | 8.1 x64 | this machine | the same, the set-up way fixed | `E0 END` at 6,463 s; the install exit 1 (the 32-bit installer refused), every device row failed behind it |
| fifth reading | 8.1 x64 | this machine | the same, the guest script fixed | `E0 END` at 3,751 s; the install exit 3; the device rows read, the disable (exit 2) and the rescan after the remove failed |

The packages are the whole build's collection (`build-rc.ps1`) at `cdac606a`, with the test key's signature on the 64-bit half. It is older than this branch's base: dev has taken batch 20 and other merges since (the whole build is the batch's, not a lane's), so these readings say nothing of the drivers at the base. Each reading is a single emulator reading on one guest.

## Checks

| Check | Result |
|---|---|
| `python tests/guests/matrix/test_legs.py` | 28 tests, passed (the `8164` profile test says its set-up way is the Win+X console and that 10 x64 keeps the Run box; one test holds the guest script to `RDCUIN64.EXE` on 64-bit Windows, before the first use) |
| `python tests/guests/matrix/test_rigparsers.py` | 10 checks, 0 failed |
| `python tests/guests/test_e0_eval.py` | 30 tests, passed |
