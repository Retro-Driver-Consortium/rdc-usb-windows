# The controller names: the installer's table, the INFs and the user document

A reading, made on the build host, for roadmap task 11.5 (the controller names by manufacturer and product, with the suffix ` (RDC)`). It reads the installer's table of names, the names built from it and the decision on a controller's FriendlyName, and holds the table to the names the four controller INFs give and to `docs/using/controller-names.md`. Host-only. Not read in a guest yet: the name the installer writes on Vista and later and on 64-bit Windows, where the INFs name the class alone, is a guest reading (section "Not read").

## What was read

| | |
|---|---|
| This repository | branch `wt/next20` at `32c3b879` (from `dev` `d971fedf`; the suite first ran at `f424ca3c`, with the same result, before its two stricter checks); `src/wdm/core.commit` rdc-usb-core `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, a detached checkout at that commit |
| The suite | `tests/host/test_names.c`, linked with `src/installer/rdcu_inst_core.c`, run by `tests/run-host-tests.ps1`, which stages `rdcuxhci.inf` and `rdcuxhci-amd64.inf` as `wdm`, `rdcucm.inf` and `rdcucm-amd64.inf` as `include\cm` and `docs/using/controller-names.md` as `docs` |
| The table | `instXhciNames` (152 rows, base `USB 3 Controller`) and `instNhiNames` (50 rows: 2 `TB1 Controller`, 2 `TB2 Controller`, 9 `TB3 Controller`, 37 `USB4 Router`) in `src/installer/rdcu_inst_core.c`; the plain names `INST_NAME_*` in `rdcu_inst_core.h` |
| Compiler | MSVC 6.0 (`cl /W3 /WX /Za`), the runner's own leg, on the second build host with `-Rebuild` |

## What the suite holds

| Part | Checks |
|---|---|
| The table | every row's product printable ASCII, no parentheses and no outer blank; one row per PCI id, in each table |
| The names built | each xHCI row "USB 3 Controller (<product>) (RDC)", each NHI row its base with the product, the suffix last, by `inst_xhci_name` and `inst_nhi_name`; every name within `INST_NAME_MAX` (46); an id the table lacks: return 0 and the plain name; a buffer too small: return 0, the buffer left empty; each base's plain name with the suffix |
| `inst_dev_canon` | `rdcuxhci` on a devnode with `PCI\CC_0C0330` among its hardware or compatible ids: the table's name; on one without the class, another service or none, or no PCI id: none; `rdcucm` on an NHI: its table name |
| `inst_name_action` | ours with no name, with the name already, with a name this installer recorded: set or nothing, recorded; a name the user gave (no record, or another record): kept, not recorded; not ours with the name this installer wrote: removed, the record forgotten; another's name, or no name: nothing |
| `rdcuxhci.inf` | `[XhciModels]` and `[XhciModels.NTx86.5.1]`: one model line per table row (152 each), each named as the table names it; `[XhciModels.NTx86.6.0]`: the class line alone |
| `rdcuxhci-amd64.inf` | `[XhciModels.NTamd64]` and `[XhciModels.NTamd64.6.0]`: the class line alone |
| `rdcucm.inf`, `rdcucm-amd64.inf` | `[CmModels]` and `[CmModels.NTamd64]`: every row but the two Thunderbolt 1 rows (48); `[CmModels.NTx86.6.0]` and `[CmModels.NTamd64.6.0]`: every row (50); each named as the table names it |
| Every models section read | one class line, `PCI\CC_0C0330` "USB 3 Controller (RDC)" or `PCI\CC_0C0340` "USB4 Router (RDC)"; every name on a model line, the hubs' and composite device's included, ending in ` (RDC)`, taken from between its quotes as it stands; in the xHCI sections no id other than a controller's, the class line's and the bus's four child ids (`USB\RDCUXHCI_ROOT_HUB`, `_HUB`, `_HUB30`, `_COMPOSITE`), in the connection manager's none but a controller's and the class line's |
| `controller-names.md` | each id of its xHCI table (152) and of its Thunderbolt and USB4 table (50) named as the table names it, no id twice, every table row present |

## Result

`OK: test_names: test_names: 92 checks, 0 failures`, among 58 suites of `tests/run-host-tests.ps1`, each `OK` (the runner's exit 0, 36 s).

Before the change to `docs/using/controller-names.md`, the same suite (built with gcc on the build host, for iteration) gave 92 checks and 2 failures: the document had no Thunderbolt and USB4 table (it said those names would be listed when the connection manager arrived, and `src/wdm/cm` with its INFs is on `dev`). The section was added from `rdcucm.inf`'s names: 23 rows, 50 ids. Every other part agreed as it stood: no INF, table or document name was changed.

## The suite against faults

Twelve altered copies of the staged files, each run once (gcc, the build host), each failing the suite with a line naming the fault: an INF name without the suffix; one line gone from `[XhciModels.NTx86.5.1]`; a product changed in the table; a model line put in `rdcuxhci-amd64.inf`'s Vista section; a name changed in `rdcucm-amd64.inf`; a document row removed; a document name without the suffix; the class line's name changed in `rdcucm.inf`; a table row twice; a Thunderbolt 1 line put in `[CmModels]`; a blank inside the quotes of `rdcucm.inf`'s class line name; a second class line (`PCI\CC_0C0340`) put in `rdcuxhci.inf`'s Vista section. The copies were not tracked.

## Not read

- No guest. On 98 SE, ME, 2000 and 32-bit XP Device Manager shows the INF's name, and the per-product name with the suffix last was read there before ("USB 3 Controller (Red Hat QEMU xHCI) (RDC)", for one in `cm-machine-key.md`). On Vista and later and on 64-bit Windows the name with the product is the FriendlyName the installer writes from its table (`names_reconcile`, `src/installer/rdcu_inst_eng.c`): the only reading of it, in `device-names-product-string.md`, was made before the suffix was put last, and showed "USB 3 Controller (RDC) (Red Hat QEMU xHCI)" on Vista and 7. The name as it is now, and its removal at the uninstall, are not read.
- The EHCI driver's names (`docs/using/controller-names.md`, "The USB 2.0 controller driver") are outside the suite.
- This host-only run exercised no controller and no guest.
