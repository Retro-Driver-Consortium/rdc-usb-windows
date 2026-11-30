# The USB Tree reads every driver, and one logging scale (design record 0064, section 9)

What was run for design record 0064's section 9 on branch `wt/treeall`: the Tree's reading of the log export (`IOCTL_RDCU_LOGX`) for `rdcuxhci.sys` and for `rdcuehci.sys` whatever the controller's type (section 9.2), the one logging scale of `rdcuxhci.sys`, `rdcuehci.sys` and `rdcucm.sys` (section 9.3), and the raw extension image at level 2 alone with its decoded state at level 1 (section 9.4, `IOCTL_RDCU_QUERY` version 4). Host-only: nothing here was read in a guest.

The core read: rdc-usb-core at `4fc6603c7d50fcde0921a8ac7bb1efeae37e69b4`, which both `src/wdm/core.commit` and `src/wdm/ehci/core.commit` name after the merge of `dev`, for the Tree, the three drivers and the host suites.

## The host suites

`tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0, `/W3 /WX /Za`), run after `dev` was merged into the branch: 104 suite runs, each an `OK:` line of the run's log with 0 failures. Among them:

| Suite | Checks |
|---|---|
| `test_trlgx` (new: the reader, its text, the scale's table) | 80 |
| `test_tr` (the levels' texts, lines and block, `/setlevel`) | 2,066 |
| `test_trlog` (the connection manager's log on the scale, its refusals; the query's version 4, its fields part's bounds and text) | 522 |
| `test_qry` (the query's version 4 builder, the earlier header offsets, the rooms of 88 and 95 bytes) | 406 |
| `test_ehci` (the level's row, `RdcUsbDebugLevel` answered from it, the start's table) | 1,952 |
| `test_cm_query` (the BAR served, the devnode handles withheld) | 334 |
| `test_ntinst` (`rdcuehcw.inf`'s `RdcUsbLogVerbosity` 1) | 318 |
| `test_lgx` | 105 |

The first run of the changed suites failed in `test_trlog` (4), `test_ntinst` (1) and `test_cm_query` (10, then 1): each was a case that held the BAR's record withheld, `rdcuehcw.inf`'s `RdcUsbDebugLevel`, or a check for no digit at all in a log whose new label holds one; each case was changed to what section 9.3 decides, and the run above followed. It was run again after the review's fixes (the connection manager's log shown on the scale, the settings rows, the read of `rdcuehci.sys`'s level, two levels refused for one machine-wide value): 104 suite runs, 0 failures. It was run again after the section 9.4 step was merged into the branch: 104 suite runs, 0 failures, the counts above.

`test_trlgx` and `test_ehci` were also built with GCC (`-m32`; `test_trlgx`'s own files with `-std=c89 -pedantic -Wall -Wextra -Werror`) and run: 80 checks, 0 failures, and 1,952 checks, 0 failures.

## Altered copies

Sixteen altered copies of `src/tree/rdcu_tr_lgx.c`, each built with `test_trlgx` by GCC and run; the unaltered copy passed (80 checks, 0 failures).

| Altered | Failed by |
|---|---|
| the magic not checked | 1 failure |
| the header's size not checked | 1 failure |
| the header-only flag ignored | 1 failure |
| a total past the answer taken | 1 failure |
| the directory's bound not checked | 1 failure |
| a section's bound not checked | the run ended with no summary line |
| a section inside the directory taken as inside | 1 failure |
| the second ask without room for new lines | 2 failures |
| level 2's text that of level 1 | 1 failure |
| two core names swapped | 1 failure |
| zero counters shown | 2 failures |
| the off flag not read | 1 failure |
| the lines shown under every controller | the run ended with no summary line |
| a kind not known not counted | 1 failure |
| a refused value not said | 1 failure |
| a driver's CR kept | 1 failure |

Five altered copies of `src/wdm/ehci/rdcu_ehci_pure.c`'s level code, each built with `test_ehci` by GCC and run, each failing it (2, 2, 5, 2 and 1 failures): the default level not taken when no value is there; a stored value above 2 not read as 2; `RdcUsbDebugLevel` not answered from the level's row; the row's value given raw to the start's table; the level's entry left absent there when no value is there.

## The builds

In a LOCALHEAVY slot of the build machine:

- `scripts/build-tree.ps1`: `RDCUTR32.EXE` (724,992 bytes) and `RDCUTR64.EXE` (985,600 bytes), every unit compiled on its own, against the core at the pin after the merge of `dev`.
- `scripts/build-wdm.ps1`: `rdcuxhci.sys` and `rdcucm.sys`, x86 and amd64, release and qemu, with the other images it builds; exit 0. The x86 `rdcuxhci.sys` builds reported 270 and 272 compiler or linker warning lines; those read in `rdcu_hcd_ctl.c` are C4024 and C4090 at its `InterlockedIncrement` and `InterlockedDecrement` calls, none at a line this change made.
- `scripts/build-ehci.ps1`: `rdcuehci.sys`, x86 release (217,725 bytes) and qemu (219,357 bytes), 0 warning lines. The amd64 qemu `rdcucm.sys` build reported 2 warning lines, C4996 and C4995 at `ExQueueWorkItem` and `ExInitializeWorkItem` in `rdcu_cm_filt.c`, a file this change does not touch.

## The checks

- `scripts/check-imports.ps1`: 15 binaries within their lists, `rdcuehci.sys` 68 imports, `RDCUTR32.EXE` 220, `RDCUTR64.EXE` 243.
- `scripts/check-settings.ps1`: 214 settings, each written by its driver's installation file or listed, and documented. Its first run named `RdcUsbDebugLevel`, which `rdcuehci.sys` now answers its core from `RdcUsbLogVerbosity`; it is listed in `scripts/settings/exemptions.allow` as a name the host answers.
- `scripts/arrival-installer/arrival.py check`: 126 files, 1,923 permitted regions, 0 differences.
- `scripts/arrival-wdm/arrival.py check`: 160 files, 1,363 permitted regions, 141 line rules, 0 differences.
- `scripts/check-text.ps1`: 1,499 files, ASCII with CRLF endings.
- `scripts/check-lists.ps1`: every summary sentence agrees, every fragment gathers.
- `scripts/gather-fragments.py check`: every fragment gathers.

## Not read

- Not host-tested, being the system half: `rdcuehci.sys`'s read of a machine-wide value of another type (`rdcu_ehci_os.c`, which gives the default level and does not read the driver key then), and the Tree's refusal of two levels for `rdcuxhci` and `rdcuehci` while the machine-wide value both read is set (`rdcutree.c`, `lv_set`); both built.

- No guest reading. Planned for the release's final round: the Tree's "Driver log (rdcuehci)" on 98 SE and XP with `rdcuehci.sys`; the Logging level window's three rows; each driver's level at 0, 1 and 2, read in its log.
- No altered copy of the Tree's level code (`rdcu_tr_core.c`, `tr_level_pick`, `tr_level_line`, `tr_level_arg`); `test_tr` holds it.
- Not host-tested, being the system half: the snapshot's paths where the driver withholds the extension region (`rdcu_tr_snap.c`, `take_dump` and `report_publish` with no `.BIN` to publish), and the door's refusal of that region below its full rung (`rdcu_hcd_door.c`); both built.
