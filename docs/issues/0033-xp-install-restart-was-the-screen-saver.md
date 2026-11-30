# 0033 - Windows XP first release: the "restart" during `rdcuehci.sys`'s install was the screen saver over an unanswered box

**State:** closed: not this driver's defect. Diagnosed from the reading's own files, no guest run: the rig's watcher answered XP's unsigned-driver box in the wrong keyboard layout, so the install waited on the box and `rdcuehci.sys` was never loaded in that start; ten minutes later XP's screen saver drew its flag on black, which the rig took for a restart. Fixed in the rig (`tests/guests/ehci/run_ehci.py`, `tests/guests/screens.py`); host tests only, the rig not run again in a guest.

## What was reported

`docs/testing/rdcuehci-ich9-2000-xp.md`, the XP first release reading on QEMU's ICH9 set: "the first start then restarted the guest during the driver's install, which the rig saw at its boot screen and ended". A cold start then installed the driver and passed six of seven checks. XP restarts on a bug check by default, so the restart could have been a stop in the driver's first start that was never seen.

## What the files show

The reading's run folder (its `host.log`, `debugcon-b1.log`, `cmdline-b1.txt` and `screens`), and the same rig's earlier XP readings on the same base and package.

- **The driver was never loaded in that start.** The qemu flavour writes its log to port 0xE9 from `DriverEntry` ("rdcuehci.sys loaded: ..."); the first start's `debugcon-b1.log` is empty (0 bytes), and the cold start's begins with that line. `RDCUDEV havedisk` printed no `EH EXIT` in the first start; in the cold start it returned 0 two seconds after the box was answered.
- **No restart happened.** QEMU ran with `-action reboot=shutdown`, under which a guest's restart, a bug check's included, ends QEMU itself. QEMU was still running when the rig noted the restart (922 s) and was ended by the host a second later.
- **The screen was the screen saver.** The rig answered the box at 321 s; it noted the "boot screen" at 922 s, 601 s later, XP's default screen saver delay being ten minutes. The screen kept (`b1-end.png`) is XP's flag and "Windows XP Professional" on black, off centre with no progress bar; an earlier reading's deadline capture (`rigw211-xp-smoke3`, `b1-deadline.png`) shows the same picture at another place on the screen, as the screen saver moves it.
- **The box was not answered.** In the earlier reading `rigw211-xp-smoke5`, same base and package, the rig found the box again at 926, 1,532 and 1,639 s after "answering" it at 321 s; its port 0xE9 log is empty too.
- **Why.** `run_ehci.py` makes the start's `screens.Watcher` with the layout it first guesses (`dvorak`); `start_phase` then finds the guest script runs only in `qwerty` and changes the rig's layout, not the watcher's. The watcher's Continue Anyway is Alt+C typed in its layout: in `dvorak` that is the key at QWERTY's I, Alt+I, which presses nothing in the box. The cold start's watcher was made after the layout had been found (`qwerty`) and answered the box at once.

The first start's stop of the install therefore says nothing of the driver; nothing in these files points to a bug check.

## The fix

- `run_ehci.py`: once the phase is found to run, the watcher is given the layout it ran in.
- `screens.py`: in XP's mode a screen that `xp_boot` takes for the boot screen is sent a Shift first and taken for a restart only when the flag is still there 3 s later; a screen saver ends at the key and the screen after it is looked at as usual. Before this, a screen saver also stopped the watcher from answering any box behind it.
- Host tests in `tests/guests/ehci/test_ehci_eval.py` (95 tests, all passed): the watcher's layout after the phase, the screen saver ended and not taken for a restart, a boot screen still there after the Shift taken for one; two altered copies, each failing its tests (the layout line removed: 1 failure; the Shift removed: 2 failures).

Not read in a guest since the fix.

## Windows 2000 SP3's msgina message

Asked with this issue: whether the "Logon User Interface DLL msgina.dll failed to load" message of the same record's 2000 readings is the base's and not this driver's. It is the base's: `docs/testing/ehci-base-images.md` records it at the base's first start before any driver of this project was put on it, and again in its reading of the message (question 235 (b)) on the base with no USB controller at all: at 1 of 5 starts with no other guest, 4 of 4 with two at once and 3 of 3 on the second machine with other guests running. Nothing in that record or this one connects it with `rdcuehci.sys`.
