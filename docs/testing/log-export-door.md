# The log's combined export through each WDM controller driver's door (design record 0064)

`IOCTL_RDCU_LOGX` on the controller device of `rdcuxhci.sys` and `rdcuehci.sys`, the door's pure half `src/wdm/rdcu_lgx.c`, `rdcuehci.sys`'s text ring, `rdcuxhci.sys`'s flush through `XhciLogxDrain`, and `RDCUDEV logx`. Read on the build host alone; not read in a guest yet.

The core read: rdc-usb-core at `693e4f347d1db446a9875eec782d8fce12b30286` (`src/wdm/core.commit`) for `rdcuxhci.sys` and the host suite, and at `e83c301f1f6c9d9a67bf50791630c83a7eea4b4f` (`src/wdm/ehci/core.commit`) for `rdcuehci.sys`; the export's files (`src/common/usblogx.c`, `usblogx.h`, `usblogw.c`, `usblogw.h`, `src/include/rdcucore.h`) are the same at both.

## The host suite

`tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0, `/W3 /WX /Za`), run again after `dev` was merged into the branch: 102 suite runs, each an `OK:` line of the run's log with 0 failures, among them `test_lgx` with 105 checks and `test_ehci` with 1945 checks, four of them this record's (the export's code routed on the controller FDO, refused on a hub's and a composite's FDO, and refused as `METHOD_IN_DIRECT`). `test_lgx` links rdc-usb-core's own `usblogx.c` and `usblogw.c`, the contract build, with a model core of one section; its cases are design record 0064, section 6's. The run before the merge, without the four checks, read `test_ehci` 1941 checks and the rest as above.

## Altered copies

Sixteen altered copies of `src/wdm/rdcu_lgx.c`, each built with `test_lgx.c` and rdc-usb-core's `usblogx.c` and `usblogw.c` by GCC (`-std=c89 -fsanitize=address`) and run; the unaltered copy passed (105 checks, 0 failures) and every altered copy failed:

| Altered | Failed by |
|---|---|
| the room below 64 bytes not refused | 2 failures |
| the input's version not checked | 2 failures |
| word 3 not checked | 1 failure |
| mode 3 taken | 1 failure |
| three cursors taken | 1 failure |
| the input's length not held to its cursors | 4 failures |
| an input below 16 bytes read | the address checker (a read past a 4-byte input) |
| a cursor's epoch and next swapped | 3 failures |
| cursors passed in every mode | 2 failures |
| the controller named as instance 1 | 3 failures |
| no controller named as one | the address checker (the ask's list read through a null pointer) |
| a count past the buffer claimed | 2 failures |
| a count below the header claimed | 2 failures |
| a refused ask answered as a failure | 3 failures |
| a core with no part answered as a bad parameter | 2 failures |
| the bytes kept on a refusal | 4 failures |

## The build

- `scripts/build-wdm.ps1 -Arch x86`: `rdcuxhci.sys` x86 release 550,525 bytes and qemu 647,821 bytes, with the helper, the connection manager, USB4 networking, `RDCUPFW.SYS` and `RDCUMARK.EXE`, each OK; no compiler or linker warning line names `rdcu_hcd_logx.c`, `rdcu_lgx.c`, `usblogx.c` or `rdcu_hcd_log.c`. amd64 not built here.
- `scripts/build-ehci.ps1`: `rdcuehci.sys` x86 release 217,341 bytes and qemu 218,973 bytes, 0 compiler or linker warning lines each.
- `scripts/check-imports.ps1` (release and `-Flavour qemu`): every binary within its lists; `rdcuxhci.sys` 76 imports (qemu 77), `rdcuehci.sys` 68 (qemu 72).
- `scripts/arrival-wdm/arrival.py check`: 160 files, 1330 permitted regions, 137 line rules, 0 differences (the two regions of `rdcu_hcd_door.c` and the two of `rdcu_hcd_log.c`, and the line rule of `src/wdm/sources`, in this branch's fragment and as two changed regions of the shared list).
- `scripts/check-irql.py`: `rdcu_hcd_logx.c` 1 function, 0 gaps; the tree's 30 gaps are those of `dev` (29 in `rdcu_hcd_msi86.c`, 1 in `rdcu_hcd_power.c`).
- `scripts/check-state.py --part-list` (rdc-usb-core's `scripts/rules/xhci-part-state.txt` at the pin) over `rdcu_hcd_logx.c` and `rdcu_hcd_log.c`: 76 fields outside the part, all of `rdcu_hcd_log.c` and the same 76 its step W6 record counts (`docs/testing/rdcuxhci-w6-inj-quirk-log.md`); none of `rdcu_hcd_logx.c`.
- The contract surface check (`scripts/check-surface.py`) was not run here. It is expected to name `XhciLogxDrain`, which `rdcu_hcd_log.c` takes from rdc-usb-core and which the core's `scripts/rules/xhci-part-entries.txt` does not list yet (question 1614).

## Not read

- In a guest: `RDCUDEV logx` on Windows XP with `rdcuxhci.sys` and with `rdcuehci.sys`. Both readings wait for the release's final round of guest readings.
- `RDCUDEV.EXE` with the `logx` command was compiled by MinGW's i686 GCC as a syntax check alone; `build-rdcudev.cmd` was not run.
