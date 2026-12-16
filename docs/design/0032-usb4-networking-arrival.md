# 0032 - USB4 networking arrives: xHCI98's NDIS 5 and NDIS 6 miniports and their link to the connection manager in src/wdm/net

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Its questions Q1 to Q5 (section 14; roadmap questions 895 to 899) are decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), the recommended option of each taken, not the maintainers' own pick; an independent review agreed with each. The same review's findings are met in this revision: the stage's types headers (section 4), the core's adaptation of `net_frame.h` (section 3.4), the deny sections of the NDIS 6 lists alone (sections 3.6 and 9), the test values' exemption rows (section 6), and the rename row of `xhcinet6` (section 5). The words in brackets stand in for a name in the instruction as given. The user-visible strings of section 5.3 were left to roadmap question 30, which approves the inventoried wording.
**Roadmap tasks:** 10.1 (the Windows side of USB4 networking to `src/wdm`) and 10.2 (its settings, written by the INFs and documented), with the readings of Phase 10's exit as far as an emulator goes (section 11). The new task 10.3 (section 12). It leaves to other records and steps: the build wiring of `scripts/build-wdm.ps1`, `scripts/make-packages.ps1` and the settings check's lists, made at the batch (section 12); the installer's networking choice and its switches, which arrived with the installer (`src/installer/rdcu_inst_core.c`, `/tbnet` and `/notbnet`, `INST_TBNET_WIRED` `1` in `rdcu_inst_core.h`) and are read, not redesigned, here; the USB Tree's networking view (`src/tree/rdcu_tr_net.c`, Phase 12); the connection manager's own networking half, the network device object `cm_net.*` and the interface header `rdcu_cmnet.h`, which arrived with design record 0017 (its section 3.2, Q4).

**Source read:** xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5` (`044021d01` below), the measure of parity. Read there: every file of `src/net` by name and line count; `src/net/ndis5/sources`, `src/net/ndis6/sources` and `src/net/ndis5/makefile` in full; the two INFs `src/net/xhcinet.inf` (in full) and `src/net/xhcinet-amd64.inf` (by its differences from the first); the version resources `xhcinet.rc` and `xhcinet6.rc` (their `VALUE` lines); the `#include` lines of every C file and header of `src/net`; the heads of `net_cmif.h` and `net_upq.h`; `n5_main.c` lines 139 to 160, 200 to 320 and 370 to 430 (the configuration reads, the worker's end on 98 SE and ME, the test build's values); the string literals of `src/net` that name xHCI98, its files or its values, and its pool tags, by a search; `scripts/import-gate/xhcinet-imports.allow`, `xhcinet-imports-amd64.allow`, `xhcinet6-imports.allow` and `xhcinet6-imports-amd64.allow` by their rows per module, `net98-runtime.list`, the four `net6-*-baselines.expected` and `scripts/inf-gate/check-net-inf.ps1` by line count; `test/test_net_upq.c`, `test_net_frame.c`, `test_cm_net.c`, `test_cm_qnet.c` and `test_trnet.c` by line count and includes, and the rows of `test/run-host-tests.cmd` that build `test_net_upq`; its design record 35 (`docs/contributing/design/35-thunderbolt-networking.md`, "record 35" below) by its headings, with sections 7.1, 10 and 11 read in full. rdc-usb-core at the commit `src/wdm/core.commit` pins, `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`: its `src/usb4` by file list and `README.md`, the two `net_frame` rows of `src/ARRIVAL-xhci98.tsv`, its design records 0004 (section 3, the tiers) and 0051 (its questions 390 and 398, section 9). usb4-emu, https://github.com/yeokm1/usb4-emu, commit `043bd51623e1f1a4e2d343f44d0edd7358accced`: `docs/XDOMAIN.md`, sections 1 and 5 (in part), and its list of documents. This repository: design record 0017 (the model of this one), `arrival-plan.md` ("What is planned to come from xHCI98"), `docs/using/settings.md` (the connection manager's and USB4 networking's rows), `src/wdm/cm/rdcucm.inf` and `rdcucm-amd64.inf` (the `RdcUsbCmNet...` lines), `src/wdm/cm/rdcucm.rc`, `src/wdm/rdcu_cmnet.h` (its head), the installer's package table (`instPkgFiles`, `src/installer/rdcu_inst_core.c`), `scripts/imports/README.md` and `systems-9x.list`, `docs/gap-analysis/wdm9x.csv`, `scripts/arrival-wdm/README.md` and `arrival.py`'s options, the networking rows of `scripts/arrival-installer/renames-additions.json`, `scripts/settings/exemptions.allow`, `scripts/check-settings.ps1` (its list of counted-string macros), and `docs/testing/xhci98-3.6.0.0-reference-build.md`.

This is a design only. No code is written and no file is moved by the record itself; the arrival it describes starts by its section 12.

## 1. What this record settles, and what it leaves open

It proposes, as design record 0017 did for the connection manager:

- where each file of xHCI98's `src/net` goes: the two miniports, the shared glue to the connection manager, the 98 SE and ME upcall queue, and the INFs (section 3);
- how the two images build against rdc-usb-core's `src/usb4`, where the frame code `net_frame.*` already is, and on which toolchains (section 4);
- the names the arriving parts take, those already decided and those proposed (section 5), and their settings, task 10.2 (section 6);
- the INFs, the packages' folders and the installer's file rows (section 7);
- how "no behaviour beyond xHCI98's" is held: the permitted changes and the arrival check (section 8);
- where the arriving code meets the rules of `AGENTS.md` (section 9), what the provenance record gets (section 10), how it will be tested, with what QEMU and usb4-emu can and cannot show (section 11), and the order of work (section 12).

"As it stands" means here what record 0001 says it means (its section 1): the files arrive with their content at `044021d01`, changed only by the permitted changes of section 8.

## 2. What arrives, measured

Lines are as `git show 044021d01:<path> | wc -l` counts them.

| Part | Files at `044021d01` | Lines | Where it is or goes |
|---|---|---|---|
| The NDIS 5 miniport, `xhcinet.sys` (`src/net/ndis5`) | `n5_cm.c` 152, `n5_data.c` 1,201, `n5_main.c` 1,005, `xhcinet.h` 224 | 2,582 | `src/wdm/net/ndis5` (Q1) |
| Its build files | `sources` 82, `makefile` 4, `xhcinet.rc` 42 | 128 | The same, renamed (section 5) |
| The NDIS 6.20 miniport, `xhcinet6.sys` (`src/net/ndis6`) | `n6_cm.c` 134, `n6_data.c` 888, `n6_main.c` 434, `n6_oid.c` 403, `xhcinet6.h` 176 | 2,035 | `src/wdm/net/ndis6` (Q1) |
| Its build files | `sources` 70, `makefile` 4, `xhcinet6.rc` 42 | 116 | The same, renamed |
| The glue to the connection manager's interface | `net_cmif.c` 262, `net_cmif.h` 71 | 333 | `src/wdm/net` (Q1) |
| The deferred upcalls' queues of 98 SE and ME | `net_upq.c` 217, `net_upq.h` 103 | 320 | `src/wdm/net` (Q2) |
| The frame code | `net_frame.c` 698, `net_frame.h` 220 | 918 | rdc-usb-core `src/usb4`, arrived (its `src/ARRIVAL-xhci98.tsv`, tier A of its record 0004); not here |
| The INFs | `xhcinet.inf` 171, `xhcinet-amd64.inf` 127 | 298 | `src/wdm/net` as `rdcunet.inf` and `rdcunet-amd64.inf` (section 7) |

So 5,812 lines arrive here, and 918 are already in rdc-usb-core. The two miniports' C files and headers are the 9 files and 4,617 lines that rdc-usb-core's record 0004 (section 3.1) counts for xHCI98's `src/net/ndis5` and `ndis6`, all of them operating-system glue. Of the rest, record 0004 (section 3.2) puts `net_cmif.*` in tier G, the driver half, and `net_upq.*` in tier B, free of operating-system calls but about Windows (NDIS deferral on 98 SE); rdc-usb-core's question 398 (its record 0051, section 9) moved neither into its `src/usb4`, as rdc-usb-dos's roadmap needs no networking.

Beside them, already here: the network device object `src/wdm/cm/rdcu_cm_net.c` and `.h`, compiled into `rdcucm.sys`, and the interface they answer, `src/wdm/rdcu_cmnet.h`, with its own GUID and the hardware id `RDCUCM\TBNET` (design record 0017, section 3.2); the six `RdcUsbCmNet...` values, written by `rdcucm.inf` and `rdcucm-amd64.inf` with `RdcUsbCmNet` at `0` and read by `rdcu_cm_reg.c` (section 6); the Tree's networking view and its suite `tests/host/test_trnet.c`.

### 2.1 What the two images are

As record 35, section 7.1, has them, and the two `sources` files say:

| Image | NDIS | Systems | Toolchain |
|---|---|---|---|
| `xhcinet.sys`, x86 | 5.0, a WDM lower edge (`NDIS50_MINIPORT`, `NDIS_WDM`, `USE_KLOCKS`) | 98 SE, ME, 2000, XP, Vista, 7 | MSVC 6.0 and the Windows 2000 DDK |
| `xhcinet.sys`, amd64 | 5.1 (`NDIS51_MINIPORT`) | XP x64, Server 2003 x64, Vista x64, 7 x64 | WDK 7.1, `x64 WNET` |
| `xhcinet6.sys`, x86 | 6.20 (`NDIS620_MINIPORT`) | 8, 8.1, 10 (32-bit) | WDK 7.1, `x86 WIN7` |
| `xhcinet6.sys`, amd64 | 6.20 | 8, 8.1, 10 (64-bit) | WDK 7.1, `x64 WIN7` |

The NDIS 5 image serves Vista and 7 too, under NDIS 6's wrapper; 8 and later load no NDIS 5 miniport, which is why the NDIS 6.20 image exists (record 35, section 7.1). Both images run as the one service `xhcinet`, never both on one system, chosen by the INF's decorated models sections (`xhcinet.inf`'s head). Each is the function driver of the connection manager's network PDO, `XHCICM\TBNET` (`RDCUCM\TBNET` here), and reaches the connection manager only through the interface of `xhci_cmnet.h` (`rdcu_cmnet.h` here), asked for by `net_cmif.c`. The x86 NDIS 5 image alone compiles `net_upq.c` (`src/net/ndis5/sources`: "the x86 image alone, so the x64 one is unchanged by them").

## 3. Placement, file by file

### 3.1 The rule used

Record 0017's (its section 3.1): a file that makes an operating-system call, or whose decisions are about a Windows interface though it makes none, comes here; tiers A and P are rdc-usb-core's. A Windows-side file arriving in `src/wdm` takes the prefix `rdcu_`; a file named after one of xHCI98's programs takes that program's decided name.

### 3.2 The miniports: `src/wdm/net/ndis5` and `src/wdm/net/ndis6`

`src/wdm/net`, a folder of its own beside `src/wdm/cm`, `src/wdm/hlpr` and `src/wdm/ehci`, with the two miniports in subfolders of their own as xHCI98 has them (Q1): `n5_cm.c` as `rdcu_n5_cm.c`, `n5_data.c` as `rdcu_n5_data.c`, `n5_main.c` as `rdcu_n5_main.c`, `xhcinet.h` as `rdcunet.h`, `xhcinet.rc` as `rdcunet.rc`, with `sources` and `makefile`, in `src/wdm/net/ndis5`; `n6_cm.c`, `n6_data.c`, `n6_main.c`, `n6_oid.c` as `rdcu_n6_*.c`, `xhcinet6.h` as `rdcunet6.h`, `xhcinet6.rc` as `rdcunet6.rc`, with `sources` and `makefile`, in `src/wdm/net/ndis6`. The relative layout is xHCI98's, so each `#include` of section 2 is unchanged but for the file names: the miniports' headers include `"..\net_frame.h"`, `"..\net_cmif.h"` and (NDIS 5) `"..\net_upq.h"` from the folder above, and `rdcu_n5_main.c` and `rdcu_n6_main.c` include `"../../xhci_version.h"`, which becomes `"../../rdcu_version.h"` by the row `rdcu_cm_entry.c`'s include already follows, found at the stage's top (section 4).

### 3.3 The shared glue and the upcall queue: `src/wdm/net`

`net_cmif.c` and `net_cmif.h` as `rdcu_net_cmif.c` and `rdcu_net_cmif.h`, and `net_upq.c` and `net_upq.h` as `rdcu_net_upq.c` and `rdcu_net_upq.h`, at the top of `src/wdm/net`, where both miniports' `sources` compile them by path (`..\net_cmif.c`, `..\net_upq.c`). `rdcu_net_cmif.h`'s `#include "../xhci_cmnet.h"` becomes `#include "../rdcu_cmnet.h"`, which finds `src/wdm/rdcu_cmnet.h` in the tracked tree and in the stage alike; `rdcu_net_upq.h`'s `#include "../xhci_compat.h"` finds `src/wdm/xhci_compat.h`, already here.

`net_upq.*` is tier B, and rdc-usb-core's question 398 left it here (Q2). `arrival-plan.md`'s placement table lists it with `cm_netr.*` and `net_frame.*` for rdc-usb-core ("USB4 networking, the operating-system-independent parts"); design record 0017's F5 left that row to this record, and the arrival brings it in line: `net_upq.*` moves to the row of the Windows side, `cm_netr.*` and `net_frame.*` stay with rdc-usb-core, where its `src/usb4` holds them.

### 3.4 The frame code, from rdc-usb-core

`net_frame.c` and `net_frame.h` are in rdc-usb-core's `src/usb4` at the pinned commit, "their content unchanged by the move" (its `src/usb4/README.md`), arrived with line endings and comments changed (the two rows of its `src/ARRIVAL-xhci98.tsv`) and one adaptation: `net_frame.h` includes `"rdcutypes.h"` where xHCI98's includes `"../xhci_compat.h"` (its line 25; the row of `net_frame.h` in the core's `scripts/arrival/permitted-adapt.json`). Nothing of them is copied here: the stage of section 4 puts the core's two files in its `net\`, where both `sources` files compile `..\net_frame.c` and both miniports' headers include `"..\net_frame.h"`, as they stand. The build's pin check already holds the core's `src/usb4` to `src/wdm/core.commit` (`scripts/build-wdm.ps1`, the check of `$coreUsb4Rel`), so the network images build against the frame code of that commit. Their suite, `test_net_frame`, is the core's (`tests/xhci98/test_net_frame.c` there).

### 3.5 What is already here

`rdcu_cm_net.c`, `rdcu_cm_net.h` and `rdcu_cmnet.h` (section 2) are not touched by this arrival; Phase 10 reads them (section 11). `test_trnet` is here already.

### 3.6 Build, install and check inputs

| File at `044021d01` | To | Note |
|---|---|---|
| `src/net/ndis5/sources`, `makefile`; `src/net/ndis6/sources`, `makefile` | `src/wdm/net/ndis5`, `src/wdm/net/ndis6` | Targets `rdcunet` and `rdcunet6`; defines, flavours (release `fre`, test `chk_qemu`), the refusal of `XHCI_EXTRA_DEFINES`, `NTNOFPO`, the x86 NDIS 5 `.rdata` merged into `.text`, the NDIS 6 image's refusal of any environment but `Win7`, all kept; source names by section 5 |
| `xhcinet.rc`, `xhcinet6.rc` | `rdcunet.rc`, `rdcunet6.rc` | Strings by section 5.3, in the form of `src/wdm/cm/rdcucm.rc` |
| `src/net/xhcinet.inf`, `xhcinet-amd64.inf` | `src/wdm/net/rdcunet.inf`, `rdcunet-amd64.inf` | Section 7 |
| `scripts/import-gate/xhcinet-imports.allow`, `-amd64.allow`, `xhcinet6-imports.allow`, `-amd64.allow` | `scripts/imports/` as `rdcunet.sys-x86.allow`, `rdcunet.sys-amd64.allow`, `rdcunet6.sys-x86.allow`, `rdcunet6.sys-amd64.allow` | Their evidence columns kept as facts, as `rdcucm.sys-x86.allow` keeps xHCI98's; the `[deny]` sections of the two `xhcinet6` lists carried as comments, as `rdcucm.sys-x86.allow` carries its own, since a name not listed fails already (section 9); the two `xhcinet` lists have none |
| `scripts/import-gate/net98-runtime.list`, `net6-*-baselines.expected` | Not carried | The 98 SE and ME evidence is held here by `docs/gap-analysis/wdm9x.csv` through `systems-9x.list` (section 9); the 8.1 and 10 baselines are xHCI98's gate's own records of export sets, kept as its facts in the lists' notes |
| `scripts/inf-gate/check-net-inf.ps1` (591 lines) | Not carried now (Q5) | Section 8 |
| `test/test_net_upq.c` | `tests/host/test_net_upq.c` | Section 11.2 |

### 3.7 Not carried

Nothing of `src/net` is left out. The two kinds of xHCI98 file above that are not carried are checks of xHCI98's own build whose work this repository's checks already do (`net98-runtime.list`, the baselines) or that Q5 leaves for now (`check-net-inf.ps1`).

## 4. Building against rdc-usb-core

- **The pin.** `src/wdm/core.commit` names `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, at which `src/usb4` holds `net_frame.c` and `net_frame.h` (and `cm_netr.*`, which `rdcucm.sys` builds). No step of the pin is needed.
- **The staged tree.** `scripts/build-wdm.ps1` builds the two images as it builds the connection manager (design record 0017, section 4): a stage of its own, `out\wdm\stage\<arch>-<flavour>-net` for `rdcunet.sys` and `-net6` for `rdcunet6.sys`, that reproduces xHCI98's relative layout so that every `#include` arrives as it stands but for the names: the stage's top holds `src/include`'s headers (`rdcu_version.h` among them), the core's top-level files as the connection manager's stage takes them (`Get-CoreStageFiles`, the core's `src/include/rdcutypes.h` and `src/xhci/xhci_types.h` among them, which `rdcu_cmnet.h` line 62 and `xhci_compat.h` line 14 include as `"xhci_types.h"`), `src/wdm/xhci_compat.h` and `src/wdm/rdcu_cmnet.h`; its `net\` holds `src/wdm/net`'s top files, the core's `src/usb4/net_frame.c` and `net_frame.h`, and a copy of the core's `rdcutypes.h`, which `net_frame.h` includes by bare name and the miniports' `sources` do not search for (their `INCLUDES` are the kit's), as the connection manager's stage puts it in its `cm\`; its `net\ndis5\` or `net\ndis6\` the miniport's folder, where the build runs. A file in both `src/wdm/net` and the core's `src/usb4` stops the build, as the connection manager's stage stops on a file in two of its sources.
- **The toolchains** (Q4). As xHCI98's two `sources` files have them, and as the reference build made both images, release and qemu, with the maintainers' copies of these kits, each held to its import list and flavour marker, every one of those gates passing (`docs/testing/xhci98-3.6.0.0-reference-build.md`, "The other binaries of the build"): `rdcunet.sys` x86 with MSVC 6.0 and the Windows 2000 DDK (`fre`, `chk_qemu`), as `rdcucm.sys` x86; `rdcunet.sys` amd64 with WDK 7.1 `x64 WNET`, as `rdcucm.sys` amd64; `rdcunet6.sys` with WDK 7.1 in its `WIN7` environment on both architectures (`setenv <WDK> free|checked x86 WIN7 no_oacr`, and `x64`), the one kit here whose `ndis.h` and `lib\win7\<arch>\ndis.lib` carry NDIS 6.20 (`src/net/ndis6/sources`). `build-wdm.ps1` runs no `WIN7` environment today; the network stage adds it.
- **The flavours stay**: release and the test build, derived from `BUILD_ALT_DIR` exactly as the `sources` files derive them, with the marker strings of section 5.1.
- **What is adapted later.** Nothing of the frame code changes for this arrival. Should rdc-usb-core change `net_frame.*` behind an adapter of its own, the miniports follow that seam, as `rdcucm.sys` follows the core's for tiers A and P (design record 0017, F3).

## 5. Names

### 5.1 Decided

The rules of `AGENTS.md` ("The names Windows shows"; "File and registry setting names"), applied as records 0001 and 0017 apply them. Decided already:

- By the installer's and the Tree's arrival (maintainers: "Accept as proposed"; the rows of `scripts/arrival-installer/renames-additions.json`), and entered in design record 0017, section 5.1: `rdcunet.sys`, `rdcunet6.sys`, `rdcunet.inf`, `rdcunet.cat`, and the service `rdcunet` (xHCI98's `xhcinet.sys`, `xhcinet6.sys`, `xhcinet.inf`, `xhcinet.cat`, `xhcinet`).
- The network PDO's hardware id `RDCUCM\TBNET`, by the map's `XHCICM` row (`scripts/arrival-wdm/renames-additions.json`, design record 0017, section 3.2), which the INFs' model lines and `Ndi` `DeviceID` take.
- `RdcUsbNetMtu` for xHCI98's `XhciNetMtu`, by the rule of `AGENTS.md`, already documented under that name (`docs/using/settings.md`, "USB4 networking").
- The flavour markers `RDCUXHCI_FLAVOUR_RELEASE` and `RDCUXHCI_FLAVOUR_QEMU` for `XHCI98_FLAVOUR_RELEASE` and `XHCI98_FLAVOUR_QEMU` (`NET_FLAVOUR_NAME`, `NET6_FLAVOUR_NAME`), by the bus driver's row; the version string `"xhcinet "` becomes `"rdcunet "` by the `xhcinet` row. The bare `xhcinet6` of `n6_main.c` (line 26, `"xhcinet6 "`) is matched by no row (the `xhcinet6.sys` row takes the file name whole, and the `xhcinet` row matches whole words): it takes a row of its own, 5.2.
- C identifiers are not renamed but those that hold `XHCI98` (maintainers: "Only the ones naming xHCI98"; record 0001, section 6): `NET_*`, `NET6_*`, `NetCmIf*`, `NetUpq*` and the interface's `XHCI_CM_NET_*` stay.
- The version: the package's, from `src/include/rdcu_version.h`, as `rdcucm.sys`'s; each INF's `DriverVer` stamped by the build.

### 5.2 Proposed (Q3)

| What | xHCI98 3.6.0.0 | Proposed |
|---|---|---|
| The arriving files | `n5_*.c`, `n6_*.c`, `net_cmif.*`, `net_upq.*`; `xhcinet.h`, `xhcinet6.h`, `xhcinet.rc`, `xhcinet6.rc`; `xhcinet-amd64.inf` | `rdcu_n5_*.c`, `rdcu_n6_*.c`, `rdcu_net_cmif.*`, `rdcu_net_upq.*` (the prefix of section 3.1); `rdcunet.h`, `rdcunet6.h`, `rdcunet.rc`, `rdcunet6.rc` (the program's name); `rdcunet-amd64.inf`, packaged as `rdcunet.inf` |
| The NDIS 6 image's bare name, in its version string | `xhcinet6` (`n6_main.c` line 26) | `rdcunet6`, a word row for C strings and text added to the map at step 2, as the `xhcinet` row is |
| The miniports' pool tag | `'tNhX'` (`NET_TAG`, `NET6_TAG`, shown as `XhNt` in a pool dump) | `'tNdR'` (shown as `RdNt`, as the connection manager's `'mCdR'` shows as `RdCm`) |
| The 98 SE and ME log name | `HKR,NDIS,LogDriverName,,XHCINET` | `RDCUNET` |
| The test build's values of the adapter's key (`n5_main.c`, the qemu flavour alone) | `XhciQemuThreadRefNet`; `XhciQemuThreadExitSleep`, `XhciQemuThreadExitOld` | `RdcUsbQemuThreadRefNet` (as `RdcUsbQemuThreadRefCm`); `RdcUsbQemuThreadExitSleep`, `RdcUsbQemuThreadExitOld`, the bus driver's names already (`scripts/settings/exemptions.allow`) |

Read at step 2 against `docs/names-to-avoid.md` (task 0.9).

### 5.3 User-visible strings

The form approved for the bus driver: xHCI98's text without its own prefix, with the suffix ` (RDC)`; the provider, `Mfg` and disk name as decided for `rdcuxhci.inf` and used by `rdcucm.inf` (`Retro Driver Consortium`, `Retro Driver Consortium`, `RDC USB Driver Disk`). The maintainers approved the inventoried wording (roadmap question 30):

| Where | xHCI98 | Wording |
|---|---|---|
| `NetDesc`, the adapter's name in Device Manager | `xHCI98 Thunderbolt Networking` | `Thunderbolt Networking (RDC)` |
| `SvcDesc` | `xHCI98 Thunderbolt Networking (xhcinet)` | `Thunderbolt Networking (RDC)` |
| `MtuDesc`, the Advanced tab's entry | `MTU` | `MTU` |
| `OID_GEN_VENDOR_DESCRIPTION` (`NET_VENDOR_DESC`, `NET6_VENDOR_DESC`) | `xHCI98 Thunderbolt networking` | `Thunderbolt networking (RDC)` |
| The version resources' `FileDescription` | `xhci98 Thunderbolt networking`; `xhci98 Thunderbolt networking (NDIS 6)` | `Thunderbolt networking (RDC)`; `Thunderbolt networking, NDIS 6 (RDC)` |
| `CompanyName`, `LegalCopyright`, `ProductName` | xHCI98's | As `src/wdm/cm/rdcucm.rc` has them |

## 6. Settings (task 10.2)

Task 10.2 names six things: on or off, the MTU, the buffers, end-to-end flow control, the polling period and the interrupt; and on 8 to 10 the adapter values NDIS reads itself, written at every install. They live in two keys.

- **In the Thunderbolt or USB4 controller's driver key**, read by the connection manager: `RdcUsbCmNet` (on or off, default `0`), `RdcUsbCmNetPollMs` (`1`), `RdcUsbCmNetRxFrames` and `RdcUsbCmNetTxFrames` (the buffers, `128` each), `RdcUsbCmNetE2E` (`1`), `RdcUsbCmNetInterrupt` (`1`). They arrived with record 0017: `rdcucm.inf` writes them (its lines 270 to 277) and `rdcucm-amd64.inf` (212 to 219), `rdcu_cm_reg.c` reads them (its lines 56 to 61), and `docs/using/settings.md` documents them with the connection manager's settings. This arrival changes none of them; their rows lose nothing, as they say nothing of "not yet built".
- **In the network adapter's own driver key**, read by the miniport: `RdcUsbNetMtu`, written by `rdcunet.inf` and `rdcunet-amd64.inf` at `1500` with no-overwrite (`FLG_ADDREG_NOCLOBBER`, a string, the form the Advanced tab writes), its `Ndi\params\RdcUsbNetMtu` entries giving the Advanced tab its range `1500` to `65522` (`xhcinet.inf`, "The driver's values"). At the arrival its row in `docs/using/settings.md` leaves "The settings of the parts not yet built" for a section of its own and loses "Not yet built"; the miniport reads it by `NdisReadConfiguration` with `NDIS_STRING_CONST("RdcUsbNetMtu")` (`n5_main.c` line 144, `n6_main.c` line 49 as xHCI98 has them), a macro the settings check already reads (`scripts/check-settings.ps1`, its list of counted-string macros, line 841). Whether the check reads the `Ndi\params\...` lines as values of their own (`ParamDesc`, `type`, `default` and the rest) is read at step 3; if it does, they are taught to it as the Advanced tab's description of `RdcUsbNetMtu`, not as settings.
- **On 8, 8.1 and 10, the values NDIS reads itself**: the NDIS 6 install sections carry `*IfType=6`, `*MediaType=0` and `*PhysicalMediaType=0` as directives of the install section, which Setup writes to the driver key at each install (`xhcinet.inf`'s comment on `[Net6.Dev.NTx86]`), not through an `AddReg` with no-overwrite. They are Windows' names, not this project's settings; `docs/using/settings.md` already says so, and keeps saying it beside the MTU's row.
- **The test build's values** (5.2): read by the qemu flavour alone, written by no INF; `RdcUsbQemuThreadRefNet`, `RdcUsbQemuThreadExitSleep` and `RdcUsbQemuThreadExitOld` each get a `test-build` row of the folder `src/wdm/net` in `scripts/settings/exemptions.allow`, as the bus driver's test values have rows of the folder `src/wdm` there, the last two among them (maintainers: "Exempt the test values").

So once the miniports arrive, every value task 10.2 names is written by an INF and documented, and the settings check finds each value the arrived code reads written and documented. Task 10.2 is ticked on that check's run over the arrived tree, recorded in `docs/testing/` as a host check (nothing a guest shows changes whether an INF line and a document row exist); that the values are written in a driver key as installed is read again with U1 (section 11.4).

## 7. INFs, packages and the installer's file rows

### 7.1 The INFs

Two, as xHCI98 has them. `rdcunet.inf`, the 32-bit file: the undecorated models and install section for 98 SE and ME (`DevLoader` `*ndis`, `DeviceVxDs` `rdcunet.sys`, the `Ndi` keys of the Windows 98 DDK's network layout, and no copy: the 98 SE and ME sections copy nothing, and the installer's `inst_place9x_dir` puts `rdcunet.sys` in `SYSTEM`, `rdcu_inst_core.c` lines 9023 to 9027), the undecorated and `NTx86` models for 2000, XP, Vista and 7 installing `rdcunet.sys` (the `NTx86` line kept beside `NTx86.6.2` for the reason `xhcinet.inf` gives: Vista's and 7's driver store staged only the decorated sections' files once the line had a decoration), and `NTx86.6.2` for 8, 8.1 and 10 installing `rdcunet6.sys`; both NT installs as the one service `rdcunet`, `Characteristics` `0x84` and `BusType` `15`. `rdcunet-amd64.inf`, the 64-bit twin: no undecorated section, `NTamd64` for XP x64 to 7 x64 installing `rdcunet.sys` x64, `NTamd64.6.2` for 8 to 10 x64 installing `rdcunet6.sys` x64, and `CatalogFile=rdcunet.cat`. The class (`Net`), the models, the sections and the start types stay as they are; the renames of section 5, the value of section 6 and the strings of 5.3 are the changes.

### 7.2 The packages

The installer's table already names them (`instPkgFiles`, `rdcu_inst_core.c` lines 7016 to 7025): `cm\tbnet\rdcunet.inf` and `cm\tbnet\rdcunet.sys` in each family folder of design record 0012 (`98-me\`, `nt-x86\`, `nt-x64\`), `cm\tbnet\rdcunet6.sys` in `nt-x86\` and `nt-x64\`, and `cm\tbnet\rdcunet.cat` in `nt-x64\`, where `rdcunet-amd64.inf` is packaged as `rdcunet.inf`. `scripts/make-packages.ps1` places them, and `scripts/sign-test.ps1` makes and test-signs `rdcunet.cat` and signs the two x64 images with the one test certificate (record 0012, section 5), at the batch (section 12). The check of `instPkgFiles` against the package that record 0017 names (its step 10) covers `cm\tbnet\` with the rest.

### 7.3 The installer

Its networking choice, `/tbnet` and `/notbnet`, its decision `inst_tbnet_decide` and its install of the adapter arrived with it (`INST_TBNET_WIRED` `1`); this record turns none of that and reads it with the packages (E2, U1).

## 8. What is carried unchanged, and the arrival check

Behaviour: "No behaviour beyond xHCI98's" (`roadmap.md`). The permitted changes are record 0001's (its section 7), as record 0017 applies them (its section 8): (1) the names of section 5; (2) the paths of sections 3 and 4 and the `#include` lines and `sources` entries that follow; (3) the line endings; (4) the INF lines that change with the names and settings; (5) a head comment naming the source file and commit on each file changed on arrival; (6) none; (7) comment text (maintainers: "Rewrite on arrival"); (8) none: nothing is removed. There is no change 9.

**The check** is `scripts/arrival-wdm`, extended, not a new tool: a plan of its own, `scripts/arrival-wdm/net-xhci98.json`, run by `arrival.py --plan` (an option it has), with a manifest per folder (`src/wdm/net/ARRIVAL.tsv`, `src/wdm/net/ndis5/ARRIVAL.tsv`, `src/wdm/net/ndis6/ARRIVAL.tsv`), so that the shared plan `wdm-xhci98.json` is not touched by this lane; the rename rows of 5.2 and the INF, `.rc` and build files' line rules go into `renames-additions.json` and `permitted-differences.json`, which other lanes change too, so their rows are added at the merge. A C file is compared by C tokens with comments removed, after the merged map; an INF or build file line by line. `net_frame.*` is not in the plan: the core's arrival check holds it (its `scripts/arrival/strip_compare.py --plan scripts/arrival/src-xhci98.json`).

**The INF gate** (Q5). xHCI98 holds its two network INFs with `check-net-inf.ps1` on every build. Here the arrival check holds every line of `rdcunet.inf` and `rdcunet-amd64.inf` to xHCI98's at `044021d01`, as xHCI98 released them (this repository's reference build did not run xHCI98's networking INF gate: `docs/testing/xhci98-3.6.0.0-reference-build.md`, "Not run"), with the renames and the line rules alone, and the settings check holds their values; the gate's own rules (the decorated sections, the staged files) are read again with the packages, E1, and carried then if E1 or the packages show a need.

**The import lists come along** (3.6), **and the log is unchanged**: the miniports log through the connection manager's `Log` (record 35, section 8.4; `src/net/ndis5/sources`: "this driver has no port-0xE9 mirror").

## 9. The rules of AGENTS.md, as the code stands

| Rule | At `044021d01` | At arrival |
|---|---|---|
| Controller logic belongs in rdc-usb-core | The frame code is there; the miniports, the glue and the 98 SE upcall queue are about Windows (record 0004, section 3.2) | Here; `net_upq.*` by rdc-usb-core's question 398 |
| ASCII, CRLF | xHCI98's files are ASCII, stored with LF | Met by the arrival's line endings; the text check reads the tree |
| C only, no C runtime in driver code | C89. The NDIS 6 lists deny `memset` and `memcpy` ("a C runtime import"). `n5_main.c`'s worker end on 98 SE and ME (`netWorkerEnd9x`, x86 alone) is MSVC inline assembly, three `__asm` blocks, the event form of the bus driver's thread end (record 35, section 19) | The assembly arrives as it stands (maintainers: "Allowed as it stands"; new assembly needs a design record) |
| Imports listed and checked | xHCI98's lists, by rows per module: `xhcinet` x86 46 (`NDIS.SYS` 27, `ntoskrnl.exe` 15, `HAL.dll` 4); amd64 42 (21 and 21); `xhcinet6` x86 37 (24, 11, 2) and amd64 36 (24 and 12); the two `xhcinet6` lists each have a `[deny]` section of three names (`memset`, `memcpy`, `NdisMRegisterMiniport`), the two `xhcinet` lists none, `NdisMRegisterMiniport` being a required NDIS 5 import there | Carried as the four lists of 3.6; the import check holds each image to its list. `rdcunet.sys-x86.allow` is named in `systems-9x.list` for 98 SE and ME: each of its 46 rows is registered on both by `docs/gap-analysis/wdm9x.csv` (read row by row for this record: none `missing`), so the table stands where xHCI98's gate read `NDIS.VXD`'s names and `net98-runtime.list` |
| IRQL and lock readable at each function | The files' heads say "IRQL: as each function says"; whether every function states its IRQL and lock is not read here | Added after the arrival, file by file, as for the bus driver and the connection manager (maintainers: "Added after arrival, file by file"; "Every function, no blanket"): F1, task 10.3 |
| Settings written by the INF and documented | Section 6 | Section 6 |
| Undocumented internals recorded | A search of `src/net` for "undocumented" and the like found none; the worker end's reliance on how 98 SE and ME unload the image after the adapter's removal is record 35's section 19 | Read again when the files arrive and recorded with why there is no other way if one is found (F2) |
| Do not refuse what a client sends | The miniports serve NDIS, not USB clients | Nothing to list |

## 10. Provenance

`docs/legal-provenance.md`, "Code that has arrived", gets one row per file, in the commit that brings it, by record 0001's rule (its section 9): the file here; `xhci98`, its path at `044021d01`; the commit in full; the licence and notices as xHCI98 states them (no file of `src/net` carries a notice of its own; the version resources state "GNU GPL v2 or later"), and any notice kept; what changed on arrival in a sentence; the task. The settings page's rows already carry xHCI98's `tuning.md` as their source. Record 35 says the INFs' 98 SE and ME keys follow the Windows 98 DDK's layout and the Windows 2000 DDK network guide as facts, "no DDK sample INF is copied" (`xhcinet.inf`'s head); that sentence is carried with them.

## 11. How it will be tested

### 11.1 The build

**B1.** `rdcunet.sys` for x86 (release and test) and amd64 (release and test), `rdcunet6.sys` for x86 and amd64 (release and test), link with every check passing: the text check, the import check against each list, the settings check, the arrival check of section 8, the flavour check. **B2.** The names check, `scripts/check-names.ps1`, reads the four images and the two INFs and finds no name of xHCI98's parts (`xhci98`, `XHCI98`, `xhcinet`, `XHCINET`, `XHCICM`) outside the kept names of `scripts/names/kept.allow`. **B3.** The stage's `net_frame.*` and `rdcutypes.h` are the core's at the pin (the pin check of section 4), and a file in both sources stops the build. **B4.** A check is shown to stop the build by planting what it refuses, as Phase 0's exit asks: a token outside a comment, an import not listed, a value read and not written.

### 11.2 Host suites

**H1.** `test_net_upq` (394 lines, `#include "../src/net/net_upq.h"`, built by xHCI98's runner with `..\src\net\net_upq.c`) arrives in `tests/host` with its include pointed at `src/wdm/net/rdcu_net_upq.h`, run by `tests/run-host-tests.ps1`, and passes with the count of checks it has at `044021d01`, read from xHCI98's runner on the same toolchain first (step 1). `test_net_frame` and `test_cm_net` are rdc-usb-core's; `test_trnet`, the Tree's, is here already and `test_cm_qnet`, the connection manager's tier B suite, comes with record 0017's step 5; neither is changed here.

### 11.3 Readings in QEMU as it is

QEMU has no Thunderbolt or USB4 model, so no network PDO exists in a plain guest and neither miniport binds there. What a plain guest can show, each an emulator reading named so:

| Reading | What is read |
|---|---|
| E1 | The two INFs accepted by each setup engine: staged on 98 SE and ME, 2000 SP4, XP SP3, 32-bit Vista SP2, 7 SP1 and 32-bit 8.1 or 10, and on the 64-bit guests with `rdcunet-amd64.inf` and the catalog, with no error in the setup log; the files each decorated section stages, against section 7.1 (the reading xHCI98's INF gate stood for, Q5) |
| E2 | The installer with the package of section 7.2: its package check finds `cm\tbnet\`; `/list` names the network driver for the system with `/tbnet`, and not without it |

### 11.4 Readings under usb4-emu

usb4-emu models an inter-domain link: "Two QEMU instances, each with a `usb4-host`, joined by one cable", the cable a socket chardev carried by a `usb4-xdomain` device on each side, with the discovery, the lane state and the DMA paths each connection manager builds (its `docs/XDOMAIN.md`, sections 1 and 5); its `docs/LINUX-TEST.md` is the Linux guest record 35 reads against. Roadmap question 27 makes usb4-emu available to this project as an optional dependency (`build-and-test.md`, "usb4-emu"), and question 653 lets its readings close Phase 10's exit, each saying it is an emulator reading on a model by the driver's author. No procedure here starts a linked pair yet (no document of this repository names `usb4-xdomain`), so these readings wait for one: two q35 guests on one host, each with its QMP and serial ports, the guests' setup by record 0017's section 11.4 (the fork's firmware, a fixed host identity, no unrelated xHCI behind a matching root port), written into `docs/testing/` with the first reading.

| Reading | What is read |
|---|---|
| U1 | Under the driver's own USB4 connection manager (`usb4-generic`), one guest of this project's package, `RdcUsbCmNet` `1`, against a Linux guest with its stock `thunderbolt-net`, the link plugged after both are up: the adapter's state, an address each side, `ping` both ways, a transfer of at least 100 MB both ways, unplug and plug again, the adapter disabled and enabled, the NHI disabled and enabled; on 98 SE, ME, 2000, XP, 7 x86, XP x64, 7 x64, and 8.1 or 10 in both architectures (record 35, section 11.3); the driver key's values as installed (section 6) |
| U2 | Under the firmware connection manager (`tb3-alpine-ridge`), on 98 SE, 2000 and XP, as record 35's table |
| U3 | Two guests of this project's, no Linux: this driver against itself (98 SE to 2000) |
| U4 | `RdcUsbCmNet` `0` on 2000: no request answered, no DMA path, the Linux side gives up its discovery |
| U5 | U1's rows read with xHCI98 3.6.0.0 on the same guest image, one after the other, never installed together: the same outcome for each row, the names aside |

Phase 10's exit ("two computers on systems of parity, joined by one cable, share files over it, and so do one of them and a computer running Linux") is met by U1 and U3 as emulator readings. What usb4-emu cannot show: real silicon and its firmware beyond what its models replay, a real cable's link training, and a peer running Windows' own Thunderbolt networking (record 35, section 2.5).

### 11.5 Real hardware

A second Thunderbolt or USB4 machine, a cable and a Linux computer (`testing/test-plan.md`); extra evidence, not a requirement (question 653). Not part of this record's steps.

## 12. Order of work

Each step ends in something checkable.

| Step | Work | Checkable end | Depends on |
|---|---|---|---|
| 1 | `test_net_upq` run in a clone at `044021d01` with this repository's toolchain, unchanged, as the reference (the images were built already, `xhci98-3.6.0.0-reference-build.md`) | H1's reference count, recorded in `docs/testing/` | None |
| 2 | `scripts/arrival-wdm/net-xhci98.json` with its rows; the rename rows of 5.2 and the line rules drafted for the merge; the names read against `names-to-avoid.md` | `arrival.py --plan net-xhci98.json` passes over a trial arrival, and a planted token outside a comment stops it | Q1 to Q3 |
| 3 | `src/wdm/net` arrives: the miniports, the glue, the queue, `sources`, `makefile`, the two `.rc`, the two INFs with their strings; the four import lists and `systems-9x.list`'s row; the settings page's row moved and the exemption row; `tests/host/test_net_upq.c`; `arrival-plan.md`'s placement row (3.3) | The arrival check passes; H1 | Step 2 |
| 4 | At the batch: `build-wdm.ps1`'s network stages and the `WIN7` environment (section 4), the check lists' rows, `make-packages.ps1`'s `cm\tbnet\` and `sign-test.ps1`'s catalog | B1 to B4 for the four images; the package lists every file of 7.2; task 10.2's settings check run recorded | Step 3; Q4 |
| 5 | E1, E2 | Test records | Step 4 |
| 6 | The linked-pair procedure under usb4-emu; U1 to U5 | Test records; task 10.1 and Phase 10's exit then readable | Step 5; roadmap question 27 |
| 7 | F1: the IRQL and lock statements, file by file (task 10.3) | Commits of comments only, each checked against the code | Step 3 |

Steps 1 and 2 depend on nothing of one another. Task 10.1 can be ticked when steps 3 to 6 are recorded and F1 is done; task 10.2 when step 4's settings check is recorded (section 6).

## 13. Follow-ups named here

| Name | What | When |
|---|---|---|
| F1 | IRQL and lock requirement at every function of `src/wdm/net` (the new task 10.3) | After the arrival, file by file |
| F2 | Each undocumented internal, if one is found, recorded with why there is no other way | With the file that uses it |
| F3 | `arrival-plan.md`'s placement table: `net_upq.*` with the Windows side (3.3; design record 0017, F5) | Step 3 |

## 14. Questions

Each lists the possible answers and the recommended one. Each was decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option taken, not the maintainers' own pick; an independent review agreed with each. The words in brackets stand in for a name in the instruction as given. The roadmap carries each under its own number.

1. **Q1. Where USB4 networking's Windows side sits** (roadmap question 895; sections 3.2 and 3.3). (a) `src/wdm/net`, a folder of its own, the two miniports in `ndis5` and `ndis6` below it and the shared glue and queue at its top, as xHCI98's `src/net` is laid out. (b) The same files flat in `src/wdm/net`, the `sources` and `.rc` files of the two images side by side under distinct names. (c) In `src/wdm/cm` beside the network device object. Recommended: (a): every `#include` and `sources` path is unchanged but for the names, each image keeps a folder its `build` runs in, and the connection manager's folder and stage stay as they are. Taken: (a).
2. **Q2. Where `net_upq.*` sits** (roadmap question 896; section 3.3). (a) Here, in `src/wdm/net`, as rdc-usb-core's question 398 left it, and `arrival-plan.md`'s placement row brought in line with that. (b) Proposed to rdc-usb-core for its `src/usb4`, the miniport built against it there. Recommended: (a): only the x86 NDIS 5 image on 98 SE and ME uses it, rdc-usb-dos needs no networking, and the core decided not to take it. Taken: (a).
3. **Q3. The names of section 5.2** (roadmap question 897). (a) As drafted: the files with the prefix or the program's name, the pool tag `'tNdR'`, the log name `RDCUNET`, and the test build's values by the rule of `AGENTS.md`. (b) xHCI98's tag and log name kept, since they name no file or setting. Recommended: (a): every name of this project differs from xHCI98's, as the connection manager's tags and names do (design record 0017, Q9). Taken: (a), subject to the collision check of task 0.9 at step 2.
4. **Q4. The NDIS 6 image's toolchain** (roadmap question 898; section 4). (a) As xHCI98: WDK 7.1's `WIN7` environment on both architectures, a build environment `build-wdm.ps1` adds for this image. (b) The NDIS 6 image built in the `WNET` environment the amd64 builds use. (c) A later kit. Recommended: (a): the `WIN7` environment is the one kit here whose `ndis.h` and `ndis.lib` carry NDIS 6.20 (`src/net/ndis6/sources`), and its `sources` refuses any other; xHCI98's reference build made the image so with this repository's kits; (b) does not build it and (c) is a kit not in `tools`. Taken: (a).
5. **Q5. xHCI98's network INF gate** (roadmap question 899; section 8). (a) Not carried at the arrival: the arrival check holds every INF line to xHCI98's, the settings check their values, and E1 reads what each setup engine stages; the gate's rules carried later if E1 or the packages show a need. (b) `check-net-inf.ps1` carried now as a check of this repository's, adapted to its names. Recommended: (a): an INF that differs from xHCI98's only by renames and listed line rules keeps the structure the gate checked, and the 591-line gate would be the one INF gate of xHCI98's here (`scripts/` holds none of them so far). Taken: (a).


## 15. Hosted networking on Windows 95 and NT 3.1 to 4.0

Task 19.1 attempts Phase 10 on these systems by the maintainers' decision.
This section belongs here because it carries the networking miniport; record
0066 already carries its connection manager. No controller or miniport code
changes. Record 0071, sections 2, 4, 5 and 8, supplies the installation form.

`src/wdm/net/rdcunetw.inf` is a separate hosted INF: undecorated models,
`DevLoader` `*WDMKIT`, `NTMPDriver` `rdcunet.sys` on Windows 95, and an
`.NT` section and function service for HOSTCTL on NT. It binds the connection
manager's network child alone. It keeps the native INF's MTU default, 1500,
as a no-overwrite string. Native NDIS loader and network control-panel keys
are omitted: the translator presents the adapter to the native network stack.
The names are the native INF's existing strings. The hosted INF check holds
its id, image, loader forms, service and MTU, with host parser cases.

Install rdc-winwdm's optional NDIS component first, using its own installer
and `docs/using/ndis.md` (design record 0030). It installs WKNDIS.SYS and the
translator files: WKNDIS95.SYS and WKNDIS95.INF on Windows 95; WKNDIS3.SYS,
WKNDIS31.SYS and OEMSETUP.INF on NT. Add the translator to the system's
network settings as that guide describes. This package carries none of those
files and neither installs nor removes them. `RdcUsbCmNet` keeps its existing
default, 0; enabling networking is the existing connection-manager setting.

Question 1882 takes the separate hosted form under the standing instruction.
The x86 NDIS 5.0 image and hosted INF go into `winwdm\`, both or neither,
when the networking source is carried. The packaging stamps the INF as for
rdcucmw.inf, refuses a missing image and holds both files to `instPkgFiles`.
The existing rdcunet.sys row gains its fourth path and rdcunetw.inf gains a
hosted-only row. NDIS 6 images and native networking INFs are not carried
there. `systems-winwdm.list` names `rdcunet.sys-x86.allow` for all seven
older systems. Kernel and HAL rows remain held to `winwdm-names.csv`;
NDIS rows are held separately to `scripts/imports/wkndis.exports`, a
recorded WKNDIS export-name surface,
resolved as the dependency module ndis.sys by rdc-winwdm's loader. Unknown
names, ordinals and other modules still fail. Export availability is no
claim that a miniport or adapter starts.

Where the package puts them now: `winwdm\` gave way to `95\` and `nt3-4\` (design record 0053, section 13), and the pair is in `95\cm\tbnet\` and `nt3-4\cm\tbnet\` (roadmap task 18.10; design record 0053, section 14).

When networking is selected, the NT hosted-driver table installs rdcunet
beside rdcucm, copying the
image to System32\drivers and retaining the INF in the install folder.
It writes `Services\WDMHOST\Drivers\rdcunet` with ImagePath, HardwareIds,
and AddReg\<ID> values in HOSTCTL's form. HOSTCTL writes `Start=3` (demand);
the NT route deliberately writes no `Start`, so the host loads the driver
(record 0057, section 6, item 3; record 0071, section 8). Its child id survives every
controller-box choice. The existing record tracks image, INF and key for
updates and uninstall; the record-lost image removal uses its version resource.
When networking is selected on Windows 95, the pair path stages the INF
in INF\OTHER and the
image in SYSTEM32\DRIVERS, where WINWDM looks, without installing a devnode.
The pair must be complete before any change. The existing SUM record tracks
both names and their successive hashes; the replacement-INF table holds
all seven package INFs; update pruning and old INF-copy
cleanup and uninstall apply to this pair as to the serial pair, including
record-lost ownership of its INF and image. The 64-entry record still holds
three generations of the enlarged seventeen-file set.

Host tests cover the INF, hosted keys, image path, child selection, package
paths, pair refusal, ownership and successive update hashes, and package
fixtures cover complete and missing networking files. Run the INF, import,
text, lists and fragment checks. No guest is started by this change. E1
acceptance, E2 traffic and the linked pair remain readings, not code and not
claimed here. No new default, binary, dependency carry or user-visible name
is chosen; this implements the supplied decision and record 0071's forms.

### 15.1 Selecting hosted networking

The older routes take /tbnet and /notbnet through the existing parser;
/set RdcUsbCmNet remains refused. Reuse the family networking question,
with the value in force as its initial answer, and install the hosted pair
only when selected. /yes preserves that answer; /list writes nothing.
An explicit off works without selecting Thunderbolt support. A missing
pair refuses an explicit on before any change. The NDIS prerequisite and
the default of 0 remain as above.

On NT, retain the choice in rdcucm's hosted Parameters key and put it in
every function ID's AddReg driver key after rebuilding the INF values.
rdc-winwdm src/host/hmain.c passes Drivers/<name> to DriverEntry;
hpnp.c WhOpenAddReg and WhApplyAddReg copy AddReg/<id>/Driver into the
node's PLUGPLAY_REGKEY_DRIVER key. The install record already owns the
whole hosted driver key, including Parameters and AddReg, for uninstall.
On Windows 95 write four binary bytes in each owned connection-manager
devnode's driver key after binding; retain a NET line in the install record
so that binding an NHI on update reapplies the choice. The existing owned
controller removal removes those keys. A pre-existing machine-wide value
must follow an explicit change too, since it takes precedence. With no
owned NHI driver key on Windows 95, store an explicit choice there as
well, so a subsequently bound connection manager reads it. Record that
value for uninstall; /defaults leaves the separate networking choice.

Host cases cover switches, selected and unselected pairs, preservation,
on/off changes, hosted AddReg values and Windows 95 record round trips.
Run the full host suites, installer build and repository checks. No guest
reading or network traffic is claimed by these cases.

## Amendment for rdc-winwdm 1.4

The maintainers dropped the Windows 95 and Windows NT 3.1 to 4.0 USB4
networking route before release. rdc-winwdm 1.4 has no NDIS host. The
hosted miniport INF and package parts described here are retired.
The connection manager still serves Windows 95 and Windows NT 3.1 to 4.0.

On Windows NT 3.1 to 4.0, Setup removes the earlier miniport files,
Drivers\rdcunet and RdcUsbCmNet on upgrade. On Windows 95, Setup removes
the earlier miniport files, the hosted adapter's entry and RdcUsbCmNet
on upgrade. If rdc-winwdm's translator adapter was added to Network
settings for USB4 networking, remove it in Network settings before
moving to rdc-winwdm 1.4, following the network guide in the
rdc-winwdm 1.3 kit (docs\using\ndis.md).
On Windows 95, also remove in Network settings any network protocols
that were bound to the old USB4 network adapter.

Setup still uses the installed file records and the existing ownership
checks. On Windows 95 it removes only Enum instances with hardware ID
RDCUCM\TBNET and their linked Class\Net driver keys. It retains the
retirement record if cleanup fails or files remain in use, and requests
a restart for retirement only if it removed something. Under this
amendment, Setup required Windows 98 SE or later for both
/set RdcUsbCmNet and /tbnet. Verify ownership, retry, restart and no-work cases in the
installer host suites, and verify cleanup on an upgrade from 0.1.7.0
in Windows 95 OSR2 and NT 4.0 guests. The native routes still carry and
offer the miniport.

[Design record 0267](0267-native-ndis-usb4-networking.md) supplies USB4
and Thunderbolt networking through each system's own NDIS on Windows 95,
Windows 98 first edition and Windows NT 3.1 to 4.0 (roadmap task 17.3).
