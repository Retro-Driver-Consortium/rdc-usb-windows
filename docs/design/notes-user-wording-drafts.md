# Notes: the user-visible wording submitted to the maintainers

Wording approved by the maintainers (roadmap question 30). This note preserves the inventory markers as recorded. The decision applies to the wording listed in the approval inventory, including the installer wording register at the revision named in question 30. Later wording follows `AGENTS.md`.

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
- `RdcUsbInterruptMode` (draft): "how to receive controller signals"; "automatic", "the interrupt line", "polling". The matching draft text is in design record 0023, section 13; the "Interrupts and polling" section of `docs/using/ehci.md`; the setting's rows and explanatory paragraphs in `docs/using/settings-ehci.md` and `docs/using/settings.md`; and the "Interrupts and polling" limit of `src/wdm/ehci/README.md`.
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
