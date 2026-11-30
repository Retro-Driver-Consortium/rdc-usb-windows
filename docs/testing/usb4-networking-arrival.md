# USB4 networking arrives: the reference count of `test_net_upq`, the arrival check and a trial of the build

Design record 0032 (roadmap tasks 10.1 and 10.2), its steps 1 to 3: xHCI98's `src/net`, less `net_frame.*`, arrived in `src/wdm/net` from xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`. Everything here was read on the build host. **No guest reading was made:** QEMU has no Thunderbolt or USB4 model, so no network PDO exists in a plain guest and neither miniport binds there (the record's section 11.3); E1 and E2 need the packages of its step 4, and U1 to U5 a linked pair under usb4-emu, which has no procedure here yet (section 11.4). Each run below was made once (single).

## Step 1: the reference count of `test_net_upq`

xHCI98's `test/test_net_upq.c` with its `src/net/net_upq.c`, from an export of the commit (`git archive`), unchanged, built as xHCI98's `test/run-host-tests.cmd` builds it (`cl /nologo /W3 /WX /Za /DXHCI_HOST_TEST test_net_upq.c ..\src\net\net_upq.c`) with MSVC 6.0, this repository's toolchain: **1453 checks, 0 failures**. That is H1's reference count (the record's section 11.2).

## Step 2: the plan and the names

`scripts/arrival-wdm/net-xhci98.json` places the 21 files of section 3, one manifest per folder (`src/wdm/net/ARRIVAL.tsv` 6 rows, `ndis5/ARRIVAL.tsv` 7, `ndis6/ARRIVAL.tsv` 8). The rows the arrival needs were added at the end of the two shared files of `scripts/arrival-wdm`: 23 rename rows in `renames-additions.json` (the file names of section 5.2; `xhcinet` and `xhcinet6` as whole words, which carry `xhcinet.sys`, `xhcinet6.sys`, `xhcinet.cat` and the version strings with them; `RdcUsbNetMtu`; `RdcUsbQemuThreadRefNet`; the pool tag `'tNdR'`; the log name `RDCUNET`; the vendor description), and in `permitted-differences.json` 11 line rules (the `DriverVer` placeholder and the version 0.1.0.0; the INFs' provider, `Mfg`, disk name, `NetDesc` and `SvcDesc`; the version resources' `CompanyName`, `FileDescription`, `LegalCopyright` and `ProductName`) and 2 regions (below). The C identifiers stay, include guards among them (section 5.1).

The new names read against `docs/names-to-avoid.md` (task 0.9): every image and folder recorded there has no `rdcu` hit, so none of `rdcunet.sys`, `rdcunet6.sys`, `rdcunet.inf`, `rdcunet.cat` or the service `rdcunet` is among them.

## Step 3: the arrival check

| Check | Result |
|---|---|
| `arrival.py check --plan scripts/arrival-wdm/net-xhci98.json`, with `--permitted` a copy of `permitted-differences.json` less its field and record moves and `--moves` an empty map (below) | 21 files, 22,405 code tokens, 2 permitted regions in 2 files, 0 differences |
| The same, with a token planted outside a comment in `rdcu_net_upq.c` (`static int planted;`), before the regions were added | 2 differences: the planted line, and the row's SHA-256 no longer the file's |
| `arrival.py check` (the shared plan `wdm-xhci98.json`, with the new rows) | 164 files, 673,727 code tokens, 507 permitted regions in 55 files, 0 differences |
| `arrival.py --self-test` | 0 failures |
| `scripts/arrival-installer/arrival.py check` (which reads `scripts/arrival-wdm`'s rename rows too) | 110 files in 5 folders, 0 differences; the guard table 0 differences |
| `scripts/check-arrival-sha.ps1` | 15 manifests, 312 rows, each SHA-256 its file's |
| `scripts/check-text.ps1` | 1039 files, ASCII with CRLF endings |
| `scripts/check-lists.ps1` | 23 ticked tasks, every summary sentence agrees |

Run with the shared rule file as it is, the net plan's check gives 112 differences, none of them the net files': the bus driver's field and record moves, whose site counts are pinned per source, find none of their sources in this plan (103), and the core's moves map names nine sources this plan has no row for. `arrival.py` does not yet take a plan that none of the moves touch; the plan says `"moves": false` for when it does.

The two regions: `rdcu_net_cmif.c` and `rdcu_net_upq.c` include `ntddk.h` first, outside `XHCI_HOST_TEST`, with the two lines that undo the kit's pool macros. In xHCI98 both reached the kit through `xhci_compat.h`, which includes no operating-system header since rdc-usb-core's design record 0031; without them `rdcu_net_cmif.c` did not compile in the NDIS 5 stage (`rdcu_cmnet.h` line 250, `INTERFACE` unknown). The bus driver's and the connection manager's arrivals carry the same lines (`rdcu_hcd.h`, `rdcu_cm.h`, `rdcu_cm_eject.c`).

## The build, the checks and H1, with the script changes of step 4

The build wiring of the record's section 4, the four import lists and `systems-9x.list`'s row, the settings check's rows, and the host runner's row for `test_net_upq` are changes to the build, check and test scripts, which the maintainers apply at the batch; they were made in a copy of this tree that is not committed, and read there:

| Run | Result |
|---|---|
| `scripts/build-wdm.ps1`, every architecture and flavour | Exit 0. `rdcunet.sys`: x86 release 20,364 bytes, x86 test 22,316, amd64 release 22,528, amd64 test 34,816; `rdcunet6.sys`: x86 release 18,944, x86 test 26,624, amd64 release 23,552, amd64 test 33,792 |
| `scripts/check-imports.ps1` | Every row of `rdcunet.sys-x86.allow` registered on 98 SE and ME (`docs/gap-analysis/wdm9x.csv`); the release images within their lists: `rdcunet.sys` x86 46 imports, amd64 41; `rdcunet6.sys` x86 36, amd64 35 |
| `scripts/check-settings.ps1` (task 10.2's check) | 212 settings, each written by its driver's installation file or listed, and documented; in this tree as committed it stops on the three test values, whose exemption rows are among those changes |
| `tests/run-host-tests.ps1 -Rebuild` | Every suite 0 failures; `test_net_upq` 1453 checks, 0 failures, the reference count (H1) |

Not run: the names check (B2), whose image table does not list the network images yet; the path check over the new images; the packages and the catalog (step 4); B4's planted faults but the arrival check's.
