# tree

The USB Tree tool.

## What came from xHCI98

xHCI98's USB Tree, `xhcitr` of the xHCI98 3.6.0.0 snapshot, as it stands apart from the decided names (`docs/arrival-plan.md`, "What is planned to come from xHCI98": `xhcitr` to `src/tree`). It carries XHCISNAP's reading too (`rdcu_tr_snap.c`, `/snapshot`, `/dump`, `/probe`), which xHCI98 had already moved into the Tree. `ARRIVAL.tsv` holds one row for each file: its path in xHCI98, the blob, its SHA-256 here, its notices and what changed on arrival. The arrival manifests carry the live checksums. See `docs/legal-provenance.md` for the snapshot evidence.

| Files here | What they are |
|---|---|
| `rdcutree.c`, `rdcutree.rc`, `rdcutree.manifest`, `rdcu_tr_res.h` | The system half: the window, the tray icon, the menus, the reads of the drivers and of Windows |
| `rdcu_tr_core.c`, `rdcu_tr_core.h` | The pure half: the tree's rows, the texts, the command line |
| `rdcu_tr_set.c`, `rdcu_tr_set.h` | The settings window and `/set` |
| `rdcu_tr_snap.c` | The snapshot, the report and the quick save (XHCISNAP's reading) |
| `rdcu_tr_log.c`, `rdcu_tr_log.h`, `rdcu_tr_hcctr.h` | The driver logs and the counter block's names |
| `rdcu_tr_pci.c`, `rdcu_tr_pci.h`, `rdcu_tr_diag.c`, `rdcu_tr_diag.h`, `rdcu_tr_acpi.c`, `rdcu_tr_acpi.h` | PCI configuration, the PCI and bridge diagnostics, the firmware tables |
| `rdcu_tr_cms.c`, `rdcu_tr_cms.h`, `rdcu_tr_cmsw.c`, `rdcu_tr_cmsw.h`, `rdcu_tr_net.c`, `rdcu_tr_net.h`, `rdcu_tr_netw.c` | The connection manager's snapshot and the networking nodes, pure half and window |
| `rdcu_tr_ctx.c`, `rdcu_tr_ctx.h` | The stream contexts and the stream trace |
| `rdcu_tr_pop.c`, `rdcu_tr_pop.h`, `rdcu_tr_popw.c`, `rdcu_tr_popw.h` | The 98 SE pop-up in the balloon's place |
| `rdcu_tr_reg.c`, `rdcu_tr_reg.h`, `rdcu_tr_regw.c` | The USB devices' driver keys |
| `rdcu_tr_rst.c`, `rdcu_tr_rst.h` | The restart of a controller |
| `rdcu_tr_pswt.c`, `rdcu_tr_pswt.h` | The Intel port switchover's record in words |
| `rdcu_tr_red.c`, `rdcu_tr_red.h` | The red tray icon's decision and tooltip |
| `README.TXT` | The readme the package carries for the Tree |

The Tree also links the installer's `rdcu_inst_core.c`, `rdcu_inst_silent.c` and `rdcu_inst_ej9x.c`, and `rdcu_inst_safe.c` and `rdcu_inst_safew.c` for the system's libraries and programs by their full paths (design record 0002, section 9.2) (`src/installer`); the mark service's pure half, `rdcu_mark_core.c` and `rdcu_mark_core.h` in `src/wdm`, whose `mk_marks_parse` and `mk_confirm_build` it calls; and two core files with `XHCI_HOST_TEST`, `xhci_psw.c` and `xhci_pirq.c`, from rdc-usb-core's `src/xhci`, as xHCI98's Tree does from its own. The headers it shares with the drivers are `src/include`'s `rdcu_version.h`, `rdcu_qry.h`, `rdcu_acpi.h` and the connection manager's five wire formats `rdcu_cm_*.h` (`src/include/README.md`).

**The mark service's pure half** came to `src/wdm`, where the mark service goes with the drivers it serves (`docs/arrival-plan.md`, "What is planned to come from xHCI98"; adopted for the work, open to the maintainers), with its manifest `src/wdm/ARRIVAL-mark.tsv`; its `#include` of the installer's core header resolves to `src/installer/rdcu_inst_core.h`, and its Stor98 section (`rdcu_mark_core.h`, from about line 281) arrives as it stands, as the other not-carried regions. The rest of xHCI98's `xhcimark` has not come: `xhcimark.c`, the NT user-mode service's main program (6,314 lines), with `xhcimark.rc` and `xhcimark.manifest`; its `README.TXT`; and its `build.cmd`, `check-imports.ps1` and `selftest.cmd`.

## What is held back, and why

Not brought, as files:

- **xHCI98's icons** (`xhcitr.ico`, `xhcitr-f.ico`): they do not come (maintainers: "New icons, drawn later", and then: "The icons can be new, but still have the green and red feature."). See "The icons".
- **xHCI98's build and gate scripts** (`build.cmd`, `check-imports.ps1`, `selftest.cmd`): their steps are carried into `scripts/build-tree.ps1`; the import gate is `scripts/check-imports.ps1`. xHCI98's list `xhcitr-imports.allow` is carried as `scripts/imports/rdcutr32.exe-x86.allow` and `rdcutr64.exe-amd64.allow`.
- **`snaptest.cmd`**: it drives the built `RDCUTR32.EXE`, which now builds; it is to come with the guest and image checks of the Tree.
- **The host suite that still needs what is held back**: xHCI98's `test_trset` reads its INFs and its `tuning.md` by xHCI98's paths, with the connection manager's and the UAS driver's INFs among them, which have not arrived. The project's `test_trset` (`tests/host`) holds the table, the values, the texts and the elevated run's request from what is here.

Carried inside the files, though this project decided not to carry it, as regions of the arrived files, neither removed nor guarded until a design record says how (`src/installer/README.md`): Stor98's eject, settings and report rows (62 lines name it), interrupt mode 4's display, its settings and the reading of `RdcUsbMode4Refusal` (89), NUSB (5).

## The icons

The USB Tree and Setup share a horizontally mirrored drawing derived
from the xHCI98 3.6.0.0 icons. The eject mark is on the left, with a
cyan root and solid blue device boxes on the right. Grey connections
and black outlines follow the source. The root is solid cyan at 16
pixels and keeps its white corner at 32 and 48 pixels.

`rdcutree.ico` carries the green eject mark for Setup and the usual
Tree window and tray icon. The Tree tray uses `rdcutree-f.ico` with a
red mark when attention is needed. The tooltip names the condition
(`rdcu_tr_red.h`). Each icon has 16-, 32- and 48-pixel images in both
16 colours and 32 bits.

The build writes both ICO files to its stage under `out\` from the
tracked `scripts/icons/tree-icons.txt` pixel map. To regenerate the
map and the ICO files from the sources identified in
`docs/legal-provenance.md`, run from the repository root:

```powershell
.\scripts\make-icons.ps1 -SourceDir <path-to-xhci98-xhcitr> -OutDir out\icons -PixelMapOut scripts\icons\tree-icons.txt
```

The generator mirrors and recolours the six images in each source
icon. The resulting geometry agrees across the two depths and mark
colours, so the map holds one drawing per size. The 4-bit images use
a 16-entry palette and an AND transparency mask. The 32-bit images
carry alpha and the same AND mask. See design record 0123.

## Names

As the installer's (`src/installer/README.md`, "Names"): the decided names, the programs' and their objects' (maintainers: "Accept as proposed"), `RDCUTR32.EXE` and `RDCUTR64.EXE` among them, and the source files' by the rule set for `src/wdm` (`rdcu_` in front; `xhcitr.c` to `rdcutree.c`). The names of the data the Tree writes and reads follow its file name (maintainers; design record 0002, section 2): `RDCUTR32.DEV`, `RDCUTR32.TXT`, the default snapshot base `RDCUTR32`, `RDCUTR32-SET`, `RDCUTR32 ANSWER` and the settings key `HKCU\Software\RDC\RDCUTR32`, into which the Tree moves, at its start, the settings an earlier build kept under `HKCU\Software\RDC\RDCUTREE` (`src/installer/rdcu_inst_trkey.c`). Code regions changed by hand where a renamed name's length is written beside it or a column was sized to the old names (the root hub's id, the controller's symbolic link, the snapshot's command line, `/setlevel`'s reading of each driver's name, XHCIPFW's value column), each with its reason in `scripts/arrival-installer/permitted-differences.json`. The maintainers approved the wording inventoried at the revision named in roadmap question 30 (see `docs/design/notes-installer-tree-strings.md`). Comments arrive as they stand; `find_citations.py` counts 886 that cite xHCI98's own work here, for the later rewrite.

The approval in question 30 supersedes the status labels on the inventoried wording in the arrival comments of `rdcu_tr_rst.c`, `rdcu_tr_snap.c` and `rdcutree.c`.

## The build

On NT 3.1 or NT 3.5, start `RDCUTR31.EXE` from the full package, and on NT 3.51 and later and Windows 95 and later on x86, use `RDCUTR32.EXE`.

`scripts/build-tree.ps1`, with xHCI98's toolchains (task 0.1): MSVC 6.0 for `RDCUTR32.EXE`, WDK 7.1's amd64 compiler for `RDCUTR64.EXE`, the flags and steps of xHCI98's `build.cmd`; outputs under `out\tree\`. Both build, with the generated icons and the silent install's list from `src/installer/rdcusil.reg`, and import exactly the 220 and 243 rows of `scripts/imports/rdcutr32.exe-x86.allow` and `rdcutr64.exe-amd64.allow`; `scripts/build.ps1` builds them.

## Host tests

`tests/run-host-tests.ps1` builds and runs `test_trpop`, `test_trctx`, `test_trpsw`, `test_tr`, `test_trreg`, `test_trred` and `test_trdiag`; `test_trrst`, `test_trlog`, `test_trpci`, `test_tracpi`, `test_trnet` and `test_trnet_device`, which link the connection manager's answer builders (`src/wdm/cm`'s `rdcu_cm_query.c`, `rdcu_cm_qpci.c`, `rdcu_cm_qacpi.c` and `rdcu_cm_qnet.c`, with the core's `src/usb4` headers, staged as `include/cm`) and, for `test_tracpi`, the bus driver's `rdcu_acpi.c`; and the mark service's `test_mark`, from `tests/host`; and this project's `test_cmring`, which links `rdcu_tr_set.c` for the ring interrupt's row (`src/installer/README.md`, "Host tests").

## The driver's layouts

The Tree is matched to the driver's present layout, the first change after its arrival (adopted for the work, open to the maintainers). rdc-usb-core's candidate left the virtual hub's fields out (its commits `90a55ab` and `3fb7ce0`; maintainers: "Remove them"): every field of `XHCI_EXTENSION` after where `VhubConfig` and `Vhub[]` stood sits 32 + 32 x `XHCI_MAX_ROOT_PORTS` bytes earlier, and the snapshot's header lost its twelve `Vhub*` words, 26 ULONGs, 104 bytes, ending at `ImodReadback`, with `XHCI_SNAPSHOT_SCHEMA` 6. The Tree follows: `rdcu_tr_snap.c`'s `SNAP_SCHEMA` 6 and `SNAP_HEADER` without the `Vhub*` fields, the hub's codes and report lines out; `rdcu_tr_log.h`'s `TR_SNAP_SCHEMA` 6 and `TR_SNAP_HDR_BYTES` 104. Each is a permitted region with its reason. The HCD region's word positions (`XHCI_SNAPSHOT_HCD_*` in the candidate's `xhci.h`) and the counter block `XHCIHC_COUNTERS` (`xhci_counters.h`) are as xHCI98's for its 326 words, so `rdcu_tr_snap.c`'s `SNAP_*_AT` and `*_WORDS` and `rdcu_tr_hcctr.h`'s order stand as they arrived. rdc-usb-core's design record 0034, step 1, appended 40 words to it, the lateness of its logical timers (words 326 to 365, 366 in all); `rdcu_tr_hcctr.h` and `rdcu_tr_snap.c` name them (`TimerLateMax[0]` to `[7]`, `TimerLate[0]` to `[31]`; roadmap question 610), where the Tree showed each nonzero one as `counter 326` and on. rdc-usb-core's contract 0.24 appended one more word, `PortNotesSuppressed` (word 366, 367 in all), the root port notes refused by the per-port budget, named in the same two files. `test_trlog` holds the list to the structure.

No offset table is needed for this: the snapshot's header is read as a structure checked by its own `HeaderBytes`, and the HCD region says where each block lies. The extension image the snapshot saves as its `.BIN` is decoded only against an offset table made from the driver's tree, which xHCI98 makes with `scripts/vm-matrix/gen-offsets.ps1` (one `offsetof` per field its `XHCI_DBG_VALUE_CHANGED` print sites name, compiled and run, written to `offsets-hcd.txt`); neither the Tree nor the installer reads one, and nothing of that generator has come.

The files that hold a layout of the driver's, for any later change of it: `rdcu_tr_snap.c` (the header, the region positions, the codes duplicated from `xhci_poll.h`, `xhci_msi.h`, `xhci_hlpr.h` and `xhci_tol.h`), `rdcu_tr_log.h` and `rdcu_tr_log.c` (the schema, the header's size, the query answer's `XHQ_*` from `rdcu_qry.h`), `rdcu_tr_hcctr.h` (the counter block's field order), `rdcu_tr_ctx.c` (the stream contexts and trace regions), `rdcu_tr_cms.c` (the connection manager's snapshot image, `rdcu_cm_snap.h`). The installer holds none.

The core's test_xhci_snap suite checks the HCD region layout. This tree's host `test_snap` checks the Windows performance append and its offsets (design record 0247). Neither suite checks the polling, MSI, helper and tolerance codes duplicated in `rdcu_tr_snap.c`.

References in `rdcu_tr_snap.c` to `test\test_snap.c` refer to xHCI98's original suite. It checks those codes and needs the bus driver's private `xhci98_xfer.h`.

## Questions for the maintainers

The installer's (`src/installer/README.md`), and: whether the Tree keeps carrying the silent install's list as a resource now that setting a value belongs to the script installer (task 11.14); the list is `src/installer/rdcusil.reg` (adopted for the work, open to the maintainers; the recommended option, kept, is recorded as roadmap question 1426, under the maintainers' standing instruction, an independent review pending).

Settings and `/set` can create the machine-wide controller settings
key on NT 3.1 to 4.0. The Class drivers tab works with recognized
device bindings and the printer monitor. The report and settings
snapshot include named class settings and audio test records.
