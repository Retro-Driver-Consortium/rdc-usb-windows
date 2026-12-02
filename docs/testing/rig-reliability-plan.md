# Guest rig reliability plan

This record says where guest rig failures cost time in the 0.1.2.0 release rounds, and the plan to cut that time in 0.1.3.0. The plan is approved (maintainers). Its tasks are roadmap tasks 11.49 to 11.56 in `docs/roadmap-release-2.md`, planned for 0.1.3.0, the release after 0.1.2.0. It describes rigs and their evidence; it is not a reading of any driver.

## What went wrong in the 0.1.2.0 release rounds

Much of the lost time was in the rigs and their tools, not in the product. Many runs failed within seconds of starting, after a wait in the guest queue, and the cause was often one that an earlier lane had already fixed elsewhere. The evidence is in the maintainers' scratch area (`E:/rdc-usb-scratch`, not tracked): `relprep/HANDOFF.txt`, `rigtri/STATUS.txt`, the guest queue logs under `guestq`, and the day log in `postsplit/AFTER-CUT-TODO.txt`.

1. **Per-lane copies of the rig and its tools diverged.** Each lane worked from its own copy, and a fix in one never reached the others. Seen: a stale tree tool (`x98tree`) without the port-row fix; box 2's site file with an empty `isos.98se`; the StoreJet QEMU path (`qemu_storejet`) missing on box 2, which blocked the Windows 10 x64 leg until it was resubmitted locally (`rigtri/STATUS.txt`); `leg.ps1` and `run.py` job-id checks broken by the round prefix the queue adds to job ids.
2. **Screen-driven automation of old Windows is fragile.** A dialog the rig did not know stalled a run until its time budget, 20 to 90 minutes and more. Seen: the Driver Signing dialog (the Windows 2000 caption at the screen corner was misread); Found New Hardware wizards (after an uninstall on Windows 98 SE, ME and 2000, and one per PCI bridge when a USB4 controller was plugged into 98 SE); the XP Logo prompt (`rdcuvdu.inf` was not known to the `xpsign` tool); Windows error dialogs (98 SE "exception in VxD IOS"); and a flake in typing into the Run box.
3. **Failures were detected late.** Budgets were long and nothing noticed that the screen had not changed and no progress marker had been written.
4. **Evaluators gave false FAILs.** The PS/2 keyboard was counted only as `PNP0303` (Windows 2000 uses `PNP030B`); the Windows 2000 removable-media device node was allowed only for XP; the tree-eject evaluator expected a disk row that the Tree draws no row for; and the Tree tool asked for window text beyond the 0x7FFF characters (`WM_GETTEXT`) that Windows 9x returns, so a 98 SE selection failed (fix `5135e715f` on `wt/rigtri`, `rigtri/STATUS.txt`).
5. **Guest and emulator flakiness.** Windows 9x power-off hangs on QEMU (`docs/issues/0074-me-post-install-power-off-hang.md`, the same family as xHCI98's run 36). A heavily loaded box 3 made 98 SE guests slow: a Setup step ran over budget and a Quick Save timed out.
6. **Seven similar rigs.** The matrix, installer, xHCI98 upgrade, treefreeze, `cmrig`, `x98sim` and `uasmap` rigs do the same work in different code, and the shared `rigcore` library is only partly adopted.

## Already landed in 0.1.2.0

- `stagesync.py` and `sitecheck.py` in the guest queue: a stage folder is copied to box 2 or box 3 and hash-checked, and a site file's paths are checked on the machine that will run it.
- Placement (design record 0156, amendment): TCG jobs are no longer forced onto the local machine and may run on box 2 or box 3.
- A cold stop before RDC is installed for Windows 9x boots.
- The setupapi logs are kept in the upgrade evidence.
- The limit on guests run at once on the local machine was raised; the cap of task 11.55 is per kind of guest.

## The plan

In priority order (maintainers).

- **P1, rig-ready base images (task 11.49).** Driver signing set to Ignore, new-hardware pop-ups suppressed (`SuppressNewHWUI` and the like) wherever the leg does not test them, autorun off, and the priming boot already done. Each image is hashed, recorded, and kept on every machine.
- **P2, one shared rig and tools bundle (task 11.50).** Built from the head once per round, versioned, used by every lane, copied to box 2 and box 3 with `stagesync.py` and checked with `sitecheck.py`. No lane keeps a private copy.
- **P3, fail fast (task 11.51).** A preflight at submit time (paths, job ids, site settings, a dry run of the wrapper), and stuck detection: no screen change and no progress marker for N minutes stops the leg with a screenshot and the registers, instead of running the whole budget.
- **P4, a known-dialog catalogue (task 11.52).** One catalogue in `rigcore`, a template and an action per operating system. An unknown dialog stops the leg at once with a screenshot and the verdict "unknown dialog".
- **P5, a screenshot replay corpus (task 11.53).** Keep every failing screen. A change to a rig or an evaluator must pass a replay over the corpus before any guest run, in the way the treefreeze reader was tried on its `tf11` and `tf12` screens (`rigtri` and treefreeze lane notes, not tracked).
- **P6, one rig owner and one expectation table (task 11.54).** One lane owns the rigs. One per-operating-system table of expectations (device ids, device nodes, residue rules) is used by every evaluator.
- **P7, load rules (task 11.55).** A cap on concurrent TCG 98 SE and ME guests per machine, and timing-sensitive Windows 9x legs kept off a loaded box.
- **P8, consolidate the rigs onto `rigcore` (task 11.56).** One rig at a time, each kept passing its own self-test (`docs/testing/rig-evaluator-tests.md`) while it moves.

## Exit

Each task is done when its piece is merged and a release round runs without a failure of the kind it addresses.
