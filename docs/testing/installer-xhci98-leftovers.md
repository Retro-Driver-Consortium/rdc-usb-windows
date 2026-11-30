# The offer to remove what an uninstalled xHCI98 left: the build, the checks and the host suite

What was run for roadmap task 11.18 (design record 0051; questions 1048 to 1050): the system half `src/installer/rdcu_inst_leftw.c` behind `rdcu_inst_left.c`'s `LEFT_IO`, the engine's plan after the guard finds no xHCI98 installed, the Components page's box, the console's question, `/leftovers`, the removal listed under `/list` and made once the run's checks before any change have passed. Host-only so far: nothing here was read in a guest, and the task is not ticked.

## Answer

1. **The host suite `test_left`**, under WSL gcc (`-std=c89 -pedantic -Wall -Wextra -DXHCI_HOST_TEST`) and with MSVC 6.0 (`cl /nologo /W3 /WX /Za /DXHCI_HOST_TEST`): 673 checks, 0 failures, on this branch's first commit, with `inst_left_offer`'s cases: for every combination of `/list`, the window, `/yes` and `/leftovers`, nothing found and the uninstall give no offer, `/list` lists only; the window shows its box (with and without `/leftovers`), `/yes` and the unattended window keep the leftovers without `/leftovers` and remove them with it. After the review's fixes, 674 (the console under `/leftovers` removes them without the question; a file that reads unreadable at the run counted as kept unread, `LEFT_RESULT.Unread`), then 679 (the Run value and the uninstall entry's `DisplayName` unreadable at the run each counted as kept unread, the entry not asked to go).
2. **The changed units compiled on their own** before the whole build, with MSVC 6.0 (`/W3 /WX /O2`, the wizard with `/MT`) and with WDK 7.1's amd64 compiler (`/W3 /WX /O2 /MT`): `rdcu_inst_left.c`, `rdcu_inst_leftw.c`, `rdcu_inst_core.c`, `rdcu_inst_eng.c`, `rdcuwiz.c`; no warning.
3. **The installer arrival check** (`scripts/arrival-installer/arrival.py check`): 115 files in 6 folders, 1310 permitted regions, 3 line rules; 0 code differences, the eight changed files' manifest rows then refreshed by `scripts/refresh-arrival-sha.ps1` (8 rows of `src/installer/ARRIVAL.tsv`); the guard table 0 differences.
4. **The settings check** (`scripts/check-settings.ps1`): OK, 214 settings; 26 sites whose value names are data, three of them `rdcu_inst_leftw.c`'s reader and writers (`scripts/settings/data-names.allow`).
5. **The text check** (`scripts/check-text.ps1`): 1175 files, ASCII with CRLF endings.
6. **The whole build** on the second machine: see "The whole build" below.

## The whole build

On the second machine, at `e1cc78a5`, with rdc-usb-core and rdc-usb-class-drivers at their dev heads and the folders' pins: `scripts/build.ps1` "BUILD PASSED" (965 s), among its steps the installer's seven programs built (`RDCUINST.EXE`, `RDCUSCR.EXE`, `RDCUWIZ.EXE` x86; `RDCUIN64.EXE`, `RDCUSC64.EXE`, `RDCUWZ64.EXE` amd64; `SETUP.EXE`), the import check of every image and the packages. Then, each its own step and each exit 0: the host suites (`tests/run-host-tests.ps1`, 57 suites, `test_left` 674 checks, 0 failures), the arrival checks of `src/wdm`, the network drivers, `src/nt` and the installer (115 files, 1312 permitted regions, 0 differences; the guard table 0 differences), the VxD ranges, the arrival manifests, the text, lists, platform and settings checks, `build-wdm.ps1` in its four flavours, and `make-packages.ps1`. An earlier run at `4097bd1a` (before the review's fixes) passed the same fourteen steps; the first run, at `42b96dc6`, stopped at the import check: `rdcu_inst_leftw.c` called `lstrcmpiA`, which the console and script installers' lists do not allow, replaced by `inst_eq` in `4097bd1a`.

## After the build

Two exit-code cases an independent review found after this build were changed afterwards: a read that fails in a branch whose other reason is ownership or use (the Run value, a critical device entry's `Service`, an INF's text or `InfInUse`, a folder's INF, the uninstall entry's `DisplayName`) is now counted as kept unread, by `kept_unread` where the read fails; and a plan whose items could not be read, with none listed, is offered, so that the removal asked for leaves a step. `test_left` 679 checks, 0 failures; the changed units compiled with MSVC 6.0 and WDK 7.1 amd64.

## The whole build after the fixes

On the second machine, at `f1539256` (the fixes above, with dev `d5e85405` merged in, rdc-usb-core at its dev head `790192d`, the pin of `src/wdm`): `scripts/build.ps1` "BUILD PASSED" (967 s); then the same thirteen steps as above, each exit 0: the host suites 58 of them with `test_left` 679 checks, 0 failures, and the installer's arrival check 115 files, 1312 permitted regions, 0 differences among them.

## Not read

- No guest reading: xHCI98 3.6.0.0 installed by its own Setup and uninstalled by its own uninstall, then this package's Setup on 98 SE, XP SP3, 7 SP1 and 10 x64, the box, the question, `/list` and the unattended mode with and without `/leftovers`, every item of the plan read back afterwards and nothing of the never-touched list changed. These need a rig that installs xHCI98 by its own Setup, which is not written yet; they are a job list for the release rounds.
- The system half (`rdcu_inst_leftw.c`) has no host suite: its reads and changes run only on a system.
- The window's self-test (`RDCUWIZ.EXE /selftest`) with the new layout variants was not run on a guest.
