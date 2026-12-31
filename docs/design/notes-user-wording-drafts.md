# Notes: the user-visible wording submitted to the maintainers

Wording approved by the maintainers (roadmap question 30). This note preserves the inventory markers as recorded. The decision applies to the wording listed in the approval inventory, including the installer wording register at the revision named in question 30. Later wording follows `AGENTS.md`.

## Isochronous queue wording draft

- Settings reference and download copy: "Windows keeps RdcUsbIsoQueueMs at 0 and always uses the standard queue size for isochronous transfers, such as USB audio. The drivers do not read this setting from the registry."

## Setting wording approved

- `RdcUsbXhciExtendedTbc`: "At controller start, 1 enables extended encoding for all isochronous transfers on supported controllers, allowing more bursts per interval. The default is 0 (off)."

- Installer description for `RdcUsbXhciExtendedTbc`: "use extended encoding for all isochronous transfers on supported controllers (read at controller start)". Reuses "off" and "on".

## Approval follow-up

- The installer and Tree source files with arrival rows in other lanes retain their arrival comments as described in `src/installer/README.md` and `src/tree/README.md`. Question 30 also supersedes the wording-status label in the Tree level fixture in `tests/host/test_tr.c`. The fixture's expected text is preserved.
- The original change-set descriptions in `scripts/arrival-installer/permitted-differences.json` and `scripts/arrival-wdm/permitted-differences.json` record what was proposed at arrival. Question 30 is the approval status for their inventoried wording, including the installer's NUSB and Stor98 change sets, Windows 95 readme and helper lines, upgrade and F6 texts, and the xHCI, helper and connection manager INF and version-resource strings. The approval applies to the inventoried text and names at the revision named in question 30.
- The record of question 42 in `src/wdm/hlpr/README.md` describes the helper's version-resource wording when that question was answered. Its following note records the approval in question 30.

The list was made in two passes at commit `ede87512`, this branch's base. First, every tracked text file was searched, case-insensitively, for `draft`: 1,175 occurrences in 159 files. Then, because several files mark the same thing a proposal or a text still the maintainers' to word, `src/` was searched for `proposal`, `proposed name`, `owner's wording`, `owner's texts`, `owner's words` and `awaiting the maintainers`, and `docs/using` for `to word`. This note keeps the places whose subject is wording, a name or a text that a user sees or hears. The places that were left out are named under "What is not counted", so that both searches can be repeated with `git grep -n -i` at that commit.

The note is read-only: it changes no string, name or page. Where a marker and a decided entry disagree, the decided entry stands.

## SETUP.EXE launch diagnostics

- "SETUP.EXE could not build the installer program's path."
- "SETUP.EXE could not build the installer's command line."
- "The installer, %s, could not be started (error %lu)." (`%s` is the console or script installer path.)

## Windows 98 SE and ME storage wording

The disconnected binding offer, UAS plan and placement messages,
the parked restart diagnostics, and the issue 0064 manual recovery
steps in the package README and release notes are drafts. The message
for a legacy disk check trigger that Setup cannot withdraw is a draft.

## The wait in an xHCI start-failure record

Both sentences are approved by the maintainers as drafted. The record adds up the waits
the driver asked for in the step that failed, which can be shorter than
the time that passed and leave out the steps before it.

- `docs/using/usb-tree.md`: "For a failed xHCI initialisation, the record
  can show the register values read by the controller driver, the failing
  step's observations and the time the driver asked to wait in that
  step." (was "the
  time spent waiting")
- `docs/using/tree-command-line.md`: "An xHCI start-failure record can
  include the observed controller registers and step details, the time the
  driver asked to wait in that step, and the controller's USB revisions,
  port ranges and parser outcomes." (was "the elapsed wait")

## The RDCUQUAL guide's paragraph on emulators

`tools/rdcuqual/RDCUQUAL.TXT`, from rdc-usb-core 0.1.7.0, carries this
paragraph in place of the Limits paragraph approved below in this note. It
is approved by the maintainers as drafted: "An emulator can show how RDCUQUAL runs and
cleans up with the controller, devices and firmware that the emulator
models. Checking a board's BIOS hand-off, physical port routing or
interrupt wiring requires readings from that board." It leaves out that
nothing has been read on real hardware, that AMD xHCI controllers are
untested, and that check C7 has never run on a real machine.

## What is counted

- the user pages under `docs/using`, and the readme texts the package carries (`README.TXT`);
- the installer's, the USB Tree's, the driver's and the tools' texts and names that a user sees: window captions, page texts, messages, reports, log sentences, Device Manager and service names, INF and version resource strings;
- names that a user types or reads in a key, a file or a command line, as setting and file names are, where the place says the name is a draft;
- a source comment that declares a user-visible string, or a group of them, a draft.

## What is not counted

- **The records' own draft numbers.** `src/installer` and `src/tree` cite `docs/design/0002`'s change sets as "record 26 section 5.3, draft 8" and so on. Those are proposals of the record, not markers on a string; where the string itself is a draft, it is in the source, in `scripts/arrival-installer/drafts.json`, or in the note named below.
- **The arrival tooling.** `scripts/arrival-installer/` alone holds 491 occurrences in `permitted-differences.json`, a Region list, not wording; `drafts.json` is the source of the sentence list below.
- **The tests.** `tests/` and `docs/testing/` mention drafts as fixtures or as what a reading used.
- **The import lists.** `scripts/imports/*.allow` say "A DRAFT for the maintainers" of the list itself: a build check's data, not a user-visible text.
- **`docs/roadmap.md`, `AGENTS.md` and the other design records**: they carry the rule, the decisions and proposals; the text itself is in the files below or in the note named below.
- **`DISK.TXT`.** No tracked file has that name (checked with `git ls-files`). The package readmes are `README.TXT`; the NT driver disk is `TXTSETUP.OEM` with `rdcuusb.tag`.

## 1. The pages under `docs/using`

Each page's own marker is given with its line; the page is a draft in the sense the marker gives.

| Page | Marker | What is marked |
|---|---|---|
| `controller-coexistence.md` | line 3: `DRAFT: the wording of this page is a draft for the maintainers.` | the whole page's wording |
| `controller-names.md` | line 156 heading "The USB 2.0 controller driver (draft names)"; line 158: "They are drafts for the maintainers to word." | the device names for `rdcuehci.sys`: the first three rows are carried as they stand; the hub and composite names await the device layer (task 24.5) |
| `ehci.md` | line 5: `A draft: the wording is the maintainers'. The names this page gives are drafts for the maintainers to word.` | the page's wording and its names |
| `install-log.md` | line 3: `A draft.` | the whole page |
| `install-unattended.md` | line 3: `A draft.` | the whole page |
| `install-winwdm.md` | line 5: `A draft: the wording is the maintainers' (AGENTS.md).` | the whole page |
| `install.md` | line 3: `A draft: the wording is the maintainers' (AGENTS.md).` | the whole page |
| `integration.md` | line 5: `A draft: the wording is the maintainers' (AGENTS.md).` | the whole page |
| `link-state-channel.md` | line 3: "The wording is a draft for the maintainers." | the page's wording |
| `README.md` | lines 5, 6, 7, 9, 11 to 18 and 21 to 25: `(a draft)` | the list's own marking of 17 pages |
| `release-notes.md` | line 3: "Its wording is a draft until the maintainers approve it"; line 21: "the list below is a draft"; line 70: `A draft, for the maintainers.` | the page's wording, the change list and the known limitations |
| `settings.md` | line 233 and line 249: "The wording of the descriptions is a draft for the maintainers"; lines 306 and 310: "What it writes itself (a draft: the wording is the maintainers', `AGENTS.md`)" | the settings tables' descriptions for `rdcuehci.sys` and `rdcucm.sys`, and the records `RDCUPFW.VXD` and `RDCUPFW.SYS` write |
| `settings-ehci.md` | line 3: `DRAFT: the wording of this page is a draft for the maintainers.` | the page's wording; the names on it are decided, `RdcUsbHubMultiTt` and its default `0` included |
| `settings-from-winusb.md` | line 3: `DRAFT: the wording of this page is a draft for the maintainers.` | the page's wording |
| `settings-nt.md` | line 3: `DRAFT: the wording of this page is a draft for the maintainers.`; lines 54, 72, 73, 74 and 110: a row's last column reads `draft`; line 100: `DRAFT: this section and the names in it are drafts...` | the page's wording; the named settings and the shim's section (section 2 below) |
| `settings-vxd.md` | line 3: `DRAFT: the wording of this page is a draft for the maintainers.` | the page's wording; the name `RdcUsbStickTestKB` (section 2 below) |
| `tree-command-line.md` | line 3: `(a draft)` | the page's wording; the Tree's `README.TXT` says the same |
| `troubleshooting.md` | line 3: `A draft.` | the whole page |
| `uninstall.md` | line 3: `A draft.` | the whole page |

The list and the pages do not mark the same set:

- `settings-from-winusb.md` carries `DRAFT` at line 3; `README.md` line 10 has no `(a draft)`.
- `settings.md` carries three wording markers; `README.md` line 8 has none.
- `controller-names.md` has a draft-names section; `README.md` line 20 has no marker.
- `thunderbolt-usb4.md` and `usb-tree.md` are called drafts at `README.md` lines 15 and 25, but neither page carries a marker of its own.
- `upgrade.md` carries no marker, and `README.md` line 19 is not marked either. This note does not list it as a draft; whether its wording is one is the maintainers' call.

## 2. Setting, file and program names

| Name | Where marked | What waits |
|---|---|---|
| `RdcUsbLendKeyboard` | `docs/using/settings-nt.md` line 54, column "Name": `draft`; `src/nt/README.md` line 84: "a draft name"; `src/nt/rdcuusb.reg` line 49: "a PROPOSED name"; written by `src/nt/TXTSETUP.OEM` line 61 | the setting's name |
| `RdcUsbDriveLetters` | `docs/using/settings-nt.md` line 72; `src/nt/README.md` line 70: "each name a draft"; `src/nt/rdcuusb.reg` line 56 | the setting's name |
| `RdcUsbLettersAfterLast` | `docs/using/settings-nt.md` line 73; `src/nt/README.md` line 70; `src/nt/rdcuusb.reg` line 56 | the setting's name |
| `RdcUsbCompactBootLetters` | `docs/using/settings-nt.md` line 74; `src/nt/README.md` line 70; `src/nt/rdcuusb.reg` line 56 | the setting's name |
| `rdcumon`, `rdcuejct` | `docs/using/settings-nt.md` line 3 | the two helper programs' names |
| `rdcuusb.tag`, `rdcuusb` | `docs/using/settings-nt.md` line 3; `src/nt/TXTSETUP.OEM` line 6; `src/nt/README.md` line 86 | the driver disk's tag and the name inside Setup's entry |
| `RdcUsbStickTestKB` | `docs/using/settings-vxd.md` line 3; `src/vxd/rdcuhcd.inf` line 45 writes it | the setting's name |
| `rdcuwdm.sys`, `RdcUsbWdm`, `Match` | `docs/using/settings-nt.md` line 100; `src/ntwdm/rdcuwdm.reg` lines 3, 4 and 18 | the shim's image and control device and the match key's name; the shim's work is stopped (roadmap question 491) and the files stay while `src/ntwdm` is in the tree (question 492) |
| `Software\RdcUsb\Upgrade`, `Software\RdcUsb\UpgradeResult`, `RDCUUPG.BOT`, `RDCUFIN.EXE`, `RDCUFN64.EXE`, the service `rdcufin`, `RDC USB upgrade finish`, the RunServices value `RDC USB Upgrade` | `src/installer/rdcu_inst_jrnw.h` lines 13 to 30: "The names, drafts" | the upgrade's store, result, marker, finishing program, service and RunServices names |
| `RemovedLeft` (`UPG_RM_LEFT`) | `src/installer/rdcu_inst_eng.c` line 36457: "A draft name." | the name the upgrade's journal keeps the removal counts under |
| `RDCUSCR.EXE`, `RDCUSC64.EXE` | `src/installer/rdcu_inst_una.h` line 26: "drafts, question 162"; `src/installer/README.md` line 15 | the script installer's program names |
| `/unattended` (the window's switch) | `src/installer/rdcu_inst_una.h` line 35: "a draft, question 160" | the switch's name |
| `RDCU NVMENT VSD ` (the IOS layer's name) | `src/vxd/vsd/rdcu_vsd_data.c` line 23: "a draft of the maintainers' wording" | historical wording for the removed image (question 2020) |
| `rdcuhdu.sys` (the HID minidriver's image name) | `src/wdm/class/rdcuhdu.inf` line 23: "The image's name is a proposal awaiting the maintainers"; `src/wdm/class/README.md` line 5: "the name a proposal, its question 690" | the image's name, put to rdc-usb-class-drivers' question 690 |
| the EHCI root hub's, hub's, controller's and composite's names, and its service's | `src/wdm/ehci/rdcu_ehci_pure.h` line 1044; `src/wdm/ehci/rdcu_ehci_pnp.c` line 46; `src/wdm/ehci/rdcu_ehci_tree.c` line 1320; `src/wdm/ehci/rdcuehci.inf` lines 186 to 196; `src/wdm/ehci/rdcuehcw.inf` line 155 and line 169; `src/wdm/ehci/rdcuehci.rc` line 29 | "USB Root Hub (RDC)", "USB 2.0 Root Hub (RDC)", "USB 2.0 Enhanced Host Controller (RDC)", "USB 2.0 Hub (RDC)", "USB Composite Device (RDC)", the service's "RDC USB 2.0 Enhanced Host Controller Driver", and the version resource's `FileDescription` |

The `RdcUsb...` names the settings pages mark `decided` are not drafts: `RdcUsbHubMultiTt` and its default `0` (`settings-ehci.md` line 3), `RdcUsbEhciTakeServed` (question 104), the NT driver's setting names the NT pages mark decided (question 40's six and two) and `RdcUsbOhciOutPackets` (question 41).

## 3. Installation files, INFs and version resources

| File | Marker | Strings, names or wording waiting |
|---|---|---|
| `src/vxd/rdcuhcd.inf` | line 2: `A DRAFT for the maintainers.`; line 49: `DiskName="RDC USB host driver for Windows 95 (draft)"` | the installation file's wording; the disk name carries `(draft)` in the string itself |
| `src/nt/TXTSETUP.OEM` | line 1: `DRAFT, for the maintainers`; line 6: "The two descriptions and the names rdcuusb.tag and rdcuusb are drafts." | the two descriptions at lines 27 and 33 and the two file names |
| `src/nt/rdcuusb.reg` | line 3: `DRAFT, for the maintainers`; lines 49 and 56: "a PROPOSED name for the maintainers", "PROPOSED names for the maintainers" | the installation file's wording, and the four names `RdcUsbLendKeyboard`, `RdcUsbDriveLetters`, `RdcUsbLettersAfterLast` and `RdcUsbCompactBootLetters`; line 14 says every name is decided, which lines 49 and 56 do not bear out |
| `src/ntwdm/rdcuwdm.reg` | lines 3 and 4: `DRAFT, for the maintainers`; line 18: "the key's name a draft" | the file's wording, `rdcuwdm.sys`, its control device `RdcUsbWdm` and the `Match` key |
| `src/wdm/rdcuxhcw.inf` | lines 424 and 425: "rdcuxhci.inf's names, and the class's name for a Windows 95 that has none, drafts for the maintainers (AGENTS.md)" | the names in `[Strings]`; the approved device names, `Mfg` and `DiskName` are question 30's, the service and composite descriptions are on question 30's draft list |
| `src/wdm/cm/rdcucmw.inf` | line 185: "rdcucm.inf's names, drafts for the maintainers." | the names in `[Strings]`, such as "TB3 Controller (Intel Alpine Ridge) (RDC)", "TB2 Controller (Intel Falcon Ridge) (RDC)", "USB4 Router (Intel Maple Ridge) (RDC)" |
| `src/wdm/ehci/rdcuehci.inf` | lines 186 and 187: "The names Windows shows are drafts for the maintainers to word (roadmap question 174)." | `EhciDesc`, `RootHubDesc`, `HubDesc` and `CompositeDesc` |
| `src/wdm/ehci/rdcuehcw.inf` | lines 155 to 157: "rdcuehci.inf's names and design record 0052, section 5.6's, drafts for the maintainers (roadmap question 174), and the class's name for a Windows 95 that has none." | the names in `[Strings]`, `UhciDesc`, `OhciDesc`, `EhciDesc` and `RootHub11Desc` among them |
| `src/wdm/usbd/rdcu_usbd.rc` | lines 2 and 3: "Its strings are drafts for the maintainers (design record 0024, section 9)." | the version resource's strings of this project's `usbd.sys` |
| `src/wdm/ehci/rdcuehci.rc` | lines 4 and 5: "Its strings are drafts for the maintainers (roadmap question 174)." | the version resource's strings |
| `src/wdm/pfw/README.md` | line 9: "the strings are drafts (roadmap question 30)" | `rdcupfw.rc`'s strings |
| `src/wdm/hlpr/README.md` | line 61 and line 64: "the version resource's strings (drafts...)"; "the version resource's strings stay drafts" | `rdcuhlpr.rc`'s strings |
| `src/wdm/cm/README.md` | line 9: "Their user-visible strings are drafts (roadmap question 30)." | the user-visible strings of `rdcucm.inf`, `rdcucmf.inf`, `rdcucm-amd64.inf` and `rdcucmf-amd64.inf` |
| `src/wdm/mark/README.md` | line 16: "a draft of the maintainers' wording (design record 0017, step 10; question 707)" | the `README.TXT` the package carries for the mark service |

`src/vxd/rdcuvxd.c` line 656 logs "RDCUHCD (draft: ...)". That `draft` names a draft build of the driver, not wording awaiting approval, and is not counted.

## 4. The installer and the USB Tree

The bulk is one note: [notes-installer-tree-strings.md](notes-installer-tree-strings.md). It holds three tables, made by `python scripts/arrival-installer/arrival.py strings docs/design/notes-installer-tree-strings.md`:

- 300 strings of `src/installer`, `src/tree` and `src/wdm/mark` that name xHCI98 or one of its programs, with the text as it arrived and a mechanical proposal. These are a starting point, not wordings;
- 6 names the mechanical pattern leaves unnamed;
- 122 sentences that design record 0002's change sets and this project's own files wrote, each a draft, listed by hand in `scripts/arrival-installer/drafts.json`; the rows marked `hard` there were put to the maintainers first.

The same three tables are the per-string list for the installer and the Tree; this note does not repeat them. The placement of the markers that declare the drafts, with no string of their own:

| Place | What it declares |
|---|---|
| `scripts/arrival-installer/drafts.json`, `about` | every sentence in it a draft; `hard` marks those put first |
| `src/installer/rdcu_inst_upg.h` line 22 | the upgrade's texts, pointing to `drafts.json` |
| `src/installer/rdcu_inst_cls.h` lines 128, 162, 186 | the class drivers' plan, log and Summary lines |
| `src/installer/rdcu_inst_core.c` lines 2135, 2326, 2385, 2576, 2609, 2626, 2649, 2669, 2935 to 2939, 2958, 2983, 8876, 8901, 10254, 11187, 11313, 11320, 11371, 11422 | page texts, warnings, the settings tables' names, defaults and texts, the Meaning and choices, the Help window's texts, the storage texts, the other sets' sentence and page texts |
| `src/installer/rdcu_inst_core.h` lines 2883, 2899, 3097, 3232, 3334, 3484, 3570 | the board verdicts' texts, the free set's sentence, the other sets' row and page texts, the page texts, the settings list's head |
| `src/installer/rdcu_inst_jrn.h` lines 51, 73, 91, 103 | the finishing runs' bound, the journal's store, boot marker and result names |
| `src/installer/rdcu_inst_jrnw.h` lines 13 and 27 | the upgrade's names (section 2 above) |
| `src/installer/rdcu_inst_nt.h` line 396; `rdcu_inst_ntw.c` line 1222; `rdcu_inst_nusb.h` line 396; `rdcu_inst_parts.h` lines 55 and 59 | the stop texts, the older systems' note, the NUSB row's texts, the parts' refusals |
| `src/installer/rdcu_inst_stk.h` lines 117, 197, 275, 285, 409, 511, 589, 594 | the controllers' rows, the switches, the EHCI line and the texts |
| `src/installer/rdcu_inst_una.h` lines 26 and 35; `rdcu_inst_vid.h` line 68; `rdcu_inst_w95.h` lines 77, 122, 223, 258; `rdcu_inst_wwdm.h` line 99 | the script installer's names and switch, the VID line, the Windows 95 texts, the rdc-winwdm message |
| `src/installer/rdcu_inst_x98.c` lines 244 and 1082; `rdcu_inst_x98.h` lines 114 and 117 | the xHCI98 guard's texts and log lines |
| `src/installer/rdcufin.c` line 3; `rdcuscr.c` line 4 | the finishing program's and the script installer's names |
| `src/tree/rdcu_tr_rst.h` lines 11, 12 and 267; `rdcu_tr_rst.c` line 4 | every user-visible string of the controller restart, word for word with the task's draft list |
| `src/tree/rdcu_tr_pswt.c` line 10; `rdcu_tr_set.c` line 1361; `rdcu_tr_snap.c` lines 2715, 4878 and 5458; `rdcutree.c` line 12850; `rdcutree.rc` line 130 | the power-switch sentences, a settings sentence, the snapshot's sentences, the restart's strings, the restart dialog's run-time texts |
| `src/installer/README.TXT`, `src/tree/README.TXT` | the package readmes: their sentences naming xHCI98 are in the note; no marker stands in either file |
| `src/wdm/mark/README.TXT` | the mark service's readme, a draft (question 707); the package build copies it beside the two programs |

Two kinds of wording are declared drafts but have no per-string list:

- the installer's window texts that name no xHCI98 program, such as the literals in `src/installer/rdcuwiz.rc` (for example lines 109, 113, 114, 201, 223 and 224) and the code's own captions, questions and summaries. Questions 30 and 751 keep the installer's wording a draft; the note above lists only the strings that name xHCI98. The source is where each is read;
- the Tree's menu, dialog and report texts that name no xHCI98 program, such as the menu captions in `src/tree/rdcutree.rc` lines 54 to 81 and the dialog caption at line 121. `src/tree/README.md` line 49: "The sentences stay drafts"; the note above lists only those that name xHCI98.

Some Tree sentences are approved as drafted and are not waiting: `src/tree/rdcu_tr_log.h` lines 546 and 566 ("approved as drafted, owner").

## 5. The README lists and their status lines

| File | Marker | What is called a draft |
|---|---|---|
| `src/installer/README.md` | line 15; lines 43 and 44; line 47; line 49; line 68 (three times); line 109 | `RDCUSCR.EXE`, `RDCUSC64.EXE`, `RDCUFIN.EXE` and `RDCUFN64.EXE`; the upgrade's stop texts and plan paragraph; the rdc-winwdm message; the Windows 95 plan rows; every stack text (design record 0002, section 11.1); the statement that the strings are drafts |
| `src/nt/README.md` | line 70; line 84; line 86; line 172; line 217; line 225; line 235; line 252 | the helper's three settings, `RdcUsbLendKeyboard`, the driver disk, the version resource's descriptions, "the banners and messages stay drafts", `rdcuusb.reg` and `docs/using/settings-nt.md`, the settings page's strings |
| `src/ntwdm/README.md` | line 3; line 17 | `rdcuwdm.sys`'s name; `rdcuwdm.reg` |
| `src/tree/README.md` | line 49 | "The sentences stay drafts." |
| `src/vxd/README.md` | line 22 | `rdcuhcd.inf` |
| `src/wdm/cm/README.md` | line 9 | the four INFs' user-visible strings |
| `src/wdm/hlpr/README.md` | line 61; line 64 | the version resource's strings |
| `src/wdm/mark/README.md` | line 16 | the mark service's `README.TXT` |
| `src/wdm/pfw/README.md` | line 9 | `rdcupfw.rc`'s strings |

`src/nt/README.md` line 193 marks `scripts/imports/rdcuusb.sys-x86.allow` a draft; that is a build import list and is not counted (see "What is not counted").

## 6. Recorded as drafts by a question or a proposal, with no `draft` marker in the file

These are named as drafts by a question or by a folder's README, or are marked a proposal, but the file carries no `draft` marker of its own. They are listed here so that an approval pass reaches them.

| Place | Recorded by | What is a draft |
|---|---|---|
| `README.md`, "Licence" | question 30 | the wording around the decided licence statements |
| `LICENSE-docs.md`, the sections "What this covers", "Documents that come from xHCI98" and "How to credit", and the sentences around the copyright line | question 30 | those sections and sentences |
| design record 0001, section 6.3, as question 30 lists it | question 30 | `CompositeDesc`, the two service descriptions, the `txtsetup.oem` disk and choice names, the version resource's `FileDescription` and `ProductName`, the wording of the licence beside `LegalCopyright`, and the silent install's messages |
| `src/wdm/rdcuxhci.inf` lines 863 to 987 | question 30 | `CompositeDesc` (`USB Composite Device (RDC)`) and the two service descriptions: the driver's `XhciSvcDesc` (`USB 3 Controller Driver (RDC)`) and the helper's `XhciHlprSvcDesc` (`USB 3 helper for 32-bit Windows 2000 to 10 (RDC)`). Windows reads each through an INF `DisplayName` entry, lines 807 and 818; the same `XhciHlprSvcDesc` string is written again in `src/wdm/cm/rdcucm.inf` line 396 and read at line 348. `src/wdm/hlpr/rdcuhlpr.rc`'s `FileDescription` repeats the helper's sentence as a version resource string, a separate wording item (section 3). The device names, `Mfg` and `DiskName` beside them are approved |
| `src/wdm/txtsetup.oem`, `src/wdm/txtsetup-amd64.oem` | question 30 | the disk and choice names |
| `src/wdm/rdcuxhci.rc` | question 30 | `FileDescription`, `ProductName` and the licence wording beside `LegalCopyright` |
| `src/nt/version.rc`, `src/nt/usbnt.rc` | `src/nt/README.md` line 172 and line 235; question 30 | the description and product strings of the version resource |
| the silent install's messages (`src/installer/rdcusil.vbs`) | question 30 | the messages the silent install shows and writes |
| `src/wdm/class/rdcuhdu.inf` line 23; `src/wdm/class/README.md` line 5 | rdc-usb-class-drivers' question 690 | the HID minidriver's image name |
| `docs/using/thunderbolt-usb4.md` | `docs/using/README.md` line 15 | the page, called a draft in the list |
| `docs/using/usb-tree.md` | `docs/using/README.md` line 25 | the page, called a draft in the list |
| `src/installer/README.TXT`, `src/tree/README.TXT` | `notes-installer-tree-strings.md` | the readme sentences listed there; the files carry no marker |
| the installer's window titles and captions, such as "RDC USB Setup", "RDC USB Settings", "RDC USB Uninstall", "RDC USB 3 drivers", and its device names with the ` (RDC)` suffix | question 30, shown near the release (question 751) | the names and wording |
| the mark service's display name: `src/installer/rdcu_inst_eng.c` line 17557 ("RDC USB Thunderbolt safe-removal mark service") and `src/wdm/mark/rdcumark.c` line 73 ("Thunderbolt safe-removal mark service (RDC)") | question 30 | the name Windows shows for the service |
| the installer's and the Tree's texts that name no xHCI98 program | question 30 and question 751; `src/tree/README.md` line 49 | see section 4 above |

## 7. Already approved, and not waiting

- The names Device Manager shows for the USB 3 controller driver: `USB 3 Controller (RDC)`, each controller's name as `USB 3 Controller (AMD Navi 10) (RDC)` and so on, `USB 3 Root Hub (RDC)`, `USB Hub (RDC)` and `USB 3 Hub (RDC)`; and the INF's `Mfg` "Retro Driver Consortium" and disk name "RDC USB Driver Disk" (question 30).
- `RdcUsbHubMultiTt` and its default `0` (`docs/using/settings-ehci.md` line 3); `RdcUsbEhciTakeServed` (question 104); the NT driver's setting names the NT pages mark decided (question 40's six and two, and question 41's test setting).
- The service and image name `rdcuusb`; `src/nt/rdcuusb.reg`'s lines 49 and 56 keep the four names above proposed.
- The USB Tree's title, its settings key and the texts that follow the same names (question 750).
- The program and file names of design record 0001, section 6.1, and of the installer, the Tree and their files and objects (question 13): `RDCUTR32.EXE`, `RDCUWIZ.EXE` and the rest. The titles and captions the installer shows, such as "RDC USB Setup", and its device names with the ` (RDC)` suffix, stay on question 30's list: question 751 decided that the texts take the project's names, but the new wording itself awaits the maintainers (sections 5 and 6).
- Two sentences about `rdcuejct` on the NT 3.1 to 4.0 driver (`docs/using/settings-nt.md` line 80: "These two sentences are approved").
- The Tree's reason words and stopped-controller lines (`src/tree/rdcu_tr_log.h` lines 546 and 566: "approved as drafted, owner").

## 8. Where an approval is recorded, and what it covers

`docs/roadmap.md`, question 30, is the entry. Write a maintainer's decision there in the form the other decided questions use, without a date. Add new questions and notes directly to the roadmap, as required by `AGENTS.md`.

An approval is of what the marker covers and no more:

- a name's approval is not the sentence's around it, and a sentence's approval is not its neighbours'. `notes-installer-tree-strings.md` line 5 and `src/installer/README.md` line 109 both say the approved names are names, not sentences;
- when the maintainers accept a text as it stands, its marker is removed from the page, the row, the comment or the note, and question 30 is extended; when they reword it, the new text replaces the old and the marker stays until the new text is approved;
- when they withdraw a text (a page, a setting, a program), the marker goes with it;
- the installer's new wording is to be shown to the maintainers near the release (question 751); the rest of this list has no such timing.

The maintainers approved "NUSB's USB storage found and kept" in question 2037. Question 30 records the approval. The wording register lists its shared source in `src/installer/rdcu_inst_nusb.c`, used by Components, Summary and the console plan. The accompanying explanations in Components Help, console usage, the package README and batch comments are drafts.

A question decided under the maintainers' standing instruction is a decision of the work, not their own approval of the wording. A name decided that way still carries its draft marker in the source, and stays in this note's waiting list: the script installer's `RDCUSCR.EXE` and `RDCUSC64.EXE` (question 162), the window's `/unattended` switch (question 160) and the upgrade's finishing program and its RunServices names (question 880) are examples. Their decisions are recorded in those questions; the markers come out when the maintainers approve or reword the names and question 30 records it.

## 9. How to check this note

- the line numbers and markers against the files at the merge base and against the branch that wrote the note;
- that no place marked a draft, a proposal or the maintainers' to word is missing, and that the places left out under "What is not counted" are not user-visible;
- that the "Already approved" list holds only decisions that are recorded, and that none of them is put back in the waiting list.

## NVMENT speed layer (question 2020)

Draft wording for the READMEs and the install, older systems, release notes and Thunderbolt and USB4 pages: "On Windows 98 SE and ME, NVMENT ships its speed layer as NVMENTVS.VXD and installs it through its own nvment9x.inf."

The uninstall page says "NVMENT manages its own speed layer." The Thunderbolt and USB4 page also says "Use the NVMENT package from rdc-nvmewin (branch rdc/changes) that includes the layer."

## Tree declined snapshot probe

Item 1 of the declined probe in
`src/tree/rdcu_tr_snap.c` (`probe_route`) is draft wording for the maintainers.

> 1. an rdcuxhci whose channel was set to level 0 (off). Run RDCUTR32 /setlevel rdcuxhci=1 to restore it, then RESTART, reproduce, and dump.

## USB Tree stop and descriptor waits (design record 0140)

Draft wording in `src/tree/rdcutree.c`:

- "Stopping the USB device..." (window status during a stop)
- "The stop could not be started." (the worker or its completion timer could not start)
- "Some descriptors were not read because the controller was busy. Press F5 to read them again." (port details)

## Installer function-driver pages (question 2050)

The strings below and the associated installer help, install, uninstall
and packaged README.TXT changes are drafts for maintainer review. Read
the three pages on 98 SE and XP, and the storage note on 98 SE with NUSB.

- wizard and console page title: "Basic drivers"
- wizard and console page title: "Class drivers"
- wizard and console page title: "Manufacturer drivers"
- wizard and console heading: "Setup copies all drivers for this Windows to the install folder. Only the ticked drivers are staged so Windows can install them automatically."
- wizard Manufacturer drivers checkbox: "Other manufacturer drivers"
- wizard Manufacturer drivers description: "Stage the remaining manufacturer drivers for this version of Windows."
- wizard storage note: "NUSB's storage driver appears to be installed. Tick to also install RDC's."
- installer log: "NUSB-bound drives may keep their current driver. In Device Manager, choose Update Driver and browse to <install>\USBDRV\bot\98-me."
- installer log: "Copied <count> function-driver files for Have Disk to <install>\USBDRV."
- console storage switch help: "starts unticked when NUSB storage is detected"
- wizard help topic: "Basic, Class and Manufacturer drivers"
- Basic page description: "Basic drivers such as USB Mass Storage and UAS start selected where Windows needs them."
- Class page description: "Class drivers such as audio, MIDI and video start selected on a first install."
- Manufacturer page description: "Setup names the devices it detects. One box covers the remaining manufacturer drivers. These choices start clear on a first install."
- Select all description: "Select all eligible Class and Manufacturer drivers and UAS where offered. Clear the box to restore your previous choices."
- Have Disk copy failure: "Some earlier Have Disk files could not be removed. Run INSTALL.BAT again."
- Have Disk copy failure: "The Have Disk copy in <install> is incomplete. Run INSTALL.BAT again."
- Have Disk destination warning: "<folder> could not be used for Have Disk."

## Single-run uninstall on Windows 2000 and XP (task 11.48)

The uninstall restart and recovery messages, ARP Comments and result
texts in the installer, and the corresponding uninstall, release notes
and packaged README.TXT wording, are drafts. Design record 0002,
section 9.13 gives the restart message.

- The restart message is "RESTART Windows to finish the removal; it finishes by itself at the start".
- The pending ARP comment is "Restart Windows to finish the removal automatically."
- The manual ARP comment is "Restart Windows if needed, then run INSTALL.BAT /uninstall."
- Setup with a pending resume says "Restart Windows and let the removal finish before running Setup again."
- Setup with work left for the user says "Run INSTALL.BAT /uninstall to finish the previous removal before running Setup again."
- The completed result is "No part of this package was found. Removal complete."
- The result after three attempts is "Removal incomplete after three attempts. See the log for what remains. Run INSTALL.BAT /uninstall."

## Hosted NT installer window (design record 0232, section 9)

- "USB audio and MIDI"
- "Wait for Setup to finish. Cancel and Close are disabled."
- "Setup declined a question that Summary could not answer."
- "%s: unticked: left out" (the hosted Thunderbolt or networking driver)
- "HKLM\\%s\\RdcUsbCmNet: %s" (the settings key and "the saved value is kept" or "the saved value is deleted")
- "Setup could not verify %s again. Nothing has been changed." (the uninstall file path)

## Setup wizard read startup (design record 0237)

- "Setup could not start its reading of this computer. Close this window and run Setup again."

## RDC USB Settings, the rdcuehci tab (design record 0255)

- "USB 2.0 and 1.1" (the tab) and "USB 2.0 and 1.1 (rdcuehci)" (its name in `/set /show` and the report)
- `RdcUsbForceBulkOnly` on that tab: "applies at the controller's next start. UAS-only disks stay on UAS. With RdcUsbBulkOnlyOwnId 0, an installed disk keeps its driver until it is uninstalled in Device Manager and plugged in again." (Setup's note but its first sentence)
- `RdcUsbBulkOnlyOwnId` on that tab: "applies at the controller's next start."; "no: one entry everywhere", "yes"
- `RdcUsbVendorConfig`: "choose a device's vendor-specific configuration where its first is a CDC network one (ECM or NCM) and it has another"; "applies when a device is plugged in after the controller's next start."; "keep the first configuration", "choose the vendor-specific one"
- `RdcUsbUsb3Hubs`: "use a USB 3 hub's SuperSpeed part (behind a USB 2.0 controller a USB 3 hub works as a USB 2 hub either way)"; "its USB 2 part only", "its SuperSpeed part too"
- `RdcUsbHubMultiTt`: "run a USB 2.0 hub that has a transaction translator for each port with a translator for each port"; "one translator for all its ports", "a translator for each port"
- `RdcUsbDisableControllers`: "controller types this driver leaves alone, added together: 1 UHCI, 2 OHCI, 4 EHCI, 8 xHCI"; "a controller type left alone has no driver here: its devices stop working at the controller's next start."
- `RdcUsbOhciOutPackets`: "a test setting: on an OHCI controller, the most packets an OUT transfer is queued in at once (0: no limit)"; "leave it as the INF writes it unless a test asks for another value."
- `RdcUsbInterruptMode` (approved, record 0271): "how to receive controller signals"; "automatic", "the interrupt line", "polling". The matching draft text is in design record 0023, section 13; the "Interrupts and polling" section of `docs/using/ehci.md`; the setting's rows and explanatory paragraphs in `docs/using/settings-ehci.md` and `docs/using/settings.md`; and the "Interrupts and polling" limit of `src/wdm/ehci/README.md`.
- The `RdcUsbDisableControllers` caution (the window asks it before Apply, with "Apply this change?"; `/set` prints it and refuses without `/yes`, adding "To set it anyway, add /yes. Nothing was changed."): "RdcUsbDisableControllers <value>: rdcuehci leaves the <UHCI, OHCI and EHCI> controllers this change is for alone from their next start. The devices on them stop working, a USB keyboard or mouse included, and Windows does not start if it starts from a disk on one of them. To keep them working, set RdcUsbDisableControllers back to 0 before Windows or the controllers start again."
- `src/tree/README.TXT`, the Settings section: the "USB 2.0 and 1.1" tab's line, the paragraph on where its values are written and when they take effect, and the `RdcUsbDisableControllers` caution
- `/set`'s result lines and restart summary name the tab's shared rows by their key, as "ehci:RdcUsbForceBulkOnly set to 1 (Bulk-Only) for <controller>."
- `docs/using/usb-tree.md`, the tab list's item 3, and the paragraph on the tab in `docs/using/settings.md` and `docs/using/settings-ehci.md`

## USB4 networking on Windows 95, 98 first edition and NT 3.1 to 4.0 (record 0267)

Approved by the maintainers (maintainers: the final wording list of this record's installer strings and documents, as drafted). A later change to any of these strings or passages goes back to the maintainers. The document passages below carry the approved wording.

| Place | Approved wording |
|---|---|
| `docs/using/install-winwdm.md`, `docs/using/thunderbolt-usb4.md`, `docs/using/install.md`, `docs/using/troubleshooting.md` | Adapter installation and removal, plus "remove v1.3 first with its own uninstaller". |
| NT networking steps in `docs/using/install-winwdm.md` | /tbnet without /thunderbolt leaves an installed connection manager as it is. |
| `docs/using/settings.md` | `RdcUsbNetWaitSeconds` and `RdcUsbCmNet` native-client mode. |
| `README.md` (the USB4 networking line) and `docs/using/release-notes.md` (the "USB4 networking" bullet), with `docs/using/release-notes-0.1.8.0.md` | Native networking on Windows 95, 98 first edition and NT 3.1 to 4.0 through each system's own NDIS, as drafted and approved by the maintainers. |
| `src/installer/README.TXT` (the networking paragraph and the shortened `/tbnet` and `/notbnet` help lines), `docs/using/readme-0.1.8.0.txt`, `docs/using/older-systems.md`, `docs/using/integrate.txt`, `docs/using/integration.md`, `README.md` (the first-edition limitation) | The approved native networking sentences reused, as committed; approved by the maintainers. |
| `docs/using/thunderbolt-usb4.md` (the sentence naming the network driver per system) | Approved by the maintainers as drafted. |
| `docs/using/settings.md` (NT 3.1) | The maintainers approved the 10-second startup default, 10 seconds for zero, a 60-second startup cap, and unlimited background discovery after startup. |
| `src/wdm/net/ndisn/oemsetup31.inf`, `oemsetup.inf`, `rdcun95.inf` | The INF addendum, with the shared NT setup title "USB4 and Thunderbolt Network Setup" and "RDC network driver folder" wording. |
| `src/installer/rdcu_inst_core.c`, `rdcu_inst_eng.c`, `rdcu_inst_ntw.c`, `rdcu_inst_w95.c`, `rdcu_inst_w95w.c`, `rdcuwiz.c` | Switch usage and refusals for absent or incomplete network files or a missing connection manager, the network question, staging and setting messages, recovery by running Setup again, and the NT uninstall warning to remove the adapter in Network. |

## NT host system start for Thunderbolt networking (record 0267)

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_ntw.c` | /tbnet requires an enabled rdc-winwdm host with a readable Start value. | approved |
| `src/installer/rdcu_inst_ntw.c` | Setup could not set the rdc-winwdm host to start with Windows. Run Setup again. | approved |
| `src/installer/rdcu_inst_ntw.c` | Setup could not restore the rdc-winwdm host's Start value. Run Setup again. | approved |
| `src/installer/rdcu_inst_ntw.c` | Setup set the rdc-winwdm host back to demand start. | approved |
| `src/installer/rdcu_inst_ntw.c` | Setup set the rdc-winwdm host back to automatic start. | approved |

## USB4 networking support and limits (record 0267)

| Place | Wording | Status |
|---|---|---|
| `README.md`, `docs/using/release-notes.md` and `docs/using/release-notes-0.1.8.0.md` (Known limits), `docs/using/readme-0.1.8.0.txt`, `docs/using/older-systems.md`, `docs/using/thunderbolt-usb4.md`, `src/installer/README.TXT` | Setting the adapter's address through the TCP/IP dialog is not yet verified on Windows NT 3.5 and 3.51. | withdrawn: the shipped driver set the address through the TCP/IP dialog and passed the address, ping and transfer checks on NT 3.5 and 3.51 |
| `README.md`, `docs/using/release-notes.md` and `docs/using/release-notes-0.1.8.0.md` (Known limits), `docs/using/readme-0.1.8.0.txt`, `docs/using/older-systems.md`, `docs/using/thunderbolt-usb4.md`, `src/installer/README.TXT` | USB4 and Thunderbolt networking does not work on Windows 95 yet. | approved |
| `README.md`, `docs/using/release-notes.md` and `docs/using/release-notes-0.1.8.0.md` (Known limits), `docs/using/readme-0.1.8.0.txt`, `docs/using/older-systems.md`, `docs/using/thunderbolt-usb4.md`, `src/installer/README.TXT` | On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again. | approved |
| `README.md`, `docs/using/release-notes.md` and `docs/using/release-notes-0.1.8.0.md` (Known limits), `docs/using/readme-0.1.8.0.txt`, `docs/using/older-systems.md`, `docs/using/thunderbolt-usb4.md`, `src/installer/README.TXT` | On Windows NT 3.5, the system can stop with a blue screen (STOP 0x0000001E) or stop responding shortly after USB4 networking starts. | withdrawn: the shipped driver passes on NT 3.5; the stop came from the test build's own recording only |
| `docs/using/install.md`, `src/installer/README.TXT` (Windows 98 first edition) | Setup offers the shared Windows 98/Me USB4 network adapter on Windows 98 first edition. | approved |

## Installer and networking guide follow-up (record 0267)

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_ntw.c` | The hosted Thunderbolt network driver key must be removed before staging. | approved |
| `src/installer/rdcu_inst_w95w.c` | The hosted Thunderbolt network driver key could not be removed. | approved |
| `src/installer/README.TXT` (native route) | On the Windows 95 route, /tbnet without /thunderbolt requires an installed connection manager. | approved |
| `src/installer/README.TXT` (switch reference) | On the Windows 98 to 10 route, /tbnet requires /thunderbolt or /cmonly. | approved |
| `docs/using/thunderbolt-usb4.md` | Networking starts out off. When you turn it on, Setup writes `RdcUsbCmNet` `2` on Windows 95 for native-client mode and `1` on other systems to carry the network adapter's traffic. | approved |
| `docs/using/thunderbolt-usb4.md` | On systems that use the NDIS 5 or NDIS 6 miniport (Windows 98 first edition through Windows 10), `RdcUsbNetMtu` in the adapter's driver key sets the largest IP packet (`1500` to `65522` bytes, `1500` by default). Raise it on both computers together. | approved |

## USB4 networking systems without Windows 98 first edition (record 0267, section 12)

The maintainers' decision: networking is not supported on Windows 98 first edition, with no notice. The passages below drop the first edition from the networking systems; the rest of each is the approved wording, unchanged. The first edition's limit sentence ("USB4 and Thunderbolt networking does not work on Windows 98 first edition yet.") is removed from `docs/using/release-notes.md` here; beside the Windows 95 lines of `README.md`, `docs/using/older-systems.md` and `docs/using/thunderbolt-usb4.md` it is removed with those lines' own change. The first edition's networking steps (`docs/using/thunderbolt-usb4.md`, "USB4 networking on Windows 98 first edition") are removed. Two approved rows above are superseded by this section and stand as history: "Setup offers the shared Windows 98/Me USB4 network adapter on Windows 98 first edition." (`docs/using/install.md`, `src/installer/README.TXT`), removed from both; and the `RdcUsbNetMtu` sentence of `docs/using/thunderbolt-usb4.md`, whose range now starts at Windows 98 SE (row below). The 0.1.8.0 release notes and readme keep their text.

| Place | Wording | Status |
|---|---|---|
| `README.md` (the Thunderbolt and USB4 line) | USB4 networking (NDIS 5 and 6, plus native NDIS on Windows 95 and Windows NT 3.1 to 4.0) | maintainers' decision as directed (first edition removed from the list) |
| `docs/using/older-systems.md`, `docs/using/thunderbolt-usb4.md`, `src/installer/README.TXT` | USB4 and Thunderbolt networking is offered on Windows 95 and Windows NT 3.1 to 4.0 through each system's own NDIS. | maintainers' decision as directed (first edition removed from the list) |
| `docs/using/release-notes.md` (the "USB4 networking" bullet) | USB4 and Thunderbolt networking is offered on Windows 95, Windows NT 3.1 to 4.0, Windows 98 SE and Windows Me through each system's own NDIS. | maintainers' decision as directed (first edition and its link removed) |
| `docs/using/release-notes.md` (supported systems) | The closing clause "NDIS 5 on Windows 98 first edition is planned for a later release" is removed. | maintainers' decision as directed |
| `docs/using/thunderbolt-usb4.md` | On systems that use the NDIS 5 or NDIS 6 miniport (Windows 98 SE through Windows 10), `RdcUsbNetMtu` in the adapter's driver key sets the largest IP packet (`1500` to `65522` bytes, `1500` by default). Raise it on both computers together. | maintainers' decision as directed (98 SE in place of the first edition) |
| `docs/using/thunderbolt-usb4.md` (the sentence naming the network driver per system) | Windows 95 uses rdcun95.sys. Windows NT 3.1 uses rdcun31.sys, and Windows NT 3.5 to 4.0 uses rdcunet.sys. Windows 98 SE to 7 uses rdcunet.sys, and Windows 8, 8.1 and 10 use rdcunet6.sys. | maintainers' decision as directed (first edition sentence removed) |
| `docs/using/install.md` (Windows 98 first edition limits) | The networking bullet is removed. | maintainers' decision as directed |

## Windows 95 VxD prerequisite and networking switch (record 0267)

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_w95w.c` | /nordcupfw cannot be used while Windows 95 Thunderbolt networking is enabled. Use /notbnet to turn networking off. | approved |
| `src/installer/rdcu_inst_w95w.c` | Windows 95 Thunderbolt networking requires RDCUPFW.VXD from this package. | approved |
| `src/installer/rdcu_inst_eng.c` | Setup could not stage or verify RDCUPFW.VXD for Windows 95 Thunderbolt networking. | approved |
| `src/installer/rdcu_inst_core.c` | /set RdcUsbCmNet: use /tbnet or /notbnet | approved |

## Installer networking dependency and removal (record 0267)

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_ntw.c` | Setup could not check the Network applet's adapter list. | approved |
| `src/installer/rdcu_inst_ntw.c`, `src/installer/rdcu_inst_w95w.c` | /tbnet requires the connection manager from this package. | approved |
| `src/installer/rdcu_inst_w95w.c` | The Thunderbolt network adapter could not be removed. Run Setup again. | approved |
| `src/installer/README.TXT` | On Windows 95 and NT 3.1 to 4.0, /tbnet without /thunderbolt requires an installed connection manager. Setup updates it from the package. Windows 95 binds the adapter through a Net-class INF. | approved |
| `docs/using/install-winwdm.md` | /tbnet without /thunderbolt requires an installed connection manager. Setup updates it from the package. | approved |
| `docs/using/settings.md` (Windows 95 `RdcUsbNetWaitSeconds`) | Seconds before the Windows 95 miniport slows its search for the connection manager's network device. After that interval, the miniport logs the delay once and checks for the network service once per second. Zero keeps the regular polling rate until the adapter is halted. | approved |

The `RdcUsbXhciUasMapPump` row in `docs/using/settings.md` and the Tree's
own-client map pump counter line are approved by the maintainers as drafted
(design record 0268).

## README section "Important registry settings"

The section of `README.md` named "Important registry settings" is approved by the maintainers as drafted: its wording, the choice of the twenty values it lists, and the sentence on what an update keeps. The README carries no inline marker (`scripts/check-draft-markers.ps1` refuses one), so the section is registered here. The values, keys, ranges and defaults in it are taken from `docs/using/settings.md`, `settings-ehci.md`, `thunderbolt-usb4.md`, `storage.md` and `serial-ports.md`.

## Windows 95 adapter install pages (record 0276)

DRAFT, not approved. Proposed for the Windows 95 steps of `docs/using/install-winwdm.md`:

- "On the first release of Windows 95, Windows shows New Hardware Found for the USB 3 root hub and for the USB4 and Thunderbolt network adapter without finding their drivers: choose Driver from disk provided by hardware manufacturer, click OK, and type the package's `95` folder for the root hub and its `95\cm\tbnet` folder for the adapter."
- "If Windows asks for a file of the Windows 95 CD, type the folder that holds the Windows 95 setup files."

## Finisher wait and INF refresh (record 0269)

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_eng.c` (finisher wait, timeout and Setup refusal) | answer any Found New Hardware windows and wait for the removal to finish | approved |
| `src/installer/rdcu_inst_eng.c` (INF refresh failure) | %s: the installed INF could not be updated. | approved |
| `src/installer/rdcu_inst_eng.c` (finisher timeout) | Windows is still installing something after ten minutes. | approved |
| `src/installer/rdcu_inst_eng.c` (finisher wait check) | The finishing service could not check whether Windows is installing something. | approved |
| `src/installer/rdcu_inst_eng.c` (finisher retry advice) | At the next start, answer any Found New Hardware windows and wait for the removal to finish. | approved |
| `src/installer/rdcu_inst_eng.c` (finisher wait advice) | Please answer any Found New Hardware windows and wait for the removal to finish. | approved |
| `src/installer/rdcu_inst_eng.c` (finisher wait) | Windows is installing something; waiting up to ten minutes for it to finish ... | approved |
| `src/installer/rdcu_inst_eng.c` (Setup and hand-started finisher wait) | Windows is installing something; waiting up to a minute for it to finish ... | approved |
| `src/installer/rdcu_inst_eng.c` (Setup refusal) | Restart Windows, then answer any Found New Hardware windows and wait for the removal to finish before running Setup again. | approved |

## Components page: USB 3 box with another driver

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_stk.c` (stk_label, Windows 7 backport) | `<head>: [Provider ]Service[ (INF)] runs <it or them>` | approved |
| `src/installer/rdcu_inst_stk.c` (stk_label, vendor driver) | `<head>: [Provider ]Service[ (INF)] runs <it or them>` | approved |
| `src/installer/rdcu_inst_core.c` (INST_PT_DRIVERS_KEEP on Components) | The RDC USB 3 driver is stored; these controllers keep their current driver. To switch one, use Device Manager (Update Driver). | approved |
| `src/installer/rdcu_inst_stk.c` (inst_stk_found_none_text, used by found_fill in rdcuwiz.c and steps_9x in rdcu_inst_eng.c) | USB 3 controllers found; another driver runs them. | approved |
| `src/installer/rdcu_inst_stk.c` (inst_stk_found_none_plan, used by summary_fill in rdcuwiz.c) | - USB 3 controllers found; another driver runs them: drivers stored for later. | approved |
| `src/installer/rdcu_inst_eng.c` (stk_print_plan, using INST_PT_DRIVERS_KEEP) | The RDC USB 3 driver is stored; these controllers keep their current driver. To switch one, use Device Manager (Update Driver). | approved |
| `src/installer/README.TXT` (Components) | When another driver runs every USB 3 controller, the box names the shared driver by provider, service and INF where the details fit. This includes a manufacturer's driver on Windows 8, 8.1 and 10 and the recognised Microsoft backport on Windows 7. For USB 3, the label "Windows' own driver" applies to the built-in driver on Windows 8, 8.1 and 10. When ticking the USB 3 box stores the RDC driver for later, the line under it says that the controllers keep their current driver. To switch one, use Device Manager (Update Driver). The console plan gives the same information. | approved |
| `docs/using/install.md` (Welcome) | When the table would otherwise be empty and another driver runs every USB 3 controller, it says "USB 3 controllers found; another driver runs them." | approved |
| `docs/using/install.md` (Components, RDC USB 3 driver) | Where a manufacturer's driver or the recognised Microsoft backport on Windows 7 runs every USB 3 controller, the label shows the shared provider, service and INF where the details fit, for example "Microsoft USBXHCI (oem4.inf)". Manufacturer details can also appear on Windows 8, 8.1 and 10. For USB 3, "Windows' own driver" refers to the built-in driver on those three systems. 1. Read the label and the line under the box. The line follows the tick. 2. Leave the USB 3 box unticked to skip storing or changing its driver. The line under the box says Setup adds the RDC USB tools. With the Thunderbolt / USB4 box ticked, the line says Setup adds the connection manager. 3. Tick the box to store the RDC USB 3 driver for later when the line says the controllers keep their current driver. Leave takeover unticked if it is offered. Windows may ask you to allow the driver. 4. To switch a controller to the RDC USB 3 driver, open Device Manager, right-click the controller, choose Update Driver > Browse my computer > Let me pick, and choose the RDC USB 3 driver. | approved |
| `docs/using/install.md` (Components, takeover) | Shown on Windows 2000 to 10 when Setup finds a USB 3 driver eligible for takeover. The line under the box names that driver. Candidates include Microsoft's USB 3 driver on Vista and USBXHCI on Windows 7. On Windows 7, Setup leaves only the recognised Microsoft Windows 8 backport (6.2.9200) outside the takeover among USBXHCI drivers. | approved |
| `docs/using/install.md` (USB 3 controller selection) | When another driver supplies USB 3, Setup leaves the controller on that driver by default. The takeover box starts unticked where offered. | approved |
| `docs/using/install.md` (Components, RDC USB 3 driver default) | The box also starts unticked where every controller has another driver, including the built-in driver on Windows 8, 8.1 and 10. | approved |
| `docs/using/controller-coexistence.md` (What the boxes do) | Windows' own driver runs them: unticked, "Windows' own driver runs it". For xHCI, this label applies to the built-in driver on Windows 8, 8.1 and 10. NUSB's or another driver runs them: unticked, the driver named. For xHCI, a manufacturer's driver or the recognised Microsoft backport on Windows 7 is named by its shared provider, service and INF where the details fit. When a tick stores the RDC USB 3 driver for later, the line under the box says the controllers keep their current driver. | approved |
| `src/installer/rdcu_inst_stk.c` (inst_stk_console_label) | The label wraps onto following lines as needed within 78 columns. | approved |
| `src/installer/rdcuwiz.c` (Components self-test) | the USB 3 driver label fits on one line beside the checkbox | approved |

## EHCI interrupt mode

| Place | Wording | Status |
|---|---|---|
| `docs/using/ehci.md`, `docs/using/settings-ehci.md` | 0: if Windows grants a line that cannot be connected, the controller is polled; 1: the start fails instead. If the core fails to start with a connected line, mode 0 can retry in polling mode. Mode 1 fails the start. | approved |

## xHCI start refusals and interrupt mode (record 0271)

| Place | Wording | Status |
|---|---|---|
| `docs/using/settings.md` (`RdcUsbInterruptMode`) | `0`: if Windows grants a line that cannot be connected, the controller is polled; `1`: the start fails instead. | approved |
| `src/tree/rdcu_tr_lgx.c` (`tr_sfr_text`, BAR above 4 GB) | This Windows cannot reach the address of this controller's registers. Turn off Above 4G Decoding in firmware setup. | approved |
| `src/tree/rdcu_tr_lgx.c` (`tr_sfr_text`, upstream bridge refusal) | PCI bridge %02lX:%02lX.%lX blocks memory or DMA (Command %04lXh). | approved |

## Settings reference in the download

The following wording is approved by the maintainers as drafted, with no wording changes. The issue 0103 item of the readme and release notes named in the readme row was approved later, in the wording of the section "Readme and release notes of 0.1.9.0, later approvals".

| Place | Approved wording |
|---|---|
| `src/installer/README.TXT` (Settings dialogs paragraph) | "SETTINGS.TXT, at the root of the download, says what each does."; "(SETTINGS.TXT says when)"; "The drivers' own install writes each value SETTINGS.TXT lists at its default". |
| `src/tree/README.TXT` (Advanced settings, Thunderbolt tab) | "SETTINGS.TXT, at the root of the download, says what each setting does."; "SETTINGS.TXT, at the root of the download, says what each does." |
| `src/tree/rdcutree.c` (the /set refusal) | "%s is not a setting the RDC USB Tree changes; see SETTINGS.TXT in the download. Nothing was changed." |
| `scripts/md2txt.py` (title and introduction of SETTINGS.TXT) | Title "RDC USB settings reference"; introduction "Every registry setting the RDC USB drivers read, where it is, its range and default, and what it does." |
| `docs/using/settings.md`, `docs/using/settings-ehci.md` (link texts and rewordings for the text form) | "the USB 3 settings section"; "the USB 2.0 section"; "USB Tree"; the documentation licence named as LICENSE-docs.md; "The maintainers approved the wording of the descriptions."; the `RdcUsbCmLinkState` sentence on where down notifications are published; the UAS values paragraphs (INF defaults, the forms the driver accepts, plug the drive in again after a change); "this project does not ship Stor98"; "`DefaultRcvWindow` is Windows' own setting for networking on 98 SE and ME." |
| `docs/using/readme-0.1.9.0.txt` | SETTINGS.TXT in "THIS DOWNLOAD" ("lists every registry setting the drivers read, where it is, its range and default, and what it does") and in the contents list ("the plain-text list of the registry settings the drivers read"); the two known-issue pointers reworded to name rdc-usb-function-drivers without a path; section 1 "Changes since 0.1.8.0" is approved by the maintainers as drafted, with `docs/using/release-notes.md` "Changes in 0.1.9.0" stating the same: the F6, Windows 95 networking, AMD port group, interrupt line, Bus Master Enable, registers above 4 GB, `rdcuehci.sys` problem code, USB 1.1 interrupt line, USB Tree record, Setup (issues 0100, 0101, 0102 and the Components page), SETTINGS.TXT and rdc-usb-core 0.1.7.0 items. The one item on issue 0103 was approved later, in the wording of the section "Readme and release notes of 0.1.9.0, later approvals". |
| `docs/using/settings.md` (the `RdcUsbStartFailure` record) | "The first 96 bytes contain sixteen little-endian 32-bit fields, starting with `RSFR`, and a 32-byte, NUL-padded ASCII step name. Version 2 keeps that layout and adds space for xHCI register and port-mapping diagnostics." |
| `src/installer/INSTALL.BAT` (its second comment line) | "rem INSTALL.BAT - install, update or uninstall this package's drivers." and "rem To install or update, double-click SETUP.EXE" (the design-record reference removed). |
| `rdcuqual/hardware-testing.md` of rdc-usb-core, shipped as `tools/rdcuqual/RDCUQUAL.TXT` (lines 3 to 15 and "Where this guide came from") | The pointers to the program's README, its issues record and the provenance record are removed. New "Limits" paragraph: "RDCUQUAL has been read on emulators only; nothing has been read on real hardware yet. AMD xHCI controllers are untested, and the classifier for the Intel 7- and 8-series port routing (check C7) has never run on a real machine. An emulator proves the program's code paths and its cleanup, not real firmware: it cannot show the BIOS hand-off, the physical routing of ports or the board's interrupt controller wiring. Other limits are stated where they apply in the sections below." Provenance: "Carried, rewritten, from the XHCIQUAL field guide in the xHCI98 3.6.0.0 snapshot." Carried by the core branch `wt/qualtxt`; approved here only, and the pin moves with 13.14-P. |

## The F6 file in the release download (question 2259)

Approved by the maintainers as drafted (question 2259's wording, every item below). The choice and disk names inside `txtsetup.oem` are unchanged (question 30).

- `docs/using/integration.md`, section "The F6 floppy": its opening paragraph, numbered steps 1 to 8, the paragraph on making the floppy without the image, the sentence on the 64-bit floppy's one choice, and the subsection "Known issues" (three items); the paragraph after "Which folder"'s table on `txtsetup.oem`, the sentence on the `noboot` download at the top, and the `txtsetup.oem` (F6) entries in the folder table. The subsection "Setup media in builds that carry BOOT" moves earlier text without new wording.
- `docs/using/integrate.txt`, section "TEXT-MODE SETUP (F6)": the whole section.
- `docs/using/readme-0.1.9.0.txt`: the two image entries under "THIS DOWNLOAD", the F6 entry under "Changes since 0.1.8.0" and the `txtsetup.oem` additions to the `nt-x86\` and `nt-x64\` lines of section 6.
- `src/wdm/txtsetup.oem` and `src/wdm/txtsetup-amd64.oem`: the comment paragraphs that say where the release carries the file and how the release image is made (shipped in the package's `nt-x86` and `nt-x64` folders and on the images).
- Each carried the inline draft marker that `scripts/check-draft-markers.ps1` refuses at the cut until the approval; the markers are removed.
- `README.md`, "Installing from Windows 2000, XP or Server 2003 Setup": the first sentence; "Downloads": the sentence on the two F6 images (their names are the maintainers').
- `docs/using/README.md`, `docs/using/install.md` and `docs/using/ehci.md`: the changed sentence on the F6 floppy in each.

## F6 Setup preparation and release downloads

Approved by the maintainers as drafted.

- `docs/using/integration.md` and `docs/using/integrate.txt` (before the F6 steps): "For the initial F6 and floppy-selection prompts on either architecture, use a keyboard that works before the RDC driver loads, such as a USB keyboard with firmware support, a PS/2 keyboard, or equivalent virtual machine input."
- `docs/using/integration.md` and `docs/using/integrate.txt` (before the F6 steps): "Before starting Setup on XP x64 or Server 2003 x64, have a PS/2 keyboard or equivalent virtual machine input available for graphical Setup, including product-key entry and unsigned-driver questions."
- `README.md` (Downloads): "The release ZIP is `rdc-usb-windows-<version>.zip` and has a `.sha256` file. From 0.1.9.0, the release page also offers `rdc-usb-f6-2kxp-x86-<version>.img` and `rdc-usb-f6-2kxp-x64-<version>.img` for text-mode Setup of Windows 2000, XP and Server 2003. Each image has its own `.sha256` file."
- `docs/using/integration.md` and `docs/using/integrate.txt` (F6 step 7): "Select a disk on the computer's own disk controller. Setup may list the USB stick as an install target, but Windows installed there may fail to boot. When text-mode Setup finishes copying files, eject the floppy, leave the Windows CD available for graphical Setup, and boot from the target disk."
- `docs/using/integration.md` (making the 32-bit floppy locally): "The command uses the ordinary `nt-x86` folder from a `noboot`, `98-up` or `full` build."

## Architecture overview and figure

Approved by the maintainers as drafted: the overview in `docs/architecture.md` and its figure, with the Windows 95 `rdcun95.sys` row (rdc-winwdm 1.5 as its minimum) and no Windows 98 first edition networking limit note. The paragraph on the core pins now says that both name rdc-usb-core 0.1.7.0.

## Known issue, Windows Me start with USB4 networking

Approved by the maintainers as drafted; in `docs/using/readme-0.1.9.0.txt` ("Known issues, new or carried from 0.1.8.0") and `docs/using/release-notes.md` ("Changes in 0.1.9.0", "Known limits"); [issue 0112](../issues/0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md).

> Windows Me, blue screen at a start with USB4 networking installed. Some starts of Windows Me can stop before the desktop at a blue screen that says "An error has occurred" and "Error: 0E". Switch the computer off and on again. Windows Me then usually starts in Safe mode. Restart from there. If the blue screen comes again, repeat these steps.

## Windows 95 USB4 networking (design record 0275)

Approved by the maintainers as drafted, with record 0275's wording; the `DRAFT.` marker is removed from each place:

| Place | Approved wording |
|---|---|
| `docs/using/settings.md` (the `RdcUsbPfwNhiLine` row; `settings.txt` generated from it) | "On Windows 95 the value has no effect: the IRQ is left as the BIOS gave it, because the connection manager uses it there" |
| `docs/using/thunderbolt-usb4.md` (XHCIPFW section) | the same sentence, ending with a full stop |
| `docs/using/thunderbolt-usb4.md`, `docs/using/older-systems.md`, `src/installer/README.TXT`, `README.md` (USB4 networking line and Known limitations; the Windows 98 first edition sentence beside it removed, as decided separately) | "On Windows 95, USB4 and Thunderbolt networking needs rdc-winwdm 1.5 or later." (replaces "does not work on Windows 95 yet"); the Known limitations line of `README.md` reads "USB4 networking: On Windows 95 it needs rdc-winwdm 1.5 or later." |
| `docs/using/readme-0.1.9.0.txt` (Changes since 0.1.8.0) | "Windows 95: USB4 and Thunderbolt networking needs rdc-winwdm 1.5 or later. RDCUPFW.VXD leaves the controller's IRQ as the BIOS gave it and publishes the network adapter's mailbox address at startup." |
| `docs/using/release-notes.md` (Changes in 0.1.9.0) | "USB4 networking on Windows 95." bullet: needs rdc-winwdm 1.5 or later; the IRQ left as the BIOS gave it; the mailbox address published at startup; the record and issue links |
| `docs/using/install-winwdm.md` (USB4 networking on Windows 95, lead sentence) | "USB4 and Thunderbolt networking on Windows 95 needs rdc-winwdm 1.5 or later. Install rdc-winwdm 1.5 first." |
| `docs/using/install-winwdm.md` (USB4 networking on Windows 95, step 2) | the New Hardware Found step for "USB4 and Thunderbolt Network (RDC)": Next and Finish, the Windows 95 CD prompt, the package's `95\cm\tbnet` folder, the computer and workgroup names on the Identification tab, then TCP/IP |

### Windows 95 and NT 3.1 to 4.0 support sentence

Approved by the maintainers as drafted; the `DRAFT.` marker is removed.

| Place | Approved wording |
|---|---|
| `docs/using/install.md` (line 40, replacing "Windows 95, Windows NT 3.1 to 4.0 and rdc-winwdm support are planned for a later release.") | "Windows 95 and Windows NT 3.1 to 4.0 are supported from 0.1.5.0 on rdc-winwdm; see Installing on Windows 95 and NT 3.1 to 4.0." |

## Readme and release notes of 0.1.9.0, later approvals

Approved by the maintainers as drafted; no inline marker is left in these places. Where the table names both the readme and `docs/using/release-notes.md`, the release notes carry the same sentences in their bullet form, as for the earlier approved items of "Changes in 0.1.9.0": the sentence's opening words become a bold lead-in, and an issue number, where the sentence has one, is a link.

| Place | Approved wording |
|---|---|
| `docs/using/readme-0.1.9.0.txt` (Changes since 0.1.8.0) and `docs/using/release-notes.md` (Changes in 0.1.9.0), interrupt line item | "USB 3 controller driver: in automatic mode, when Windows grants an interrupt line that cannot be connected, the driver polls the controller on every Windows, where it failed to start before except on 2000 and XP. RdcUsbInterruptMode=1 makes the start fail instead." |
| the same two places, registers above 4 GB item | "... and, for a USB 3 controller, USB Tree says to turn off Above 4G Decoding in the firmware setup." |
| the same two places, `rdcuehci.sys` item | "USB 2.0 and 1.1 controller driver (rdcuehci.sys): a controller whose initialisation fails is now shown with a problem code in Device Manager. It was shown as working before." |
| the same two places, issue 0103 item | "Windows 98 SE and Me, USB storage: a disk under load could stop after a cache flush with "Error Reading Disk". The cause found in our tests is fixed in rdc-usb-function-drivers 0.1.9.0 (issue 0103)." and its limit sentence "A file-system read that Windows 98 runs inside one of the driver's own transfers could still wait about 20 seconds; this was not seen in our tests." |
| `docs/using/readme-0.1.9.0.txt` (Changes since 0.1.8.0) | "Windows NT 3.1, USB storage: a disk that is unplugged and plugged in again now keeps its drive letter. It got none before." |
| `docs/using/release-notes.md` (Changes in 0.1.9.0) | "Windows NT 3.1, replugged disk. `rdcumsc.sys` reads the disk geometry before the partition layout on NT 3.1, so a replugged disk gets its drive letter back (function drivers 0.1.9.0)." |
| `docs/using/readme-0.1.9.0.txt` (Changes since 0.1.8.0) | "USB keyboard input is never written to a driver log. The HID and gamepad trace lines now record only the event, its time and the length of the report. These trace lines could not be turned on by any setting." |
| `docs/using/release-notes.md` (Changes in 0.1.9.0) | "Keyboard input is not logged. `hidclass.sys` and `rdcuhdu.sys` kept key bytes in a trace that no user setting could turn on; the trace now holds the event, its time and the report length. A source check keeps it so." `rdcupad.sys` is left out, as the draft's note asks. |
| `docs/using/readme-0.1.9.0.txt` (Known issues, new or carried from 0.1.8.0) and `README.md` (Known limitations) | The NT 3.1 sentence on a disk that is unplugged and plugged in again is removed; the sentence on a disk attached while Windows starts stays. |
| `docs/using/readme-0.1.9.0.txt` (Known issues, new or carried from 0.1.8.0, UAS throughput) | "remains a known limit in 0.1.9.0" (was "in 0.1.8.0"); the figures are unchanged. |
| `docs/using/readme-0.1.9.0.txt` (Known issues, new or carried from 0.1.8.0) and `docs/using/release-notes.md` (Changes in 0.1.9.0, Known limits) | "USB4 networking, connected but no traffic. On Windows 95 to Me, NT 3.1 to 4.0, 2000, XP and Server 2003, two computers joined by a Thunderbolt 3 cable can in rare cases choose the same network address; both then show a connection but exchange nothing. Try restarting one of the two. This mostly concerns two copies of one virtual machine started at the same moment." The draft's recommended form, naming the systems, is the approved one. |
| `src/installer/README.TXT` (uninstall on 32-bit Windows 2000 and XP) | The paragraph from "On 32-bit Windows 2000 and XP, run the uninstall once." to "follow the steps it gives." is approved; the words "Draft for 0.1.3.0." are removed. |
| `src/wdm/net/ndisn/oemsetup31.inf` | Its display strings are approved with the list of record 0267; the comment "Display strings are drafts." is removed. |
| Stalled UAS disk on Windows 98 SE | No known-issue sentence: a stalled read gives the usual DOS or Windows question, and Retry continues once the drive answers (`docs/testing/uas-per-command-readings.md`, "Stalled-device reading"; issue 0103). |

Also approved by the maintainers:

| Place | Approved wording |
|---|---|
| `docs/using/readme-0.1.9.0.txt` (the heading of section 1's known issues) | "Known issues, new or carried from 0.1.8.0:", the heading of the 0.1.7.0 and 0.1.8.0 readmes with the version moved on. |
| `docs/using/readme-0.1.9.0.txt` (Changes since 0.1.8.0) and `docs/using/release-notes.md` (Changes in 0.1.9.0) | "USB 1.1 controllers (OHCI): a transfer slot of an audio or video stream could be reused too early. This is fixed." (rdc-usb-core 0.1.7.0's fix), in the same form in both. |
| `docs/using/install-winwdm.md`, `docs/using/older-systems.md`, `docs/using/install.md`, `docs/using/README.md` | The rdc-winwdm minimum is "rdc-winwdm 1.5 or later" for everything (maintainers: "1.5 or later for everything"); statements of what an earlier release ran on stay as they are. The two introductions keep "supported from 0.1.5.0", say "(then 1.2 or 1.3)" and add "this release needs rdc-winwdm 1.5 or later"; the storage, serial, controller and unattended pages say "run on rdc-winwdm 1.5 or later"; `docs/using/integrate.txt` (INTEGRATE.TXT) and `docs/using/integration.md` say "rdc-winwdm 1.5 or later" in their install instructions; the install steps of `README.md` and section 2 of `docs/using/readme-0.1.9.0.txt` say "install rdc-winwdm 1.5 or later first"; the release notes' "The systems" and `docs/architecture.md` name 1.5 or later for 0.1.9.0, and "The systems" now says 0.1.5.0, the first download that carried the `95` and `nt3-4` folders; `docs/using/install.md` says that Setup installs only where rdc-winwdm is installed, adds "rdc-winwdm 1.5 or later" as the requirement, and says that Setup names rdc-winwdm and where it is found, as Setup's message does (Setup checks that the host is present, not its version). The section "Limits inherited from rdc-winwdm 1.2" of `docs/using/install-winwdm.md` becomes "Limits inherited from rdc-winwdm", its paragraph "This package needs rdc-winwdm 1.5 or later. The limits below are those of rdc-winwdm; see its release notes for the ones a later version lifts.", and the list stays; links to the section follow its new anchor, and the two introductions say "the limits this package inherits from rdc-winwdm" to match it. |
| `docs/using/install-winwdm.md`, `docs/using/older-systems.md`, `docs/using/thunderbolt-usb4.md`, `docs/using/troubleshooting.md`, `src/installer/README.TXT` | "Before installing rdc-winwdm 1.5, remove any earlier rdc-winwdm with its own uninstaller and restart." replaces "Before moving to rdc-winwdm v1.4, remove v1.3 first with its own uninstaller."; the 0.1.8.0 notes and readme keep the old sentence. |
| `docs/using/release-notes-0.1.8.0.md` (the USB4 networking bullet of the changes) | Windows 98 first edition is dropped from the systems the networking is offered on, and the bullet says "In 0.1.8.0, USB4 and Thunderbolt networking on Windows 98 first edition is not supported." |

Exceptions to the rule on testing status in user documents (`AGENTS.md`, "Commits and tracked text"), decided by the maintainers ("Keep, as an exception"): the AMD item's "This has not been tried on the reported computer yet (issue 0105)." and the issue 0103 limit sentence's "this was not seen in our tests", in `docs/using/readme-0.1.9.0.txt` and `docs/using/release-notes.md`.

## Readme and release notes of 0.1.9.0, testing remarks and the keyboard item removed

The maintainers withdrew the exceptions above ("Remove testing-status remarks from release text"): the 0.1.9.0 release texts (`docs/using/readme-0.1.9.0.txt` section 1, the "Changes in 0.1.9.0" section of `docs/using/release-notes.md` and `docs/using/release-notes-0.1.9.0.md`) say nothing of what was or was not tried, read, emulated or awaited. The 0.1.8.0 and earlier sections are unchanged. The rows above stay as the record of the earlier approvals; these replace them in the 0.1.9.0 texts.

| Place | Change |
|---|---|
| readme and both release notes, AMD item | "This has not been tried on the reported computer yet" is removed; the issue 0105 reference stays on the sentence before. |
| readme and both release notes, issue 0103 item | "The cause found in our tests is fixed" becomes "The cause is fixed"; "; this was not seen in our tests" is removed after "about 20 seconds". |
| readme and both release notes, keyboard item | The item ("USB keyboard input is never written to a driver log ..." and "Keyboard input is not logged ...") is removed from the release texts; the repository records keep it. |
| readme and `release-notes-0.1.9.0.md`, UAS throughput | The known limit is removed from the 0.1.9.0 texts. |
| readme and `release-notes-0.1.9.0.md`, Windows Me standby | "the reporter's split test is awaited" is removed; "The cause is not known." stays. |
| Windows 2000 SP4 standby | "S3 suspend and resume with the RDC USB drivers remains unverified." stays as it is, in `release-notes-0.1.9.0.md` too (maintainers). |
| readme, rdc-winwdm limits | "Windows 95 retail is open (the stop before Init_Complete is answered on OSR2 by one emulator reading only)" becomes "on Windows 95 retail, the stop before Init_Complete is open". |
| readme, Windows Me UAS 16 KiB piece setting | "No fault was seen in runs at the default piece size." is removed. |
| readme, the first-write fix of record 0079 | "; it was read on the emulator" is removed. |
| readme and both release notes, Bus Master Enable item | "USB 3 controller driver, Bus Master Enable. On Windows 95, 98 SE, Me and NT 3.1 to 4.0, a controller that the firmware left without Bus Master Enable now starts. If a PCI bridge above it has Bus Master Enable off, the driver turns it on, except on NT 3.1 to 4.0 with more than one processor." (the readme in its plain-text form) replaces "..., unless a PCI bridge above it does not pass memory access or DMA." |
| readme, `release-notes.md` and `release-notes-0.1.9.0.md`, known issue "USB4 networking, connected but no traffic" | With USB4 networking on Windows 95 not supported in 0.1.9.0, "On Windows 95 to Me" becomes "On Windows 98 to Me" (maintainers); the row above records the earlier approval. |
| readme, `release-notes.md` and `release-notes-0.1.9.0.md`, known issue on Windows 98 first edition (issue 0114) | "After the USB4 network adapter is disabled and enabled again on Windows 98 first edition, no traffic passes, and network programs on the other computer can stop responding. This is not fixed yet. (issue 0114)" (maintainers: supported, with the known issue; no restart claim). |

## Tree audit wording

Approved by the maintainers as drafted.

- "Mouse polling interval (0 uses the descriptor interval)".
- "Seconds before the Windows 95 adapter slows its search or the NT
  startup wait ends".
- NT 3.1 report line `    %s startup wait [%s]: %lu seconds`.
- "Enable xHCI performance counters. Class counters require the
  machine-wide value (Services\RdcUsb)."
- "The network adapter list could not be read whole, so %s cannot be
  set for every adapter. Nothing was changed."

- "Class drivers", "Every RDC class device", and "class devices".
- "Network adapters", "Every RDC network adapter", "network adapter",
  and "network adapters".
- "Registry inputs"; per-binding reading `    %s [%s] %s: %s`
  (name, key, instance ID, reading).
- Stored reading prefix `    %s [%s%s]: ` (name, hive prefix, key).
  The user hive prefix is `HKCU\`. The type and size are
  `(%s, %lu bytes)` or `(registry type %lu, %lu bytes)`. A DWORD
  appends ` %lu`, four binary bytes append ` %02X %02X %02X %02X`,
  and a short string appends ` %s`. Statuses are "not set" and
  "could not read". The type names are REG_NONE, REG_SZ, REG_EXPAND_SZ,
  REG_BINARY, REG_DWORD, REG_DWORD_BIG_ENDIAN, REG_LINK, REG_MULTI_SZ,
  REG_RESOURCE_LIST, REG_FULL_RESOURCE_DESCRIPTOR,
  REG_RESOURCE_REQUIREMENTS_LIST and REG_QWORD.
- EHCI effective reading `    %s effective [%s] %s: %s` (name, selected
  key, instance ID, reading), or `    %s effective [%s]: hosted controller
  key unresolved` (name and instance ID). The Settings row also uses
  "hosted controller key unresolved".
- `    [%s]: host did not provide the exact driver key.`
- "Hosted EHCI controller list could not be read whole."
- "HID polling reads the first registering minidriver's DriverEntry key
  once. The chosen key and applied interval are unavailable."
- "Tree could not confirm every hosted EHCI controller's driver key."
- "The host can restore EHCI installation defaults at restart.
  Per-controller changes are unavailable."
- "The host did not provide the exact driver key for the USB device."
- "MaximumTransferLength"; `default` and `delete` remove the override.
  "Windows usbstor transfer cap in bytes
  (shared by VID/PID)"; "no override"; "stored override is ignored";
  "%lu bytes with bus transfer policy".
- "Reader fallback: %s"; "The monitor reads it when deleting a print job."
- `%s set to %d - %s, machine-wide (Services\RdcUsb).` and
  "%s could not be saved and verified machine-wide (error %d)."
- "The UAS drive %s does not take %s. Nothing was changed."
- "%s has conflicting values for [%s]. Nothing was changed."
- "No device here takes %s. Nothing was changed."
- Write error label `%s [%s]` (value name and resolved registry key).
- "A settings device could not be identified. Nothing was changed."
- "The settings devices have changed since this window opened. Close
  it and open it again; nothing was changed."
- "A settings destination changed. Open Settings again. Nothing was changed."
- "There is not enough memory to check the settings destinations."
- "%s is not the device the Settings window showed (its driver key
  changed). Close Settings and open it again. Nothing was changed."
- "xHCI command timeout in milliseconds".
- "Enable Thunderbolt / USB4 networking"; "off", "enabled", and
  "native client" for CM networking.
- "The adapter MTU in bytes".
- "0 to 3600" on NT 3.1 and "0 to 60" on NT 3.50 through 4.0 for
  the adapter wait range.
- "Seconds before the Windows 95 adapter slows its search".
- "Lend a USB keyboard during Windows startup".
- "Seconds to wait for system files and the USB host before retrying
  driver loads".
- "Use the Windows 9x storage mapper".
- "Cap the number of commands in flight".
- "Use tag 1 for every normal command".
- "Cap each command piece on the own-IOS path".
- "Enable xHCI performance counters".
- `cm:RdcUsbInterruptMode` and `uas:RdcUsbUasMaxRequestKB` (scoped setting names).
- Settings tabs, EHCI writes and the class bindings in the
  [Tree download readme](../../src/tree/README.TXT).
- The command-line syntax, legacy NT destinations, usbstor scope and HID
  polling in the [command reference](../using/tree-command-line.md).
- The Tree's Settings scope and legacy NT limitations in
  [USB Tree](../using/usb-tree.md#the-settings-window) and its
  [older systems section](../using/usb-tree.md#on-windows-nt-31-to-40-and-windows-95).
- EHCI fallback and logging in [Settings](../using/settings.md#the-usb-20-controller-drivers-settings)
  and [EHCI settings](../using/settings-ehci.md#the-drivers-settings).
- Class keys, ranges, UAC3 installation defaults, HID polling and the
  printer monitor in [Settings](../using/settings.md#class-drivers-in-usb-tree).
- The parallel controller and class passages in
  [plain-text Settings](../using/settings.txt) and the
  [download settings guide](../using/settings-download.txt).
## Serial port driver package (record 0280)

Approved by the maintainers as drafted; the `DRAFT` marker is removed from each place in `docs/using`.

| Place | Approved wording |
|---|---|
| docs/using/serial-ports.md, docs/using/install.md, docs/using/install-winwdm.md | The native serial triplet on both Windows 98 editions and ME. |
| docs/using/release-notes-0.2.0.0.md, docs/using/release-notes.md, docs/using/readme-0.2.0.0.txt | The serial port driver VxD on Windows 98 first edition, Windows 98 SE and ME, and the condition for its removal. |

## Serial uninstall leftovers (design record 0281)

Approved by the maintainers as drafted; in `docs/using/serial-ports.md`, before Settings:

> On Windows 98 and Me, uninstall keeps the serial INF copy and its .PNF in
> `INF\OTHER` when Setup cannot prove it placed the copy. This includes a
> 0.1.9.0 Have Disk install and any copy with the stand-alone kit's bytes.
> Setup keeps `rdcuser.sys` when no install record or Have Disk list proves
> it placed the file. On Windows 95, a by-name uninstall keeps
> `rdcuser.sys` while the stand-alone port driver is present. Delete these
> files by hand only if the stand-alone serial kit is not installed.

## Windows 95 serial ports (record 0280)

Approved by the maintainers as drafted; the `DRAFT` marker is removed from each place.

| Place | Approved wording |
|---|---|
| README.md, docs/using/install-winwdm.md, older-systems.md, install.md, serial-ports.md | "On Windows 95, USB serial ports need rdc-winwdm 1.6 or later." |
| docs/using/install.md, serial-ports.md, release notes and readme Changes item | "With an earlier version, Setup installs the rest and leaves USB serial as it is." |
| docs/using/release-notes-0.2.0.0.md, docs/using/release-notes.md, docs/using/readme-0.2.0.0.txt | Windows 95 named with the 98 editions and Me in the serial port item and the chip item. |
| docs/using/serial-ports.md | The Windows 95 set, the move of earlier adapters, the port on VCOMM and the by-name uninstall. |
| Setup, plan on Windows 95 | "USB serial ports on Windows 95 need rdc-winwdm 1.6 or later: the serial driver is not installed or updated" |
| Setup, Windows 95 | "The serial set is incomplete or unreadable. Unzip the whole package.", "rdcusrpd.vxd: put in <Windows>\SYSTEM", "rdcusrpd.vxd could not be put in <Windows> (error <n>)." and "rdcuser.sys and rdcuserw.inf are kept with the serial port driver." |

These replace the approved "The serial port driver is unowned or
unreadable: nothing is changed.", which named no file. Approved by the maintainers as drafted.

| Place | Approved wording |
|---|---|
| Setup, Windows 95, a file of another installation | "<Windows>\SYSTEM\rdcusrpd.vxd from another installation is present; the serial driver was not updated", or the same with rdcusrpd.RD~ |
| Setup, Windows 95, the package's port driver cannot be read | "<package>\USBDRV\serial\95\rdcusrpd.vxd could not be read: nothing is changed." |
| Uninstall, Windows 95 | "<Windows>\SYSTEM\rdcusrpd.RD$: removed" and "<Windows>\SYSTEM\rdcusrpd.RD$ could not be removed (error <n>): delete it after the restart." |

## Windows 95 first release, New Hardware Found boxes (issue 0082)

Approved by the maintainers as drafted, with the PS/2 keyboard sentence after the first paragraph, which the maintainers approved as it stands in the guide.
Changed after the approval, and approved as drafted: step 4 reads "Plug in the device. Each time a **New Hardware Found** box names a device, repeat steps 2 and 3. After an upgrade from an earlier release, this can also be the box for **USB Serial Port (RDC)** with its COM number.", and the sentence "The port of a serial adapter installs without a question." is removed: on the first release an upgraded adapter's port showed the box.

| Place | Approved wording |
|---|---|
| docs/using/install-winwdm.md, "First release: the New Hardware Found boxes" | The section and its five steps, as they stand there. |
| docs/using/serial-ports.md | "On the first release of Windows 95, answer the New Hardware Found boxes." |
| docs/using/older-systems.md, docs/using/release-notes-0.2.0.0.md, docs/using/readme-0.2.0.0.txt | The known limit: the box must be answered, or no USB device behind the controller works, and where the steps are. |

## F6 and nLite (maintainers: guide only, no MAKEF6)

Approved by the maintainers as drafted.

| Place | Approved wording |
|---|---|
| docs/using/integrate.txt (after the nLite, NTLite and DISM table), docs/using/integration.md (nLite section) | "Integrating with nLite does not avoid the F6 step on Windows 2000 and XP. On an integrated CD, Windows 2000 stops at the first boot, and on XP the USB keyboard stops working during \"Installing Devices\". Use the F6 floppy with the four files of your Windows CD, or use a PS/2 keyboard and install the drivers after Setup." |

## Windows 2000 and XP serial ports (record 0280)

Approved by the maintainers.

| Place | Approved wording |
|---|---|
| docs/using/release-notes-0.2.0.0.md, docs/using/release-notes.md, docs/using/readme-0.2.0.0.txt (plain-text form) | "**Windows 2000 and 32-bit Windows XP, USB serial ports.** The adapter now appears under Multi-port serial adapters, and each COM port under Ports (COM & LPT). Setup installs both and moves adapters from 0.1.9.0 over; a restart may be needed. A port usually keeps its COM number, but check it in Device Manager after the upgrade. For Have Disk, keep `rdcuser2.inf`, `rdcuserc.inf` and `rdcuser.sys` in one folder." |
| docs/using/serial-ports.md, docs/using/install.md, docs/using/integration.md | The guide passages on the Windows 2000 and 32-bit Windows XP set, as drafted. |
| Setup, uninstall | "Remove the USB serial adapter in Device Manager and run uninstall again." |

## USB serial chips on Windows NT 3.1 to 4.0 (record 0071, section 9)

Approved by the maintainers as drafted.

| Place | Approved wording |
|---|---|
| `src/wdm/class/rdcuserw.inf` | "WCH CH340 and CH341 USB serial (RDC)", "MCT U232 USB serial (RDC)", "Belkin and Peracom USB serial (RDC)", "ARK3116 USB serial (RDC)", "OTi6858 USB serial (RDC)", "Fintek F81232 USB serial (RDC)", "MosChip USB serial (RDC)" and "Exar USB serial (RDC)" |
| docs/using/serial-ports.md, docs/using/older-systems.md, release notes and readme Changes line | The chip list on Windows NT 3.1 to 4.0, as drafted. |

## Serial COM numbers of adapters without a serial number

Not approved. The rule is not settled in rdc-usb-function-drivers, so no
user document here states it. The sentences it can change are "and saves
it for the adapter" in docs/using/serial-ports.md and docs/using/install.md,
and "stays with the adapter" in the Windows 98 item of the release notes
and the readme.

## Cancelled transfers (rdc-usb-core record 0120)

Approved by the maintainers as drafted; the `DRAFT` marker is removed.

| Place | Approved wording |
|---|---|
| docs/using/release-notes-0.2.0.0.md, docs/using/release-notes.md, docs/using/readme-0.2.0.0.txt | "**USB 1.1 and 2.0 controllers, cancelled transfers.** A sound or video transfer that was cancelled, or on USB 2.0 controllers a device request that timed out, is no longer reported as completed." |

## Windows 2000 and XP serial wizard, and Windows 95 (record 0280)

Approved by the maintainers as drafted; the `DRAFT` marker is removed
from each place in `docs/using`. These replace parts of the approved wording above, which
said that the COM ports install by themselves.

| Place | Approved wording |
|---|---|
| docs/using/release-notes-0.2.0.0.md, docs/using/release-notes.md, docs/using/readme-0.2.0.0.txt (plain-text form), in place of "Setup installs both and moves adapters from 0.1.9.0 over; a restart may be needed." | "Setup moves adapters from 0.1.9.0 over; a restart may be needed. Windows may then ask to install each COM port: answer its wizard. A new adapter needs Have Disk." |
| docs/using/serial-ports.md, install steps 2 to 5 and the upgrade paragraph; docs/using/install.md | The Found New Hardware wizard and the Windows Logo message for each COM port, on a new install and at the upgrade; Setup does not wait for it. |
| Setup, unticking USB serial ports while an adapter uses an INF | "Remove the USB serial adapter in Device Manager and run Setup again." |

## Windows 2000 serial ports that need no wizard (record 0280)

Approved by the maintainers; it replaces the wording approved above. In the Windows 2000 readings each COM port installed without a wizard.

| Place | Approved wording |
|---|---|
| docs/using/serial-ports.md, install step 2, in place of "Windows then opens" and "The port works after you finish its wizard." | "Windows can then open the **Found New Hardware Wizard** for each COM port" and "If it opens, the port works after you finish its wizard." |
| docs/using/install.md, in place of "Windows then opens the Found New Hardware wizard for each COM port." | "Windows can then open the Found New Hardware wizard for each COM port. If it opens, the port works after you finish its wizard." |

## Staged INF dating on Windows 2000 and XP

Approved by the maintainers as drafted. Setup shows it when a staged INF in the driver store cannot be dated anew for Windows' driver search; the stage fails and the next run retries.

| Place | Approved wording |
|---|---|
| Setup, a staged INF whose date cannot be renewed (`%s` is the INF's name, then its store name such as oem3.inf) | "%s (%s) could not be prepared for Windows' driver search." then "Run Setup again." |

## The 64-bit F6 image name from 0.2.1.0

Approved by the maintainers as drafted; the inline `DRAFT` marker is removed. The new name is the maintainers' (Windows 2000 has no 64-bit version).

| Place | Approved wording |
|---|---|
| docs/using/release-notes.md, "Changes in 0.2.1.0" | "**Text-mode Setup (F6), 64-bit floppy image.** The 64-bit floppy image is renamed from `rdc-usb-f6-2kxp-x64-<version>.img` to `rdc-usb-f6-xp-x64-<version>.img`, because Windows 2000 has no 64-bit version. The 32-bit image keeps its name, `rdc-usb-f6-2kxp-x86-<version>.img`." |
| README.md, the F6 image list; docs/using/integration.md, the F6 floppy, step 1 | "`rdc-usb-f6-2kxp-x64-<version>.img` up to 0.2.0.0", in parentheses after the new name. |

## xHCI start settings (rdc-usb-core task 4.18, record 0121)

Approved by the maintainers. Each setting takes 0 (off), 1 (on the listed uPD
controllers only, the default) or 2 (on every xHCI controller). The wording
below is used in Setup, the USB Tree and the three settings references in
docs/using. The controllers named are those the core lists for the rule.

Setup descriptions:

- `RdcUsbXhciPacketAlign`: "a bulk or interrupt transfer that reaches the end of an xHCI ring segment ends on a whole packet burst before it: 1 (default) on the listed Renesas uPD720201 and uPD720202 controllers only, 2 on every controller, 0 off, the ring filled as in earlier versions"
- `RdcUsbXhciDoorbellReadback`: "after each endpoint doorbell write the register is read back once: 1 (default) on the listed Renesas uPD720201 and uPD720202 controllers only, 2 on every controller, 0 off, no read-back as in earlier versions"

Setup and USB Tree choices, for both: "off", "on the listed uPD controllers", "on every controller". The one caution, for QEMU virtual machines, is in its own section below.

Settings references (settings.md writes the values and the IDs in code
spans):

- `RdcUsbXhciPacketAlign`: "A bulk or interrupt transfer that reaches the end of an xHCI ring segment ends on a whole packet burst before it. 0 off: the ring is filled as in earlier versions; 1 (default) on the listed Renesas uPD720201 and uPD720202 controllers (1912:0014, 1912:0015) only; 2 on every xHCI controller. Read at controller start. The Windows 9x boot driver RDCUMSBV cannot change it and uses the default 1."
- `RdcUsbXhciDoorbellReadback`: "After each endpoint doorbell write the register is read back once. 0 off: no read-back, as in earlier versions; 1 (default) on the listed Renesas uPD720201 and uPD720202 controllers (1912:0014, 1912:0015) only; 2 on every xHCI controller. Read at controller start. The Windows 9x boot driver RDCUMSBV cannot change it and uses the default 1."

## The 64-bit serial set (record 0280, task 8.16)

Approved by the maintainers as drafted.

| Place | Approved wording |
|---|---|
| Setup, the serial row's description on the function drivers page | "USB serial ports for supported USB-to-serial adapters. For Windows 98 SE, ME, 2000 and XP, and 64-bit Vista and 7." |
| docs/using/serial-ports.md, new section before Settings | "## Windows XP x64 and 64-bit Windows Vista and 7" then "The Have Disk folder is `USBDRV\serial\nt-x64`. Keep `rdcuser2.inf`, `rdcuserc.inf`, `rdcuser.sys` and `rdcuser.cat` together in that folder. Setup offers and stages the set as on 32-bit Windows XP, and the steps to install an adapter are the same. On 64-bit Windows Vista and 7 the driver needs Test Mode, and Setup trusts its certificate as for the other signed drivers (see Installing). If the Windows Security message appears, choose **Install this driver software anyway**." |
| docs/using/serial-ports.md, Settings | "On Windows 2000 and later, `rdcuser2.inf` writes the three port number and receive settings, preserving existing values." (was "On Windows 2000 and 32-bit Windows XP") |
| docs/using/install.md, new subsection after "Windows 2000 and 32-bit Windows XP" | "### Windows XP x64 and 64-bit Windows Vista and 7" then "Keep `rdcuser2.inf`, `rdcuserc.inf`, `rdcuser.sys` and `rdcuser.cat` together in `USBDRV\serial\nt-x64`. Setup offers and stages them as on 32-bit Windows XP, and the adapter is installed the same way." |
| docs/using/install.md, Secure Boot | "the signed UAS, gamepad, MIDI, audio and serial drivers require Test Mode" (serial added) |
| docs/using/integration.md, class INFs | "...; on XP x64 and 64-bit Vista and 7, keep them with `rdcuser.cat` in `USBDRV\serial\nt-x64`." and "the pinned UAS, gamepad, MIDI, audio and serial drivers require Test Mode" (serial added) |

## The drivers of function-driver pin 42b1e0e0

Approved by the maintainers as drafted. The package carries function-driver 0.2.1.0, so the two serial settings rows are true of it.

| Place | Approved wording |
|---|---|
| docs/using/install-winwdm.md, NT 3.5 and 3.51 boot loader stop | "On these two systems this package's hosted storage driver `rdcumsc.sys` puts its volatile keys, `RdcUsbDiskClassAlias` and `RdcUsbCdClassAlias`, under `HKLM\HARDWARE`, which the loader never reads. A fresh install therefore does not trigger the stop. On Windows NT 4.0 the same keys are under `Services`, where that system needs them and starts with them." |
| docs/using/storage.md, Windows NT 3.1 to 4.0 | "Four disks and four CD or DVD drives at most." (the function drivers' approved sentence) and "`RdcUsbStorageMaxDisks`, the number of disks NT 3.1 to 4.0 can show (4 by default; CD and DVD drives take the places left of 8)" |
| docs/using/settings.md, class drivers | "The volatile `RdcUsbDiskClassAlias` and `RdcUsbCdClassAlias` subkeys are internal storage class records." |
| docs/using/settings-download.txt (SETTINGS.TXT of the download) | "RdcUsbDiskClassAlias and RdcUsbCdClassAlias are internal volatile storage class subkeys." |
| docs/using/serial-ports.md, the Windows NT 3.1 to 4.0 paragraph, first sentence | "On Windows NT 3.1 to 4.0 an adapter the driver can recognize again keeps its COM number while that number is free. Any other port gets the lowest free COM number starting at `RdcUsbSerialMinPort`; a number kept for an absent adapter is not free." |
| docs/using/serial-ports.md, Settings, `RdcUsbSerialRxTransfers` | "Reads from the adapter kept in flight for each port. OTi6858 and MCT U232 adapters always have one read of one USB packet and ignore this value." |
| docs/using/serial-ports.md, Settings, `RdcUsbSerialRxSize` | "The bytes of each, and the memory set aside for each, rounded down to whole USB packets and at least one. A CDC-ACM device's reads are always one USB packet long, and on Windows 95, 98 and ME so are those of every adapter except an FTDI one; those ports set aside one USB packet a read and ignore this value. OTi6858 and MCT U232 adapters always have one read of one USB packet and ignore this value." |

## The serial driver's kept COM numbers at uninstall (record 0280)

Approved by the maintainers as drafted.

| Place | Approved wording |
|---|---|
| Setup on Windows 2000 and later, uninstall or unticking USB serial ports | "HKLM\SYSTEM\CurrentControlSet\Services\rdcuser\RdcUsbSerialPorts: removed.", "...: could not be removed (error %ld)." and, with /list, "(/list) HKLM\...\RdcUsbSerialPorts would be removed." Where a device keeps the driver from another copy: "HKLM\...\RdcUsbSerialPorts: kept; %s still uses the driver." |
| Setup on Windows NT 3.1 to 4.0, uninstall without its install record | "HKLM\SYSTEM\CurrentControlSet\Services\WDMHOST\RdcUsbSerialPorts: kept (no install record)" |
| docs/using/serial-ports.md, before the Windows NT 3.1 to 4.0 paragraph | "On Windows NT 3.1 to 4.0 the driver keeps each adapter's COM number in the registry key `HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\WDMHOST\RdcUsbSerialPorts`. Setup's uninstall removes the key with the serial driver. It keeps the key when its install record is missing, and on a system installed from the RDC USB driver disk. On Windows 2000 and later Windows keeps the numbers with the ports. When Setup withdraws the serial driver it installed, at uninstall or after you untick USB serial ports, it also removes the key `Services\rdcuser\RdcUsbSerialPorts`, if there is one. The key stays while a device is still installed with the serial driver, while Setup keeps its record of the driver, and where Setup did not install the driver." |
| docs/using/uninstall.md, Windows 2000 to 10 | "When it withdraws the serial driver, it also removes the key `Services\rdcuser\RdcUsbSerialPorts`, if there is one, as [USB serial ports](serial-ports.md) says. The service key `Services\rdcuser` and its other values stay." |

## Windows 95 first release: the box after the restart

Approved by the maintainers. Setup prints it at the end of an install on
Windows 95 4.00.950 that gave a USB controller this project's driver for the
first time and asks for the restart; README.TXT has the same with
`C:\WINDOWS\INF\OTHER`.

"After the restart, Windows asks for the driver of the USB root hub, and later of each new USB device. In the New Hardware Found box, leave "Driver from disk provided by hardware manufacturer" selected and choose OK. Then type %s and choose OK. USB does not work until the root hub's box is answered."

## RdcUsbXhciPacketAlign 2 in a virtual machine

Approved by the maintainers, for the three settings references in
docs/using.

"Do not use 2 in a QEMU virtual machine that has a UAS disk (usb-uas): QEMU mishandles the empty entries this setting adds, so the disk stalls or QEMU itself stops. The default 1 does not use them on QEMU's own controller."

## A copy an earlier Setup left unfinished on 98 SE and ME (record 0002)

Approved by the maintainers, for the known limits of the 0.2.1.0 release notes and download readme, under Windows 98 SE and Me:

"If the power went off while Setup 0.2.0.0 or earlier was copying files, a later Setup can stop with "... is in the install folder, and Setup did not put it there: cannot continue." Move the file it names out of the install folder (`C:\RDCUSB` unless you chose another) and run Setup again; it can name another file each time. Or choose another folder in Setup."

## Release 0.2.1.0

Approved by the maintainers: the "Changes" of `release-notes-0.2.1.0.md`,
as they stand in that file and in `readme-0.2.1.0.txt` (the first four are
the function drivers' approved "What's new" entries, the serial folder
written `USBDRV\serial\nt-x64\`); the links in the two READMEs and in
`release-notes.md`; and, for the Setup window on Windows 95:

| Place | Approved wording |
|---|---|
| docs/using/install-winwdm.md, Installing on Windows 95 | "With rdc-winwdm found, the Setup window installs on Windows 95: it shows the plan and its choices, then installs. The console and the script installer do the same." |
| docs/using/install-winwdm.md, the systems table, Windows 95 | "shows the plan; installs" |
| src/installer/README.TXT | "The Setup window installs there; INSTALL /console from the top of the package does the same." |

Approved by the maintainers afterwards: in `readme-0.2.1.0.txt`, the known
issue on pulling a stick during a copy on Windows ME ("or end in a blue
screen", the same words in `troubleshooting.md` and issue 0076), and in
section 3 the paragraph on removing a device on 64-bit Windows, on the
condition that its steps are tried in a guest first.

64-bit Windows 7 is named as a serial system on the condition that its
guest test passes. If it fails, only XP x64 is named.
## Windows 95 HID class stand-in (record 0284)

Approved by the maintainers as drafted.

| Place | Approved wording |
|---|---|
| Setup, WINWDM unavailable | "USB HID is skipped because WINWDM or its StaticVxD path is unavailable." |
| Setup plan, unreadable destination | "%s could not be read: USB HID is skipped." |
| Setup, kept copy | "hidclass.sys: kept (%s)." |
| Setup, destination | "hidclass.sys: put in %s." |
| Setup plan, refresh | "hidclass.sys: refresh in %s." |
| Setup, incompatible kept copy | "hidclass.sys: kept (%s). Its bytes do not match the package or install record. USB HID is skipped." |
| Setup, failed legacy removal | "USB HID is skipped because the legacy hidclass.sys could not be removed." |
| Setup plans, legacy removal | "  the legacy hidclass.sys in %s\SYSTEM32\DRIVERS will be removed where its bytes match the install record" |
| Setup, failed publication | "hidclass.sys could not be put in %s: USB HID is skipped." |
| Uninstall plan, receipted copy | "  hidclass.sys (%s), where its bytes match the install record" |
| Setup or uninstall, receipted removal | "hidclass.sys: removed (%s)." |
| Setup or uninstall, unreadable file | "%s could not be read: left as it is." |
| Setup or uninstall, failed removal | "%s could not be removed (error %lu): delete it after the restart." |
| Setup, unreadable package file | "%s could not be read. Setup stopped." |
| Setup, full package record | "Cannot continue: the install's record cannot hold every file of this update beside the older copies still installed. Uninstall this package first, then run Setup again." |

## Release 0.2.2.0 texts

Approved by the maintainers: the changes list of `docs/using/release-notes-0.2.2.0.md`, `docs/using/release-notes.md` and section 1 of `docs/using/readme-0.2.2.0.txt`, and the readme's paragraph on `HOSTCTL host register` in section 2.

## Windows 95 needs rdc-winwdm 1.7 or later (record 0054, section 9)

Approved by the maintainers for 0.2.4.0.

| Place | Text |
|---|---|
| Setup, Windows 95, an earlier rdc-winwdm | "This Windows needs rdc-winwdm 1.7 or later, and version %s is installed. Install the newer rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup again. Nothing has been changed." |
| Setup, Windows 95, the version not read | "This Windows needs rdc-winwdm 1.7 or later, and the version installed could not be read. Install the newer rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup again. Nothing has been changed." |
| Setup, Windows 95, no rdc-winwdm | "This Windows needs rdc-winwdm 1.7 or later, installed first, and it was not found: %s. Install rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup again. Nothing has been changed." |
| Setup, Windows NT 3.1 to 4.0, no rdc-winwdm | "This Windows needs rdc-winwdm, installed first, and it was not found: %s. Install rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup again. Nothing has been changed." |
| `docs/using/install-winwdm.md` | the paragraph "On Windows 95, Setup also reads the version of rdc-winwdm. ..." |
| `docs/using/install-winwdm.md`, `older-systems.md`, `thunderbolt-usb4.md`, `troubleshooting.md`, `src/installer/README.TXT` | "Before you install a newer rdc-winwdm over 1.4 or earlier, remove the old one with its own uninstaller and restart. A newer one installs over 1.5 or later." |

## Version resources (docs/testing/version-resources.md)

Approved by the maintainers for 0.2.4.0. Each is the FileDescription that Windows shows on a file's Version page.

| File | Text |
|---|---|
| `RDCUPFW.VXD` | "PCI settings corrected at start (RDC)" |
| `rdcupg.dll` | "USB property pages for Windows 95 Device Manager (RDC)" |
| `rdcun31.sys`, `rdcun95.sys` | "USB4 and Thunderbolt Network (RDC)", as `rdcunet.sys` on NT 3.5 to 4.0 |
| `RDCUMARK.EXE`, `RDCUMK64.EXE` | "Safe removal mark service (RDC)" |
| `RDCUFIN.EXE`, `RDCUFN64.EXE` | "RDC USB Setup, unfinished upgrade or uninstall completed at start" |
| `RDCUDI.EXE` | "RDC USB Setup, device installer for Windows 95, 98 and Me" |

## Storage box on Windows 95 and NT 3.1 to 4.0 (record 0057, section 19)

| Place | Wording | Status |
|---|---|---|
| `src/installer/rdcu_inst_core.c` (`INST_PT_STOR_OLD`, the Components page) | USB Mass Storage drivers (including UAS) | approved |
| `src/installer/rdcu_inst_help.c` (Components, Windows 95 and NT 3.1 to 4.0) | USB Mass Storage drivers: USB sticks, disks, floppy drives and CD or DVD drives, also UAS drives and those in USB4 enclosures that connect over USB. | approved |

## Release 0.2.4.0 texts

The maintainers approved the texts of 0.2.4.0: the release notes and the readme,
Setup, the USB Tree, the settings, the guides, and the README's known
limitations, among them the sentences on Windows ME ("Error: 0E") and on USB4
networking on Windows 98 first edition.
