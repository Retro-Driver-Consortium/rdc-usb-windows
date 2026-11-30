# The host suites of the connection manager's readers and formats

Design record 0017, section 11.2 puts the connection manager's tier B host suites in this repository, and the sources of four of its files say so ("host-tested by test\test_cm_tagid.c", "Pure, host-tested (test_cm_snap)") while no such suite was in `tests/host`. Four of xHCI98's suites arrive here (task 9.14): `test_cm_tagid`, `test_cm_query`, `test_cm_qnet` and `test_cm_snap`. A fifth, xHCI98's `test_cm_status`, is not here: its subject, the status record's builder, is rdc-usb-core's `cm_status.c` since that repository's design record 0064 (the pair change).

## How they arrived

By the arrival method of the installer and the Tree (`scripts/arrival-installer/arrival.py`): four rows of `scripts/arrival-installer/installer-tree-xhci98.json` name the files of xHCI98's `test/` at commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, eight path rules take their `#include`s to the layout the host runner stages (`include\cm` for `src/wdm/cm` and rdc-usb-core's `src/usb4`, `tree` for `src/tree`), and the renames map the file names. The manifest rows and the permitted regions are in the shared lists; the arrival check reports no difference. Each suite's text is xHCI98's, with two kinds of change recorded as permitted regions with their reason: one comment's date removed (`test_cm_query.c`), and the cases added below.

The suites are built as xHCI98's runner builds them (`tests/run-host-tests.ps1`, four new rows after `test_cm_ports`): MSVC 6.0, `/W3 /WX /Za /DXHCI_HOST_TEST`.

| Suite | Links | Subject |
|---|---|---|
| `test_cm_tagid` | `rdcu_cm_tagid.c` | the tunnel id on Windows 98 SE and ME: the id list's test in both separators, the step's decision, the per-boot record of devnodes (design record 31 section 5 of xHCI98's) |
| `test_cm_query` | `rdcu_cm_query.c`, the core's `cm_status.c` | the query device's answer: header, router extensions, instance id, sizing answers, router-count edge, content generation, age, and the log answer with its head, stamps and withholding |
| `test_cm_qnet` | `rdcu_cm_qnet.c` | the query device's networking answer: states, links and their cut, the peer's texts made printable, the client block, sizing |
| `test_cm_snap` | `rdcu_cm_snap.c`, `rdcu_cm_snapf.c`, `rdcu_tr_cms.c`, `rdcu_tr_core.c`, `rdcu_inst_core.c`, `rdcu_mark_core.c` | the state snapshot's image: the builder, the generated field directories (every field inside its structure, the fields of five of the twelve directories round-tripped through the Tree's decode, the others held to their layout), windows, hashes, and the Tree's reader `rdcu_tr_cms.c` (whose header says it is tested here) |

## What the dedicated suites add to the Tree's

`rdcu_cm_query.c` is also linked by `test_trrst`, `test_trlog` and `test_trset`, and `rdcu_cm_qnet.c` by `test_trnet`. Those suites call the builders only to make an answer for the Tree's own readers to decode; none of them checks a builder's rules. `test_cm_query` and `test_cm_qnet` do: the byte layout against golden headers, the bounds (24 routers, 200 id bytes, the log's ring and head limits), the sizing answers at each edge, the content generation, the age's hold, the withholding of address records at each verbosity, and the peer text's printable range.

## What was run

Each suite built and run with MSVC 6.0 (a copy of `tests/run-host-tests.ps1` holding the four rows alone, the stage it makes and its flags, rebuilt, not the whole list) and with gcc, 32-bit, `-std=c89 -pedantic -Wall -Wextra -Werror`, through `gcc` in WSL:

| Suite | Checks as xHCI98's | Checks with the cases added | Failures (MSVC 6.0 / gcc) |
|---|---|---|---|
| `test_cm_tagid` | 32 | 42 | 0 / 0 |
| `test_cm_query` | 316 | 333 | 0 / 0 |
| `test_cm_qnet` | 64 | 85 | 0 / 0 |
| `test_cm_snap` | 92 | 160 | 0 / 0 |

`test_cm_snap` under gcc needs `-Wno-error` beside the flags above: the shipped installer core it links, `rdcu_inst_core.c`, has literals past C90's 509 bytes and initialisers that leave members out, which MSVC 6.0 accepts, and xHCI98's `test_saved_line` passes two arrays it has not set to `tr_cms_saved_line` with a count of 0, which gcc reports as possibly uninitialised. Neither is changed.

## The altered copies

For each source file, copies with one wrong rule each, compiled with the suite's other files and run; a copy counts only if it compiles and the suite then reports a failure (or aborts on a buffer overrun it was built to avoid). 178 altered copies of six shipped files:

| Source | Altered copies | Failed the suite as it arrived | Fail it with the cases added | Not failed |
|---|---|---|---|---|
| `rdcu_cm_tagid.c` | 21 | 17 | 20 | 1 |
| `rdcu_cm_qnet.c` | 24 | 17 | 23 | 1 |
| `rdcu_cm_query.c` | 55 | 46 | 54 | 1 |
| `rdcu_cm_snap.c`, `rdcu_cm_snapf.c`, `rdcu_tr_cms.c` | 78 | 38 | 77 | 1 |

The copies the arrived suites did not fail (60 of them) are what the added cases are for. The rules the added cases hold, by suite:

- `test_cm_tagid`: a tab around an entry is not part of it; `CmTagSeenInit` starts the replacement index again; the index wraps after a full turn of the table.
- `test_cm_qnet`: the printable range's two ends (a space is printable, 0x7F is not); the long text flag and the long text copies; exactly the most links is not cut; a room past the header and short of the whole gets the header alone; the age is written at exactly the header and not under it.
- `test_cm_query`: a record whose own size field disagrees; a port whose lane was never seen is unknown; an id of 201 printable bytes is none (the arrived case relied on a NUL inside its buffer); a longer answer with the same prefix is a change; the age's hold reached by the sum of its parts; a ninth digit of an address value is not withheld; a leading record that only begins like a stamp is no stamp; control bytes in the head's text are replaced.
- `test_cm_snap`: signed byte and half-word values extend, unsigned ones do not; the records start on a word when the names do not end on one; a name past its bound is cut; the image's bound and the last table that fits; a window is at most its maximum and starts inside the image; the byte at a window's end is not written; a set identity never hashes to 0; the detector after is stored and tears the image; the reader refuses an image wrong in one place only (a wrong magic, a size not the bytes given, records past the end, a record count past its bound, records not on a word, record words not the fields' sum, a width of three, a field of no element, a hash of two words, a name inside the header, an empty name, a name one over the bound, two tables' records overlapping, sixty-five tables); the window agreement refuses a torn window, a moved detector after, another epoch and another size; the withholding zeroes the hash word and no other; the decode prints a signed field's sign, withholds with `/nosysinfo` alone, says a later version is not read, and prints an odd name byte as `?`; the saved-files list refuses a suffix past F, lists a repeated suffix once and needs the dot.

The altered copies that no case fails, with the reason:

- `rdcu_cm_tagid.c`, the first of the two guards that end a list at two NULs removed: the second guard, a few lines on, ends the list at the same place, so the copy reads the same lists. Both removed, the suite fails.
- `rdcu_cm_qnet.c`, the peer text's zero fill removed: the answer's whole buffer is cleared first, so the fill writes zeros over zeros.
- `rdcu_cm_query.c`, the router bound one over: a record of one router more is longer than the record bound, which the check before it refuses.
- `rdcu_cm_snapf.c`, a member left out of a generated directory: nothing here knows a structure's members, the directories being generated from the structures by a script of xHCI98's that is not carried; the suite holds each listed field to its structure and to the decode, not the list to the structure. An omission would show only to a reader of the structure.

Of the copies the suites fail, some are failed by a crash and not by a check: `rdcu_cm_tagid.c`'s copy that reads a NULL list, and one that never replaces an entry of a full table (an overrun the compiler's own check stops), and `rdcu_cm_query.c`'s copy that writes a counter line past its room.

## Findings

No shipped defect. The suites found no behaviour of a shipped file that disagrees with its header or its record; what they found was in the suites: cases the arrived text did not make (the added cases above; of the 60 altered copies the arrived suites did not fail, 56 are now failed), and the generated directories being held to their structures one way only. Nothing in the shipped files was changed.

## What was not run

No guest reading: the files are pure and a guest cannot show them. The PowerShell checks that could be run on this tree were run (`check-text.ps1`, `check-lists.ps1`, `check-arrival-sha.ps1`) and the arrival check of the installer and the Tree's arrival (`arrival.py check`); the other `.ps1` checks and the whole build are the batch's. The amd64 leg is not run: the four suites read 32-bit layouts (`tr_cms` and the builders use `unsigned long`) and xHCI98's runner has no amd64 leg for them.
