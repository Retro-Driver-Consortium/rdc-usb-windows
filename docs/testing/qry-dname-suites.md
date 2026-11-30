# The host suites of the query answer builder and the controller name bitmap

Two units ship with no host suite of their own: the answer of
IOCTL_RDCU_QUERY (`src/wdm/rdcu_qry.c` with `rdcu_qryb.h`; `rdcu_qry.h`
holds the framing) and the controller's `\DosDevices` name, its pure half
(`src/wdm/rdcu_dname.c` with `rdcu_dname.h`). Both are DDK-free and pure,
so both run on the host as they stand. Their suites are `test_qry` and
`test_dname` (`tests/host`); `tests/run-host-tests.ps1` builds and runs
them.

## What was run

Both suites under gcc, 32-bit, `-std=c89 -pedantic -Wall -Wextra -Werror`,
each with the unit it holds:

| Suite | Built with | Checks | Failures |
|---|---|---|---|
| `test_qry` | `rdcu_qry.c`, `/I` on `rdcu_qry.h` and the core's `xhci_types.h` | 199 | 0 |
| `test_dname` | `rdcu_dname.c`, `/I` on the core's `xhci_types.h` | 452 | 0 |

The altered copies, each compiled and each failing:

- `rdcu_qry.c`, eight: a room of exactly the version 1 header is refused;
  a terminal of 2 is not failed; a ring that is no power of two is
  accepted; the transport records' maximum is one short; the cut
  keeps the line end; the PCI part is served whatever its state; level 4
  omits `XHQ_F_ADDRESSES`; the log's start ignores the used count. Each
  fails the check named for it.
- `rdcu_dname.c`, twelve: the two forms are the other way round; the
  alias is given to Vista and later; init clears one word; a bit is set
  by the wrong bit number; a full record answers 0 instead of
  `XHCI_DNAME_MAX`; claim-down starts below its top; a top past the
  record is clamped one short; release clears the wrong bit; probe-free
  asks for both statuses; delete-releases gives the number back on a
  path not found; held reads the wrong bit; claim-down's exhausted
  answer is 0. Each fails the check named for it.

## What was not run

`tests/run-host-tests.ps1` (MSVC 6.0, `/W3 /WX /Za`) was not run here;
the two rows are added to it and build the same sources the table above
names, with `rdcu_qry.c`, `rdcu_qryb.h`, `rdcu_dname.c` and
`rdcu_dname.h` staged in `wdm` and `/I..\include` for `rdcu_qry.h` and
the core's `xhci_types.h`. The amd64 leg is not carried: the two units'
values are 32-bit words at fixed offsets, each answer read as bytes
rather than through a structure overlay (`rdcu_qry.h` says so), so there
is no per-target layout for a suite to assert, as there is for
`test_streams_map` and `test_usbd`.

No guest reading: both units are host-only, and a guest cannot show them.

## What the suites hold

- `test_qry`: a NULL buffer and a room under the version 1 header, each
  reporting no bytes and leaving the buffer untouched; a room of 64 or
  under 88 serving the first 64 bytes of the header; a room of 88 or
  under the whole serving the whole header, its part offsets following
  what is served; the whole answer at exactly its size, a room past it,
  and nothing written past what `*info` reports; the counters from level
  1, their block's maximum and its refusal; the log from level 2, the
  ring's power of two, its size limit, its wrap at the buffer's end, a
  used count past the ring, and the text's rule for a byte outside
  0x20 to 0x7E, CR and LF; the cut after the first line end when bytes
  were dropped or the ring drained, and its empty answer when no line
  end remains; the PCI part at each state, only when read; the transport
  and ports parts counted, clamped and placed last; every part at its
  maximum making `XHQ_MAX_BYTES`; and the flags and the header's
  read-backs of the level applied, the level read, the appends, the
  drops, the PCI state, the flavour and the driver's version.
- `test_dname`: the form and the alias over each pair of facts; init;
  claim from 0, from a gap, from the last number and from past the
  record; each word's edges; claim-down from its top, over the clamp and
  across a released gap; release of a held, an unheld and an
  out-of-range number, its own bit alone; held read at every number; a
  bitmap filled whole and then handed back at both ends, with the scan
  neither wrapping down nor up; and the probe's and the delete's
  statuses over the statuses they name and those they must not.
