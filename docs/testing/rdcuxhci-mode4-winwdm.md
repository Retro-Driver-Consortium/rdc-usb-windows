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

## Hosted NT strategy 0 reporter

Superseded: the figures in this section (274 checks, five altered copies) are those of the first host run. The later run in "Hosted NT strategy 0 exclusive claim" below (310 checks and 59 checks, 15 altered copies) replaces them.

The MSVC 6.0 host run gave `test_m4gate: 274 checks, 0 failures` and
`test_m4resolve: 34 checks, 0 failures`. The gate suite crosses the hosted
verdict with the system classes. The resolver suite compiles the driver
lookup bodies and supplies kernel facts through NT service doubles. It
checks major versions 3, 4 and 5, each missing standard name, an absent
version routine, a non-NT platform, and a WDM 6.0 answer. It also checks
the detection reporter, near-miss names and the hosted registry answers.

`tests/run-host-tests.ps1` uses `scripts/altpar.ps1` to compile and run all
five altered copies. Each copy ran 34 checks and failed its named check.

| Copy | Named failure | Total failures |
|---|---|---|
| Filter always on | `hosted-nt3` | 2 |
| Filter always off | `nt5` | 6 |
| Allow major 5 | `nt5` | 1 |
| Ignore missing names | `missing-affinity` | 3 |
| Ignore system class | `wrong-class` | 1 |

Guest readings of the exposed reporter are in "Hosted NT strategy 0 guest readings" below.

## Hosted NT strategy 0 exclusive claim

Record 0231 section 6 forces an exclusive claim for qualified hosted
NT 3.x and 4.0 in the NT 5 dispatch class. A guest trace should show
`msg4.claim.share=00000000`. The driver clears SHARE and JOIN_FIRST so
the claim admits one member. The pinned msi4nt validates MaxMembers even
for an exclusive claim and rejects 1, so the driver passes 0, the
accepted default for this field. The hosted lookup runs after the
library initializer has released HcdMsgNtLock.

The rebuilt MSVC 6.0 host suites returned `test_m4gate: 310 checks, 0
failures` and `test_m4resolve: 59 checks, 0 failures`. The resolver suite
runs the production claim and its option builder against an msi4nt double
that captures the submitted options. It checks exclusive flags and a zero
cap on hosted NT, configured sharing and cap clamping on NT 5, and a
one-candidate override with the configured pools and upper-pool options.

All 15 altered copies compiled and ran 59 checks each. Each exited with
its named assertion failure. The five copies of the table above ran again under the 59-check suite; the ten below include the seven new ones.

| Copy | Named failure | Total failures |
|---|---|---|
| Ignore the version-found prerequisite | `version-required` | 1 |
| Ignore missing affinity routine | `missing-affinity` | 1 |
| Ignore missing active-processor routine | `missing-active` | 1 |
| Ignore missing current-processor routine | `missing-processor` | 1 |
| Always set SHARE and JOIN_FIRST | `hosted-options-flags` | 3 |
| Pass a literal cap of 1 | `hosted-options-cap` | 5 |
| Bypass option construction at the call site | `claim-options-size` | 10 |
| Always share on hosted NT (`always-share`) | `hosted-claim-exclusive` | 6 |
| Never exclusive (`never-exclusive`) | `exclusive-setting` | 6 |
| Exclusive on major 5 (`exclusive-major-5`) | `nt5-claim-sharing` | 5 |

The x86 release, x86 qemu and amd64 release bus builds passed. Their
xHCI import tables matched the baseline at 76, 77 and 68 distinct
imports, respectively, and passed the xHCI allowlist checks.

## Hosted NT strategy 0 guest readings

Emulator readings, each a single reading, on QEMU's `pc` machine with
`qemu-xhci` at 00:05.0 and a `usb-storage` stick on the root hub. Host
side: the `WDMHOST.SYS` of rdc-winwdm's dev head (SHA-256
`107881e2fcd8ae337f4cb65b1b9dce476aac49a86dd80b849103c4c9c65fafa6`) and its
`HOSTCTL.EXE`; driver side: the x86 release `rdcuxhci.sys` of this branch
(SHA-256 `01a5369c5fa1fc6030286c668472abab6a6fb7dc300256a472b90a1a07308267`,
built with MSVC 6.0 and the Windows 2000 DDK), with the
package's INF edited to `RdcUsbInterruptMode` 4 (or 0 for the control), the log
level 4 and the debug view on. The batch (`HOSTCTL install`, `start`, `tree`,
`restart 0`, `eject 0`, `rescan`) and the verdict are in the lane's rig; the
raw port 0xE9 and screen captures are kept with the guest queue's results. Fixtures: NT 3.1,
3.50 and 3.51 on the Standard PC HAL, NT 4.0 on `halapic.dll`, one processor,
CPU model `pentium` (a local APIC) except where stated.

| Reading | Jobs | What the guest showed |
|---|---|---|
| Mode 4, strategy 0 starts | `m4nt-nt31-basic-f1`, `m4nt-nt35-basic-f1`, `m4nt-nt351-basic-f1`, `m4nt-nt40-basic-f1` | start device 0 for the controller and the root hub, interrupt delivery 4 (MSI-X), `msg4.noop` 01010000 (the witness seen, one claimed interrupt), the stick listed under the root hub (enumeration only; no class driver was staged) |
| Stop and start again, removal | the same four jobs | `HOSTCTL restart 0` status 0, a second start device 0 with a new claim, the stick listed again; `HOSTCTL eject 0` status 0 and `msg4.disconnect` 0, `msg4.release` 0 after each stop. A rescan after the eject returns C000000E: the host does not make the PCI node again |
| Competing claim, `RdcUsbMsiIsaIrq` 6 | `m4nt-nt31-conflict6-f1`, `m4nt-nt35-conflict6-f1`, `m4nt-nt351-conflict6-f1`, `m4nt-nt40-conflict6-f1` | `msg4.claim.share` 0, `msg4.claim` 4 (no vectors), the line's reason word 06090018 (IRQ 6, reason 9 conflict, status low word 0x18), `intr.reason` 0x21, start device C0000182, the run completed and the host answered; the full status and conflict flag the kernel returned are not kept |
| No local APIC (`pentium,-apic`) | `m4nt-nt351-noapic-f1` | the library has no message path: `msg4.claim` 3, delivery none, C0000182, completed |
| Mode 0 control | `m4nt-nt31-mode0-f1`, `m4nt-nt35-mode0-f1`, `m4nt-nt351-mode0-f1`, `m4nt-nt40-mode0-f1` | delivery 1 (the line), start device 0, the stick listed, no claim words |

The successful readings log the claim's own words only when a claim fails,
so a successful claim is shown through the witness, the delivery and the
release. Earlier builds of this branch read the same way (`-r1` to `-r3`
jobs), and the build before the exclusive claim was refused with `msg4.claim`
3 on the Standard PC HAL (`m4nt-nt31-basic-r1`).

Open: a Standard PC HAL and two processors on NT 4.0, a second controller, a
conflict that the kernel reports as success with the conflict flag, a failed
withdrawal, the native return and flag of a conflict on each kernel, and a
class driver on the stick (the readings show enumeration).

## Windows XP and 98 SE smoke readings (nothing changed there)

Emulator readings, single readings, Windows XP (`winxp-base.qcow2`, QEMU
`qemu-xhci` p3=0, the rdcu-nt rig of rdc-usb-core's tests with the x86 qemu
flavour package, the log level 4 and the debug view on). Package builds:
this branch's final x86 qemu `rdcuxhci.sys` (SHA-256
`253ce45190c187a06fd8d13328f5bee60d8c64bf41c6131b998e5e5961ccda81`) and a
control built from the commit this branch started at (SHA-256
`feab7951ef715eac409faeea0a24868bd91c957f4b9b67635963e1dfe81e70b6`), with the same
INF and the same rig.

| Reading | Job | What the guest showed |
|---|---|---|
| Mode 0 (the INF as written), earlier branch build | `m4nt-xp-im0-r2` | reached its end; keyboard token typed, mouse and tablet moved, the stick written and read back, hashes equal |
| Mode 0, final build | `m4nt-xp-im0-r3` | the same, hashes equal |
| Mode 4, final build | `m4nt-xp-im4-r4` | the same, hashes equal: the keyboard token, mouse, tablet and both stick passes |
| Mode 4, final build | `m4nt-xp-im4-r3`, and with the earlier branch build `m4nt-xp-im4-r2` | the controller started (problem 0) but the keyboard and the stick were not seen: 5 checks failed (r3), 3 failed (r2) |
| Mode 4, control built from the starting commit | `m4nt-xp-im4b-r1` (3 checks failed), `m4nt-xp-im4b-r2` (5 checks failed) | the same failures as the branch build in r2 and r3: keyboard no line typed, stick drive not found |

Mode 4 on Windows XP does not enumerate in some readings with the control
driver as it was before this change, and with the branch driver; the
branch driver passed once (`-r4`) and failed twice. The change is therefore
not the cause of those failures, and they are an existing property of mode 4
on XP in this fixture, not read further here (`RdcUsbInterruptMode` 4 is an
unsupported test feature (since 0.2.0.0: using MSI4NT), `docs/using/settings.md`). The code a Windows XP
start runs differs by the added qualification lookup and one log line.

### Windows 98 SE: not read for stick enumeration

The 98 SE smoke was tried with the exit matrix rig (`run_matrix.py one`,
the `w98se-nonusb` base and the Windows 98 SE CD) on two packages of
earlier trees with `rdcuxhci.sys` replaced by this branch's final x86 build
(`m4nt-w98-m-r3`; others stopped at the set-up start, `m4nt-w98-m-r2`,
`m4nt-w98-m-r4`) and on one of them unchanged (`m4nt-w98-mb-r1`,
`m4nt-w98-mb-r2`). The installer step failed in every reading (exit 1 with
the replaced image, exit 3 with the unchanged package), so the controller
was never bound and no check of the mode could be read: the failure is of
the rig, the package and the base, and is the same with the package unchanged.
The second rig, `rig98` (`run_rig98.py one --guest 98se --controller xhci`, qemu flavour, same base and CD), did install and start the driver. Three readings: this branch's final x86 `rdcuxhci.sys` with the default setting (`m4nt-r98-def-r2`), the same with `RdcUsbInterruptMode=4` in the INF, which 98 SE runs as 0 (`m4nt-r98-m4-r2`), and a control with the unmodified starting-commit driver (`m4nt-r98-ctl-r1`). All three read the same: install, driver file, port power, start (problem 0), keyboard token and end PASS; the stick check FAIL (no device record for 46f4:0001 with a speed, so the stick read-back was never reached). The failure is present in the control as well, so it is not new; that one control reading shows nothing more, and the failure is not explained here. "Ended PASS" is only the rig's completion check (the use start said RD END), not a result for the driver.
Windows 98 SE was NOT read for stick enumeration, and nothing is claimed as a pass for it from a guest. What covers it is that the
library is never initialised there (a 4 runs as 0 by the platform answer,
`test_m4gate`'s system-class table) and that the changed functions are
reached only from the library's host table and claim, which that path does
not call.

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
- Missing standard-name, unsupported HAL and processor-arrival cases: record the library's refusal and absence of a message connection or programming; expect no removed client-floor reason 22 or `msg4.init` `0xFFFFFFFD`. Strategy 0 was unavailable on these older systems in the section-13.1 baseline. It does not borrow implicitly.
- Windows 95 OSR2 under `WINWDM.386`, the same with `4`: the controller started on the line or the poll, the value run as `0`.

The former queued kernel-floor refusal, including the hypothetical helper-answering case, is superseded by design record 0009 section 13.1. Helper lookup failure still precedes library initialization; successful lookup leaves support to the library. No class-4 or PIC-path guest reading is claimed here.
