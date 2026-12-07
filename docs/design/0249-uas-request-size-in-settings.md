# 0249 - The UAS request size in RDC USB Settings

**State.** Proposed for roadmap task 11.63 (`roadmap-release-2.md`); agreed
under the maintainers' blanket decision once an independent review agrees.
The wording of the row, its header and the user documents is draft.

## What changes

`RdcUsbUasMaxRequestKB` is read by rdc-usb-function-drivers' UAS driver,
`rdcuas.sys`, on Windows 98 (First and Second Edition) and ME, on its own
route there, where it serves the disk itself through NTKERN and not through
Microsoft's mapper (that repository's design record 0089); the read checks
the route, not the edition. 0.1.4.0 writes it only through the
pinned `rdcuas.inf`, as 64 in `HKLM\System\CurrentControlSet\Services\RdcUsb`
(four bytes of `REG_BINARY` on 98 and ME, a `DWORD` on NT, never over a
value already there), and documents only its name. The driver reads it
each time a drive starts: the drive's own key first, then that key; it
takes 64, 128, 256, 512 and 1024 and reads any other value, and none, as 64.

This record shows it in the RDC USB Tree's settings window, RDC USB
Settings:

1. A row of Setup's table, `instValues[]`, in a new place,
   `INST_LOC_UAS_MW`: `Services\RdcUsb` alone. The value is never in a
   controller's driver key, so the rule of the other machine-wide rows
   (the machine-wide value, else each controller's own key) does not fit
   it. `INST_LOC_TREE_ONLY` takes the new place, so Setup neither shows,
   asks, lists nor writes it, as for the two UAS drive rows. Setup's
   uninstall keeps removing it by name from `instClassMwValues[]` (design
   record 0240).
2. Its kind is a range of five picks (64 to 1024 KiB), as
   `RdcUsbXhciEventRingTrbs`'s, so the window offers a list of the five
   sizes and `/set` takes those alone. The rule is
   `INST_APPLY_9X_XHCI`: shown on Windows 98 (either edition) and ME with
   an xHCI controller, greyed on 2000 and later (no driver reads it
   there), not shown with no xHCI controller, and not shown on Windows 95
   or NT 3.1 to 4.0, which run no `rdcuas.sys` (their UAS path, in
   `rdcumsc.sys`, reads no machine-wide UAS value).
   After Apply the window's summary names it with the drive values, as
   taking effect when the drive is plugged in again; it is never reported
   as `RdcUsbForceBulkOnly`.
3. The Tree's row: the "USB" tab, advanced, under its own header
   "Advanced: every UAS drive", effect `TRS_EFF_RANGE` (a pick as set,
   anything else 64), default 64 when absent and as installed, applied
   when the drive is plugged in again (`TRS_AP_REPLUG`; a restart of
   Windows does the same).
4. A new Tree place, `TRS_LOC_MACHINE`, read and written as the fixed-key
   rows are (the PCI port filter's and the mark service's), in
   `Services\RdcUsb`. Apply creates the key where it is missing. There is
   no "Applies to:" and no `/on`: one value for every drive.
5. The Tree reads a four-byte `REG_BINARY` of a `TRS_LOC_MACHINE` row as
   its little-endian number (`trs_raw_from_query_row`), as the driver does
   and as the 98 SE and ME INF writes it; every other row reads values as
   before. Apply writes a `DWORD` where it changes the value; a value
   already equal to the one chosen is left as it is, in its type.

## What stays

- The value's meaning, its picks, its default and where the driver reads
  it are 0.1.4.0's (rdc-usb-function-drivers 0.1.4.0, `UasRequestKB` and
  `FdSettings`). A drive's own value still wins; the window shows the
  machine-wide value and says so in the row's note.
- Setup's settings pages, `/set`, `/list` and the silent install are
  unchanged. Every other row of both tools is unchanged.

## Dependency

rdc-usb-function-drivers may change UAS request sizing in this release
(its UAS speed work). This row holds to the semantics shipped in its
0.1.4.0 release; a change of the picks, the default, the key or when the
value is read needs this row, its host cases and the documents changed
with it.

## How it is tested

- Host suite `test_trset`: the row's tab, view, effect, defaults, place
  and scope; shown on 98 (First Edition included) and ME, greyed on XP,
  hidden with no xHCI and on Windows 95 and NT 4.0; the summary after
  Apply naming it, alone and with a drive value, and never
  `RdcUsbForceBulkOnly`; the
  five picks offered and taken, other numbers refused, `default` 64; the
  driver's reading (0, 100, 2048 and none read as 64); a four-byte
  `REG_BINARY` read as the number for this row alone; Setup's `/set`
  refusing it; the uninstall's list still holding it. The cases fail on
  the parent commit.
- A guest reading on Windows 98 SE: the request size changed through RDC
  USB Settings takes effect after Windows restarts (the UAS driver's log
  line `RdcUsbUasMaxRequestKB <n>, using <n> KiB`).
