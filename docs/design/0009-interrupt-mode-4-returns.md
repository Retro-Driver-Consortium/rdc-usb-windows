# 0009 - The message-signalled interrupt on Windows 2000 and XP returns: interrupt mode 4, on msi4nt

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the return of interrupt mode 4.** The maintainers chose to return and retain mode 4 (roadmap question 78). Their other answers are quoted where they apply (questions 79, 94 and 95). Section 12 records the other choices and their options.

**Roadmap:** question 78 (maintainers: "Bring it back now as xhci98 has it. ONce msi4nt has first relesae, we reevaluate"), which stands in place of the first part of question 18 for now; question 79 (maintainers: "Tracked copy with provenance, as xHCI98"); question 94 (maintainers: "Today's MSI4NT main"), the header's commit, stepped to msi4nt 1.0.0 under question 270 (section 4); question 95 (maintainers: "As xHCI98 everywhere"), a `4` where mode 4 does not run; tasks 6.1 (event delivery) and 11.29 (the installer and the USB Tree adapted); questions 31 and 39, which the narrowing had raised. It leaves the connection manager's part (`RdcUsbCmRingInterrupt` `2`, question 39) to the connection manager's arrival (Phase 9), and any step to a newer msi4nt header to a later record (section 4).

**What it was written from.**

- This repository at `a6499c3` (`dev`): design record 0001, section 7.1 (what was not carried, file by file) and section 7, changes 8 and 9; design record 0002, section 4.3 and its change set 1; `scripts/arrival-wdm` and `scripts/arrival-installer` with their plans and permitted differences; `docs/using/settings.md`; `docs/legal-provenance.md`.
- xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`: `src/msi4nt.h`, `src/hcd_msg4.c`, `src/hcd_msgnt.c`, `src/xhci_msg4.c`, `src/xhci_msg4.h`, the mode-4 regions of the `hcd_*` files, `src/sources`, the two INFs, `xhciinst/inst_core.c`, the files of `xhcitr/`, `test/test_msg4.c`; its design record 15 (`docs/contributing/design/15-polled-event-delivery.md`), sections 4.5 to 4.5.22; its `docs/using/tuning.md`; its `docs/contributing/legal-provenance.md`, section 2a, the row of `src/msi4nt.h`; its `docs/contributing/source-files.md`.
- msi4nt, https://github.com/Retro-Driver-Consortium/rdc-lib-msi4nt (the maintainers' own project), at its local `main`, commit `bb628809d12d9411af5cc492aa55f29cdb933794`, and at commit `b93417fc5bd4f4b0fc2739e6d41baaa28c113e28` (section 2): `src/include/msi4nt.h`, `LICENSE`, `LICENSE-MIT`, `README.md`, `docs/using/api.md`, `docs/using/integration.md`.
- rdc-usb-core at `fdc97bdcba3fe4500d354361dd5d56aad4db9045`, the commit `src/wdm/core.commit` names: `candidate/xhci98`, read only.

## 1. What this record settles, and what it leaves open

Settled by the maintainers: the feature returns as xHCI98 3.6.0.0 has it, and is looked at again at msi4nt's first release (question 78); the header is a tracked copy with its provenance recorded (question 79).

The first implementation's choices (section 12): which commit of msi4nt the tracked copy is taken at (Q1); where the copy lies and under what name (Q2); what a `4` does on Windows 98 SE and ME and on Vista and later, where the earlier decision "Treated as automatic" and "as xhci98 has it" differ (Q3); where `HcdMsgNtFindRoutine` lies now that its file returns (Q4); the user-visible wording (Q5; inventoried wording approved in roadmap question 30); the connection manager's value `2` (Q6); the host suite of the pure half (Q7).

## 2. How xHCI98 3.6.0.0 carries it

Read at `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

| Fact | Where it is read |
|---|---|
| The header is a tracked file, `src/msi4nt.h`, 7,647 lines, beside the driver's own sources; "never edited here; a new copy comes from that repository with its row updated" | `docs/contributing/source-files.md`, the row of `msi4nt.h` |
| Its git blob is `bc9238288f5f48800564997ba8fac49606418641`, which is also the blob of `src/include/msi4nt.h` at msi4nt's commit `b93417fc5bd4f4b0fc2739e6d41baaa28c113e28` ("Attach mode reserved: ..."): the two are the same bytes. With LF line endings its SHA-256 is `74f1afce5a7b51c8b74d3cfbb4d0613c772d03a1687f52020367804bc251467b`; with CRLF, as xHCI98's working tree and this repository's hold it, `f2b6b8f9d855cb887cca73a6483a054bc9eef3f0c0bfd0692bbf7263a74ac54b`. xHCI98's provenance row gives the same two hashes and names the copy "version 1, before its publication, with its end call `MsgIrqUninitialize`" | `git rev-parse 044021d0:src/msi4nt.h` in xHCI98; `git rev-parse b93417fc:src/include/msi4nt.h` in msi4nt; xHCI98's `legal-provenance.md`, section 2a |
| The header's own notices: `/* SPDX-License-Identifier: MIT */`, `/* Copyright (c) 2026 Yeo Kheng Meng */`; `MSI4NT_VERSION` is `1`; every image that compiles the implementation carries the string `MSI4NT_SIGNATURE`, "msi4nt 1 (c) 2026 Yeo Kheng Meng" | the file's first 30 lines |
| It is compiled into the bus driver once, in `src/hcd_msgnt.c`, which defines before the include `MSI4NT_HOSTED` (the library's services come from a table the driver gives it), `MSI4NT_NO_NATIVE` (no path to Vista's own `IoConnectInterruptEx`: xHCI98 keeps its own), `MSI4NT_ISA_LINE` (the claim of a spare ISA interrupt) and `MSI4NT_IMPLEMENTATION`. No build flag in `src/sources` and no compiler option names it: the three files `xhci_msg4.c`, `hcd_msg4.c` and `hcd_msgnt.c` are three lines of `SOURCES`, in both flavours and on both architectures | `src/hcd_msgnt.c` lines 28 to 32; `src/sources` |
| The same header is compiled a second time into the connection manager, `src/cm/cm_rirqnt.c`, for `XhciCmRingInterrupt` `2` | `src/cm/cm_rirqnt.c`; not part of this record |
| The files: `hcd_msgnt.c` (864 lines, the seam to the library: its host table, the claim and its pools, the connect, the re-arm, the disconnect with the absence proof or the quarantine, the library's end at the unload, and `HcdMsgNtFindRoutine`), `hcd_msg4.c` (991 lines, the lifetime: the refusal table, the connection at the start, the No Op by interrupt, release, D3 and D0, the lost connection's watchdog, the record `XhciMode4Refusal`), `xhci_msg4.c` and `xhci_msg4.h` (495 and 324 lines, the pure half: the decision from the values, the IRQ choice, the walk of a resource list), and the regions in twelve other files that design record 0001, section 7.1 lists | the files' head comments |
| The feature is off unless asked for: `XhciInterruptMode` is written `0` by both INFs, automatic never chooses `4`, and `tuning.md` calls `4` and each value that goes with it "an unsupported test feature" | `src/xhci98.inf`, `src/xhci98-amd64.inf`; design record 15, section 4.5.1, decision 1; `docs/using/tuning.md` |
| It has no fallback: a connection refused fails the controller's start (Code 10) and a connection lost while running fails the controller | design record 15, section 4.5.1, decision 2 |
| Where it runs: 2000, XP, Server 2003 and XP x64 (NT 5.x). On 98 SE and ME a `4` runs as `0`, mapped before the decision (`hcd_ctl.c`), with no line in the log. On Vista and later a `4` fails the start, reason 22 (`XHCI_POLL_R_MSG4_NO_SYSTEM`, set by `XhciMsg4Decide` in `xhci_msg4.c`) | `src/hcd_ctl.c` lines 2813 to 2820; `src/xhci_msg4.c` line 48; `src/xhci_poll.h` |
| The settings, each a `DWORD` of the controller's key: `XhciMsiStrategy` (`0` a spare interrupt claimed, `1` the controller's own line borrowed), `XhciMsiIsaIrq`, `XhciMsiShare` (written `8`), and on the 32-bit image alone `XhciMsiPools`, `XhciMsiInputFirst`, `XhciMsiInputLast`, `XhciMsiInputBudget`; the x86 INF writes all seven in both its registry sections, the amd64 INF the first three. The driver writes `XhciMode4Refusal` itself, a `REG_BINARY` in the controller's driver key. The test build reads `XhciQemuMsg4Fail` | the INFs; `src/hcd_ctl.c` lines 207 to 216 and 2671 to 2763; `src/hcd_msg4.c` |
| Strategy 1 is "the user's assertion that the line is private, with this driver's veto when it sees another device on the interrupt": section 7 | design record 15, sections 4.5.1 (decision 3) and 4.5.3 |

The quiet step (design record 15 section 4.5.3) takes its window from the mapped BAR before the contract's start sets ResourceBase and IoSpaceLength; a host suite checks the window and its invalid inputs, with the refusal policy unchanged.

## 3. What returns, and what stays cut

"As xHCI98 has it" is read here as: every line of xHCI98 3.6.0.0 that the narrowing removed from the bus driver, its INFs, the installer and the USB Tree comes back as that commit has it, under this project's names, and nothing is added to it.

| Part | State before | Now |
|---|---|---|
| `msi4nt.h` | neither vendored nor fetched | a tracked copy, `src/wdm/msi4nt.h` (section 4) |
| `hcd_msgnt.c`, `hcd_msg4.c` | not carried, but for `HcdMsgNtFindRoutine` and its lock, which had moved into `rdcu_hcd_msi86.c` | arrive as `src/wdm/rdcu_hcd_msgnt.c` and `src/wdm/rdcu_hcd_msg4.c`; `HcdMsgNtFindRoutine`, its lock and the full `HcdMsgNtInit` are in `rdcu_hcd_msgnt.c` again, and the copy in `rdcu_hcd_msi86.c` goes (Q4) |
| `xhci_msg4.c`, `xhci_msg4.h` | not carried | arrive as `src/wdm/rdcu_msg4.c` and `src/wdm/rdcu_msg4.h`, as the other Windows-side `xhci_*` files placed here are named (`rdcu_usbdx.c`, `rdcu_silent.c`); rdc-usb-core's record 0006 already places their user here |
| The 79 permitted regions of twelve files that removed mode 4 (`hcd.h` 7, `hcd_ctl.c` 37, `hcd_dma.c` 1, `hcd_door.c` 3, `hcd_entry.c` 2, `hcd_inj.c` 3, `hcd_msi86.c` 4, `hcd_pnp.c` 8, `hcd_power.c` 6, `hcd_quirk.c` 1, `hcd_retry.c` 6, `hcd_svc.c` 1), changes 8 and 9 of design record 0001, section 7 | each a region of `scripts/arrival-wdm/permitted-differences.json` | the regions are removed from that file, so the arrival check compares those lines with xHCI98's again; the `Msg4` fields of `rdcu_hcd.h` are xHCI98's structures again, no longer reserved words (the layout is unchanged: the reserved words had their size) |
| The INFs' rows | dropped at arrival | `RdcUsbMsiStrategy`, `RdcUsbMsiIsaIrq`, `RdcUsbMsiShare` in both INFs, and `RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast`, `RdcUsbMsiInputBudget` in the 32-bit one, with xHCI98's values; `RdcUsbInterruptMode` stays written `0` |
| `sources` | three lines dropped | the three lines, renamed |
| Change 9 (maintainers: "Treated as automatic"; question 31 (i)): a `4` runs as `0` on every system with the log line `intr.mode4.auto` | in force | not in force while question 78 stands: on 2000, XP and XP x64 a `4` is mode 4; elsewhere it does what xHCI98 does (Q3). The constant `HCD_INTR_MODE_NOT_CARRIED` and the log line go with the regions |
| The core's side (`xhci_poll.c`, `xhci_init.c`'s quiet step, `xhci_evt.c`'s removal bar, `xhci_tol.c`, `xhci_retry.c`, `xhci_counters.h`, `xhci_inj.c`) | never removed from rdc-usb-core's candidate, which is unadapted | unchanged; nothing of rdc-usb-core changes and its pin does not move |
| The installer's and the USB Tree's mode-4 parts (design record 0002, change set 1) | removed as regions of `scripts/arrival-installer/permitted-differences.json` | return (section 8), but for what belongs to the connection manager's value `2` |
| The connection manager's `XhciCmRingInterrupt` `2`, with `cm/cm_rirqnt.c` | not arrived | stays as it is: the connection manager has not arrived, and question 78 was put and answered for the xHCI driver. Its rows in the installer and the Tree stay without the value `2` (Q6) |
| The host suite `test/test_msg4.c` | not carried | section 9 and Q7 |
| Windows 98 SE and ME | no message path in xHCI98 3.6.0.0 | none here |

## 4. The header

**Decided** (maintainers: "Tracked copy with provenance, as xHCI98"; question 79): the header is committed here at a named msi4nt commit, its notice kept, its source recorded in `docs/legal-provenance.md`, and a fresh clone builds with no other repository present.

**Which copy (Q1; first implementation): xHCI98's exact copy, msi4nt at `b93417fc5bd4f4b0fc2739e6d41baaa28c113e28`.** The two candidates and what each brings:

| | (a) The copy xHCI98 3.6.0.0 tracks: msi4nt `b93417fc` | (b) msi4nt's local `main`, `bb628809` |
|---|---|---|
| Size, SHA-256 (CRLF) | 7,647 lines, `f2b6b8f9d855cb887cca73a6483a054bc9eef3f0c0bfd0692bbf7263a74ac54b` | 8,491 lines, `513c9f0f7cb7f3fbf32afe3aea06ca518291090d17c1cfcb71eb27ca3d8a798f` |
| Distance | the commit itself | 185 commits later, 8 of them changing the header: 889 lines added, 45 removed |
| What changed in the header between them | - | the processor-bound work moved to a thread of the library's own (its design record 01, section 11), the kernel's connect and disconnect of an interrupt object made by that thread, a new status `MSGIRQ_STATUS_NO_THREAD` (15), the legacy build for NT 4.0 (`MSI4NT_LEGACY_NT`, `MSI4NT_NT4_DDK`) reworked, test-only macros added. `MSI4NT_VERSION` is `1` in both |
| What "as xHCI98 has it" means | exactly that: the code that calls the header and the header are the pair xHCI98 3.6.0.0 built, read and released | the calling code is xHCI98's and the library under it is not the one xHCI98 ran: `rdcu_hcd_msgnt.c` asserts the status numbers 10, 12, 13 and 14 it knows and maps the library's statuses 0 to 14 into its own record, so status 15 would need a place in the refusal record and in what the Tree prints, and the library's thread would be new behaviour in this driver, read by nobody in it |
| The arrival check | exact: the file is compared byte for byte with xHCI98's (line endings apart) | the header would not be xHCI98's, so its row would name msi4nt as its source and any change to the calling code would be a permitted region |
| What it costs later | a second step to a newer header, with its own record and readings, at msi4nt's first release, which is when the maintainers look again anyway | none then, more now |

This record takes (a), since the decision says "as xhci98 has it", since it makes the arrival comparison exact, and since msi4nt has no release yet; the step to a newer header is a later record's, with what it changes in the calling code set out there.

**Decided later** (maintainers: "Today's MSI4NT main"; roadmap question 94): the other option, msi4nt's `main`, taken at commit `31b6f7a65a69cc0de04620bef5ee33305bcdf368` (git blob `7db49b35f2d1f551976765c14fa01b1ecc687272`, SHA-256 `8be721186f58e998e21690b6f1a6ba9590f8c39019f79e98c49832ed4dbc5c4b` with CRLF), 214 commits after xHCI98's copy, 11 of them changing the header (988 lines added, 92 removed): besides what the table above lists, the re-arm checks the route again before it enables anything, and every connect checks that the vector and IRQL agree before it connects (a client's own line treated as a claimed one, refused with `MSGIRQ_STATUS_HAL_UNSUPPORTED`). What it changed here: the plan's row names msi4nt as its `origin`, with the blob and the SHA-256 pinned, and the arrival check holds the file to the pins with no other repository present (`scripts/arrival-wdm/README.md`); the calling code (`rdcu_hcd_msgnt.c`, `rdcu_msg4.c`) is xHCI98's unchanged: the host table is the same size, the six routines the later header finds by name (`PsCreateSystemThread`, `PsTerminateSystemThread`, `ObfReferenceObject`, `ObfDereferenceObject`, `KeGetCurrentThread`, `KeQueryActiveProcessors`) come through the same resolver, and the images import nothing new; the USB Tree names status 15, `MSGIRQ_STATUS_NO_THREAD`, which xHCI98's Tree would print as "this driver's own" (six permitted regions of `rdcu_tr_snap.c`, `scripts/arrival-installer/permitted-differences.json`). Mode 4 was read again with it (`docs/testing/rdcuxhci-interrupt-mode-4.md`).

**Stepped to msi4nt 1.0.0** (roadmap question 270: the step recorded here rather than in a record of its own, adopted for the work, open to the maintainers). msi4nt's first release, version 1.0.0, is published as one commit, `af85d62f088068d7243be8e2bae7c1c44f6a105e` on its `main`; the commit `31b6f7a` above was of its development history and is not in the published repository, nor is the earlier build of 1.0.0, commit `24882c918b34ec237cc89a49877bfd1f9bd716c6`, that this repository carried before. `src/wdm/msi4nt.h` is now that commit's `src/include/msi4nt.h` (git blob `0e17ce4902308711c130efd312d702bbc5f94908`; SHA-256 `b71a80f4fff1934e80158f3afb946e53626c6cb88d48aae762ce96d5e02c291d` with LF, `e791d206e2e565c052fd6d091b5e87780bbbdb8440272e8535b2866bc47a227b` with CRLF), arrived by the same verbatim row with its pins moved to that commit. What changed in the header against `31b6f7a` (864 lines of the diff, before the kernel-version floor below): its licence line, `/* SPDX-License-Identifier: MPL-2.0 */` in place of MIT; its copyright line, "Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng."; a version line and a "Last edited" line in its head comment; `MSI4NT_VERSION_MAJOR`, `_MINOR` and `_PATCH` (1, 0, 0), `MSI4NT_VERSION_STRING`, `MSI4NT_VERSION_NUM` (for `#if` comparisons) and `MSI4NT_DATE`, with `MSI4NT_VERSION` still the integer `1`, now defined as the major number, and `MSI4NT_SIGNATURE` still "msi4nt 1 (c) 2026 Yeo Kheng Meng"; the legacy builds for NT 3.1, 3.5 and 3.51 with a PIC-mode path (`MSI4NT_NT35`, `MSI4NT_NT31`, the legacy PIC option, `MSI4NT_PIC_ENABLE`), each refused at compile time without `MSI4NT_LEGACY_NT`; test-only macros; and comments. Against the earlier build of 1.0.0 the header now also carries a kernel-version floor in a WDM build (default or hosted): `MsgIrqpSystemClass` answers 0, a system it serves no path on, for a kernel whose major version is below 5 or whose `PsGetVersion` cannot be resolved, so that NT 3.1 to 4.0 under a WDM layer is answered as not NT 5; `PsGetVersion` is resolved through the library's own resolver (`MsgIrqpResolve`, which this driver's `hcdMsgNtResolve` serves from `HcdMsiResolve`, which answers any name), never imported. The status codes 0 to 15 and the calls and structures this driver uses are the same. With this driver's macros (`MSI4NT_HOSTED`, `MSI4NT_NO_NATIVE`, `MSI4NT_ISA_LINE`, `MSI4NT_IMPLEMENTATION`) the headers of `31b6f7a` and of the earlier build of 1.0.0 preprocess, for x86 and for amd64, to the same code but for two places where a variable's declaration is split from its first assignment (the local APIC's spurious-vector read, and the interrupt mode passed to the kernel's connect, now read into a local just before the call). How the earlier build was read: each header run through a C preprocessor with those macros and the architecture's, blank lines dropped, and the outputs compared. The floor was not read this way; it changes the library's code, not the calling code, and no line of the calling code changes, no permitted region is added, nothing here uses `MSI4NT_VERSION` other than as before (only the header's own signature does), and the USB Tree's names for the statuses stand. The header carries msi4nt's own dates (its "Last edited" line, `MSI4NT_DATE`, and the dated decisions in its comments, as the copy at `31b6f7a` did); they are that project's text, kept with every other byte, not this repository's documents. The readings of mode 4 to make again with it are listed in `docs/testing/rdcuxhci-interrupt-mode-4.md`, "With msi4nt 1.0.0".

**Where it lies (Q2; adopted for the work): `src/wdm/msi4nt.h`**, beside the files that include it, as xHCI98 keeps it in `src/`. Its name is kept: it is another project's file, never edited here, and `rdcu_hcd_msgnt.c` includes it by that name as xHCI98's file does. The build stages every `.h` of `src/wdm`, so nothing in the build changes for it.

**How it arrives.** A row of the arrival plan (`scripts/arrival-wdm/wdm-xhci98.json`) with `"verbatim": true`, new in `arrival.py`: the file is written as the source's bytes with CRLF line endings, this repository's rule (`AGENTS.md`), and nothing else: no rename map, no region. The check compares the bytes, so a comment changed here is a difference too. Line endings are the one permitted difference, and the git blob it makes here is `bc9238288f5f48800564997ba8fac49606418641`, msi4nt's own, since this repository stores LF and checks out CRLF. The file is ASCII throughout (no byte of 0x80 or above, no control byte but CR and LF), so the text check passes on it as it stands. The manifest row names xHCI98's file as the source, as every row of that manifest does; `docs/legal-provenance.md` names msi4nt's repository and commit.

**The rule against tracking third-party material** (`AGENTS.md`, "Third-party material and provenance"). The facts, with no conclusion drawn here: msi4nt is the maintainers' own project; its `LICENSE` says "The header and the samples - src/include/msi4nt.h and everything under src/samples ... - are under the MIT License (SPDX: MIT). Its text is in the file LICENSE-MIT"; the header's first two lines carry the SPDX line and "Copyright (c) 2026 Yeo Kheng Meng"; its `README.md` says of the header "Copy it into your driver's source tree"; xHCI98 tracks a copy; and the maintainers decided the tracked copy here (question 79). `docs/legal-provenance.md` records these. At msi4nt 1.0.0 (above) the facts read: its `README.md`, "License", says "Code (the header, samples, tests, scripts, INFs and every other non-Markdown file): MPL-2.0 (LICENSE). Your own driver that includes the header can be under any licence."; its `LICENSE` is the text of the Mozilla Public License, version 2.0; the header's first two lines are `/* SPDX-License-Identifier: MPL-2.0 */` and "Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng."; and the header carries no "Incompatible With Secondary Licenses" notice (that licence's Exhibit B).

## 5. Settings and names

The names follow the rule of `AGENTS.md` (`RdcUsb` plus xHCI98's wording); every one was already in rdc-usb-core's rename map, so no row is added for a setting.

| xHCI98 | Here | Written by | Read |
|---|---|---|---|
| `XhciInterruptMode` `4` | `RdcUsbInterruptMode` `4` | the INFs write `0`, as xHCI98's | every start |
| `XhciMsiStrategy` | `RdcUsbMsiStrategy` | both INFs, `0` | a mode-4 start on 2000, XP and XP x64; and by the requirements filter's cache |
| `XhciMsiIsaIrq` | `RdcUsbMsiIsaIrq` | both INFs, `0` | the same, under strategy 0 |
| `XhciMsiShare` | `RdcUsbMsiShare` | both INFs, `8` | the same |
| `XhciMsiPools`, `XhciMsiInputFirst`, `XhciMsiInputLast`, `XhciMsiInputBudget` | `RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast`, `RdcUsbMsiInputBudget` | the 32-bit INF, `0`, in both its sections | the 32-bit image alone (the reads are inside `#if !defined(_WIN64)`), on 2000 and XP; the settings check takes a `targets` row for each (`scripts/settings/exemptions.allow`) |
| `XhciMode4Refusal` | `RdcUsbMode4Refusal` | the driver itself (`rdcu_hcd_msg4.c`), on 2000 and later; a `self-written` row | by the driver, to mark it cleared; by the USB Tree |
| `XhciQemuMsg4Fail` | `RdcUsbQemuMsg4Fail` | nobody; a `test-build` row | the test build alone |

The test build's `RdcUsbQemuMsi86NoStrip` and `RdcUsbQemuMsi86InjNoLine`, and `RdcUsbQemuMsgConnectFail`, belong to the requirements filter and to Vista's own messages; they were carried all along and are unchanged.

Four file names are added to `scripts/arrival-wdm/renames-additions.json` (`hcd_msg4.c`, `hcd_msgnt.c`, `xhci_msg4.c`, `xhci_msg4.h`) and one include guard (`XHCI_MSG4_H`).

Every value is documented in `docs/using/settings.md`; the text there follows xHCI98's wording (Q5; the inventoried settings wording is approved in roadmap question 30).

## 6. Imports

The library is a hosted build: it calls the kernel through a table the driver fills (`rdcu_hcd_msgnt.c`), so what the image imports for it is what the driver's own code names. xHCI98's x86 image is one image for 98 SE, ME, 2000, XP and later, and its import list is held to what Windows 98 SE's loader resolves; a routine that 98 SE lacks is looked up by name at run time (on x86 through the helper's routine service, on amd64 by `MmGetSystemRoutineAddress`). The import check (`scripts/check-imports.ps1`) decides: a pair the restored code adds is entered in `scripts/imports/rdcuxhci.sys-x86.allow` or `-amd64.allow` with its reason, and compared with the pair's row in xHCI98's own lists (`scripts/import-gate` there). What the build added is in the test record (section 9).

**What the build showed:** nothing to add. With the mode-4 files and regions back, every image of `rdcuxhci.sys` imports only what its list already held (x86 release 74 imports, qemu 75; amd64 release 65, qemu 66), so `scripts/imports/rdcuxhci.sys-x86.allow` and `-amd64.allow` are unchanged. Sizes: x86 release 500,315 bytes, qemu 595,997; amd64 release 556,032, qemu 1,082,368. With msi4nt's later header (question 94) the import counts are the same, and the sizes x86 release 503,067 bytes, qemu 598,749; amd64 release 558,080, qemu 1,085,440.

## 7. The assertion that the line is private (strategy 1), carried exactly

`RdcUsbMsiStrategy` `1` is the user's assertion that no other device uses the controller's interrupt line; the driver passes it to the library as `MSGIRQ_CONNECT_FLAG_PIN_PRIVATE`. Before it does, it looks for another device on the line and refuses the start if it finds one or cannot look (reason 25, `XHCI_POLL_R_MSG4_SHARED`). As xHCI98's design record 15, section 4.5.3 states it and its code makes it, restored here without a change:

1. The PnP manager's resource map (`\Registry\Machine\HARDWARE\RESOURCEMAP\PnP Manager\PnpManager`): every `.Translated` value but this controller's own, walked by the bounded pure `XhciMsg4ShareScan` (`rdcu_msg4.c`), for an interrupt descriptor with this controller's vector.
2. When the map is clear, every present PCI function, read through the HAL (`HcdCtlLineShared`, `rdcu_hcd_ctl.c`): any function but this controller whose Interrupt Pin is 1 to 4, whose Interrupt Disable is clear and whose Interrupt Line is this controller's (its own register, and the raw level of the interrupt this start was given when that differs).
3. Another device found, a map or a walk that cannot be read, or a line register of this controller's that reads 0 or 255, refuses: "the veto does not pass by default".

Its stated limits stand too: it does not see a device whose firmware routes it to the line under another Interrupt Line value, nor one assigned the interrupt after this start. Strategy 0, the default, does not use the controller's line at all.

## 8. The installer and the USB Tree

xHCI98's installer and Tree show mode 4 (`xhciinst/inst_core.c`, `xhcitr/`), and design record 0002's change set 1 took that out as 76 regions of `scripts/arrival-installer/permitted-differences.json`. What returns, as xHCI98 has it:

- the installer's settings table: the value `4` of the interrupt mode's row with its label ("MSI on 2000 / XP, no fallback") and its warning, offered on 2000, XP and XP x64 alone; the seven rows of the group "Advanced: interrupt mode 4 on 2000 and XP", with the apply kinds for NT 5 and for 32-bit NT 5;
- the Tree's settings rows for the same values, the value `4` shown with "Show advanced settings", and the effective-value rule of the share row;
- the Tree's resource lines: the claimed IRQ's own line and the line IRQ marked not in use under mode 4, with the counter reader they rest on;
- the snapshot reader's mode-4 section and the refusal record `RdcUsbMode4Refusal`, with the Tree's dump of it when no controller can be opened.

What does not return with it: the ring interrupt's value `2` in the installer's and the Tree's rows (Q6). A region of change set 1 that mixes the two is kept, narrowed to the ring interrupt's part.

Strings that name xHCI98 or its programs in those lines take this project's names by the rename maps as every arrived string does; new user-visible wording is a draft (`AGENTS.md`).

## 9. How it is tested

**The arrival.** `python scripts/arrival-wdm/arrival.py check` and `--self-test`, and `scripts/arrival-installer/arrival.py` the same: 0 differences and 0 failures, with the mode-4 lines present and compared.

**The build.** The whole `scripts\build.ps1`: text check, settings check, each folder's build, the import check in both flavours, the checks' self-tests, the host suites.

**Host suites.** xHCI98's `test/test_msg4.c` is the suite of the pure half (`xhci_msg4.c`); the installer's and the Tree's suites (`tests/host`) cover their rows. Whether `test_msg4.c` arrives in `tests/host` is Q7: it did (Q7 (a)), by the installer's arrival plan as `test_silent.c` did, with a path rule for `xhci_msg4.h`, and runs in `tests/run-host-tests.ps1` with `rdcu_msg4.c` and the core's `xhci_poll.c` as xHCI98's runner links it: 316 checks, 0 failures.

**Emulator readings** (each an emulator reading, single where single; recorded in `docs/testing/`), with the test build on `qemu-xhci`:

| Reading | Systems | What is looked for |
|---|---|---|
| The default mode | 2000 SP4, XP SP3 | behaviour unchanged: the delivery the earlier records read (line or polling), the devices working |
| Mode 4 selected (`RdcUsbInterruptMode` `4`, strategy 0) | 2000 SP4, XP SP3 | whether a message connects, by which of the library's paths (the claimed IRQ, MSI or MSI-X), and what the driver's log says; where it does not connect, the reason and `RdcUsbMode4Refusal` |
| The devices under mode 4 | the same | keyboard, mouse, a High-Speed stick with the file compared on the host, 64 MiB written and read, an unplug during a write |
| Lifetime under mode 4 | the same | restart; hibernation (design record 15, section 4.5.4 covers D3 and D0: the re-arm); the uninstall |
| The refusal of strategy 1 on a shared line | one of them | a second device on the controller's line as Windows shows it: the start refused, reason 25 |
| XP x64 | if a base image is at hand | as XP |
| Where mode 4 does not apply | 98 SE, 7 x64, once each | the default mode unchanged |

The library needs a HAL in APIC mode (msi4nt's `README.md`: "an APIC-mode HAL"; "Not for a PIC-mode HAL"). The Windows 2000 image the earlier records name runs the Standard PC HAL with the APIC off, so on it mode 4 is expected to be refused by the library, which is itself a reading (the refusal, with no fallback); a connection on 2000 needs an image with an APIC HAL.

**What the readings showed** (`docs/testing/rdcuxhci-interrupt-mode-4.md`, emulator readings): on XP SP3 a message connected under strategy 0 at every cold start after the install (reason 21), twice, and served the keyboard, the tablet and the stick at both speeds; the start in the running system right after the install was refused (reason 26, msi4nt's connect status 5) until the restart; on 2000's Standard PC HAL every start was refused (the claim, status 3, HAL unsupported), as expected; strategy 1 beside a second device on the line was refused by the veto (reason 25); the default was unchanged on 2000, XP, 7 x64 and 98 SE. Not read: 64 MiB, an unplug during a write, hibernation, XP x64, a 2000 image with an APIC HAL, and which of msi4nt's paths delivered.

## 10. Order of work

1. This record.
2. The bus driver: the plan's five rows, the regions removed, the rename rows, the manifest; the arrival check at 0 differences.
3. The settings check's rows and `docs/using/settings.md`; the import lists; the whole build.
4. The installer and the Tree: change set 1's regions, the ring interrupt's part kept; their arrival check and host suites.
5. The emulator readings and their record.
6. The documents: the roadmap's lines added to beside the earlier ones, `docs/legal-provenance.md`.

## 11. What changes for a user who does nothing

Nothing: `RdcUsbInterruptMode` is written `0`, automatic never chooses `4`, and the three or seven new values are read only at a mode-4 start (but `RdcUsbMsiStrategy`, which the requirements filter caches when the controller is added, as xHCI98's does, and uses only when the mode is `4`). The image grows by the library and the three files. One difference reaches a user who had set `4` by hand: Q3.

## 12. Questions for the maintainers

Each with the answer adopted for the work, which is this record's and not a decision.

- **Q1. Which msi4nt commit the tracked header is taken at.** (a) xHCI98's exact copy, `b93417fc5bd4f4b0fc2739e6d41baaa28c113e28`; a newer header later, by its own record. (b) msi4nt's current `main`, with the calling code adapted now. Adopted: (a) (section 4). **Answered** (maintainers: "Today's MSI4NT main"; roadmap question 94): (b), at msi4nt's commit `31b6f7a65a69cc0de04620bef5ee33305bcdf368` (section 4).
- **Q2. Where the header lies.** (a) `src/wdm/msi4nt.h`, its name kept, beside its one user. (b) `src/include/msi4nt.h`, for a second user later (the connection manager). (c) A folder of its own for vendored files, as `src/wdm/vendor/`. Adopted: (a), as xHCI98's layout; (b) or (c) can follow when a second user arrives.
- **Q3. A `4` where mode 4 does not run.** xHCI98: on 98 SE and ME it runs as `0`, silently; on Vista and later the controller fails to start (reason 22). The earlier decision here ("Treated as automatic", question 31 (i)): `0` on every system, with a log line. (a) As xHCI98 on every system, which is what "as xhci98 has it" reads as and what keeps the arrival exact. (b) As xHCI98 on NT 5.x, and "Treated as automatic" kept on 98 SE, ME, Vista and later, as a permitted region. Adopted: (a). Its consequence: a controller of Vista or later whose key holds a `4` does not start until the value is changed; no INF writes a `4`, and the installer does not offer it there. **Answered** (maintainers: "As xHCI98 everywhere"; roadmap question 95): (a), which stands in place of question 31 (i) for interrupt mode 4.
- **Q4. `HcdMsgNtFindRoutine`** (question 31 (ii), which asked where the one surviving routine of `hcd_msgnt.c` goes). With the file back the question has nothing left to place: (a) the routine is in `rdcu_hcd_msgnt.c`, as xHCI98's. (b) It stays in `rdcu_hcd_msi86.c` as a permitted region. Adopted: (a).
- **Q5. The wording.** The rows and paragraphs of `docs/using/settings.md` for mode 4 and its values, and the installer's and the Tree's strings, are xHCI98's wording under this project's names: the inventoried settings wording is approved in roadmap question 30.
- **Q6. The connection manager's `RdcUsbCmRingInterrupt` `2`.** (a) Stays not carried until the connection manager arrives, and is decided then (question 39 stands). (b) Its rows return to the installer and the Tree now, ahead of the driver that reads them. Adopted: (a). Later: decided with the connection manager's arrival, design record 0017, Q5 (a), and its rows returned by that record's step 9 (F4).
- **Q7. `test_msg4.c`.** (a) It arrives in `tests/host` with the pure half and runs with the host suites. (b) It waits for the host suites of `src/wdm`'s other pure files, none of which is in `tests/host` yet. Adopted: (a), done (section 9); `test_urbx` had already put a suite of `src/wdm`'s pure rules in `tests/host`.
- **Q8. At msi4nt's first release** (the maintainers' own condition): what is looked at again. This record proposes the list: the header's commit (Q1), whether mode 4 stays "an unsupported test feature", whether the installer offers it, and the connection manager's value `2`. Answered at the release: mode 4 stays as it is (maintainers: "Keep it, as now (Recommended)"); the header arrives as msi4nt publishes it, its own dated lines included, as msi4nt's text and not this project's (maintainers: "Allow, it's msi4nt's text (Recommended)").
- **Q9. The step to msi4nt 1.0.0** (roadmap question 270), taken now that msi4nt's first release is published, the header's commit of Q8's list. (a) The step recorded in section 4 of this record, since no line of the calling code changes, with the readings of mode 4 made again before it reaches a release. (b) A design record of its own, as section 4 had foreseen for a step that would change the calling code. Adopted: (a) (section 4, "Stepped to msi4nt 1.0.0"). The rest of Q8's list stays with the maintainers.

## 13. Under rdc-winwdm: Windows 95 and NT 3.1 to 4.0

rdc-winwdm loads this project's WDM binaries on Windows 95 (`WINWDM.386`) and on NT 3.1 to 4.0 (`WDMHOST.SYS`) (roadmap questions 491 and 493; Phase 25). The library `rdcu_hcd_msgnt.c` builds is msi4nt's hosted build (`MSI4NT_HOSTED`, `MSI4NT_NO_NATIVE`). msi4nt's `README.md` at its 1.0.0 commit `24882c918b34ec237cc89a49877bfd1f9bd716c6`, whose `src/include/msi4nt.h` is the tracked copy (SHA-256 `ab04f70b0ebb4569d92a24ddfdecc2ceb3bcd1c877bed0e940a7894aef8ab10c`, both), names the systems "2000 and XP (x86); XP x64 and Server 2003 x64", and "NT 4.0 SP1 and NT 3.1, 3.5 and 3.51 through the legacy build", a separate build for "a legacy (non-Plug-and-Play) driver built with `MSI4NT_LEGACY_NT`". This section keeps mode 4 off on both hosts by facts, not by the WDM level a host answers. Roadmap questions 1164 and 1165 (Q10 and Q11 below).

**Before this section** (read from the source at `d3b417e3`, not in a guest):

- `HcdMsg4SystemClass` (`rdcu_hcd_msg4.c`) asked `IoIsWdmVersionAvailable(1, 0x10)`, then (6, 0). Windows 95 under `WINWDM.386` answers 1.0 (design record 0025, section 4), so its class was that of 98 SE and ME, and a `4` ran as `0` (`rdcu_hcd_ctl.c`, where the mode is read): right, but by the level. NT 3.1 to 4.0 under `WDMHOST.SYS` answer 1.10, so their class was NT 5's, and the start went to `HcdMsgNtConnect`; lowered to 1.0 by the override, it was that of 98 SE and ME.
- On NT 5's class, `hcdMsgNtLibrary` (`rdcu_hcd_msgnt.c`) starts the library only once `HcdMsiFindRoutineLook` has the name routine from the helper `rdcuhlpr.sys`. The helper is installed on no system older than 2000 and refuses a kernel that does not answer WDM 1.10 (`hlpr/rdcu_hlpr_entry.c`, step 1 of its `DriverEntry`). So under `WDMHOST.SYS` the look fails, the log note `msg4.init` is `0xFFFFFFFF`, and the start is refused with reason 26 before `MsgIrqInitialize`: nothing is programmed. Had a helper answered, nothing stood between the hosted library and a kernel it is not for: its own `MsgIrqpSystem` (`msi4nt.h`, the hosted branch) asks the WDM level alone, which `WDMHOST.SYS` answers as 1.10.

**What changes.**

1. **The system class from the platform answer** (Q10). `HcdMsg4SystemClass` takes `RdcuPlatIsNt` (`rdcuplat.h`, design record 0025) in place of (1, 0x10): a kernel that is not surely NT's (98 SE and ME, Windows 95 under `WINWDM.386`, or facts that disagree) is the class of 98 SE and ME, where a `4` runs as `0`; on NT, (6, 0) tells NT 5's class from Vista's, as before. The platform answer was read as NT on 2000, XP, 7 and 10 x86 and on NT 4.0 and 3.51 under `WDMHOST.SYS`, and as VMM on 98 SE and ME (`docs/testing/platform-stage1.md`, `plat.facts`, each reading single); on each of those the class is the one the default level gave before. Under `WINWDM.386` the answer was not read in a guest; record 0025 has the path in NTKERN's form there, read, and the selector not read. Two cases differ from before: on NT 3.1 to 4.0 with the override lowered to 1.0, a `4` that ran as `0` now goes to NT 5's class and its start is refused as at the default level (reason 26, or 22 by step 2); and on any NT system whose platform answer is unsure, which no reading has shown, a `4` now runs as `0`: on 2000 to XP where msi4nt was tried, on Vista and later where the start was refused with reason 22.
2. **The kernel's version before the library** (Q11). Once the look has the name routine, `hcdMsgNtLibrary` asks `PsGetVersion` through the library's own resolver (`HcdMsiResolve`), never imported, so the image's import list is unchanged (98 SE and ME have no `PsGetVersion`: design record 0016, section 4, and `docs/gap-analysis/calls.csv`). When it is not found, or answers a major version below 5, the library is not started: the log notes `msg4.kernel` (bit 31 when found, the major in bits 8 to 15, the minor in 0 to 7) and `msg4.init` `0xFFFFFFFD`, and the start is refused with reason 22 (`XHCI_POLL_R_MSG4_NO_SYSTEM`, the reason of a system without mode 4, as on Vista under question 95) before any call of the library. 2000, XP and XP x64 answer 5, and take the path they took before. Of the kernels under `WDMHOST.SYS`, NT 4.0 SP1's exports `PsGetVersion`, which answers 4; NT 3.1's, 3.5's and 3.51's export none (`docs/gap-analysis/calls.csv` and `usbnt-exports.csv`; msi4nt's comment at its `MSI4NT_NT35` branch says the same of 3.5 and 3.51), so it is not found there and the start is refused. Whether the host answers the name itself was not read: an answer of the underlying NT 3.x version is refused by the gate, and one of a major version of 5 or more would pass it.
3. **The pure half.** The two rules are `RdcuM4SystemClass` and `RdcuM4KernelFits` in `src/wdm/rdcu_m4gate.c` and `.h`, with the host suite `tests/host/test_m4gate.c`. The arrival check carries the changed lines as seven permitted code regions and the sources line rule of `rdcu_m4gate.c`; the platform check's list loses the row of (1, 0x10) in `rdcu_hcd_msg4.c`.

**What stays.** `msi4nt.h` is unchanged: its hosted `MsgIrqpSystem` asking the WDM level alone is msi4nt's own (design record 0025, section 9, its row). With the platform answers expected there and the default WDM levels, Windows 98 SE, ME, 2000, XP, XP x64 and Vista and later take the paths they took. Nothing is installed differently: no INF writes a `4`.

**How it is tested.** `docs/testing/rdcuxhci-mode4-winwdm.md`: the host suite with its altered copies, the arrival check, the whole build. Not read yet in a guest: a mode-4 start under `WDMHOST.SYS` on NT 4.0 with `halapic.dll` (refused, nothing programmed, the controller served by the line or the poll after the value is changed back) and a `4` under `WINWDM.386` on Windows 95 OSR2 (run as `0`); both are queued for the release rounds.

**Questions** (roadmap questions 1164 and 1165).

- **Q10 (1164). What keeps mode 4 off on Windows 95 under `WINWDM.386`.** (a) The platform answer: not surely NT is the class of 98 SE and ME. (b) The WDM level, as before: 1.0 answered. (c) Both: the class of 98 SE and ME when either says so. Recommended: (a): the level is a service the host may answer otherwise and the override changes, and design record 0025 asks a fact for a platform question; (c) adds nothing on the systems read. Taken under the maintainers' standing instruction (roadmap question 1164), not by their own choice; an independent review agreeing.
- **Q11 (1165). Mode 4 on NT 3.1 to 4.0 under `WDMHOST.SYS`.** (a) Kept off by the helper's prerequisite, as before, and a gate of the kernel's version beside it: when the look for the helper's name routine fails, the start is refused with reason 26; otherwise `PsGetVersion`, through the library's resolver, not found or answering a major version below 5 refuses the start with reason 22, before `MsgIrqInitialize`. (b) Left to the helper's absence alone, as before. (c) A `4` run as `0` there, as on 98 SE and ME. Recommended: (a): the hosted build is for 2000 and later by msi4nt's own text, and a start refused with reason 22 is, by analogy with Vista, what question 95 ("As xHCI98 everywhere") gives an NT system where mode 4 does not run; (b) rests on what is installed, not on the kernel. Taken under the maintainers' standing instruction (roadmap question 1165), not by their own choice; an independent review agreeing.

### 13.1 Hosted NT 3.1 to 4.0 with standard names

The earlier retake for question 1890 used msi4nt 1.0.0 at commit
`3596f53eca054efd59d9f7c5d50eed71ebf9c04a`, the publication candidate,
with design record 14 and the later standard-name and publication decisions.
The client version floor in section 13 is superseded: let the library
choose its class and decide support. Section 13 item 3's RdcuM4KernelFits
is removed; RdcuM4SystemClass remains, and RdcuM4Hosted and
RdcuM4PinPrivate cover hosted detection and explicit privacy. No client
version check precedes MsgIrqInitialize. The library requires WDM 1.10, PsGetVersion major 3 or 4
and KeSetSystemAffinityThread, KeQueryActiveProcessors and
KeGetCurrentProcessorNumber for class 4, then confirms arrival at connect.
A missing processor-number name refuses service; an older no-op affinity
implementation can work on one CPU but cannot silently program a message
on the wrong CPU in a multiprocessor system.

Every x86 WDM build carries class 4 and the PIC path selected at run time.
rdcuxhci keeps MSI4NT_HOSTED because the same image also loads on 98 SE
and ME, and MSI4NT_NO_NATIVE as before. No extra PIC build define is used.
The library allows the PIC path only on class 4 with active mask exactly
1h; its HAL, local APIC and arrival checks remain. Windows 95, 98 SE, ME,
Vista and later retain their existing mode-4 policy.

msg4.kernel is diagnostic, after library initialization: bit 31 means
PsGetVersion resolved, bits 24 to 30 are reserved and zero, bits 16, 17
and 18 mean the affinity, active-processors and processor-number names
resolved respectively, bits 8 to 15 hold the major and bits 0 to 7 the
minor. The former library-class field is removed: the client does not
call the library-private MsgIrqpSystem classifier. The diagnostic asks
all three names on every system, even where the library itself need not
ask them. These inputs do not establish library support or connection
success; initialization and connection status supply that evidence.

The hosted rig (tests/guests/winwdm-usbd/run_msi.py, decode_kernel and
evaluate) reads the version and the three resolver names from this note
and takes service evidence from the connection and refusal checks; the
reserved bits are not read as a library class.

The core's start zeroes the extension and its log ring after the
delivery decision and connection. For effective mode 4 on the NT 5
system class, the host notes the saved strategy, kernel and status again
after the zeroing, with the vector and data for a successful connection
and the line for a successful borrow, and `msg4.shared`, a constant
marker (0) written after any successful borrow, not a separate reading.
The hosted rig can then read the message path from the successful
start's log.

Strategy 1 must be selected explicitly on these older systems: strategy
0's ISA claim is unavailable and does not fall back to borrowing.
RdcUsbMsiStrategy defaults to 0 in the INFs. Only its explicit 1 permits
MSGIRQ_CONNECT_FLAG_PIN_PRIVATE, asserting the controller is physically
alone on its line. WDMHOST's shared resource descriptors provide no such
evidence. The PCI sharing veto remains.

The hosted borrowing veto (question 1891) omits only the NT 5 PnP
resource-map check when PsGetVersion resolves major 3 or 4 and all three
standard names resolve. WDMHOST publishes no PnpManager entry; requiring
it would refuse every connect. This qualification identifies the older
NT environment, not physical privacy or library readiness. Safety still
rests on explicit privacy, the PCI scan (including unreadable-walk
refusal) and the library's HAL and arrival checks before device writes.
The names are resolved again for each veto; native NT 5 and later retain
the resource-map check. Host tests enumerate majors 0 to 15, version
presence and all eight combinations of the three names.

Publication stays enabled, following msi4nt's README and record 14
section 3.4: no MSI4NT_NO_PUBLISH. On eligible NT 3.1 to 4.0, class 4
publishes HKLM\HARDWARE\msi4nt-state snapshots and history as on 2000 and
XP. Class 0 publishes nothing. MsgIrqReadHistory remains available.
Names are resolved, never added to the image's import lists. Checks hold
the header's bytes, arrival pins, ASCII, CRLF and shared lists.

The same rdcuxhci image is owed across U1 to U8 and U10: 2000/XP APIC
and Standard PC regression; hosted NT 4.0 halmps two CPUs and private-line
hal.dll; NT 3.51 and 3.1 Standard PC; old-host missing-name refusal and
no-op-affinity two-CPU arrival refusal (one CPU can be served); disabled
local APIC refusal; 98 SE/ME with WDM 1.20 opt-in off and on, class 0;
and publication, disconnect updates and caller-handle counts on NT 3.1,
3.5, 3.51 and 4.0. U9's two-processor PIC predicate is host-only evidence
in msi4nt, not a guest leg. U11 is the external library's NT 4.0 legacy
opt-out build, no key and the old 24-name imports; this driver keeps
publication. Also owed are the library's existing legacy regressions.

Retain L1 (NT 4.0 halapic one CPU), L2 (U2), L4 (U6), L5 (default
msgtest thread, re-arm and drain legs if hosted), L6 (affinity arrival
and handle-bit probe, no private service export needed), L7 (NT 3.5/3.51
APIC start attempts; unread if no system starts), P1 (U3), P2 (U5),
P3 (NT 3.5 Standard PC), P4 (U4), P5 (prior level-sensitive connection
and recovery), and P6 (privacy and IDT refusals, APIC two-CPU service).
L3 is superseded. The U rows supersede the older build split and service
export expectations. No guest readings are claimed here.


The final 1.0.0 copy includes msi4nt records 15 and 16. MSI4NT_HOSTED
is kept as the deprecated alias for MSI4NT_LOADS_ON_9X: it retains the
resolver-only import set. MSI4NT_NO_NATIVE, MSI4NT_ISA_LINE and
MSI4NT_IMPLEMENTATION keep their meanings. No other build macro changes.
Before class selection the library opens ProductOptions through resolved
ZwOpenKey and ZwClose. The helper's routine service answers both from
its imports before forwarding other names to MmGetSystemRoutineAddress.
HcdMsiResolve forwards the host's routine service on NT, including
WDMHOST's registry overrides, and answers nothing on a non-NT platform.
This preserves the host's registry handle ownership. No new rdcuxhci
import is required. Tests execute both resolver bodies with native and
hosted answers, absent lookups, non-NT facts and unrecognized names.
The x86 build and import check follow the host suites. Guest evidence
for the sample images is separate from the controller's outstanding rows.

### 13.2 Windows addendum to upstream record 15, sections 4.5.x

Record 15 in the arrived comments means xHCI98's record, not this
repository's 0015 (EHCI). Its Windows addendum is kept here.

- Resolver (4.5.3): HcdMsiFindRoutineLook keeps FindRoutine, and
  HcdMsiResolve passes Unicode names unchanged on an NT platform.
  The helper's xhcihlprFindRoutine answers ZwOpenKey and ZwClose from
  its imports, forwarding other names to MmGetSystemRoutineAddress.
  Under WDMHOST those imports retain the host's registry overrides.
  rdc-winwdm src/host/hkernel.c, mmGetSystemRoutineAddress, routes
  names to WhResolveImport; hexport.c tries WhRegistryOverride before
  the kernel and HAL exports, then the fallback tables. hreg.c supplies
  regZwOpenKey and regZwClose. hkernel2.c answers the affinity,
  active-processors, current-processor and version names. The client
  refuses names on a platform that is not surely NT; neither route
  substitutes kernel addresses for the host's registry overrides.
- Strategy (4.5.3): the driver returns a failed MsgIrqIsaClaim without
  automatic borrowing; the header resolves IoReportResourceForDetection,
  which the host does not answer. Explicit strategy 1 uses the device's
  own line; hcdMsgNtVeto skips only the unavailable map, retaining the
  PCI scan. The source locations below pin these facts.
- Process (4.5.3): src/ntboot/rdcuboot.c:1244 creates Thread with NULL
  process handle (System); :1134 calls HostAsk, :734 sends the request.
  In rdc-winwdm src/host/hmain.c:487 to :488 retain that thread and call
  hostNew; :465 calls WhPnpStartAll, src/host/hpnp.c:2017 calls
  WhNodeStart, src/host/hbus.c:745 sends START_DEVICE. This driver's
  rdcu_hcd_ctl.c:5327 calls hcdConnect, :3686 calls HcdMsg4Connect,
  rdcu_hcd_msg4.c:333 calls HcdMsgNtConnect, which starts the library.
  This is code evidence of the boot-provider path, not a guest reading.
  The library's class-4 threads and publication handles no longer use
  OBJ_KERNEL_HANDLE and close handles in the opening call; the host's
  handle-bit override is not required for those operations.
- State (4.5.16): MsgIrqpPublishes accepts every nonzero class;
  registry routines are resolved unless MSI4NT_NO_PUBLISH is defined.
  Class 4 now publishes snapshots and history. The previous absence
  statement is superseded. The event-history API remains available.

The host's interrupt resource at src/host/hpnp.c:1234 and translated
resource at :1402 are always shared. Neither asserts physical privacy.
RdcUsbMsiStrategy 0 remains installed; explicit 1 authorizes PIN_PRIVATE.

The current copy's MsgIrqpPublishes and publication lookup retain state
on every eligible NT class. MsgIrqIsaClaim still refuses a missing claim
routine. HcdMsgNtConnect and hcdMsgNtVeto retain explicit borrowing and
the PCI scan. Names are resolved rather than new imports.

The final copy's ProductOptions test additionally requires ZwOpenKey
and ZwClose before the version and processor names matter. On native NT
the helper serves those two from its imports. Under WDMHOST the HCD
keeps the host's lookup intact: hexport.c tries WhRegistryOverride before
kernel exports, and hreg.c supplies regZwOpenKey and regZwClose. The
host therefore retains its key and handle dispatch. The HCD adds no
ZwOpenKey import and installs no additional helper for this path.

### 13.3 Published msi4nt 1.0.0 header

The first published commit carried here,
`27358712b5a392bfb32a09a8f9015cb961737b24`, superseded the publication
candidate in section 13.1 after the upstream history was squashed.
Its default WDM PCI configuration path began allocating and completing
a driver-owned IRP_MJ_PNP request. This avoids the NULL StartingOffset
crash in the FSD request builder on NT 3.51 and 4.0.

The HCD and connection manager select MSI4NT_HOSTED, the upstream
alias for MSI4NT_LOADS_ON_9X. This excludes the default WDM PCI
configuration path and keeps the existing routine service in sections
13.1 and 13.2. Verify the x86 HCD and helper builds and imports, the host
suites and resolver test, and the WDM arrival and hash checks. The
controller guest readings stay under task 25.3-R.

### 13.4 Published header with ISA claims built in

msi4nt 1.0.0 at commit `80bea216567b0bda031a2d66f5adc72cc8aef39e`
supersedes the pin in section 13.3. The header always compiles the
ISA claim code and removes the MSI4NT_ISA_LINE build macro described
in section 13.1. In fake IRQ mode, MsgIrqConnect tries a private own
line first, then an ISA claim when eligible. ISA_LINE selects ISA
alone and ignores the supplied line. NO_ISA suppresses the ISA route.
MsgIrqInitializeForDriver supplies the driver object needed to make
a new automatic claim. The classic resource reporting fixes also add
an IoReportResourceUsage fallback to the hosted NT 3.1 to 4.0 class.

The HCD and connection manager drop MSI4NT_ISA_LINE and keep
MSI4NT_HOSTED, MsgIrqInitialize and their explicit claim and release.
The HCD keeps strategy 0's claim options and failure handling. Its
msi4nt resolver withholds IoReportResourceUsage, since WDMHOST can
resolve it and strategy 0 on NT 3.1 to 4.0 still requires
IoReportResourceForDetection. Strategy 1 keeps its privacy veto and adds NO_ISA
so that a failed own-line attempt cannot use a retained claim. The
connection manager keeps the explicit ISA route and existing recovery.

Verify the x86 and amd64 HCD and connection manager builds, the x86
helper build, import checks, host suites, the resolver's name filter
and the WDM arrival checks. Controller guest readings stay under 25.3-R.

### 13.5 Published source pin after the 98 SE and ME sample install fix

msi4nt 1.0.0 at commit `d50f3dab105a3172ea6587314197f3f0fbe5ee2a`
supersedes the pin in section 13.4. The upstream 98 SE and ME sample
install fix is outside `src/include/msi4nt.h`. The header has the same
git blob and SHA-256 in both publications, and the vendored copy still
matches after CRLF conversion. The HCD and connection manager continue
to use the hosted initialization and explicit routes in section 13.4.
The build and import checks in that section apply to this retake.

### 13.6 Source pin (unpublished development commit) after the NT 3.1 WDMHOST sample fixes

msi4nt 1.0.0 at commit `19f96a148b5dd2e3104569ea6056e425ee246be3`
supersedes the pin in section 13.5. Its header revises the WDM version
comments around MsgIrqpSystemClass. The code tokens are identical.
The upstream NT 3.1 privilege check and PIT lock fixes are in its
samples. Its WDMHOST readings cover the sample's ISA IRQ and own-line
routes.

The Windows drivers keep MSI4NT_HOSTED, MsgIrqInitialize and the
explicit routes from section 13.4. MsgIrqInitialize supplies no owner
for a new automatic ISA claim. Adopting MsgIrqInitializeForDriver and
automatic claims requires a separate decision on the resolver, route
policy and claim lifetime. The build and import checks in section
13.4 apply to this retake. Controller guest readings stay under
25.3-R.

### 13.7 Source pin (unpublished development commit) after the header date refresh

msi4nt 1.0.0 at commit `ae42369270d85565ea6025da57eeb5837485a82d` in
https://github.com/Retro-Driver-Consortium/rdc-lib-msi4nt supersedes the pin in
section 13.6. The header differs in its Last edited comment and its
MSI4NT_DATE macro. The x86 and amd64 WDM builds and the arrival checks
verify the retake.

Sections 13.6 and 13.7 record unpublished development commits. The
published msi4nt 1.0.0 source is rdc-lib-msi4nt commit
`9cf07c86a61efe3e4380369954021089bed6934b`. Its header matches
the date-refresh header in section 13.7, with Git blob
`a74f601cf5b8be8814275f144b5cd401250cd96a`.

### 13.8 The legacy reporter on hosted NT 3.1 to 4.0 (amends 13.4)

The maintainers chose to make forced mode 4 with strategy 0 work on NT 3.1,
3.50, 3.51 and 4.0 under WDMHOST (rdc-winwdm roadmap question 671, option A:
"make it work"). Record 0231 carries the design. In short: the resolver in
section 13.4 no longer withholds IoReportResourceUsage when the hosted
qualification of section 13.1 holds (version routine found, major 3 or 4, all
three standard names resolved) and the HCD's dispatch class is the NT 5 one
(RdcuM4ExposeLegacyReport tests both); on every other system it still
withholds it. On a
qualified host the claim is exclusive, because msi4nt refuses a shared claim
on the one-processor PIC path. Strategy 1, its privacy assertion and its PCI
veto are as in sections 13.1 and 13.4. The sentence of 13.4 that strategy 0 on
NT 3.1 to 4.0 requires IoReportResourceForDetection is superseded, and so is
the part of 13.4 that keeps strategy 0's claim options as they were: on a
qualified host the options are the exclusive ones. The rest of 13.4 stands.

### 13.9 The msi4nt 1.1.1 mirror and platform handoff

The mirror takes `src/include/msi4nt.h` from rdc-lib-msi4nt commit
`5f2dc4f6f6919c8a1cfd89cfb242707d3b88aead` on the msi4nt
`1.1.0` branch. The header is msi4nt 1.1.1, Git blob
`253856c7a653ec2e4549ea113ad303fbf5b7a2ee`, copied byte for byte in CRLF
checkout form. The LF and CRLF SHA-256 values are in
`docs/legal-provenance.md`.

The xHCI and connection manager callers zero their `MSGIRQ_HOST` tables
and supply the saved platform answer (record 0025, section 9.5). The
header recognises the explicit NT and VMM magic values. Other values
select its unknown-platform fallback. The hosted initialization entry
point, the explicit interrupt routes and the caller-owned claims of
sections 13.4 and 13.8 still apply.

Check both header hashes, the platform allowlist and the arrival
records. Run the platform and MSI host suites and build xHCI and the
connection manager on x86 and amd64 with import checks. Record the
results in `docs/testing/msi4nt-final-header.md`. Controller guest
readings remain under 25.3-R.

### 13.10 The released msi4nt 1.1.1 header

The mirror takes `src/include/msi4nt.h` from msi4nt's release 1.1.1,
commit `52e02bc038ea14e01b257165e5d8d5011c54decf` on `main`: Git
blob `24b0ca2f9e0f8d378604f2a941b1aad6fc563a10`, copied byte for byte in
CRLF checkout form. The commit of section 13.9 was the same version before
its release; msi4nt's repository no longer holds it. The LF and CRLF
SHA-256 values of both are in `docs/legal-provenance.md`.

The release adds the forms Open Watcom and MinGW-w64 need: their inline
assembly, their offsets as constants, the import of `KeNumberProcessors`
and the read of the current processor's number. What Visual C++ compiles
is meant to be unchanged. The callers here, their platform answers and the
rules of sections 13.4 and 13.8 are unchanged.

The images settle it, not the diff: every driver built with either header
is compared byte for byte. Where only build stamps differ, the readings of
Mode 4 made with the earlier header stand, and one reading on XP with the
new image is enough. The results are in
`docs/testing/msi4nt-final-header.md`.

### 13.11 The msi4nt 1.1.2 header

The mirror takes `src/include/msi4nt.h` of msi4nt 1.1.2, tag `v1.1.2`, commit
`f7643a89c69e0505fec7b9307c9ae0fc3065a545`: Git blob
`22ffd07f845b2f323c9436ac1713e1774f36970b`, copied byte for byte in CRLF
checkout form. The LF and CRLF SHA-256 values are in
`docs/legal-provenance.md`.

1.1.2 looks again at the function and at its MSI-X table before a re-arm or
a disable, checks the version of a caller's parameters first, and guards a
table address at the 4 GB border. The interface is that of 1.1.1, so no
caller here changes. Four answers are new, and both callers already take
them as failures of the call:

- A disconnect returns `MSGIRQ_STATUS_CONFIG_ACCESS` when the other
  mechanism, MSI beside MSI-X or the reverse, does not switch off.
- In PIC mode a re-arm returns `MSGIRQ_STATUS_HAL_UNSUPPORTED` when the local
  APIC is off or has changed since the connection.
- On x86 without PAE, with no usable RSDT and the ACPI tables above 4 GB, an
  ISA claim returns `MSGIRQ_STATUS_NO_MEMORY`.
- An MSI-X table above 4 GB that this kernel cannot map returns
  `MSGIRQ_STATUS_NO_MSI_CAP`. The library asks the kernel where the new
  mapping leads (`MmGetPhysicalAddress`), and refuses it as well where it does
  not find that routine. It asks through the `Resolve` routine each caller
  gives it, and both find every name of the kernel.

On NT 3.1 to 4.0 an ISA claim also reads the resource map
(`ZwEnumerateValueKey`, through the same `Resolve` routine) and passes over
the lines other drivers hold, so that the reporter writes no conflict entry
to the System log for them. If no other line remains, it asks for the held
ones after all. Without the routine the claim works as before.

Unlike in section 13.10, code changes. `rdcuxhci.sys` and `rdcucm.sys` hold
the library, and each is one 32-bit image for Windows 95 to 10 and NT 3.1 to
4.0. Their objects are therefore compared one by one: only the object that
compiles the header may differ. On Windows 95, 98 SE and ME neither driver
calls the library (`RdcuM4SystemClass`), and elsewhere only with
`RdcUsbInterruptMode` 4 or `RdcUsbCmRingInterrupt` 2. The readings are those
of these two settings, with standby, and one start or load reading at the
default settings for each group of systems. The results are in
`docs/testing/msi4nt-final-header.md`.
