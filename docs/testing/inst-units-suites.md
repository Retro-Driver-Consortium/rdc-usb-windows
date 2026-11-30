# The host suites of the system disk's filter path and the silent install's merge

Two installer units ship and build with no host suite of their own: whether
the disk Windows starts from sits below a devnode that names a filter
(`src/installer/rdcu_inst_bootp.c`; design record 23 section 5.14, roadmap
task 44.32) and the silent install's list merged into the registry
(`src/installer/rdcu_inst_silent.c`; design record 25 section 22, roadmap task
47.35). The suites named in their comments are the engine's and the Tree's,
which are not host suites here; `test_bdk` links `rdcu_inst_bdk.c` alone, and
`test_silreg` and `test_silent` link `rdcu_silent.c`, a different unit. This
project's suites `test_bootp` and `test_silentinst` (`tests/host`) cover them;
`tests/run-host-tests.ps1` has their rows.

Both units call Windows directly: the first DeviceIoControl, SetupAPI and the
configuration manager, the second the registry. `tests/host/fakewin/` holds
the Win32 and SetupAPI declarations they are written against, and each suite
supplies every routine its unit calls, so the units compile and run on a host
with no Windows header: `test_bootp` with a fake volume, disk interface class
and configuration manager, `test_silentinst` with a registry in memory. The
runner stages `fakewin` beside the suites and puts it first on their include
path; the units themselves are not changed.

## What was run

The two suites under gcc, 32-bit, `-std=c89 -pedantic -Wall -Wextra
-Werror`, with `-Wno-cast-function-type` (the suites hand their fakes out of
`GetProcAddress`, as the units take them), `-Wno-overlength-strings`,
`-Wno-missing-field-initializers` and `-Wno-unused-function` (MSVC 6.0's /W3
does not report them; `rdcu_inst_core.c` and its tables are written to it):

| Suite | Built with | Checks | Failures |
|---|---|---|---|
| `test_bootp` | `rdcu_inst_bootp.c`, `rdcu_inst_core.c`, `fakewin` first | 56 | 0 |
| `test_silentinst` | `rdcu_inst_silent.c`, `rdcu_inst_core.c`, `fakewin` first | 66 | 0 |

The altered copies, each compiled and each failing:

- `rdcu_inst_bootp.c`, four: a volume of two extents or more taken for one disk;
  the parent read's success taken as the end of the walk; the match of the
  instance-id walk inverted; a disk of another number taken for the system
  disk. Each fails the checks named for it, 3, 25, 1 and 23 of them.
- `rdcu_inst_silent.c`, four: a value of the same length but other bytes kept
  unwritten; an empty list accepted; lines outside the key's section taken;
  a write not recorded. Each fails the checks named for it, 2, 3, 4 and 7 of
  them.

## What was not run

The MSVC 6.0 leg of `tests/run-host-tests.ps1` and its `/Za` were not run:
the lane cannot start a PowerShell script, and its shell refused the
equivalent batch command, so its result for these two rows is unread. The rows build the same sources the table above names, with
`/Ifakewin` in place of the gcc include path. The checks' Python equivalents,
copies from other checkouts of the project family run with `--root`, passed:
`check-text.py` read the worktree's 1,440 files as ASCII with CRLF line
endings, and `check-lists.py --check` found the 36 ticked tasks and every
summary sentence in agreement. No guest reading: both units are host-only,
and a guest cannot show them.

## What the suites hold

- `test_bootp`: the volume's disk number answered by its own number and, where
  that fails, by a list of exactly one extent; two extents and no answer each
  unread; the disk found among the interface class's disks, one of another
  number skipped first; a filter on the disk, on its parent, on the bus above
  it and at the root; upper and lower filters; the name compared whole and
  without case, a value of two entries, and a value that does not fit the
  first buffer and is read again; the disk's own devnode and every ancestor,
  another branch, and an id that is no devnode; and every read that fails,
  a filter of another type, a success claiming more than its buffer, a parent,
  the root's devnode, the volume, the system directory, a missing routine of
  each of the seven, and a chain longer than the walk's bound.
- `test_silentinst`: the key that will not open; a value written and read
  back; the same value kept without a write; other bytes, another type and
  another length written again; the key's other values left in place; a kept
  and a written value counted together; the section's name in another case;
  lines before any section and under another; CRLF text and text with no
  final newline; no value at all, a subkey's section and a line that is no
  value; a name too long and more bytes than the reader takes; a good value
  then a bad line, the good one written; a write that fails; and a read-back
  that disagrees, the write kept.
