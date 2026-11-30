# 0064 - The log's combined export through each WDM controller driver's door

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the stored log level in section 9.** The maintainers answered roadmap question 1638, and questions 1635 to 1643 record the decisions for that section. Section 8 records the separate questions on the export door.

**Roadmap:** rdc-usb-core's task 2.11, each host's door (its design record 0060, section 8, question 1182, option (a): "One function code for both WDM drivers"); here task 2.7, the driver's log, and task 24.5, `rdcuehci.sys`'s user-mode door (design record 0020).

**What it was written from.**

- This repository at `5d20de47` (`dev`): `src/wdm/rdcu_hcd_door.c` (`HcdDoorControllerIoctl`, `hcdDoorQuery`, `HcdDoorGateEnter`), `src/wdm/rdcu_hcd_ctl.c` (`HcdStartController` and `HcdStopController`, each under the door gate), `src/wdm/rdcu_hcd_log.c` (`HcdLogFlush`), `src/include/rdcu_qry.h` (`XHR_IOCTL`, function `0xA4B`), `src/wdm/ehci/rdcu_ehci_door.c` (`RdcuEhciDoorControl`), `rdcu_ehci_pnp.c` (`DriverEntry`, `HcStart` and `HcStop` under the core's mutex, `CoreRemove`), `rdcu_ehci_pure.c` (`RdcuEhciDoorRoute`), `tests/guests/rdcu-nt/guest/rdcudev.c`.
- rdc-usb-core at the two pins: `693e4f34` (`src/wdm/core.commit`) and `e83c301f` (`src/wdm/ehci/core.commit`), read only: `src/include/rdcuhost.h` (`RdcuLogExport`, `RDCU_LOG_ASK`, the image's words), `src/include/rdcucore.h`, `src/common/usblogx.c` (the export's contract build) and `usblogx.h` (`UsbLogTap`), `src/common/usbutil.c` (`UsbLog`, the tap before `OsLogStr`), `src/xhci/xhci_logx.h` (`XhciLogxDrain`), `src/xhci/xhci_adapt.c` (`RdcuCoreXhci`'s log part), `src/common/rdcuctl.c` (`UsbCtlLogPart`), `scripts/rules/xhci-part-entries.txt`; its design records 0037 and 0060. The export's files are the same at both pins (`git diff` of `usblogx.c`, `usblogx.h`, `usblogw.c`, `usblogw.h` and `rdcucore.h` between them is empty).

## 1. What changes, and what stays

- **Changes.** Both WDM controller drivers answer one request on their controller device, `IOCTL_RDCU_LOGX`, with rdc-usb-core's export image of that controller, passed unchanged: `rdcuxhci.sys` the xHCI core's four sections (the identity, the log state, the counters and the notes) with no text ring; `rdcuehci.sys` its image's text ring, which it now gives the core, and the controller's identity. `rdcuxhci.sys`'s flush drains the notes through the export's drain. `RDCUDEV logx`, the guest readings' tool, reads it.
- **Stays.** `IOCTL_RDCU_QUERY`, `XHH_IOCTL`, `XHR_IOCTL` and every other request of both doors; the log ring `IOCTL_RDCU_QUERY` serves; `rdcuehci.sys`'s lines to the debugger and, in the qemu flavour, to port `E9h`; the USB Tree, which does not send the request yet (section 7); the retired hosts, `src/nt` and `src/vxd`, which have no door (core record 0060, section 1).

## 2. The request

`src/include/rdculogx.h`, constants only, shared by both drivers, the readers and the host tests:

- **The code.** `CTL_CODE(FILE_DEVICE_UNKNOWN, 0xA4C, METHOD_BUFFERED, FILE_ANY_ACCESS)`, `00222930h`, the function after `XHR_IOCTL`'s `0xA4B`, as core record 0060, section 8 proposed it; a search of this repository's branches found `0xA4C` and `00222930` named nowhere before this record. One code for both drivers (question 1613).
- **The input.** None asks the newest records that fit. Otherwise 16 bytes, then 16 per cursor: the version (1), the mode (`RDCU_LGX_NEWEST`, `_FROM_CURSORS`, `_FROM_OLDEST`, the core's `RDCU_LOG_*` values), the count of cursors (at most 2: the text ring's and the notes'), a word 0; each cursor an earlier answer's entry's kind, instance, epoch and next. Cursors are passed to the core in mode 1 alone, as the ask takes them. Any other input is `STATUS_INVALID_PARAMETER`, nothing written.
- **The output.** Below 64 bytes, `STATUS_BUFFER_TOO_SMALL`, told before the input is read; short of the header and the directory, the header alone with `RDCU_LOGF_HEADER_ONLY` and `NeededBytes`; otherwise the image, cut where `RDCU_LOGF_CUT_BY_MAX` says. A cursor the export refuses is `STATUS_INVALID_PARAMETER`; a controller whose core gives no part, `STATUS_NOT_SUPPORTED`; any other refusal `STATUS_UNSUCCESSFUL`.
- **One controller.** Every answer names the device's own controller, as instance 0, so that a reader's cursors stay its own per device. The image's own words a reader needs are restated in `rdculogx.h`; the door's pure half holds each to `rdcuhost.h`'s value at compile time.

## 3. The pure half

`src/wdm/rdcu_lgx.c` and `rdcu_lgx.h`, DDK-free, built by both images (`rdcuehci.sys` by path, as `rdcu_dname.c`):

- `RdcuLgxMake(ask, in, inLen, outLen, ctl)`: the room checked first, then the input read into an `RDCU_LGX_ASK` that holds the ask, its cursors, the controller and its instance. The ask is made before the export writes, since the system buffer is the input and the output both.
- `RdcuLgxAnswer(status, bytes, outLen, &info)`: the export's status and count to the request's kind; an `RDCU_OK` whose count lies outside 64 to `outLen`, which the export never answers, is a failure, so that no byte past the buffer is claimed.

## 4. Each driver

### 4.1 `rdcuxhci.sys`

`HcdDoorLogx` (`src/wdm/rdcu_hcd_logx.c` and `.h`, written here), called from `HcdDoorControllerIoctl` for the code (one region of `rdcu_hcd_door.c`, with its `#include`): the ask with `hc->Ctl`, made at `AddDevice` and destroyed at the removal; `RdcuLogExport` inside the door gate, which `HcdStartController` and `HcdStopController` hold for their whole run, so that no export runs beside a start or a stop of that controller (core record 0060, section 6; question 1615). The export takes the controller lock itself for the controller's sections and copies them into the system buffer, which is nonpaged. The image links the export's contract build, `usblogx.c` (`src/wdm/sources`, a line rule of `permitted-differences.json`; `scripts/build-wdm.ps1` takes it and `usblogx.h` from the core's checkout at the pin, beside the front's files), and gives the core no text ring: it links no shared layer and never calls `RdcuLogSetup`, so every answer is flagged `RDCU_LOGF_NO_TEXT_RING`. The services the export calls, `RdcuSvcAtomicXchg`, `RdcuSvcAtomicAdd` and `RdcuSvcClockMs`, are this driver's already (`rdcu_hcd_svc.c`).

The resume (`RdcuCtlResume`, under the power gate) is not a start or a stop and is not kept out; `IOCTL_RDCU_QUERY` reads the same ring under the door gate alone, and the core's rule names the start and the stop.

### 4.2 The flush

`HcdLogFlush` drains the notes through `XhciLogxDrain(hc->Core, ...)` in place of `XhciLogDrain(&ext->Log, ...)`, under the same hold of the controller lock (one region of `rdcu_hcd_log.c`, with its `#include`), so that the export's drain state sees every byte the DebugView copy takes (core record 0060, section 5.2: "Every drain of a controller's notes, the host's flush among them, goes through this"). Without it, with `RdcUsbLogDebugView` set, the notes section's first record and its cut would be read from a drain count that never moved. `XhciLogxDrain` is not yet in rdc-usb-core's `scripts/rules/xhci-part-entries.txt` (its line 259 lists `XhciLogDrain`), so the contract surface check, held to that list and to `rdcuhost.h` and `rdcuxhc.h`, will name it until the core lists it (question 1614).

### 4.3 `rdcuehci.sys`

- **The text ring.** `DriverEntry` gives the core a 16 KB array of its own, nonpaged as the image's data is (`LogRing`, `rdcu_ehci_pnp.c`; record 0037's proposed size), by `RdcuLogSetup`, right after `RdcuEhciOsInit` and before the first line, and sets the shared layer's tap, `UsbLogTap`, to `RdcuLogPut`, so that each line `UsbLog` and `UsbHexDump` make is put once before it goes to the debugger (question 1616). Every line of the cores and of this driver goes through `UsbLog`; no code of the image calls `RdcuSvcLogLine` but `OsLogStr`. A refused set-up leaves the tap unset and the answers without a text section.
- **The door.** `RdcuEhciDoorRoute` routes the code on the controller FDO to `RDCU_EHCI_DR_LOGX` (`rdcu_ehci_pure.c`; `RDCU_EHCI_IOCTL_LOGX`, held to `RDCU_LGX_IOCTL` at compile time in `rdcu_ehci_door.c`); `DoorCtrlLogx`, counted on the controller's door as its other requests are, takes the core's mutex, which `HcStart`, `HcStop` and `CoreRemove` hold, names `Host->Ctl` while `Host` is set (from `RdcuCtlCreate` to `RdcuCtlDestroy`) and nothing otherwise, and calls `RdcuLogExport` (question 1615). The answer holds the text ring, the export's counts and, for a named controller, its identity section, `UsbCtlLogPart`'s (core record 0060, section 4).
- **The build.** `usblogx.c` and `rdcu_lgx.c` in `src/wdm/ehci/sources`; `scripts/build-ehci.ps1` stages `rdcu_lgx.c`, `rdcu_lgx.h` and `rdculogx.h` by path; `usblogx.c` is in the core's `src/common`, which it stages whole.

## 5. The reader

`RDCUDEV logx <name> [oldest]` (`tests/guests/rdcu-nt/guest/rdcudev.c`, test code): `\\.\<name>` opened with no access rights, the request sent with 64 bytes, then with `NeededBytes` and 4 KB of room for lines put between the two; the header's words, every entry, each text or notes section line by line and each word section eight words a line, each size held to the image; an end line with the count of what did not hold. The USB Tree's reading is not in this record (question 1618).

## 6. How it is tested

- **Host.** `tests/host/test_lgx.c` (`tests/run-host-tests.ps1`; rdc-usb-core's `usblogx.c` and `usblogw.c` staged as `corecom`, `rdcucore.h` in `coreinc`, built with `RDCU_ON_CONTRACT`): every refusal of the input; the ask for a controller and for none; the cursors' words and their mode; every answer of `RdcuLgxAnswer`; and through the core's own export with a model core, the input and the output in one buffer: the answer with no text ring, the header alone for 64 bytes with the whole answer's size, a buffer four bytes short flagged cut, nothing written below 64 bytes, a core with no part not supported, the text ring newest, from the oldest and from a cursor taken from the answer before, the export's refusals of a cursor. Altered copies of `rdcu_lgx.c`, each failing the suite, in `docs/testing/log-export-door.md`.
- **The build.** Both images built, the import check (`scripts/check-imports.ps1`), the arrival check of `src/wdm` (`scripts/arrival-wdm/arrival.py check`), `scripts/check-irql.py`.
- **A guest.** On an emulator, `RDCUDEV logx` on Windows XP with `rdcuxhci.sys` and with `rdcuehci.sys`, to be recorded in `docs/testing/log-export-door.md` as emulator readings. Not read in a guest yet: the two readings wait for the release's final round of guest readings.

## 7. What it does not do

- The clear: `RdcuLogClear` is not offered through the door (question 1617).
- The USB Tree, Device Manager's pages and the installer do not send the request; the Tree's reading, with its texts, is a later step (question 1618).
- Several controllers in one answer: each device answers its own.

## 8. Questions

Roadmap questions 1613 to 1618, each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): its recommended option, (a), taken, not by the maintainers' own choice; an independent review to check each. The words in brackets stand in for a name in the instruction as given.

- **1613, the request's form.** (a) One code, `0xA4C`, for both drivers, its input the version, the mode and up to two cursors, each answer one controller as instance 0; (b) no input, the newest records alone (a reader cannot ask what it has not read since its last answer); (c) a code of each driver's own (core record 0060's question 1182, option (b), not taken there).
- **1614, `rdcuxhci.sys`'s flush.** (a) Through `XhciLogxDrain` now, rdc-usb-core asked to list it in `xhci-part-entries.txt` (one line, no code); (b) left on `XhciLogDrain` until the core lists it (with the DebugView copy on, the notes section's first record and cut read wrong); (c) the flush taken out while the export is read.
- **1615, what keeps the export out of a start and a stop.** (a) What each driver's start and stop already hold: `rdcuxhci.sys`'s door gate, `rdcuehci.sys`'s core mutex; (b) the power gate too (the resume kept out, which the core does not ask, and a wait on a held gate in a user's request); (c) a lock of the export's own in each driver.
- **1616, `rdcuehci.sys`'s text ring.** (a) 16 KB of the image's own data, given at `DriverEntry` before the first line, the shared layer's tap set to `RdcuLogPut`; (b) pool allocated at the first start (lines before it lost, and a free at the unload); (c) no text ring (the answers hold the identity alone).
- **1617, the clear.** (a) Not through the door in this record; (b) a second code for `RdcuLogClear`; (c) a flag of the input (one request that writes and reads).
- **1618, the reader.** (a) `RDCUDEV logx` for the readings now, the USB Tree's reading a later step with its texts; (b) the USB Tree now (user-visible texts, the maintainers' wording, and the Tree's arrived file changed in the same step).

## 9. The USB Tree reads every driver this project ships

Built on branch `wt/treeall`. The questions this section adds (section 9.8) are roadmap questions 1635 to 1643, each decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice, where an independent review agreed, but for 1638, which the maintainers decided. Numbers 1644 to 1654 are reserved for this work's later steps. This section is the later step that question 1618 left to the Tree. It also takes the maintainers' decisions given for it:

- "the USB Tree's driver log, report and snapshot cover EVERY controller type our drivers run, not only xHCI";
- "all of them consistent, the connection manager included";
- the logging scale: "0 = off. 1 = default: the log, counters, port status change events, and the PORTSC (port register) table in the snapshot's text ... 2 = diagnostic: adds kernel memory addresses, for maintainers", the same scale for `rdcuxhci.sys`, `rdcuehci.sys`, `rdcucm.sys` and rdc-usb-dos's `RDCU_OPT_DEBUG`, and "Defaults written as 1 everywhere"; and, closing question 1638: "There is no older value as this project has not been released yet. This is a new installation." That decision replaces the mapping of earlier values the scale's first wording gave (0 to 0, 1 to 3 to 1, 4 to 2, and `rdcuehci.sys`'s `RdcUsbDebugLevel` read as a fallback): nothing is mapped from an earlier scale.

What it was written from, besides this record's own list: this repository at `48455bb5` (`wt/logdoorw` on `dev` `2c0aa3ee`). In it: `src/tree/rdcutree.c` (`ctrl_add`, `log_node_add`, `log_hcd`, `log_cm`, `details_log`, `snap_all`, `report_snapshots`), `src/tree/rdcu_tr_log.h` and `.c`, `src/tree/rdcu_tr_core.h` (`TR_LV_*`, `tr_level_*`), `src/tree/rdcu_tr_snap.c` and `rdcu_tr_cms.c`, `src/include/rdcu_cm_query.h` (`CM_QL_*`) and `rdcu_cm_snap.h` (`CM_QS_*`), `src/wdm/rdcu_hcd_ctl.c` (the level's read), `src/wdm/rdcu_hcd_door.c` (the pass-through door), `src/wdm/cm/rdcu_cm_reg.c` and `rdcu_cm_log.c`, `src/wdm/ehci/rdcu_ehci_pure.h` (`RDCU_EHCI_SETTING_NAMES`), the INFs, `src/installer/rdcu_inst_core.c` (the settings table), `docs/using/usb-tree.md`, `ehci.md`, `settings.md`, `settings-ehci.md` and `releases/README.md` ("None yet"). From rdc-usb-core, read only: at `e83c301f`, `src/ehci/hcehci.c`, `src/uhci/hcuhci.c`, `src/ohci/hcohci.c` (each table's `CtlSnapshot`, `LogPart`, `LogClear`), `src/common/rdcuctl.c` (`UsbCtlLogPart`; `UsbDebugLevel` from `RDCU_SET_DEBUG_LEVEL`) and `src/common/usbutil.c` (`UsbLog`); at `693e4f34`, `src/xhci/xhci_log.h` (the 0 to 4 ladder) and `xhci_logx.h`. Each fact below read from rdc-usb-core at `e83c301f` or `693e4f34` was read again at `4fc6603c`, the commit both pins name after this branch took `dev` in, and holds there with the same lines. From rdc-usb-dos at `dev` `73325d2c`, read only: `src/wintools/rdcutree.c`, `rdcutrls.c` and `.h` (`RDCUTR16.EXE`), `src/dostools/rdcuinfo.c` (`RDCUTRDO.EXE`), `src/include/rdcuapi.h` (`RDCU_FN_*`, `RDCU_OPT_DEBUG`). From rdc-winwdm at `dev` `3ad1451`: no logging-level setting of its own (a search of `src` and `docs` for one found none). The drivers it hosts read their own settings.

### 9.1 Where the Tree runs, and which drivers it meets there

- **The Tree's systems.** `RDCUTR32.EXE` runs on Windows 98 SE, ME, 2000, XP and 32-bit Vista to 10, and `RDCUTR64.EXE` on the 64-bit ones (`usb-tree.md`).
- **NT 3.1 to 4.0 and Windows 95.** The Tree runs there from the step of roadmap task 19.3, "The USB Tree there", that ports it (maintainers: the Tree is in release 1 there), the step that brings it under rdc-winwdm's doors. The UHCI and OHCI controllers that `rdcuehci.sys` drives on those systems (record 0052) are then read as section 9.2 reads any of its controllers; until that step, `RDCUDEV logx` reads them.
- **The drivers it meets.**
  - `rdcuxhci.sys`: xHCI, every system of the Tree.
  - `rdcuehci.sys`: EHCI alone, on 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1 (`ehci.md`; its INF there names `PCI\CC_0C0320` alone, record 0052, section 4).
  - `rdcucm.sys`: Thunderbolt and USB4 controllers.
- **What the reader assumes.** The Tree now has xHCI-specific log and snapshot paths: it marks `rdcuxhci`'s controllers by their service (`Ours`, `rdcutree.c`, `ctrl_add`) and reads their own formats. The reader this section adds goes by section kind and takes the controller's type from the identity section's word 0 (`RDCU_LOG_CORE_*`), so a UHCI or OHCI controller of `rdcuehci.sys` reads the same as an EHCI.

### 9.2 The log: one request, one report section

The request is `IOCTL_RDCU_LOGX` (section 2) on each driver's own device.

- **`rdcuxhci.sys`.** Its answer holds the controller's identity, log state, counters and notes.
- **`rdcuehci.sys`.** Its answer holds the image's text ring, the export's counts and the controller's identity, whatever the controller's type.
- **One way of reading.** The Tree opens the controller's door, as it does for its other requests, and sends the request with a 64-byte buffer, then with `NeededBytes` and 4 KB more, as `RDCUDEV logx` does.
- **The pure half.** A new file, `src/tree/rdcu_tr_lgx.c` and `.h` (not an arrived file), reads the image: `tr_lgx_parse`, then `tr_lgx_text`. It checks the header, walks the directory by the sizes the image gives, marks a section that lies outside the answer and passes over a kind it does not know. It writes the "Driver log" text from the sections in the directory's order:
  1. the identity: the core's type, PCI ID, running or failed, and the level the driver applied where the identity gives one (its words 6 to 8, the ladder's rung, shown on the scale of section 9.3 by `RDCU_LVL_FROM_LADDER`). The xHCI core gives them. The EHCI, UHCI and OHCI cores write `RDCU_LOG_IDENT_NONE` there at `rdcuehci.sys`'s pin (`UsbCtlLogPart`, `rdcuctl.c`, core `e83c301f` and `4fc6603c`); rdc-usb-core's record 0072 (its question 1471, built on its branch `wt/coresnap`, not at the pin yet) makes word 6 the image's applied `UsbDebugLevel`, word 7 the value the controller's start was given and word 8 0, which the same macro shows on the scale, since the shared layer's levels 0, 3 and 4 are the scale's 0, 1 and 2 as the ladder's rungs are. Until then no applied level is shown for those cores; a level read from the registry cannot stand in for it, since the controller started last sets the image's level;
  2. the export's counts (the text ring's size, its records, those given up and refused), which are the export's own, not the controller's;
  3. the controller's nonzero counters, by the names in `rdcu_tr_hcctr.h`, where the section is the xHCI counter block. The EHCI, UHCI and OHCI cores give none at the pin; record 0072 gives them a section of kind 8, `CTL_COUNTERS` (17 words, `RDCU_CTLC_*`), and one of kind 10, `CTL_PORTS` (each root port's register, the status the poll last saw and its failed attempts), which the reader is to name when the pin moves to them;
  4. the text or notes lines, oldest first, with what the section's flags say (`RDCU_LGX_S_OFF`: nothing is recorded at this level; `_BUSY`; `_CUT`; `_CUT_BY_MAX`; `_EMITTED`).

  To be host-tested in a new suite, `test_trlgx`, with altered copies.
- **The node.** A "Driver log (rdcuehci)" item goes under every controller whose service is `rdcuehci` (a new `UCTRL` field `Drv`, `TR_DRV_XHCI`, `TR_DRV_EHCI` or `TR_DRV_OTHER`, set in `ctrl_add` beside `Ours`, which keeps its meaning: `rdcuxhci`'s own requests). `rdcuxhci`'s "Driver log (rdcuxhci)" asks `IOCTL_RDCU_LOGX` first. A driver from before it answers `ERROR_INVALID_FUNCTION`, and the Tree then reads as it does now: the query, then the pass-through door. Its text then keeps today's form (question 1635).
- **The shared text ring.** `rdcuehci.sys`'s ring is the image's, one for all its controllers (question 1616), and every controller's answer carries it whole. The report prints the lines once, under the first `rdcuehci` controller, and each later one's item says that the lines are the same driver's and shown under that controller. Its identity and counts are printed for each (question 1636).
- **The report.** Save Report already writes each item's details. The new item brings `rdcuehci`'s log into it with no other change. Each driver's "Driver log" text begins with the driver's name and gives the level, the counters and the lines; the export's text (`tr_lgx_text`: the controller, the level where the identity gives it, the counts, the counters, the lines) and the connection manager's (`tr_qlog_text`: recording, counters, log) still differ in their headings, and the export's text leaves the xHCI log state section out. One set of headings for the three is a later step, with `rdcucm.sys`'s answer of the request.
- **`rdcucm.sys`.** It does not answer `IOCTL_RDCU_LOGX` in this step: its log cannot be put into the image whole with the kinds the image has (question 1637).
  - It is not a host of rdc-usb-core's contract. It links none of `RdcuLogExport`'s services and has no `RDCU_CTL`.
  - Its log is xHCI98's ring (`src/wdm/xhci_log.c` built by path), with a counters text and a state (the level applied and read, recording, withheld values, the head of the first connection) that no kind of the image carries. Kinds 3 to 7 are the controllers', and the kinds are rdc-usb-core's to give (`rdcuhost.h`).
  - The text alone would fit kind 1. Its counters and state need a kind of rdc-usb-core's for a host's own counters and state: rdc-usb-core's record 0072 gives it, kind 9, `HOST_STATE` (words of the host's own layout, the entry's `Version` that layout's), on its branch `wt/coresnap`, not in a merged core yet.
  - Until that kind is in the core this repository pins, the Tree reads `CM_QL_IOCTL` as now, its level shown on the scale of section 9.3. Then `rdcucm.sys` answers `IOCTL_RDCU_LOGX` on its query device, its ring as kind 1 and its counters and state as kind 9, with `CM_QL_IOCTL` kept answering for the older Tree (a later step of this section).
- **Shipped interfaces that stay.** `IOCTL_RDCU_QUERY`, the pass-through door and `CM_QL_IOCTL` all keep answering. `RDCUDEV` and the connection manager's tools read them unchanged.

### 9.3 The logging scale: one table

- **The table.** The scale is written once, in `src/include/rdculvl.h` (constants and one table, no DDK type), which the three drivers, the installer, the Tree and the host tests include:

  | Level | Name | What it holds | `rdcuxhci.sys` and `rdcucm.sys` ladder | shared layer (`UsbDebugLevel`) |
  |---|---|---|---|---|
  | 0 | off | nothing | 0 | 0 |
  | 1 | normal (default) | the log, counters, port status change events, the snapshot's PORTSC table | 3 | 3 (`LOG_DBG`) |
  | 2 | diagnostic | adds kernel memory addresses, for maintainers | 4 | 4 (`LOG_TRACE`) |

- **Changing the scale.** The two ladder columns are `RDCU_LVL_TABLE_XHCI` and `RDCU_LVL_TABLE_USB`; a change of what a level holds is a change of that table alone.
- **Addresses** (maintainers: physical hardware addresses at level 1, kernel memory pointers at level 2 alone). The records of a BAR, a chipset base or a physical DMA address are plain records, served at level 1 with the log: `rdcuxhci.sys`'s `start.bar`, `pirq.rcba`, `noroute.rcba` and `evt.ring.pa`, the event ring's physical address (`rdcu_hcd_ctl.c`), `rdcucm.sys`'s `cm.live.bar-changed` and `u4.recover.bar-changed` (`rdcu_cm_nhi.c`), the first of which leaves the connection manager's list of labels withheld below level 2 (`rdcu_cm_query.c`). Kept at level 2: `rdcucm.sys`'s devnode handles and PDO pointers, kernel memory pointers (maintainers: a physical DMA address is no kernel pointer and is at level 1). The xHCI core's own address records (`xhci_log.c`) are rdc-usb-core's, unchanged here. Every other gate of the drivers compares the ladder's rung, which the table sets: the UAS URB notes at rung 3 (`rdcu_hcd_io.c`), the query's counters, ring and address flags (`rdcu_qry.c`), the connection manager's withholding below rung 4 (`rdcu_cm_query.c`, `rdcu_cm_log.c`), so each falls on the level the decision names with no change.
- **The snapshot's own text.** `/snapshot` and its `.TXT` name the level by the driver's internal rung, 0 to 4, as the driver's header records it; its help now says that rung 3 is level 1 and rung 4 level 2 (`rdcu_tr_snap.c`). Their decoding is the later step of section 9.4.
- **A stored value.** It is read on the scale as it is, and a value above 2 as 2 (`RDCU_LVL_FROM_STORED`): no value of an earlier scale exists, since no release has been published (question 1638, decided by the maintainers). `RDCU_LVL_FROM_LADDER` shows a ladder rung a driver reports (its identity's words 6 to 8) on the scale: 0 as 0, 1 to 3 as 1, 4 as 2.
- **The defaults.** The default is 1 wherever one is written:
  - the INFs (`HKR,,RdcUsbLogVerbosity,0x00010003,1` and the connection manager's line), with `FLG_ADDREG_NOCLOBBER` kept;
  - the installer's settings table;
  - the settings pages;
  - the check-settings lists;
  - each driver's default when no value is there;
  - rdc-usb-dos's help text.
- **How each driver reads it, the same way.** `RdcUsbLogVerbosity` (`RdcUsbCmLogVerbosity` for `rdcucm.sys`) is read first from `HKLM\System\CurrentControlSet\Services\RdcUsb` and then from the device's driver key, as `rdcuxhci.sys` and `rdcucm.sys` read it now. Then the value is mapped by the table.
- **`rdcuehci.sys`'s change.** It reads `RdcUsbLogVerbosity` that way, in place of `RdcUsbDebugLevel`, which it reads no longer (questions 1638 and 1639). Its host answers the core's `RDCU_SET_DEBUG_LEVEL` with the level's `UsbDebugLevel` from the table. Its other settings keep their order. Its level stays one for the image, as the shared layer's `UsbDebugLevel` is: the controller started last sets it (`settings-ehci.md`).
- **Port status change events.** At level 1, one line per connect, disconnect, reset, speed change or enable change, logged when the change happens. The EHCI, UHCI and OHCI cores do not log that set now: the lines a root port's connection and its reset and speed already have are at `LOG_TRACE` (`src/common/usbenum.c`, "port %d connected" and "port %d reset: %d speed %u", core `e83c301f`), a device's removal at `LOG_INFO`, and the complete set, once per change at `LOG_DBG`, is not written. A search of `hcehci.c`, `hcuhci.c`, `hcohci.c` and `src/common` at `e83c301f` found:

  | Level | Lines |
  |---|---|
  | `LOG_ERR` | 82 |
  | `LOG_INFO` | 30 |
  | `LOG_DBG` | 1 (a port handed to its companion) |
  | `LOG_TRACE` | 4 |

  None of them is a per-poll line (an inference from the search, not read in a guest). Adding the events to the three cores, reconciled with the existing `LOG_TRACE` lines, is rdc-usb-core's work, asked of it (question 1640). For `rdcuxhci.sys` and `rdcucm.sys`, level 1 maps to the ladder's 3, which holds everything their level 3 holds now. Whether a ladder level of 3 or below records a line per poll is read from the core's and the connection manager's note sites before the code step; a per-poll line found is reported, not changed here.
- **The Tree's dialog.** "Logging level..." has one row per driver: `rdcuxhci`, `rdcuehci`, `rdcucm`. Each row has the same three choices, read and written the same way: Set writes the machine-wide value where one is set, else each device's driver key, through the elevated `/setlevel` on NT. `tr_level_arg` takes `rdcuehci=<n>` beside the other two, `<n>` 0 to 2 (question 1641). A machine-wide `RdcUsbLogVerbosity` couples the `rdcuxhci` and `rdcuehci` rows: both read it, both rows show it as the value in force, and the window's note says that a machine-wide value sets both drivers. Each row changes one driver alone only where no machine-wide value is set.

### 9.4 The snapshot: one door, one naming scheme

The scheme is written here once, against rdc-usb-core's record 0072 (on its branch `wt/coresnap`, its design at `9ab4e0c2`). Its code is a later step: it waits for that record's core step to be in the core this repository pins. At core `6064ddd1`, at `rdcuehci.sys`'s earlier pin `e83c301f` and at the pin now, `4fc6603c`, the EHCI, UHCI and OHCI cores' `CtlSnapshot` answers `RDCU_E_NOT_SUPPLIED` with nothing written (`hcehci.c` line 4413, `hcuhci.c` 2007, `hcohci.c` 2691).

- **The image.** Record 0072's, from `RdcuCtlSnapshot`: a header of 12 words (`RDCU_SNAPH_*`: the magic `RDSN`, its version, 48 header bytes, the bytes written, the bytes a whole image takes, the core, the body's version, the flags (cut at the room given; registers not read), the counter block's offset and words, the contract version, the clock); for xHCI the counter block `XHCIHC_COUNTERS` whole as the body; for UHCI, OHCI and EHCI a head of offsets and counts, then the state, the 17 counters, the registers, the ports (three words each), the schedule's heads, the devices and the pipes. A reader asks with 48 bytes, then with the whole image's size. The image holds no kernel memory address.
- **The door.** `IOCTL_RDCU_SNAPX`, `CTL_CODE(FILE_DEVICE_UNKNOWN, 0xA4D, METHOD_BUFFERED, FILE_ANY_ACCESS)`, `00222934h`, the function after `0xA4C` (question 1642), on the controller device of `rdcuxhci.sys` and `rdcuehci.sys` and on the query device of `rdcucm.sys`.
  - **The shape.** The connection manager's window shape (`rdcu_cm_snap.h`): input none or one word, the offset into the image. Output: as much of the image from that offset as fits, at most 60 KB a window, the image's own header first in the window at offset 0, so a reader learns the size from the first window.
  - **What each driver serves.** `rdcuxhci.sys` and `rdcuehci.sys` the image `RdcuCtlSnapshot` copies, at every level from 1 (the image holds no kernel memory address). `rdcucm.sys` its `CM_QS` image as it serves it now, its own header naming it.
  - **Shipped requests that stay.** `rdcuxhci.sys`'s pass-through door and `CM_QS_IOCTL` keep answering, so `/snapshot`, `/dump`, `/probe` and the connection manager's tools read as before.
- **The raw extension image.** The maintainers' decision: the raw image, with its kernel memory pointers, is served or exported at level 2 alone, and the fields of it a report needs are written as text at level 1. Built: the pass-through door serves the extension region only at `XHCI_LOG_VERBOSITY_FULL` (rung 4, level 2); below it the region answers `XHCI_SNAPSHOT_S_BAD_REGION`. The Tree then writes no `.BIN` (`.Bk` in Save Snapshot) and says that the raw image is saved at level 2 only. `IOCTL_RDCU_QUERY` version 4 has a 96-byte header, keeping all earlier header offsets, with the decoded fields part's offset at byte 88 and its byte count at 92. Its little-endian words begin with version 1 and the word count. At every rung from 1 it serves `EventCounts[0..7]` (TRB types 32 to 39), `PortEventsMapped`, `PortEventsUnmapped`, `PortEventChanges`, `RootHubInvalidatesOwed`, `RootHubInvalidates`, `RootHubInvalidatesGated`, `LastPortEventId`; `Tol.Stats.Tolerance`, `CapMode`, `AvgTrbMode`, `CapApplied`, `Contained`, `Tol.Unreadable`, `Tol.Clock`, all six `Tol.Obs` words, `Tol.Window.Count`, its three stamps and `Refused`, all three `Tol.Dead` words; `ImodStatus`, `ImodRequested`, `ImodInterval`, `ImodReadback`, `RemovedDoorbells` and `RemovedErdp`. The query copies these under the controller lock, with no pointer or physical DMA address. The Tree accepts query versions 1 to 4 and bounds-checks the new part. Its snapshot text reads the query and writes these words as a Decoded state block, named and decimal, omitting zero words with their count; no extension offset table is needed. Holds keep preferring `XHH_IOCTL` with the existing fallback. Host tests cover the builder, earlier header offsets, versions 1 to 4, the fields part's bounds and its text.
- **The files.** There is one count k across every controller and connection manager a snapshot takes: the USB controllers in the tree's order, then the Thunderbolt and USB4 controllers; 0 to 9, then A to Z (question 1643). There is one letter for what the file holds:

  | File | What it holds | Written for |
  |---|---|---|
  | `NAME.Dk` | the device report | every USB controller |
  | `NAME.Tk` | the snapshot as text | every controller and connection manager |
  | `NAME.Bk` | the raw image, for the maintainer | every controller and connection manager; the extension image at level 2 alone |
  | `NAME.Pk` | the raw port registers | where the image holds them |

  `NAME.CTn` and `NAME.CBn` become `NAME.Tk` and `NAME.Bk`. Each `.Tk` begins with a line naming the controller, its driver, its type and its door, so the files need no index. This is the one table `usb-tree.md` gives, in place of its two lists.
- **The report.** It ends with each `.Tk`'s text, for every controller and connection manager.
- **The steps**, each after this one:
  1. `src/include/rdcusnapx.h`, the door's code and the window's words; `rdcuxhci.sys` and `rdcucm.sys` answering it from what they serve now; the Tree's reader and the naming scheme, with the table in `usb-tree.md`. It waits for record 0072's names in the pinned core (`RDCU_SNAP*` in `rdcuhost.h`).
  2. `rdcuehci.sys`'s door on record 0072's `CtlSnapshot`, and the log reader naming kinds 8 and 10.
  3. The Tree's text of the UHCI, OHCI and EHCI bodies, and the decoded fields of the extension image at level 1, the raw image at level 2 alone.
  4. `rdcucm.sys`'s answer of `IOCTL_RDCU_LOGX` with kinds 1 and 9 (section 9.2).

### 9.5 rdc-usb-dos's tree tools (release 2)

The whole of rdc-usb-dos's release is release 2 (maintainers), and so is this section: it is designed here so that the names and file formats are shared, and is coded in rdc-usb-dos after the Windows side's steps, as release-2 work (its questions are rdc-usb-dos questions 1018 to 1025, recorded there with that step).

The target (maintainers): the Windows 3.x tool, `RDCUTR16.EXE`, has the Windows Tree's features, and the DOS tool, `RDCUTRDO.EXE`, has them where a text tool can, with the same menu names and wording where the Win16 window allows:

1. a "Driver log" item for each controller, read through `RDCU_FN_LOGX` (`0042h`, rdc-usb-dos's `wt/logdoord`) by the pure reader of section 9.2 brought across, with the same headings;
2. the logging level shown and set on the scale of section 9.3: `RDCU_OPT_DEBUG` and the `/D` switch take it (DOS driver work), `RDCUTR16.EXE` sets it through `RDCU_FN_SETOPT`, the help text says `1` is the default;
3. Save Snapshot with the file scheme of section 9.4 (D, T, B and P per controller k), through a new DOS function code over record 0072's `RdcuCtlSnapshot`;
4. Save Report with the same sections: the versions, the settings, the levels, the controllers, the devices, each controller's log, the snapshot's text, the Thunderbolt and USB4 view and the connection manager's state;
5. a quick save;
6. the same menu names and wording.

The gaps were read at rdc-usb-dos `dev` `73325d2c`: `RDCUTR16.EXE` and `RDCUTRDO.EXE` report every controller type alike (the list `RDCU_FN_HCS`, the details `tl_detail_hc`), with one image-wide log (`RDCU_FN_LOG`), no level, no snapshot and no settings in the report; `wt/logdoord` had no commits of its own.

In 386 enhanced mode `RDCUTR16.EXE` shows the driver's status alone today: Windows has the controllers there, and the enhanced-mode driver, `RDCUENH.386`, is release 2 as well. Through the interfaces that exist, the status answer (`RDCU_FN_INFO`) is read there; the controllers' list, the log, the level, the snapshot, the report's controller and device sections and the quick save each need the controllers, so in enhanced mode they wait for `RDCUENH.386` (inferred from `rdcutree.c`'s `away` path, which reads `RDCU_FN_INFO` and `RDCU_FN_HCS` alone and leaves the rest; not read in a guest).

### 9.6 Files

- **The log (section 9.2).**
  - `src/tree/rdcu_tr_lgx.c` and `.h`, new (`tr_lgx_parse`, `tr_lgx_text`), and `scripts/build-tree.ps1`'s list of units;
  - `src/tree/rdcutree.c` (`UCTRL.Drv`, `ctrl_add`, `log_node_add`, `lgx_get`, `lgx_failed`, `log_ehci`, `log_hcd`, `details_log`);
  - `tests/host/test_trlgx.c`, new, and its row in `tests/run-host-tests.ps1`.
- **The scale (section 9.3).**
  - `src/include/rdculvl.h`, new;
  - `src/wdm/rdcu_hcd_ctl.c` (the read and the map; `start.bar`, `pirq.rcba` and `noroute.rcba` plain records);
  - `src/wdm/cm/rdcu_cm_log.c` (`CmLogApply`: the map), `rdcu_cm_nhi.c` (the two BAR records plain), `rdcu_cm_query.c` (the BAR's label out of the withheld list);
  - `src/wdm/ehci/rdcu_ehci_pure.h` and `.c` (the name list, `RdcuEhciDebugLevel`, the answer of `RdcUsbDebugLevel` and of the start's table) and `rdcu_ehci_os.c` (the read, the key for every controller first), `scripts/build-ehci.ps1` (the table staged);
  - the INFs `src/wdm/rdcuxhci.inf`, `rdcuxhci-amd64.inf`, `rdcuxhcw.inf`, `src/wdm/cm/rdcucm.inf`, `rdcucm-amd64.inf`, `rdcucmw.inf`, `src/wdm/ehci/rdcuehci.inf` and `rdcuehcw.inf`: the default 1, and `RdcUsbLogVerbosity` in place of `RdcUsbDebugLevel` in the last two;
  - `src/installer/rdcu_inst_core.c` (the two values' rows on the scale);
  - `src/tree/rdcu_tr_core.c` and `.h` (`TR_LV_*`, three drivers, the texts, `/setlevel`), `rdcutree.c` (the window's three rows, the right click, the self-test), `rdcu_tr_res.h` and `rdcutree.rc` (the window), `rdcu_tr_snap.c` (the help), `README.TXT`;
  - `scripts/settings/exemptions.allow` (`RdcUsbDebugLevel`, the core's name the host answers);
  - the host tests `test_tr.c`, `test_trlog.c`, `test_cm_query.c`, `test_ehci.c` and `test_ntinst.c`.
- **The arrival lists.** The regions of the arrived files changed by hand, each with its reason, in this branch's fragments of `scripts/arrival-installer/permitted-differences.json` and `scripts/arrival-wdm/permitted-differences.json` (two INF line rules among them), and those that merged an earlier region in place in the shared lists; the arrival rows refreshed in the fragments of the `ARRIVAL.tsv` files.
- **The documents.** `docs/using/usb-tree.md`, `ehci.md`, `settings.md`, `settings-ehci.md`, `troubleshooting.md` and `release-notes.md`.
- **rdc-usb-dos (section 9.5, release 2).** `src/include/rdcuapi.h`, the driver's option code, `src/wintools/rdcutree.c` and `rdcutrls.c`, `src/dostools/rdcuinfo.c`, `docs/using/dos-tool.md` and `manual.txt`.

### 9.7 How it is tested

- **Host suites.** `test_trlgx` holds the image reader and its text: every refusal (short, another magic, version, header or entry size, a directory past the total or inside the header, a total below the header), the header alone and the second ask, a section outside the answer or inside the directory, each kind, an unknown kind passed over, the flags, the shared ring shown once; and the scale's table, the stored value's clamp, the ladder's rungs on the scale. `test_tr` holds the levels' texts, the three drivers, the reading of a value, its line, the levels' block, `/setlevel` with `rdcuehci=`. `test_ehci` holds the level's row, `RdcUsbDebugLevel` answered from it and the start's table. `test_cm_query` and `test_trlog` hold the BAR served and the devnode handles withheld. `test_ntinst` holds `rdcuehcw.inf`'s `RdcUsbLogVerbosity` 1.
- **Altered copies.** Copies of `rdcu_tr_lgx.c`, each failing `test_trlgx` (`docs/testing/tree-every-driver.md`).
- **Builds and checks.** The Tree and the three drivers are built in a LOCALHEAVY slot, then `check-imports`, both arrival checks, `check-settings`, `check-text` and `check-lists` are run (`docs/testing/tree-every-driver.md`).
- **Guest readings.** Not read in a guest. The planned readings are listed for the release's final round: the Tree's "Driver log (rdcuehci)" on 98 SE and XP with `rdcuehci.sys`, and each driver's level at 0, 1 and 2.

### 9.8 Questions

Roadmap questions 1635 to 1643, decided as section 8's are, by the recommended option under the maintainers' standing instruction (as question 1613 quotes it), where an independent review agreed with it; 1638 was decided by the maintainers. 1644 to 1654 are reserved, with no options yet.

- **1635, the xHCI log's request.** (a) `IOCTL_RDCU_LOGX` first, the query and the pass-through door for a driver before it; (b) `rdcuxhci`'s item left on the query, the request for `rdcuehci` alone. Recommended: (a): one request for every driver is the maintainers' decision, and a driver before it still reads.
- **1636, `rdcuehci.sys`'s one ring in the report.** (a) The lines once, under the first controller, the others' items saying so, each controller's identity and counts printed; (b) the lines under every controller. Recommended: (a): the ring is the image's, and (b) repeats it as many times as there are controllers.
- **1637, `rdcucm.sys` and the request.** (a) The request once rdc-usb-core gives a kind for a host's own counters and state, `CM_QL_IOCTL` kept; until then `CM_QL_IOCTL` read and written under the same headings; (b) the request now with its ring as kind 1 alone, its counters and state left on `CM_QL_IOCTL`; (c) a kind of this repository's own in the image. Recommended: (a): the image's kinds are rdc-usb-core's, (b) splits one log across two requests, and (c) writes a contract number outside the core.
- **1638, a stored 2.** Decided by the maintainers: "There is no older value as this project has not been released yet. This is a new installation." A stored value is read on the scale as it is, above 2 as 2; nothing is mapped from an earlier scale, no marker is written, and `rdcuehci.sys` reads no `RdcUsbDebugLevel`. The options were: (a) read as the new scale, 3 and 4 as old values; (b) the installer rewriting a stored 2 to 1 at an upgrade; (c) a new value name; (d) a marker of the scale beside the value. The independent review had disagreed with (a), the option first proposed, and proposed (d); the maintainers' answer takes neither.
- **1639, how `rdcuehci.sys` reads its level.** (a) `RdcUsbLogVerbosity`, the machine-wide key first and then the driver key, as the other two read it; (b) `RdcUsbLogVerbosity` in its own settings' order, the driver key first. Recommended: (a): one way of reading for the three is the maintainers' decision, and the Tree's dialog writes one rule.
- **1640, the port status change events of the EHCI, UHCI and OHCI cores.** (a) Asked of rdc-usb-core, each core's line per change at its `LOG_DBG`; (b) logged by `rdcuehci.sys` from its root hub's port answers. Recommended: (a): the port's change is the core's knowledge, and rdc-usb-dos's driver gets the same lines.
- **1641, the dialog's third row.** (a) One row per driver with the same three choices, `/setlevel` taking `rdcuehci=<n>`; (b) one level for every driver. Recommended: (a): each driver's value is its own where no machine-wide value is set, and a problem report may ask one driver's level alone; a machine-wide `RdcUsbLogVerbosity` couples the `rdcuxhci` and `rdcuehci` rows, as section 9.3 says.
- **1642, the snapshot's request.** (a) One code, `0xA4D`, on every driver, the connection manager's window shape, the shipped snapshot requests kept; (b) each driver's own request, as now. Recommended: (a): one door is the maintainers' decision, and the window shape already serves an image larger than one buffer.
- **1643, the snapshot's file names.** (a) One count k across every controller and connection manager, one letter for what a file holds, each `.Tk` naming its controller; (b) a letter for the type in the extension (`.TXk`, `.TEk`, `.TCk`), k each driver's door number. Recommended: (a): it keeps today's extension forms and needs one table, though a suffix may change, since k becomes the capture's own count, not the driver's door number (today a sole xHCI controller at `HCD2` writes `.T2`; under (a) it writes `.T0`); (b) spends the extension's three characters on a type the text already names.
