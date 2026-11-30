# The upgrade's changed settings: the wiring and the host suites

What was run for roadmap task 11.33 and design record 0002, section 6.5
(questions 1481 and 1483): stage 1's list of xHCI98's changed settings,
read from the values step 3 kept and before step 4's first change,
compared with the defaults the moved controllers' and host interfaces'
INFs write and with a value no INF writes, and written to the log under
the list's head, each value whole; the upgrade stopped before its first
change when the list is not whole or the log did not take it; and the
finish's result naming the log, where the list stays after the journal
that held the values is dropped. Host-only in this task: not built with
the installer's compilers here, and not read in a guest (the upgrade's
readings are task 11.34's).

## What the list holds and when the upgrade stops

- A value that is no setting (a name not beginning `Xhci`, the Tree's
  notice apart) is passed over whatever its name's or its data's length:
  the scan reads names and data as long as a key's copy holds them
  (`inst_upg_settings_scan`, `src/installer/rdcu_inst_upg.c`), so an
  unrelated long name or a value of 2048 bytes or more no longer makes the
  scan of its key fail.
- A setting of a driver key is passed over as at its default only where
  its device's INF writes it in that key: by an HKR line with no subkey in
  an AddReg section that the key's install section names (the key's
  `InfSection`, with its `InfSectionExt` after it where it has one; one
  such line, or lines that agree), with the same registry type (from the
  line's flags; a delete, an append or a key alone writes no default; a
  line that goes on in the next, or a default with a quote in it, gives
  none) and
  the same data whole: a DWORD's four bytes, or a string's text exactly,
  ended by its one NUL with nothing after it. Anything else is listed: a
  key that names no install section, or one the INF does not hold, has no
  default, and a value another system's or another device's section
  writes is no default of this key. The machine-wide key and the other keys of step
  3 are scanned with no INF (an INF's AddReg lines write a device's driver
  key, not these), so every setting in them is listed.
- A setting's value is written whole, in a form no other value shares
  (`inst_upg_settings_value`): a DWORD of four bytes as its decimal digits
  alone; a REG_SZ string between double quotes when its text gives it back
  (printable, no space at either end and no double quote in it, ended by
  its one NUL with nothing after it); anything else, an expandable string and a string without its
  NUL among them, as its type's number, a colon and every byte in hex. Its lines
  (`inst_upg_setting_line`, `src/installer/rdcu_inst_core.c`) carry 160
  value characters each: the first `scope: name = ` (a name of letters,
  digits and `_` alone as itself, any other as `#` and its bytes in hex, so
  that no name or value reads as part of the line around it), each further one
  `  (continued) `, the project name after the last, so that no line is cut
  by the log's writer (2048 characters a call) and the lines joined give
  the value back byte for byte.
- The upgrade stops before its first change, xHCI98's values where they
  are, when a key cannot be read, a scan cannot read a key whole, an
  entry's scope, value or line cannot be made, or entries were listed and
  the log did not take them (`inst_upg_report_kept`, called by
  `upg_settings_report` in `src/installer/rdcu_inst_eng.c`). A key that is
  not there holds no setting.

## What was run

1. **`test_upg`**, under WSL gcc (`-std=c89 -pedantic -Wall -Wextra
   -Werror`, and `-Wno-overlength-strings -Wno-missing-field-initializers
   -Wno-unused-function` because the suite links `rdcu_inst_core.c`, whose
   existing text holds a 699-character string literal, partial
   `INST_VALUE` initializers and helpers this suite does not call), run
   from a folder beside a copy of `src/installer`'s engine and wizard that
   the suite reads: 432 checks, 0 failures, on x86 and on amd64. Checks: a
   key's copy scanned against a fixture INF (a DWORD differing from its
   default, one at its default, a string at its default, a value no INF
   writes, other data, a value that is not a setting, the Tree's notice);
   the same copy with no INF (every setting listed); a list too small for
   the entries; the entry's line, and one that does not fit; a
   255-character name and a 3000-byte value that are no settings passed
   over beside a setting that is listed; a setting with a 255-character
   name and a 3000-byte value listed whole, each line bounded, the lines'
   value characters joined equal to the value before and after the copy is
   cleared; a 1000-character string as its text between quotes; a string
   with a space at its end, one with data after its NUL, and a string and
   an expandable string without their NUL as their bytes; values that
   would read alike written apart (a DWORD 9 as `9` and a string "9" as
   `"9"`, a string "3:ff" as `"3:ff"` and a binary byte 0xff as `3:ff`, an
   expandable string as its type and bytes; a name and a string that
   would read as one line, `XhciFoo` with the text `a" = "b` and
   `XhciFoo = "a"` with the text `b`, written as the string's bytes and as
   `#` and the name's bytes); the install section's
   AddReg sections giving the defaults (a comment and spaces on its AddReg
   line apart), a value of a section it does not name (as xHCI98's
   `Cm.ValuesNt5`, which Vista and 7's section leaves out) listed, a
   subkey's value no default of the key, a key that names no install
   section, one the INF does not hold, sections that write a value
   differently, an AddReg line that goes on in the next line and a default
   with quotes in it (the INF's doubled quotes) each giving no default; a scope that
   does not fit refused; an entry the copy no longer holds not read back;
   a string with data after its first NUL, a string where the INF writes
   a DWORD and a DWORD where it writes a string each listed, the same type
   and data whole not;
   the scope of each key step 3 keeps; a value's text out of a copy; and
   the report's gate: nothing listed and every key read goes on however
   the log stands, entries listed whole go on only when the log took them,
   and a list not whole stops whether or not anything was listed.
2. **`test_upgset`**, under WSL gcc (`-std=c99` and the three
   suppressors, for the same reason): 155 checks, 0 failures, on x86 and
   on amd64. The project name of a setting is the shipped settings table's
   (`instValues[]`): a controller-specific setting keeps xHCI98's Xhci
   (`XhciEventRingTrbs` gives `RdcUsbXhciEventRingTrbs`, `XhciMsiAvoid`
   gives `RdcUsbXhciMsiAvoid`), an area setting drops it
   (`XhciInterruptMode` gives `RdcUsbInterruptMode`, `XhciCmMode` gives
   `RdcUsbCmMode`), a name the table holds nowhere (the test build's,
   `TrayFasterNotice`) has no project name; every setting of the shipped
   table maps from its xHCI98 name to its own name and back; and a
   1200-character value's lines: each bounded, the first naming the scope
   and the setting, the others marked `(continued)`, the project name after
   the last, their value characters joined equal to the value; an empty
   value's line; a value of exactly one chunk in one line.
3. **The engine's report** (`log_report_ok`, `upg_settings_say`,
   `upg_settings_report`), its text taken from `rdcu_inst_eng.c` as it
   stands by a lane script and compiled against stubs of the engine's
   globals, its log (a 2048-character buffer a call, as `logonly`'s) and
   its registry and INF reads, with the real pure half, under WSL gcc (x86
   and amd64, the flags of item 1): 19 checks, 0 failures, each. A healthy
   log with every key read goes on and holds the changed settings' lines
   (a setting of the driver key at its INF's default not listed, the same
   value in the machine-wide key listed, though that key's copy names an
   install section too); no log, and a log on
   `/dev/full`, stop; an unreadable machine-wide key stops with a healthy
   log; an unreadable driver key stops with nothing listed, and the log
   does not then say that nothing differs; a copy that does not parse
   stops; keys that are not there go on, the log saying nothing differs; a
   255-character name and a 3000-byte value that are no settings do not
   stop it; a setting's 3000-byte value goes on, the log's lines giving
   every byte back, no line of the log longer than 1023 characters. The harness is a script of the lane, outside the tree: the host suites do not run these 19 checks. `test_upg` holds what it can of the report from the engine's text, as it holds the other engine wiring: the call in stage 1 before step 4's first change, its failure returning there, and the answer being the pure gate's over the list's completeness and `log_report_ok` (four altered copies of the engine, each failing it: the call deleted, the answer not the log's, the log's `ferror` dropped, the failure going on). What the report does at run time, and the stop when the log cannot be written, is read by no suite: the guest reading of the upgrade is owed.
4. **The engine and `rdcu_inst_upgw.c` compiled** for their types and
   declarations by WSL's mingw gcc (`i686-w64-mingw32-gcc` and
   `x86_64-w64-mingw32-gcc`, `-std=gnu89 -fsyntax-only -Wall`): exit 0, no
   warning. `rdcu_inst_upgw.c` holds the registry reader's name length to
   the list's entry at build time.
5. **Altered copies**, each one change, each failing at least one of the
   three under gcc while the unaltered files pass (the failures of
   `test_upg`, then the report's, where both fail): the gate that ignores
   whether the list is whole (2 and 3); the scan's name buffer back to 64
   characters (5 and 2); its data buffer back to 4096 characters (5 and
   4); a value cut to fit as before (3 and 1); a string as the text up to
   its NUL alone (`test_upg` 3); a string without its NUL as its text (1);
   a string's text without its quotes (5); an expandable string as its
   text (1); a string with a quote in it as its text (1); a name of other
   characters as itself (1); a scope cut to fit (1); a value taken for its
   default by its text up to the NUL alone (1) and by its data whatever the
   INF's type (1); every section of the INF giving defaults (3); a
   subkey's value taken for the key's default (1); sections that disagree
   taken (1); a line that goes on in the next read alone (1); a default
   with quotes in it compared (1); a comment left on an INF line (3); the
   machine-wide key scanned against the devices' INFs (the report 2); a
   value on one line (4, the report 2, `test_upgset` 3); an unreadable
   driver key (the report 2), an unreadable key (1) and a scan that failed
   (1) let pass; a key that is not there taken as unreadable (the report
   5). And the blind `Xhci` to `RdcUsb` replacement put back into
   `inst_upg_setting_rd` (26 failures in `test_upgset`).
6. **The installer's arrival check** (`scripts/arrival-installer/arrival.py
   check`, against xHCI98's source at the plan's commit and rdc-usb-core's
   tooling): this task's changes to the arrived files (`README.TXT`,
   `rdcu_inst_core.c` and `.h`, `rdcu_inst_eng.c`, `rdcuwiz.c`,
   `rdcuwiz.rc`, `rdcuwiz_res.h`) recorded as permitted regions with
   `arrival.py regions --merge` (set `0056`), which also recorded the
   comment lines of those files that differ from the source and had no
   region (a new region's optional `source_first_line`, a quote of the
   source's line that the check does not read, left out where it holds a
   date); then 115 files, 0 differences, and the guard table 0
   differences. The rows of those files in `src/installer/ARRIVAL.tsv` are
   this lane's fragment (`refresh-arrival-sha.ps1`), and
   `check-arrival-sha.ps1` reads every row its file's.
7. **`check-text.ps1`** and **`check-lists.ps1`**: OK (the roadmap's
   questions 1481 to 1483 and task 11.33's notes, and the three wording entries,
   are this lane's fragments and gather).

## Not run here

- The installer's programs built with the build's toolchains, and the
  host suites and checks as `tests/run-host-tests.ps1` and
  `scripts/build-installer.ps1` run them: the batch's whole build.
- A guest reading: task 11.34's round, where the log's lines are read
  after an upgrade.
- The system half's INF read (`inst_upgw_inf_text`) and the engine's
  registry reads: they read a live system and have no host suite.
