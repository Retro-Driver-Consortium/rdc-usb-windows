# The host suites of the board's identity, the Help texts and the Tree's settings

Three units ship and build with no host suite of their own: the ASM4242
board's identity as Setup reads it (`src/installer/rdcu_inst_board.c`; xHCI98's
design record 0032, section 12.8.15.12), the windowed installer's Help texts
(`src/installer/rdcu_inst_help.c`; xHCI98's design record 0026, section 5.10) and the
USB Tree's Settings and `/set` (`src/tree/rdcu_tr_set.c`; xHCI98's design
record 0025, section 22). Each names its suite in its comments; the suite is xHCI98's
`test_inst` or `test_trset`, which reads xHCI98's INFs, Stor98's settings
table and the connection manager's and UAS driver's INFs and cannot run here
(`src/installer/README.md`, `src/tree/README.md`). This project's suites
`test_board`, `test_help` and `test_trset` (`tests/host`) hold what needs none
of those files; `tests/run-host-tests.ps1` builds and runs them.

## What was run

The three suites under gcc, 32-bit, `-std=c89 -pedantic -Wall -Wextra
-Werror`, with `-Wno-overlength-strings` (C90's 509-byte literal limit, which
MSVC 6.0 does not enforce and which the installer's texts exceed),
`-Wno-missing-field-initializers` and `-Wno-unused-function` (MSVC 6.0's /W3
does not report them; the installer's own table and its host-only helpers are
written to it):

| Suite | Built with | Checks | Failures |
|---|---|---|---|
| `test_board` | `rdcu_inst_board.c`, `rdcu_inst_core.c`, `cm_oscp.c`, the core's `cm_oscs.c`, `/DXHCI_HOST_TEST /DCM_OSCP_RELEASE` | 165 | 0 |
| `test_help` | `rdcu_inst_help.c` | 256 | 0 |
| `test_trset` | `rdcu_tr_set.c`, `rdcu_tr_core.c`, `rdcu_inst_core.c`, `rdcu_mark_core.c`, `xhci_psw.c`, `cm/rdcu_cm_query.c` | 7,360 | 0 |

The altered copies, each compiled and each failing:

- `rdcu_inst_board.c`, six: the two checked classes rank the other way round;
  Windows 2000 reads the identity; the tables are asked for without an
  ASM4242 host; a helper at exactly the routine version cannot be sent the
  handover; the tables' length is not held to the block; any function of the
  NHI's vendor counts as the NHI. Each fails the check named for it.
- `rdcu_inst_help.c`, five: the Finish page's "nothing done" variant loses to
  the uninstall flag; the Progress page names the wrong wizard; an
  out-of-range topic answers the last page; a page's text is empty; a kind
  that does not exist lands on the Welcome page. Each fails the check named
  for it.
- `rdcu_tr_set.c`, seven: a one-valued setting takes any number; the request
  carries no end line; a change applies as on NT on 98 SE and ME; F12 is
  accepted as a hotkey; a second quick save reuses the first's name; 98 SE
  and ME read the ring interrupt's 2 as 2; a typed range value is held to no
  top. Each fails the check named for it.

## What was not run

`tests/run-host-tests.ps1` (MSVC 6.0 and `/Za`) was not run here; the three
rows are added to it and build the same sources the table above names. The
PowerShell checks (`check-text.ps1`, `check-lists.ps1`) were not run; a text
check read the changed files for ASCII, CRLF and control bytes.
No guest reading: all three are host-only, and a guest cannot show them.

## What the suites hold

- `test_board`: the NHI's id alone; the rank two classes read together, with
  ties; when Setup asks for the SMBIOS tables and on which systems it reads
  the identity; when the driver can be sent the handover and the helper's
  first version; the installer's own installs and the page's line; and every
  route of `inst_board_class` with its reason, a table no profile matches,
  and a table the SMBIOS half refuses.
- `test_help`: every page's title and text are there and are ASCII; a topic
  out of range answers an empty string; every kind's route, the Finish page's
  variant first and the uninstall flag after it; and every page is reachable.
- `test_trset`: every value Setup asks about has a row, listed or out with its
  reason; every row's name, tab, view, apply, cycle and effect are known
  ones; within a tab the common rows come first; names are unique and fit;
  the row's place and scope; the system rules; choices, parsing, the driver's
  reading of each effect kind, a held value and the 98 SE and ME readings;
  what a change takes and the summary's texts and exit codes; the elevated
  run's request whole or nothing and `/set`'s argument; quick save and its
  hotkey; the STOP 0xA5 question; the tray's menu; and a caution's text with
  no format left in it.
