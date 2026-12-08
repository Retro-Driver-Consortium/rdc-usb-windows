# AGENTS.md

The maintainers' guide for rdc-usb-windows. Read it before changing anything here.

## Purpose

rdc-usb-windows holds the USB host controller drivers for each operating system, with their installer and tools: Windows 95 and Windows NT 3.1 to 4.0 as WDM drivers on rdc-winwdm, which the user installs first, and Windows 98 to 10 as WDM drivers (the host drivers this repository held for the first two, `RDCUHCD.VXD` and `rdcuusb.sys`, were retired: roadmap question 493, task 25.9); and Windows 3.0 and 3.1x in 386 enhanced mode as WDM drivers on WINWDM, an external dependency the user installs, never bundled or copied in (maintainers). DOS and Windows 1 to 3, Windows 3.1 in enhanced mode included, are in rdc-usb-dos. rdc-usb-dos also carries a Windows 95 driver of its own, a monolithic Plug and Play VxD in WINusb's style, and its own 386 enhanced mode driver; each is kept side by side with the drivers here for the same system and is not installed together with them (maintainers). The class drivers are in rdc-usb-function-drivers. Each driver is the operating-system side only. The controller logic is in rdc-usb-core, which this repository embeds. Dropped by question 141: carried by rdc-usb-dos's Phase 7. This repository then has no Windows 3.x driver.

Since roadmap question 82 (maintainers: "Own VxD host later (Recommended)"), Windows 3.0 and 3.1x in 386 enhanced mode are to be served by a VxD host of this project's own, with the controller and class cores built in; no WDM driver is loaded there and nothing of WINWDM is needed (design record 0010, proposed when written and since superseded; `docs/roadmap.md`, Phase 23). The decision on WINWDM above stands as written; nothing of WINWDM is used, bundled, copied in, installed or tracked here. Dropped by roadmap question 141 (maintainers: "rdc-usb-dos only (Recommended)"): Windows 3.x in 386 enhanced mode is carried by rdc-usb-dos's Phase 7 and this repository has no driver for it; the text above stands as history.

It began from two existing projects, named in `README.md`. Code arrives in any order, core by core (maintainers: "Any order, core by core"); an improvement comes after the code it improves. This replaces the order decided earlier, the layout, then the WINusb code, then the xHCI98 code.

## Status

Code has arrived in every source folder the layout below names. `src/wdm` holds the xHCI bus driver, the EHCI driver (`src/wdm/ehci`), the helper (`src/wdm/hlpr`), the connection manager (`src/wdm/cm`), the USB4 networking miniports (`src/wdm/net`), `RDCUPFW.SYS` (`src/wdm/pfw`), the safe-removal mark service (`src/wdm/mark`), this project's `usbd.sys` (`src/wdm/usbd`) and the INFs for the older systems' class drivers (`src/wdm/class`); `src/vxd` `RDCUPFW.VXD` (`src/vxd/pfw`); `tests/ntwdm` the WDM 1.0 test driver. The installer (`src/installer`), the installed-system USB boot converter (`src/bootconv`), the USB Tree (`src/tree`), the shared interfaces (`src/include`), the tests (`tests`) and the build, check and packaging scripts (`scripts`) are here too. What each driver has been read on, and on which system, is recorded in `docs/testing/`.

## Repository layout

| Path | Holds |
|---|---|
| `src/include` | Interfaces shared between the drivers and the user-mode programs |
| `src/vxd` | VxD: Windows 95, 98 SE and ME. The Windows 95 host, `RDCUHCD.VXD`, was retired (roadmap question 493, task 25.9); `src/vxd/pfw` serves Windows 95, 98 SE and ME |
| `src/wdm` | WDM: Windows 98 to 10; `src/wdm/class` holds the INFs that install rdc-usb-function-drivers' drivers on Windows 95 and NT 3.1 to 4.0 under rdc-winwdm |
| `src/installer` | The installer |
| `src/bootconv` | The installed-system USB boot converter |
| `src/tree` | The USB Tree tool |
| `tests` | Tests: the host suites (`tests/host`), the guest scripts and rigs (`tests/guests`), the QEMU composite fixture (`tests/qemu`), the WDM 1.0 test driver (`tests/ntwdm`) and the `usbd.sys` mutation run (`tests/usbd`) |
| `scripts` | Build, check and packaging scripts |
| `releases` | Published base download files and SHA-256 inventories by version |
| `docs` | User documents, architecture, roadmap, design records, issues, build and test, test records, provenance |
| `external`, `tools` | Local reference mirrors and toolchains, git-ignored except a README |

## The rules that define this repository

- A driver here supplies services to rdc-usb-core and presents the result to its operating system. Controller logic does not belong here: if a fix is about how a controller behaves, it goes to rdc-usb-core.
- Each operating-system folder builds with that system's own toolchain and uses only what that system provides. Keep an explicit list of the imports each binary may use, and check it in the build.
- Every value a driver reads from the registry or a configuration file is written by its installation file and documented in `docs/using/`.
- In the NT and WDM drivers, every function's IRQL requirement is readable at the function, and whether its caller holds a lock (maintainers: "Every function, no blanket"; xHCI98's own rule allowed a file-header blanket, so arriving files that rely on one do not yet meet it).
  - Arriving code meets this rule by `docs/roadmap.md`, task 2.10: the statements are added after the arrival, file by file, each checked against the code (maintainers: "Added after arrival, file by file").
- Do not refuse what a client driver sends unless there is evidence the operating system's own USB stack refuses the same input. A check stricter than the system's own breaks drivers the system tolerates.
- User-visible strings (installer, Tree, readme texts) are the maintainers' wording. New ones are drafts until approved.
- The names Windows shows (maintainers): the driver provider is `Retro Driver Consortium`, and every driver carries the suffix ` (RDC)` in the name Device Manager shows for it, except manufacturers' drivers. The same holds in rdc-usb-function-drivers. File and registry setting names (maintainers): output files carry the prefix `rdcu`, within 8.3, subject to the collision check recorded in `docs/roadmap.md`; registry settings are named `RdcUsb` plus xHCI98's wording, as `RdcUsbDeviceIsolation` for xHCI98's `XhciDeviceIsolation`; the area parts are kept (`RdcUsbCm...`, `RdcUsbNet...`, `RdcUsbUas...`, and `RdcUsbQemu...` for the test build's values); a controller type is named only where a setting is specific to one (`RdcUsbXhci...`, `RdcUsbEhci...`). No setting name is shared with xHCI98.

## How work is done

This is agreed under the maintainers' blanket decision (maintainers: "Existing and future"; the roadmap, "Decided"); treat every rule here as binding and raise what does not fit.

- **Design before code.** A change of behaviour starts as a numbered record in `docs/design/`, agreed before its code is written. The record says what changes, what stays, and how it will be tested.
- **Agreement under a blanket decision.** Every design record and every `AGENTS.md` draft that exists now, as it stands, and every record written later once an independent review agrees it, is agreed under the maintainers' decision (maintainers: "Existing and future"; the roadmap, "Decided"). A question on which an independent review disagreed is not covered and goes to the maintainers.
- **The roadmap is the plan, in two files.** `docs/roadmap.md` is release 1: its phases and tasks with their state, and a final section, "Superseded", for the tasks that are superseded or not to be ticked, each with its reason. `docs/roadmap-release-2.md` takes every task of release 2 and later. A task keeps its number wherever it is, and the two files hold every number once (`scripts/check-lists.ps1` fails a number twice or missing). A release 1 task is ticked when its code is done and merged, whether or not a guest has read it (maintainers); its line says what is merged and points at the record. Each guest reading still owed is a task of its own, unticked, right after its task and numbered `N.M-R`; a reading that release 1 knowingly does not make is named in `docs/testing/untested-release-1.md`, and its `-R` task says so. That file also summarises readings owed in release 1. A reading task is ticked when its reading is recorded. Emulator readings count (maintainers: "Same rule, all repos (Recommended)"; the roadmap, question 600): a task whose full text is met by recorded emulator readings may be ticked, its line saying the readings are emulator readings; a task whose text asks for a real machine or a real device may be ticked the same way (question 653; maintainers: "Yes, for everything"): emulator readings, custom QEMU models and usb4-emu included, may close any hardware exit, each saying so, and a reading on a real machine is extra evidence, not a requirement; the earlier rule, that such a task stays open until one is read, is history.
- **Test records say what was read.** `docs/testing/` holds records: what was run, on what, and what was observed. A reading on an emulator is called that. A single reading is called single. Nothing is described as tested that was not.
- **Issues are evidence.** `docs/issues/` records each field report and known issue with what was observed, on which system and hardware, and its state.
- **Edit shared lists directly.** Add roadmap questions and notes, README status lines, arrival manifest rows, permitted differences and draft strings to their shared files. Design record 0059 is superseded and records the former workflow.
- **Maintainers decide.** Where a choice belongs to a maintainer (user-visible wording, defaults, what a release contains), ask; record the decision where it applies, with no date: no document in the rdc repositories carries a date (maintainers). A copyright notice keeps its year; an upstream release tag is not cited: use the source identity rules in `Third-party material and provenance` below (maintainers). Do not change a line that records a maintainer's decision.
  - One-time release 1 exception (maintainers): the root README and "docs/using/release-notes.md" each carry the ISO release-date line (design record 0120).
  - A file-format fact, beside the rule on dates: an INF's `DriverVer` line carries a date because the INF file format requires one. Windows templates carry `@DRIVERVER_DATE@` and `@RDCU_WINDOWS_VERSION@`. The build stamps the cut date (the local build date, or `RDCU_DRIVERVER_DATE` in `MM/dd/yyyy`) and the Windows release version from `src/include/rdcu_version.h`. `RDCU_DRIVERVER_DATE` is the same variable in every RDC repository. Windows-owned INFs carry the Windows cut date, checked by `scripts/check-driverver.ps1`. Function-driver-owned INFs match their pinned release byte for byte (design record 0113). It is not a document's date.
  - The rule on tags covers every tag, a tag in a fetch URL included (maintainers): write a version as a version (for example, "xHCI98 3.6.0.0"). Identify a fetched file by its repository, file name and SHA-256, "from that repository's releases page".

## Third-party material and provenance

The record is `docs/legal-provenance.md`. Record first-arrival hashes and upstream identities in `docs/provenance/source-files.tsv`. The live arrival manifests carry the working-tree checksums. For WINUSB 1.4, WINUSB 1.2, the NT line, WINusb and xHCI98, the source identity is the snapshot name, SHA-256 and Git blob ID of each file (maintainers: "Only our own lineage"; maintainers: "Snapshot + hashes everywhere"). No public upstream commit is pinned for these arrivals. Third-party sources retain their repository, version, commit and file evidence. For files received from RDC repositories before the squash, record the repository, path, SHA-256 and Git blob ID (maintainers: "Accept (Recommended)"). Build pins and the published msi4nt header retain their commits. The first-arrival check uses this repository's Git objects, and the live manifest check uses the working tree.

- **How the NT-line source is named** (maintainers: "We don't mention USBNT" and "earlier records should be adjusted to say winusb1.4 which is not wrong as winusb 1.4 history came from both usbnt and original winusb"; roadmap question 625). Prose names it WINUSB 1.4, in every document, earlier records included. Where a source is declared with its repository URL and commit, it reads "WINUSB 1.4 (its NT line, as it stood at 1.3)"; elsewhere "WINUSB 1.4" alone. Bare WINUSB is the original project (WINUSB 1.2); WINUSB 1.4-pre is the later snapshot. Folder, file and identifier names, URLs, SHA-256 values, commit ids, sizes, line counts, quoted decisions and quoted output are not changed.
- Never track a third-party document or binary: not a specification PDF, not a driver, not a listing. Keep them in a git-ignored folder (`external/`, `tools/`, `docs/references/`) and record where to fetch them: filename, version, SHA-256, URL.
- A fact may be tracked; the artifact it came from may not. Write facts so a fresh clone can check them: the specification section, the page, the exact command.
- Other open-source stacks are interface documentation, not source. Structure layouts, offsets, constants and observed call order may be taken; function bodies are not copied. An exception is recorded in `docs/legal-provenance.md` with the adapted file's notices kept. ReactOS 0.4.16 is an exception: function bodies may be adapted from its files whose own header says GPL-2.0-or-later, LGPL-or-later, MIT or BSD (maintainers: "Adapt compatible files (Recommended)"), each adapted file with its own entry in `docs/legal-provenance.md`, notices kept; files that say only "See COPYING", MS-PL files and files with no licence line stay reading only.
- Defeat no protection mechanism and patch no binary.
- Keep the licence statements in `README.md`, `LICENSE` and `LICENSE-docs.md` true. Write no legal conclusion into any file.

## Commits and tracked text

- Commit messages are plain statements of what changed. No `Co-Authored-By` or other attribution trailer.
- Never push, tag, sign or cut a release unless a maintainer asks for that action.
- No tracked file or commit message names a review tool, a reviewer or a review round, or a development machine by its host name.
- User documents (`README.md`, `docs/using/`, installer and tool texts) say what the software does. Testing status belongs in `docs/testing/`. The maintainers also require the release 1 notes to name the Windows 2000 SP4 standby coverage limit and point readers to the test record.
- Source is ASCII with CRLF line endings. No byte of 0x80 or above, and no control byte other than TAB, CR and LF. Documents count as source for this rule (maintainers: "Docs count as source").

## Coding style

- C only. No C++ syntax and no C runtime library in driver or core code.
  - What "C only" rules out (maintainers: "Allowed as it stands"): it rules out C++. Assembly already in arriving code, as the x86 inline assembly in xHCI98's files, is allowed as it stands; new assembly needs a design record. Assembly files that arrive are covered as well, as the NASM entry stubs of WINUSB's code (maintainers: "Yes, arriving NASM is allowed").
- Comment on why, where that is not obvious; not on what the code does.
- Error paths release everything they acquired.
- Do not assume physical addresses above 4 GB are usable.
- Take register layouts, field encodings and state transitions from the specification, not from memory, and cite the section.

## What not to do

- Do not put controller logic here; it belongs in rdc-usb-core.
- Do not copy code in from either parent project without recording where it came from in `docs/legal-provenance.md`.
- Do not commit a third-party document, binary or listing, and put no other vendor's file into a release without a recorded maintainer decision.
- Do not sign a binary by hand or let a signing key or its password reach a tracked file, a package or a log.
- Do not use undocumented operating-system internals without recording why there is no other way.
- Do not write testing status into `README.md` or `docs/using/` outside the release-notes exception above.
