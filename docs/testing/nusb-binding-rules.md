# The NUSB classifier's bindings, effective INFs and filters as rules

A reading, made on the build host, for roadmap task 11.22 (design record 0002, section 7.6; questions 1360 to 1364): the rules of `src/installer/rdcu_inst_nusb.c` that judge each storage device's and EHCI controller's binding, the INF in effect, the USB device and its disk unit together and the filters, and the two table changes of that section (98 SE's own `NTMAP.SYS` allowed to be absent; 98 SE's own `USB.INF` and `NTMAP.INF` held as the media has them). Host-only. The engine does not call the new rules yet, so nothing of them is visible in a guest; the `NTMAP.SYS` change is a change of the table the engine already classifies with, visible on a 98 SE guest with no NUSB that never had a 1394 controller, and not read in one (section "Not read").

## What was read

| | |
|---|---|
| This repository | branch `wt/nusbdet`, cut from `dev` `eeb24ec6` |
| The suite | `tests/host/test_nusb.c`, linked with `src/installer/rdcu_inst_nusb.c` and `rdcu_inst_core.c`, run by `tests/run-host-tests.ps1` |
| Compilers | MSVC 6.0 (`cl /W3 /WX /Za`), the runner's own leg with `-Rebuild` and rdc-usb-core's `dev` checkout; and gcc under WSL (`-std=c89 -Wall -pedantic`), for iteration and for the altered copies |
| Facts read | NUSB 3.3's and 3.6's `USBSTOR.INF` and `USBNTMAP.INF`, taken out of `nusb33e.exe` and `nusb36e.exe` (the SHA-256 values of design record 0002, section 7.5, read again); the 98 SE CD (4.10.2222): `USB.INF` and `NTMAP.INF` from `PRECOPY1.CAB`, and every INF of its cabinets searched for `ntmap.sys`. Nothing of them is tracked |

## What the suite holds

| Part | Checks |
|---|---|
| `NTMAP.SYS` absent | 98 SE alone without it, and without it and the four USB 1.1 drivers: cleanly absent; NUSB 3.3 without it: unknown, "NTMAP.SYS: not there"; 3.6 with 98 SE's own: unknown; 3.3's uninstall leaving without it: unknown, not the uninstall's state |
| 98 SE's media INFs | the two values held, for those two files alone, neither a profile's; 98 SE alone with them: cleanly absent, each named 98 SE's own; with other bytes: cleanly absent, named other; 3.3 beside 98 SE's own `USB.INF`: coherent |
| The stick as read | for each profile, the USB device on `USBSTOR.SYS` through `USBSTOR.INF` with the upper filter `USBNTMAP.SYS`, its disk unit on `USBMPHLP.PDR` through `USBNTMAP.INF`, two EHCI controllers on `USBEHCI.SYS`: counted on NUSB, coherent, the profile named; values in any case, the filter as a multi-string, an `InfPath` with a folder: coherent |
| The INF in effect | a renamed copy (`OEM3.INF`, told by its name from the INF reading): coherent; `InfPath` another INF, none: odd, unknown with its item, and with the disk unit on NUSB a split too; the same device with no disk unit: odd alone, unknown; the table's own name with the INF there or not, kept with no names; more copies than the list holds: a name not in it cannot be told, a failed read, unknown; a copy not found or of a kind that is no INF keeps no name |
| Not as NUSB's INF sets it | no upper filter, an upper filter other than `USBNTMAP.SYS`, `USBNTMAP.SYS` as a lower filter only, another loader, no loader, `wdmstub.sys,USBSTOR.SYS`, the same with the file as a path first or last; the file alone as a path: NUSB's; a file whose name ends the same: another; a disk unit with another loader, through the parent's INF, through `NTMAP.INF` |
| Parent and child | `USBSTOR.INF` without `USBNTMAP.INF`, the disk unit on `NTMAPHLP.PDR`: on another driver, a split, unknown; neither half bound: no split; both this project's: no split |
| Other bindings | a maker's driver on both halves: counted other, unknown beside NUSB's files and beside 98 SE alone; a VxD loader with no driver file: other, with problem 28 none; a device `USBSTOR_BULKNO` takes (no loader, no file): no driver, coherent; this project's driver: unknown with no record, coherent with it; the package's own device and the disk unit under it: not counted; a failed read: unread, no split read from it; an index outside the list, no list |
| Filters | `USBAUTH.SYS` as NUSB's lower filter: coherent; named while absent: counted, unknown; a filter of no profile on NUSB's drivers: counted, unknown with its item; the same on a maker's driver: not counted; names separated by blanks and commas; a name too long for the table: foreign; 98 SE alone with no driver: cleanly absent, and with a filter left naming `USBNTMAP.SYS`: unknown |
| From the devices | NUSB's own uninstall's leaving, for each profile, the controllers still on `USBEHCI.SYS`: the fourth outcome, both counted; one controller on another's driver: one counted; a filter of no profile on NUSB's EHCI controller, and an EHCI filter naming an absent file: each counted, unknown, no split |
| The outcome | an odd binding, a split, a foreign filter, each alone: unknown |

The suite's earlier checks (the table, the four outcomes, the owner, the INF kinds, the box and the texts) run unchanged.

## Result

MSVC 6.0: `OK: test_nusb: test_nusb: 2247 checks, 0 failures`, among 68 suites of `tests/run-host-tests.ps1` with `-Rebuild`, each `OK` (the runner's exit 0). gcc under WSL: `test_nusb: 2247 checks, 0 failures`. Before this change the suite had 1759 checks.

## The suite against faults

Seventeen altered copies of `rdcu_inst_nusb.c`, each built with gcc under WSL and run once, each failing the suite: `NTMAP.SYS` not allowed to be absent; the upper filter rule, the `InfPath` rule, the loader rule each removed; a list naming `USBSTOR.SYS` taken as that file alone; a driver value's folder stripped before its entries are read (a list ending in a path taken as the file alone); an EHCI controller's filters not counted; the split not counted; the coherent outcome not asking for no odd binding; cleanly absent not asking for no split; the foreign filter not counted; an `InfPath` that cannot be told taken as none; the media values not naming 98 SE's own; a disk unit under the package's device counted; no driver file with no loader taken as another driver; an EHCI controller on any driver taken as NUSB's; a filter naming an absent file not counted. The copies were not tracked.

## Not read

- No guest: the engine fills the classifier's counts by its own reading (design record 0002, section 7.5) and does not call the new rules yet. The `NTMAP.SYS` change takes effect in the engine at once: a 98 SE with no NUSB that never had a 1394 controller now reads cleanly absent; not read in a guest.
- How 98 SE writes `InfPath` for an INF copied into `INF\OTHER` was not read; the rules ignore the folder.
- That a 98 SE that never had a 1394 controller has no `NTMAP.SYS` rests on the CD's INFs (only `1394.INF` and `SBP2.INF` copy it) and on one installer log of a 98 SE guest, single, not a test record. That the installed `NTMAP.INF` of such a machine has the media's bytes rests on the same log alone.
- A NUSB of a second language: no package held.
