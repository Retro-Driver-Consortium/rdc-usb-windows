# 0067 - Hubs, SuperSpeed, streams and UAS, the controller limits and the hand-back, and power on Windows 95 and NT 3.1 to 4.0

**Status: Agreed under the maintainers' decision in roadmap question 2029.** The requested independent review checked and agreed the design, including section 6's existing shutdown path and the Windows 95 APM route through rdc-winwdm. Roadmap questions 1677 to 1682 record the delegated choices (section 7).

**Roadmap:** tasks 18.4 (hubs, SuperSpeed, streams and UAS there, as far as each system carries them), 18.6 (the controller limits WINUSB's and WINUSB 1.4's documents state, taken as facts into the quirk work of rdc-usb-core, each checked before use; with them WINUSB's vendor quirks and its BIOS hand-back where these systems need them) and 19.6 (power, as far as each system has it). Beside it: design record 0053 (the USB side on rdc-winwdm, task 25.3), whose section 3 is the row by row comparison this record does not repeat; design record 0052 (the UHCI and OHCI drivers there); task 18.5 (the connection manager there), which is not covered here.

**Release 1 amendment (question 2025).** The readings of 18.4-R and 18.6-R are owed in release 1. The roadmap gives their cases and supersedes the earlier untested listing in sections 1, 6 and 9.

**What it was written from.**

- This repository at `e683401a` (`dev`): `docs/roadmap.md` (Phases 18, 19 and 25; tasks 6.3 and 6.5; questions 1584 and 1585; "Learned from WINUSB and WINUSB 1.4"); design records 0052, 0053 and 0060; `src/wdm/rdcuxhcw.inf`, `src/wdm/ehci/rdcuehcw.inf`; `src/wdm/rdcu_hcd_pdo.c`, `rdcu_hcd_urb.c`, `rdcu_hcd_power.c`, `rdcu_hcd_quirk.c`, `rdcu_hcd_ctl.c`, `rdcu_hcd_hubfdo.c`; `src/wdm/ehci/rdcu_ehci_pnp.c`. The two core pins, `src/wdm/core.commit` and `src/wdm/ehci/core.commit`, are both rdc-usb-core `4fc6603c`.
- rdc-usb-core at `4fc6603c`, read only, the lines named below read with `git show 4fc6603c:<file>`: `src/xhci/xhci_quirk.c`, `src/xhci/xhci_quirkctl.c`, `src/xhci/xhci_caps.c`, `src/xhci/xhci_xfer.c`, `src/ehci/hcehci.c`, `src/common/usbdisc.c`; its roadmap's task 3.5 at `dev` `54834443`.
- rdc-winwdm at `8d310c8` (`dev`), read only: `src/host/hbus.c` (the start's system S0, `WhShutdown`), `src/host/hkernel.c` (`poRequestPowerIrp`), `src/host/hpnp.c` (`WhPdoDispatch`), `src/kernel/vxd_pnp.c` (the start's system S0, `shutdownAll`, `WkPnpConfigHandler`, `WkPnpShutdown`), `src/kernel/vxd_plat.c` (`WkStage2Exit`), `src/kernel/vxd_hio.c` (`poRequestPowerIrp`), `src/kernel/vxd_vmm.h` (the `WK_CONFIG_*` values); its design records 0003, section 3.6, and 0004, section 3.10.
- The Windows 95 DDK's `INC32/CONFIGMG.H` (the kit's tree, `CONFIG_APM_TEST_STANDBY` to `CONFIG_APM_RESUME_CRITICAL`, its lines 1311 to 1320), read for the subfunctions of `CONFIG_APM`; nothing of it is tracked.
- WINUSB 1.4-pre, read only, nothing taken: `MANUAL.md` (SHA-256 `906096e1b62d1b85173a3848491272240eb3367efcfc82df72b1ef86e123c12f`), its lines 945 to 971 ("BIOS handoff", the hand-back at line 950, the xHCI and EHCI limits) and 560 to 581 (the hand-back at the exit of Windows 95 and 98); `MANUAL-NT.md` (`d966bd100cd98760e1d6772806beacfe4879eabfb8f6b0c2971099208afcbf1f`), its lines 520 to 545 (the controllers it names); `MANUAL.md` also at lines 1638 and 1639 (the Intel 7 series restart hang) and 1754 (the short packet reported as success); `src/nt/CHANGELOG.md` (`3b4d8d85fc6fb0f1232984c752e0d122a30acfd4814e8373d241ad4ff653b800`), line 52 (the FL1100 and the xHCI 0.96 TD size).

Nothing here was run in a guest. Every statement of what a system does is read from the source or a record named, and says so.

## 1. What changes and what stays

- **New:** this record; questions 1677 to 1682; task 18.4 ticked on its merged code with its reading task 18.4-R, and a note under each of tasks 18.6 and 19.6, as section 6 gives them, under the roadmap's rule for release 1 (a task ticked when its code is done and merged, each guest reading still owed a task N.M-R of its own); a line in `testing/untested-release-1.md`, "The older systems".
- **Stays:** every driver image, INF and host test of this repository. No line of code changes here.
- **Proposed elsewhere, each its own lane (section 5):** the hand-back of an xHCI controller at the exit of Windows 95 to MS-DOS, in this repository; system power at an APM standby or suspend on Windows 95, in rdc-winwdm; a log line for a Renesas controller with no firmware, in rdc-usb-core.

## 2. How the drivers reach these systems

The same images as on Windows 98 SE and 2000, not a build of their own (record 0053, section 2): on NT 3.1 to 4.0 rdc-winwdm's `WDMHOST.SYS` hosts them and answers `IoIsWdmVersionAvailable` TRUE up to 1.10, so they take the paths written for Windows 2000; on Windows 95 `WINWDM.386` answers 1.0, so they take the Windows 98 paths (record 0053, section 3, row 1). Whatever an image carries it carries on these systems, as far as the host delivers the requests it is written for. So each task below is read as two questions: is it in the image, and does the host send what the image needs for it.

## 3. Task 18.4: hubs, SuperSpeed, streams and UAS

| Part | In the image | What the hosts give it | Read |
|---|---|---|---|
| Hubs | `rdcuxhci.sys` serves external hubs itself; `rdcuxhcw.inf` lists its root hub, USB 2.0 hub, SuperSpeed hub and composite ids (`USB\RDCUXHCI_ROOT_HUB`, `USB\RDCUXHCI_HUB`, `USB\RDCUXHCI_HUB30`, `USB\RDCUXHCI_COMPOSITE`, its lines 208 to 211), each served by the same image; `rdcuehcw.inf` the UHCI, OHCI and EHCI root hubs, the EHCI's hub and composite ids (its lines 68 to 72). The hub FDO keeps both the Windows 98 and the NT power rules, chosen by the version answer (`rdcu_hcd_hubfdo.c`, the comment above `hcdHubSystemComplete`, and `hcdHubSystemDone`) | Children reported by bus relations become nodes or devnodes served by the INF's driver (record 0053, section 3, rows 3 and 4) | The root hub on NT 4.0 and Windows 95 OSR2, in rdc-winwdm's records (record 0053, section 2); no external hub on either |
| SuperSpeed | `rdcuxhci.sys`'s own; nothing in it depends on the system for SuperSpeed but the version-chosen paths every device takes | As above | Not read on these systems |
| Streams | Offered to a client through `GUID_USBD_INTERFACE_V1` (the Windows 8 shape), answered at a device PDO by `HcdUrbQueryUsbdx` (`rdcu_hcd_pdo.c`, `IRP_MN_QUERY_INTERFACE`, lines 4460 to 4473), with no test of the system; the count from the controller's streams flag (`rdcu_hcd_pdo.c`, line 1155); rdc-usb-core's streams quirk list held off where streams are broken (section 4) | The client's request reaches the PDO through the client's own stack; nothing of the host is between them | Not read on these systems |
| UAS | None: no device kind is in this repository (`AGENTS.md`). UAS is rdc-usb-class-drivers' `rdcuas.sys` (its tasks 4.3 and 4.4), and its upper sides on these systems are its tasks 5.2 (NT 3.1 to 4.0) and 5.3 (Windows 95) | - | - |

**What is missing in this repository:** nothing. What each system carries of UAS is rdc-usb-class-drivers'. What is owed are readings, none of which a rig exists for yet (record 0053, section 7, readings 2 and 3): an external USB 2.0 hub and a SuperSpeed hub with a device under each, and a SuperSpeed stick, on NT 4.0 and Windows 95 OSR2 with `rdcuxhci.sys`, and the same hub with `rdcuehci.sys`. A UAS drive with streams is read where rdc-usb-class-drivers' upper sides there exist. Question 1677.

## 4. Task 18.6: the controller limits, the vendor quirks and the hand-back

### 4.1 The limits, each checked

Each limit WINUSB's documents state, against what rdc-usb-core's pin carries. "Checked" names the source beside WINUSB that rdc-usb-core's file cites for it. The images carry each of them on these systems as on Windows 98 and 2000 (section 2); the settings that turn them on or off are written by the older systems' INFs as by the others (`rdcuxhcw.inf`, lines 284 to 287 and 375 to 378: `RdcUsbXhciMsiAvoid`, `RdcUsbXhciStreamsOff`, `RdcUsbXhciIntelShutdownToEhci`, among them).

| Limit (WINUSB 1.4-pre's documents) | In rdc-usb-core `4fc6603c` | Checked |
|---|---|---|
| Etron EJ168 and EJ188, Fresco Logic FL1000 and FL1009: broken streams, UAS on Bulk-Only there (`MANUAL.md`, lines 953 and 954) | `src/xhci/xhci_quirk.c`, `xhciQkStreamsOff`, lines 34 and 35 (`1B73:1000`, `1B73:1009`, `1B6F:7023`, `1B6F:7052`), `RdcUsbXhciStreamsOff` | Linux's `XHCI_BROKEN_STREAMS`, as the file's comment cites it |
| Intel 7 series (Panther Point) hang at restart, `/NOROUTE` (`MANUAL.md`, lines 1638 and 1639) | `xhci_quirk.c`, `xhciQkShutToEhci`, line 53 (`8086:1E31`), `RdcUsbXhciIntelShutdownToEhci`; run at the shutdown by `HcdQuirkShutdownRun` (`src/xhci/xhci_quirkctl.c`, line 369), which this driver calls on its shutdown's D3 (`rdcu_hcd_quirk.c`, `HcdQuirkShutdown`; `rdcu_hcd_power.c`, lines 525 and 870) | Linux's `XHCI_SPURIOUS_REBOOT`, as the file's comment cites it |
| A short packet reported as success with a residual length (Fresco Logic FL1000 and FL1100; `MANUAL.md`, line 1754; `CHANGELOG.md`, line 52) | `src/xhci/xhci_xfer.c`, the comment at line 2276 and the code it describes: a success event with a residual ends the transfer on every controller | Linux's `XHCI_TRUST_TX_LENGTH`, now its default, as the comment says |
| An xHCI 0.96 controller's TD size in its own unit (`CHANGELOG.md`, line 52) | `src/xhci/xhci_caps.c`, `XhciTdSizeFormOf`, lines 1059 to 1063: below 1.0 the form in KB left, from 1.0 in packets | Not checked here against the xHCI 0.96 specification: owed before task 18.6 is ticked |
| The AMD-8111 EHCI not used, its ports served by its OHCI (`MANUAL.md`, lines 956 and 957) | `src/ehci/hcehci.c`, line 4091 (`1022:7463` refused at `RdcuCtlCreate`), as `src/common/usbdisc.c`, line 55, refuses it in the seam's discovery; `rdcu_ehci_pnp.c`, lines 679 to 689, discards its host wrapper when creation is refused; no core controller is retained | WINUSB 1.2's code (rdc-usb-core's design record 0020), as the comment cites it |
| The AMD SB600 and SB700 (A12) and VIA VT6212 EHCI fixes (`MANUAL.md`, line 956) | `hcehci.c`, lines 1031 to 1036 (`1002:4386`, `1002:4396`) and 1059 (`1106:3104`, revision 6xh) | WINUSB's code (rdc-usb-core's design record 0020) |
| Renesas uPD720201 and uPD720202 cards with no firmware ROM need a firmware loader; the log says so (`MANUAL.md`, lines 954 and 955) | Not in rdc-usb-core: no firmware loader and no log line for it | - |

So every limit but the last is in the images already, on these systems as on the others; each is checked by the source named but the xHCI 0.96 TD size, whose check against that specification is owed. The firmware loader stays an improvement (Phase 22; "Learned from WINUSB and WINUSB 1.4": the firmware is a third-party file, never tracked); the log line that tells the user why such a controller does not start is proposed to rdc-usb-core (section 5.3). Question 1678.

### 4.2 The hand-back

WINUSB hands every controller back to the firmware "when Windows exits or restarts in MS-DOS mode" (`MANUAL.md`, line 950), so that the firmware serves a USB keyboard at the DOS prompt again. What the images do:

- `rdcuehci.sys`: rdc-usb-core's hand-back (`RdcuCtlBiosReturn`) at S5 after the core's stop, at the remove of a present controller and after a failed start, each only where the controller has no companions (task 6.3; questions 590 to 592; `rdcu_ehci_pnp.c`, `HandBack`, the S5 call at line 1585); the UHCI and OHCI it serves on these systems at the same points (question 1212). Both hosts send `PowerSystemShutdown` to every started stack at the shutdown, children first (on NT unless the host's Plug and Play lock is not taken in time, below) (rdc-winwdm `src/host/hbus.c`, `WhShutdown`; `src/kernel/vxd_pnp.c`, `shutdownAll`, called at `CONFIG_SHUTDOWN` and at `System_Exit`), so the hand-back is reached there as on Windows 98 and 2000, as far as each stack is told in time (from the source; not read on these systems). On NT, `WhShutdown` passes over a stack that does not answer in 10 seconds, and tells no stack at all when its Plug and Play lock is not taken in 10 seconds (`hbus.c`, lines 1198 to 1205). On Windows 95 the callers wait for the pass for a while, not for its end: `CONFIG_SHUTDOWN` reaches it through `runSync`, whose caller waits 10 seconds (`vxd_pnp.c`, lines 1259 to 1268 and 1315 to 1317), and `System_Exit` through `WkPnpShutdown`, whose caller waits 5 seconds (lines 1436 to 1441) before `WkStage2Exit` cancels the scheduler's time-outs and events (`vxd_plat.c`, lines 625 to 632); these are the callers' wait budgets, not bounds on the pass, which `shutdownAll` makes stack after stack, each waited for (lines 1155 to 1160), and neither wait shows the pass ended or its requests cancelled. So on Windows 95 a controller whose turn comes late, behind slow children, may not reach its hand-back before the exit goes on.
- `rdcuxhci.sys`: the hand-back after a start that failed, alone (question 1585, (a); `rdcu_hcd_ctl.c`, `hcdHandBack` and its comment, lines 4891 to 4921); its shutdown suspends and releases nothing (question 1584), so no xHCI controller is handed back at S5 on any system.

**Where these systems need it.** NT 3.1 to 4.0 never return to DOS: a restart goes through the firmware's start, which takes its controllers again (inferred from NT's restart; not read). Windows 95 returns to MS-DOS at "Restart in MS-DOS mode" and when it is ended to the DOS prompt, which reach `WINWDM.386` as `System_Exit` (`vxd_pnp.c`, the comment of `shutdownAll`; that both reach it is inferred, not read): there an EHCI with no companions, a UHCI and an OHCI are handed back, and an xHCI is not. The same holds for Windows 98 SE and ME, which take the same VMM paths. The missing part is the xHCI hand-back at S5 where the platform is VMM: a change of the driver's shutdown that question 1584 and question 1585 decided against for every system, so not small; proposed as its own lane (section 5.1). Question 1679.

## 5. The parts proposed as lanes of their own

### 5.1 `rdcuxhci.sys`: the hand-back at the exit of Windows 95, 98 and ME

At `PowerSystemShutdown`, where `RdcuPlatIsVmm()`, after the shutdown's quirks and the D3 suspend as today: the contract's stop, close and release, then `hcdHandBack` with the BAR kept mapped, the outcome logged, the shutdown going on whatever it answers. Question 1585 gains a part for VMM; question 1584's shutdown stays as it is on NT. A pure rule for when (`RdcuPlatIsVmm`, the system state, the controller started and not failed), host-tested, altered copies; a reading needs a firmware that serves USB through SMM, which QEMU's models stand in for (task 6.3: `legsup-bios-xp` and its kind). Size: about 250 to 400 lines with its host tests, one lane; a design section of record 0060 first. A prerequisite outside it, in rdc-winwdm: the shutdown pass on Windows 95 ended, or safely contained, before the scheduler is torn down, a late child and a late controller completion included (section 4.2); this repository's estimate does not include that work, which rdc-winwdm sizes by its own record.

### 5.2 rdc-winwdm: system power at an APM standby or suspend on Windows 95

`WINWDM.386` answers `CONFIG_APM` with `WK_CR_DEFAULT` (`vxd_pnp.c`, `WkPnpConfigHandler`, from line 1283, its `default` case; `WK_CONFIG_APM` 0x08 in `vxd_vmm.h` is not named in the switch): a hosted stack is told nothing before an APM standby or suspend or after its resume, so a controller that lost its state in the sleep is driven as if it had not (inferred from the source; not read). Proposed to rdc-winwdm, by a record of its own there: `CONFIG_APM_TEST_STANDBY` and `CONFIG_APM_TEST_SUSPEND` answered by a system `IRP_MN_QUERY_POWER` to each started stack, children first, a refusal answered as a failure that vetoes the sleep; the sleep itself as `IRP_MN_SET_POWER` for a sleeping state, children first; `CONFIG_APM_RESUME_STANDBY`, `CONFIG_APM_RESUME_SUSPEND` and `CONFIG_APM_RESUME_CRITICAL`, and a failed test, as system S0, parents first. Which sleeping state each APM state maps to is that record's, from a reading of Windows 98 on an APM machine. The images need nothing new: they serve a standby and its resume on their Windows 98 paths (the header of `rdcu_hcd_power.c`: Windows ME's standby read through the resume's reinitialization; task 24.6 for `rdcuehci.sys` on ME). Size: about 200 to 350 lines in `vxd_pnp.c` with its host test (`src/qa/vmm_pnplife_test.c`), one lane in rdc-winwdm. Question 1681.

### 5.3 rdc-usb-core: a log line for a Renesas controller with no firmware

Where a `1912:0014` or `1912:0015` controller does not become ready at its start, one log line saying that the card needs its firmware loaded and that no loader is carried. How the core tells "no firmware" from another failure is that core's design (a register of the controller's, from its data sheet, checked before use). Size: under 50 lines with a test, one small step in rdc-usb-core. Question 1678.

## 6. Task 19.6: power

| System | What it has | What the hosts send | What the images do |
|---|---|---|---|
| NT 3.1 to 4.0 | No system sleep in these kernels (from NT's documented power model before Windows 2000, not read in a kit here); the shutdown | System S0 to the host's own PDOs at a start (`hbus.c`, the start, lines 727 to 731); `PowerSystemShutdown` with `PowerActionShutdown` to every started stack, children first, each waited for up to 10 seconds, none told when the host's Plug and Play lock is not taken in 10 seconds (`hbus.c`, `WhShutdown`, lines 1186 to 1221); a device power request delivered by `poRequestPowerIrp` (`hkernel.c`, lines 558 to 579) and answered at the host's PCI PDO (`hpnp.c`, `WhPdoDispatch`, lines 557 to 563) | The shutdown's D3, its quirks and its flush (`rdcu_hcd_power.c`); read on NT 4.0 with `rdcuxhci.sys` in rdc-winwdm's records (record 0053, section 3, row 11) |
| Windows 95 | APM standby and suspend where the firmware has APM; the shutdown | System S0 to each started stack at a start (`vxd_pnp.c`, line 867); `PowerSystemShutdown` with `PowerActionShutdownOff` at `CONFIG_SHUTDOWN` and `System_Exit` (`shutdownAll`, lines 1150 to 1161), the callers waiting 10 and 5 seconds for it, not for its end (section 4.2); nothing at `CONFIG_APM` | As on Windows 98, where the host sends it; not read on Windows 95 |

So the shutdown is carried on both, on Windows 95 as far as the pass reaches each stack before the exit goes on, and NT 3.1 to 4.0 have nothing more. Windows 95's standby and suspend are not carried until rdc-winwdm translates `CONFIG_APM` (section 5.2). Selective suspend of a device is a client's request and is the same on every system; no client on these systems is known to make it (not read). Questions 1680 to 1682.

The roadmap's lines, as the questions decide them:

- **18.4** ticked on this repository's merged code (section 3), with **18.4-R** for its readings: the external hubs and a SuperSpeed stick of section 3 on NT 4.0 and Windows 95 OSR2, not read in release 1 and listed as untested.
- **18.6** not ticked: the facts are in the images (section 4.1), and the xHCI hand-back at the exit to MS-DOS (section 5.1) with rdc-winwdm's shutdown prerequisite, the core's log line (section 5.3) and the check of the xHCI 0.96 TD size are owed.
- **19.6** not ticked: NT 3.1 to 4.0 carry what they have; Windows 95's standby and suspend wait on rdc-winwdm (section 5.2).

Since then rdc-winwdm's design record 0038 (its task 3.5), the translation of `CONFIG_APM` and the bounded shutdown pass described in section 5.2, is merged on its `dev` (`4cdfc69`); the images needed nothing new, so task 19.6 is ticked for its code, its readings task 19.6-R.

Windows 95's APM 1.1 route has no separate hibernation event for a
WDM driver. rdc-winwdm's CONFIG_APM translation covers standby,
suspend and their resumes. Where a machine does suspend-to-disk, the
firmware or an OEM component supplies it, so this route cannot offer
or report a separate hibernation state. See the Hardware Design Guide
for Microsoft Windows 95, chapter 3, "Power Management", pp. 60-61.

## 7. Questions

The delegated choices below were checked and agreed by an independent review (roadmap question 2029).

- **Q1 (1677). Task 18.4's tick.** (a) Ticked on this repository's merged code, the parts of section 3 being in the images and the older systems' INFs; UAS there left to rdc-usb-class-drivers' tasks 4.3, 4.4, 5.2 and 5.3; the readings a task 18.4-R. (b) Held until rdc-usb-class-drivers' UAS runs there. (c) Held until the readings. Recommended: (a): this repository carries no UAS (`AGENTS.md`), and a task is ticked on its merged code with its readings a task of their own (the maintainers' rule for release 1).
- **Q2 (1678). The limits as facts.** (a) Taken as rdc-usb-core's pin carries them (section 4.1), each checked by the source its file cites; nothing added here; the Renesas firmware loader left an improvement, its log line proposed to rdc-usb-core (section 5.3). (b) A log line for the Renesas cards written in this driver. (c) The Renesas limit left out. Recommended: (a): a controller's behaviour is rdc-usb-core's (`AGENTS.md`), and every other limit is in the images already.
- **Q3 (1679). The xHCI hand-back at the exit of Windows 95.** (a) A lane of its own in this repository (section 5.1): at S5 on VMM, after the suspend, the stop, the release and the hand-back, by a section of record 0060 first, with rdc-winwdm's shutdown on Windows 95 made to end or be safely contained before its scheduler is torn down as its prerequisite; questions 1584 and 1585 unchanged on NT. (b) Not made, Windows 95's exit to MS-DOS listed as leaving an xHCI controller to the firmware's next start. (c) Made at S5 on every system. Recommended: (a): WINUSB does it on these systems and the task asks it "where these systems need them"; NT never returns to DOS, so (c) adds a stop to a shutdown that needs none.
- **Q4 (1680). Power on NT 3.1 to 4.0.** (a) The start's S0 and the shutdown alone, as the host sends them; no sleep, since those kernels have none; nothing new. (b) A sleep offered through the host. Recommended: (a): there is no system sleep there to serve.
- **Q5 (1681). APM standby and suspend on Windows 95.** (a) Proposed to rdc-winwdm as a lane of its own (section 5.2): `CONFIG_APM` translated into the system power requests Windows 98 sends, a refused query vetoing the sleep; nothing here. (b) `WINWDM.386` vetoing every APM sleep while it hosts a started stack. (c) Left as it is, listed as not carried. Recommended: (a): the images already serve a sleep on Windows 98's paths; (b) takes the sleep away, and (c) leaves a controller driven after a sleep that lost its state.
- **Q6 (1682). Tasks 18.6's and 19.6's ticks.** (a) Neither ticked until the lanes of sections 5.1, with its rdc-winwdm prerequisite, and 5.3 and the check of the xHCI 0.96 TD size (18.6), and 5.2 (19.6) merge, then each ticked with a reading task of its own. (b) Both ticked now, the lanes as later work. Recommended: (a): each task asks what those lanes add.

## 8. How it is tested

Nothing here changes a built file, so no host suite or altered copy changes: host-only, not visible in a guest. The roadmap's lines are held by `scripts/check-lists.ps1` and the text by `scripts/check-text.ps1`. The readings each lane owes are its own. The readings of section 3 are owed in release 1 under [roadmap task 18.4-R](../roadmap.md).

## 9. Order of the work

1. This record, its questions and the roadmap's lines (this branch).
2. The lane of section 5.1 in this repository, a section of record 0060 first; then task 18.6 with the core's line of section 5.3.
3. The lane of section 5.2 in rdc-winwdm, by its own record; then task 19.6.
4. The readings of tasks 18.4-R, and those of 18.6 and 19.6 once ticked, in the release's final round where a rig exists, listed as untested otherwise.
