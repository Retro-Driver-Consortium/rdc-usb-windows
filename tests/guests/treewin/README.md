# tests/guests/treewin

Draft instructions for reading the RDC USB Tree window on `98se`, `me`,
`2000`, `xp`, `vista` and `7` (roadmap readings 12.1-R, 12.2-R, 12.4-R and
12.5-R; the `cli` scenario covers 12.7-R). The host sends keys and mouse events and retains PNG screens. A person reads the
screens; window content receives no automatic verdict. Pixels locate the pointer and notification icon only.

`run_treewin.py` imports `tests/guests/tree/run_tree.py` and substitutes
`guest/WLEG.CMD` and `guest/WLEG.BAT` for its legs. Installation and first
plug phases are unchanged. The topology is its keyboard on root port 1,
full-speed hub on root port 2 with a mouse on hub port 1, and Bulk-Only
stick on root port 3 of qemu-xhci. The base images, installer package,
E0CM build and setup requirements are those of the Tree and matrix rigs.

```
python tests/guests/treewin/run_treewin.py one --guest <profile> --base <image> --package <package> --e0cm <exe> --work <folder> --port <N> [--cdrom <iso>] [--qemu <exe>] [--layout qwerty|dvorak]
python tests/guests/treewin/run_treewin.py check --dir <work>/<profile> [--qemu <exe>]
python tests/guests/treewin/selftest.py
```

The self-test uses PowerShell to generate the icons for its tray
screens. The `one` command ends by running `check`. Matrix leg options are accepted
as by the command-line rig; these guest scripts end after their window
phase. Each window scenario says `E0 WANT win <scenario> <seconds>`, waits, then
says `E0 EXIT <scenario> 0`. That exit means the wait completed, not that
a window was correct. The host disables the wizard watcher at the first
window request. It uses the inherited focus check, Alt+Tab when needed,
and the existing `TRUN.VBS /keep` on Vista and 7, renewed before each
window interaction. The keeper is stopped
before shell-menu navigation. Every chord and other step retains a
screen, including intermediate states. Chords are 1.5 seconds apart.

The window scenarios are:

- `tree`: expand, retain each named selection and a row-by-row sweep,
  View ticks, descriptors on a USB device and descriptors off again.
  `REP1.TXT` and `TREE.TXT` on the out disk provide comparison evidence.
- `eject`, `eject-menu`: select the stick, Delete or Action > Safely
  Remove, retain the question, Enter, retain the answer. Each checks
  disappearance within 60 seconds and both HID instances with E0CM find.
  The stick is unplugged, plugged, written and compared between ejects.
- `settings`, `level2`, `level1`: settings tabs, Find, advanced settings,
  logging groups, level 2, Set, decline restart, read the controller's
  driver key, then level 1 and another read. The reads are `E0 VALUE`
  markers and are compared with 2 and 1 by `check`.
- `save`, `quick-key`: report save dialog, snapshot and firmware folder
  dialogs, file existence and sizes, then Ctrl+Alt+F11. The out volume
  is labelled TREEOUT for the shell tree's keyboard selection.
- `icon-open`, `icon`, `quick-icon`: start `/tray`, use its context menu
  to open the window, Alt+F4, retain the right-click menu and left-click
  removal list, stop the stick, then Quick save from the icon menu.
  Successive quick saves must have distinct folders and nonempty reports.
- `close`: Escape, File > Exit, allowing a fresh process between groups.

`WREAD.VBS` checks files, the drive and HID instances. QEMU's keyboard
and mouse share VID/PID 0627:0001: exactly two distinct USB instance IDs
from E0CM find are required in this fixed topology. `WVAL.VBS` exports
Enum PCI locally, finds each qemu-xhci controller's Driver value and reads
RdcUsbLogVerbosity from that driver key. It does not change the registry.
The NT leg reuses the command-line rig's disappearance poll. A separate
presence check is required for each eject verdict.

`check` extracts the out disk into `files/`, writes `check.txt` and
`check.json`, retains every `E0 CHECK` verdict, requires missing checks
and exits to fail, adds eject and logging-level verdicts, and lists the
screens and file sizes. Screenshot presence alone says nothing about its
content. The selftest uses synthetic images, made-up markers, mocked input delivery and a
temporary output folder; it checks script dependencies, unchanged phases,
ASCII/CRLF, key encodings, wait margins and failure paths without QEMU.

## Command-line settings (`cli`)

After installation and device discovery, before the window exercises, both
legs run six commands through the Tree helper and `TRUN.VBS`. The 9x
helper `WTR9.BAT` uses `TR9.BAT`'s launch and box protocol, saving the exit
for the readback helper before deleting X.TXT. All six use mode `box`:
these commands display an answer, without a confirmation question or a
restart offer. The host answers with Enter and keeps `tree-cli-*.png`.
No controller restart or guest reboot is requested by this scenario.

| Point | Tree arguments | Expected exit | Readback |
|---|---|---|---|
| cli-lv2 | /setlevel rdcuxhci=2 | 0 | driver-key RdcUsbLogVerbosity 2 |
| cli-lv1 | /setlevel rdcuxhci=1 | 0 | driver-key RdcUsbLogVerbosity 1 |
| cli-on | /set RdcUsbLogDebugView=1 /yes | 3 | machine-wide value 1 |
| cli-def | /set RdcUsbLogDebugView=default /yes | 3 | machine-wide value 0, or absent |
| cli-bad | /set RdcUsbLogDebugView=5 /yes | 1 | unchanged since cli-def |
| cli-lv9 | /setlevel rdcuxhci=9 | 1 | unchanged since cli-lv1 |

The sources for those expectations are `src/tree/rdcutree.c`'s
`run_setlevel`, `lv_set`, `run_set`, `set_check` and `set_apply`;
`rdcu_tr_core.c`'s `tr_parse_args` rejects level 9 before `run_setlevel`;
`rdcu_tr_set.c`'s `trs_arg`, `trs_parse`, `trs_sum_add` and `trs_sum_exit`
validate the setting and report restart needed (3) when changed.
`src/installer/rdcu_inst_core.h` defines DONE=0, REFUSED=1, FAILED=2,
RESTART=3. The installer's `instValues` row for RdcUsbLogDebugView has
default 0 and choices no/yes; `trs_parse` refuses 5 with "not a value the
RDC USB Tree offers for it". The level parser's refusal says
"/setlevel takes rdcuxhci=<0-2>, rdcuehci=<0-2> and rdcucm=<0-2>, each once."
A successful unchanged `/set` returns 0; these two changes are expected
to write new values, so an unexpected no-op does not pass the exit check.

`WCLI.VBS` runs `WVAL.VBS` for controller driver keys and the command-line
rig's `CVAL.VBS` for the machine-wide value, emits `E0 VALUE` and
`E0 CHECK <point>-value`/`<point>-exit`, and saves earlier readings for
unchanged comparisons. The Tree helper emits the actual `E0 EXIT`.
`check` independently requires all six values, exact exit codes, guest
checks and retained command screens. Missing evidence fails.

The poller on Vista and 7 is elevated. The guest emits a NOTE about this;
read each retained answer for any administrator-rights request and record
whether one appeared and the result after the host's Enter. A refusal
fails the expected success exit and value checks. Do not infer that no
rights request appeared from a success marker alone.

The machine-wide read is deliberate: the Tree writes there only when an
existing machine-wide setting applies; otherwise it can write controller
driver keys. The first guest must settle this scope from the answer and
registry evidence. An absent machine-wide value after cli-on fails; the
rig does not create a registry override to make the reading pass. Also
settle the exact refusal texts, restored default representation, all
controller readbacks, and box focus/Enter handling on each of the six
profiles, especially ME, Vista and 7. Earlier manual readings on 98 SE,
2000 and XP do not substitute for this scenario's evidence.

## Notification-icon mouse navigation

All six profiles use `tray-click` steps (`left`, `right` or `double`),
without shell Tab counts or Windows+B. The rig parks the USB pointer at
(0,0), grabs the screen with `q.grab`, then looks in the last 240 columns
and bottom 36 rows. It looks for the generated 16-pixel icon's green mark
(0,255,0) first and its red mark (255,0,0) second, using the tray colour
ranges. The locator joins the arrow and bar across their four-pixel
separation and matches the six-column, seven-row mark. If several
candidates have that shape, it prefers a single candidate in the
generated shades. An unresolved tie stops the action.

On Vista and 7 only, if no mark is visible, the rig finds a small neutral
upward triangle in the tray strip, chooses its leftmost column, positions
the pointer there and clicks. It retains the opened overflow and searches
again in the last 240 columns and bottom 240 rows. This is a provisional
shell-layout heuristic. 98 SE and ME have no overflow path; 2000 and XP
also require the mark in the visible tray strip.

`pointer.py` pins the relative USB mouse at the top-left with a large
negative motion. Its first separated move measures counts per pixel on
both axes and learns the old cursor's changed pixels at the known corner.
Later pairs of screens match that shape in the changed region, separating
the new cursor from its old drawing and unrelated changes such as a clock.
The loop corrects using the observed motion gain, damping and bounding
moves until the hotspot is within three pixels of the icon centre. It stops
with an error on missing or ambiguous pointer evidence, bad calibration,
or failure to converge within 25 moves (after pinning). Calibration and
each correction retain PNGs and the motion readings go to the host log.
The synthetic selftest covers overlapping cursor drawings and screen edges;
it cannot establish the cursor's actual rendering on any guest.

Screens before and after each click, overflow opening and all positioning
moves are kept. Button down/up events are 80 ms apart; double-click sends
two left down/up pairs. The context menu is built by `tray_context_menu`
in `src/tree/rdcutree.c`, using `trs_tray_item` in `rdcu_tr_set.c`:
`&Open`, `Setti&ngs...`, `&About`, separator, `&Quick save`, separator,
`E&xit`. The rig uses `o` for Open and `q` for Quick save. Left click
opens `tray_unit_menu`: optional warning entries, disabled headings,
USB devices, then Thunderbolt devices, followed by other actions and Open.
Down/Enter chooses the first enabled entry; the fixed topology expects
this to be the stick. The guest's drive-disappearance and distinct,
nonempty quick-save report checks remain required.

First guest run open points:

- Settle the actual pointer shape/hotspot, screen-dump cursor inclusion,
  pinning, calibration, acceleration and convergence on every profile.
  Confirm the mark colours and uniqueness, Vista/7's overflow triangle
  and popup bounds, and that the retained target is the Tree icon.
- Read the context and removal menus: confirm `o` and `q`, Down skipping
  disabled headings/devices and selecting "Safely remove <the stick>".
  Warning entries can precede it and invalidate that selection. Confirm
  the removal question's default button and retained before/after clicks.
  The 80-second positioning allowance in the host wait estimate remains
  provisional; settle actual margins under each guest's acceleration and
  emulator speed before accepting the readings.
- Confirm default tree row offsets (`ROWS`), the eight-port hub and the
  Home/Right/Down expansion against TREE.TXT and REP1.TXT. The full sweep
  preserves evidence if enumeration differs; no named row is inferred
  from a screenshot automatically.
- Confirm Find's heading and match count, Ctrl+Tab's destination,
  Alt+0/arrow logging radio selection, Enter's Set action, and Alt+N's
  restart refusal. Confirm each driver's value is in its driver key;
  a machine-wide override may instead be written by the Tree.
- Both folder dialogs in the source use BIF_RETURNONLYFSDIRS without
  BIF_EDITBOX. Do not assume an editable path even on XP and later.
  `FOLDER_KEYS` provisionally walks Home, Down, Down, Right, then types
  TREEOUT. Read each shell's actual tree and correct that per-profile
  sequence. Confirm the selection resolves to the out disk root, the
  OK/answer behaviour, snapshot suffixes and firmware availability.
- Confirm the report dialog's filename mnemonic and overwrite behaviour,
  quick-save completion/notifications, distinct folders and copies,
  focus recovery, dialog dismissal and the long waits under TCG. A wait
  overrun stops the host actions; the guest checks may already have run.

No roadmap reading is closed by the selftest. Guest observations belong
in `docs/testing/`; these instructions describe the procedure only.
