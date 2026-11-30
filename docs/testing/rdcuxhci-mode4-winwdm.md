# Interrupt mode 4 under rdc-winwdm

**Historical floor, superseded by design record 0009 section 13.1.** The change of design record 0009, section 13 (roadmap task 25.3, questions 1164 and 1165): `HcdMsg4SystemClass` (`src/wdm/rdcu_hcd_msg4.c`) takes the platform answer in place of the WDM level, and `hcdMsgNtLibrary` (`src/wdm/rdcu_hcd_msgnt.c`) starts msi4nt's hosted build only when `PsGetVersion`, looked up through the library's own resolver, answers a major version of 5 or more. Build-host readings only. Not read yet in a guest; the readings below are queued for the release rounds.

The floor and its host readings below describe the earlier code. Section 13.1 removes the client floor and leaves class-4 support and the runtime PIC path to msi4nt. The queued readings below follow that behaviour; no new guest reading is claimed.

## The host suite

`tests/host/test_m4gate.c` against `src/wdm/rdcu_m4gate.c`, built with gcc `-m32 -std=c89 -Wall -DXHCI_HOST_TEST` against rdc-usb-core's `src/xhci` and `src/include` at the commit `src/wdm/core.commit` names: `test_m4gate: 30 checks, 0 failures`, exit 0. It holds the system class for every pair of the two facts (not surely NT, with and without WDM 6.0: the class of 98 SE and ME; NT without and with WDM 6.0: NT 5's and Vista's), and the kernel's version: not found refused whatever the major; majors 0, 3 and 4 refused; 5, 6 and `0xFFFFFFFF` started; every major below 16 against the floor; the floor itself 5. The suite runs in `tests/run-host-tests.ps1` with the others.

## Altered copies

Each a copy of `rdcu_m4gate.c`, `rdcu_m4gate.h`, `rdcu_msg4.h`, the suite and its harness under a scratch root, one change each, built and run the same way; each must fail:

| Copy | Change | Read |
|---|---|---|
| a1 | `if (!nt)` made `if (!nt && !wdm60)` | exit 1; 1 failure of 30 |
| a2 | the class of 98 SE and ME returned as NT 5's | exit 2; 2 failures |
| a3 | `major >= RDCU_M4_KERNEL_MAJOR_MIN` made `>` | exit 2; 2 failures |
| a4 | the test of `found` removed | exit 1; 1 failure |
| a5 | the floor made 4 | exit 2; 2 failures |
| a6 | NT 5's class returned whatever WDM 6.0 says | exit 1; 1 failure |

All six failed.

## The arrival check

`python scripts/arrival-wdm/arrival.py check`: "162 files, 583615 code tokens compared, 504 permitted regions in 58 files, 129 line rules; 0 differences", with the seven code regions and the sources line rule of `rdcu_m4gate.c` this change adds to `scripts/arrival-wdm/permitted-differences.json`. `--self-test`: "arrival.py self-test: 0 failures". The three rows of `src/wdm/ARRIVAL.tsv` for the changed files were refreshed by `scripts/refresh-arrival-sha.ps1`.

## The whole build

`scripts/build.ps1` at `d5847184` (the code of `29af022c`; later commits change documents and comments only), with the core at `16f81a9`: "BUILD PASSED", exit 0, `rdcu_m4gate.c` compiled into each of the four WDM builds (x86 and amd64, release and qemu). Its import check, in both flavours: "4 list(s) of systems-winwdm.list, every row answered on each system named" and "44 binaries within their lists" (release), "46 binaries within their lists" (qemu); `rdcuxhci.sys` imports nothing new, `PsGetVersion` being looked up and not imported. After it, as separate steps, each exit 0: the host suites (`test_m4gate: 30 checks, 0 failures` among them, no suite failing), the arrival checks (WDM, network, NT, installer, VxD ranges), `check-arrival-sha`, `check-text`, `check-lists`, `check-paths`, `check-platform` ("307 C files, 90 use(s) of IoIsWdmVersionAvailable, each listed"), `check-settings`, the four `build-wdm` builds and the packages.

## What each host does, from the source

Not read in a guest; from the source and the readings named.

| Host | Before section 13 | Section 13.1 behaviour |
|---|---|---|
| Windows 95 under `WINWDM.386` | WDM 1.0 answered: the class of 98 SE and ME, a `4` run as `0` (automatic) | the same, by the platform answer (VMM, or unsure: not NT); the answer there not read in a guest (design record 0025, section 3) |
| NT 3.1 to 4.0 under `WDMHOST.SYS` | WDM 1.10 answered: NT 5's class; the helper not there, so the look fails (`msg4.init` `0xFFFFFFFF`) and the start is refused with reason 26 before `MsgIrqInitialize` | the section-13 client floor and reason-22 / `msg4.init` `0xFFFFFFFD` path are superseded by section 13.1; after the helper look succeeds, msi4nt decides class 4 from WDM 1.10, a resolved major 3 or 4 and the three standard names, then checks HAL and processor arrival at connect; the PIC path requires active mask `1h` |
| 98 SE, ME | the class of 98 SE and ME | the same; the platform answer read as VMM (`platform-stage1.md`) |
| 2000, XP, XP x64 | NT 5's class, msi4nt's start tried | the same; the platform answer read as NT on 2000 and XP (`platform-stage1.md`); `PsGetVersion` answers 5 |
| Vista and later | Vista's class: reason 22 | the same; the platform answer read as NT on 7 and 10 x86 (`platform-stage1.md`) |

## Not read yet in a guest

Queued for the release rounds:

- NT 4.0 SP1 with `halapic.dll` under `WDMHOST.SYS`, `rdcuxhci.sys` on `qemu-xhci` with `RdcUsbInterruptMode` `4` and explicit `RdcUsbMsiStrategy` `1`: class-4 APIC connection and interrupt delivery on a private line; record `msg4.kernel` version/name inputs, `msg4.init`, connection status and vector, ISR entries and ring events. The diagnostic no longer carries a library-class field (record 0009 section 13.1).
- Hosted NT 4.0, 3.51 and 3.1 Standard PC: the same image's runtime PIC path on one CPU, with explicit strategy 1 and private-line evidence; record connection, delivery and teardown. The full queued APIC, PIC, missing-name, processor-arrival, privacy and publication legs remain listed in record 0009 section 13.1.
- Missing standard-name, unsupported HAL and processor-arrival cases: record the library's refusal and absence of a message connection or programming; expect no removed client-floor reason 22 or `msg4.init` `0xFFFFFFFD`. Strategy 0 remains unavailable on these older systems and does not borrow implicitly.
- Windows 95 OSR2 under `WINWDM.386`, the same with `4`: the controller started on the line or the poll, the value run as `0`.

The former queued kernel-floor refusal, including the hypothetical helper-answering case, is superseded by design record 0009 section 13.1. Helper lookup failure still precedes library initialization; successful lookup leaves support to the library. No class-4 or PIC-path guest reading is claimed here.
