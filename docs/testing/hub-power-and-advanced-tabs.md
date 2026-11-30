# The controller's Advanced tab and each hub's Power tab: a second reading on Windows 2000 and XP

The exit matrix's rig (`tests/guests/matrix/`, `run_matrix.py all --guests xp,2000`) read once more, for roadmap task 3.5, to open the tabs the first reading left unopened: the controller's Advanced tab and the hub's own Power tab. Emulator readings, single. The reading is of the unchanged development tree: no driver, installer or rig file differs from `dev`. Windows Vista and 7 were not read (nothing in this note is of them), and 98 SE and ME serve no property sheet to the matrix.

## Answer

1. **The controller's Advanced tab opened on Windows 2000** and read as `usb-interfaces-and-bandwidth-page.md` records it: the Bandwidth page with "System reserved 14 %" alone in the device list, a bandwidth indicator bar, "Disable USB error detection" and a Refresh button (screen `props-controller-1`, read by eye). The page is Windows' own; on 2000 it opens the controller through the devnode's `SymbolicName` value (design record 0020, section 2). The reading shows nothing more than that earlier one did.
2. **The controller's Advanced tab did not open on Windows XP**: the sheet shows its General, Advanced and Driver tabs, and the five screens of the walk (`props-controller-0` to `-4`) are of the General tab (`-2` to `-4` are byte for byte the same file; `-1` and `-4` were looked at by eye, `-0` and `-3` were not; none of the five differs from the General tab in the ones looked at). The tab is there; no reading opened it.
3. **The hub's own Power tab did not open on either system.** The hub's sheet shows General, Power and Driver on both, and the screens of the walk (`props-hub-0` to `-4`) looked at by eye (`-1` and `-3` on XP, `-4` on 2000) are of the General tab; on 2000 `-0` to `-3` are one file. The root hub's sheet gave no sign of a tab change either (`props-roothub-1` to `-4` are four identical files on each, `-0` differing; not looked at by eye).
4. **Why none opened was not found.** `MTAB.VBS` printed `MTAB pid <n> True` for every step on both systems, so the sheet's process was found and `AppActivate` returned True; the Ctrl+PgDn that followed did not move the tab on the XP controller sheet or on the root hub and hub sheets of either system, and did move it on the 2000 controller sheet (its screens `-0` to `-4` show General, Advanced and Driver, a fourth page not looked at by eye, and General again). Whether the keys never reached the sheets, or reached a sheet that does not take Ctrl+PgDn on its General page, was not read.
5. **Everything else the matrix reads passed as before** on both systems (`run-a.log` of the second machine, 2000 in 2,477 s and XP in 2,783 s, each `END seen`): install exit 3; the controller and root hub problem 0 after a cold start; keyboard, stick and composite device on a root port; the hub "USB Hub (RDC)" problem 0 with the keyboard, mouse, stick and audio device behind it; the stick kept its entry moved to a root port; disable, enable, remove and rescan; the cold start with the hub plugged. One difference from the exit matrix's wording: on 2000 the cut copy had ended at the unplug (`cut copy: at the unplug: ended`), as that matrix says Windows' cache can do.

## What was read

| | |
|---|---|
| Source | `wt/next8` at `dev` 964be266, no commits of code; pins: rdc-usb-core 6e960ad, rdc-usb-class-drivers 334f105 |
| Build | `scripts/build-installer.ps1`, `build-tree.ps1`, `build-class.ps1`, `tests/guests/build-e0cm.cmd` and `make_pkg.py`, each exit 0 (the release flavour of `rdcuxhci.sys`, 515,645 bytes, was built by an earlier run of the whole script that stopped at a step after it); the whole build and the host suites were not run for this note; the earlier `build-wdm.ps1` invocation did not complete |
| Emulator | QEMU 11.1.0 on the second machine, the matrix's machines and base images of 2000 and XP, each on a fresh overlay; two guests at once |
| Pages | `devmgr.dll,DeviceProperties_RunDLL /DeviceID` for the controller, the root hub and the hub; `MTAB.VBS` then `Ctrl+PgDn` between screens |
| Not run | Vista, 7, 98 SE, ME; any reading that opens the hub's Power tab |

## Not read, and why task 3.5 is not ticked

- The hub's own Power tab, opened, on any system. The next reading needs the sheet's tabs chosen another way than Ctrl+PgDn after `AppActivate`: the host clicking the tab through the emulated pointer, or the guest posting the tab change to the sheet. Neither was tried; it is listed in the job list of the branch as a rig change to make first.
- The controller's Advanced tab on XP, 98 SE and ME. Earlier readings opened it on Vista (`phase2-3-exit-matrix.md`) and 7 (`usb-interfaces-and-bandwidth-page.md`).
- What the Power tab shows (the per-port current and the "this hub is bus powered" line that the page works out from `bNumberOfPorts` and `HubIsBusPowered`, design record 0020, section 2) against the emulator's hub: not read, since the tab was not opened.
