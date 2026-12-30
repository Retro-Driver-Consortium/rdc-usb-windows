# 0052 - The UHCI and OHCI WDM drivers for Windows NT 3.1 to 4.0 and Windows 95, on rdc-winwdm

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Steps 1 to 3 built and step 4 written, not read yet in a guest (sections 10 and 13). Its questions (section 12) are roadmap questions 1053 to 1059, each decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice; an independent review agreeing.

**Roadmap:** Phase 21, task 21.1, for the systems on which Phase 21 is in the goal and in the first release; Phase 18 (every controller type on Windows 95 and NT 3.1 to 4.0), whose UHCI and OHCI rest on these drivers since question 499; Phase 25 (tasks 25.1, 25.3, 25.5 and 25.7), which loads them through rdc-winwdm. It leaves to other records: Phase 21 on Windows 98 SE to 10 (beyond the goal, "Decided" below), with its tasks 21.2 to 21.4 there; the packages and the installer on the older systems (task 25.7); the class drivers and upper sides above the devices (task 25.5, rdc-usb-class-drivers); the convergence of rdc-usb-core's two seams, which is that repository's.

**What it was written from.**

- This repository at `2ffeb694` (`dev`): `AGENTS.md`; `docs/roadmap.md` (the goal, the phase table, "How the order is reached", Phases 18, 21, 24 and 25, task 25.1 and its study, questions 166, 491 to 499); design records 0003 (section 14), 0015 (sections 3, 5 and 6), 0016 and 0024; `docs/gap-analysis/winwdm-names.csv` (rdc-winwdm's names per system, made at its `dev` `87d27ab`); `docs/testing/rdcuhcd-ehci-ohci.md`; `docs/testing/test-plan.md` (rows 18 and 21); `docs/references/README.md`; `src/wdm/ehci` (its `README.md`, `rdcu_ehci_os.c`, `rdcu_ehci_pnp.c`, `rdcu_ehci_pure.c` and `.h`, `rdcu_ehci_none.c`, `rdcuehci.inf`, `sources`, `core.commit`); `src/nt/ntos.c` and `src/nt/sources`; `src/vxd/rdcuos.c`; `scripts/imports/rdcuehci.sys-x86.allow`; `tests/run-host-tests.ps1` (the `test_ehci` row).
- rdc-usb-core at `99a6075` (`dev`), read only: `src/uhci/hcuhci.c` (its start, the legacy support register `LEGSUP` at 0C0h, `UhciOps`), `src/ohci/hcohci.c` (`OhciOps`, its settings), `src/common/usbdisc.c` (`AddControllerAt`, `LinkCompanions`, the start order by type, `UsbBiosReturnAll`), `src/common/usbenum.c` (`UsbPortPoll`), `src/include/usbnt.h` (`HCD_OPS`), `src/include/usbos.h`; and the two cores at `46435a5`, the commit `src/wdm/ehci/core.commit` names (4 commits of `46435a5..dev` touch `src/uhci` or `src/ohci`; both tables at `46435a5` have the same entries filled as at `dev`).
- rdc-winwdm at `b4a3a8a` (`dev`), read only: its design records 0003 (`WDMHOST.SYS` and bus drivers; section 3.3, how drivers are chosen and what `HOSTCTL` records) and 0004 (`WINWDM.386` stage 2: section 3.11, owning a devnode by `DevLoader` `*WDMKIT`; its question 40).
- WINUSB 1.4-pre, read only, as a reference and not as source: `docs/SPLIT-DESIGN.md` (SHA-256 `5601cc33c403e2b66e044ad79d20727c074d82da0621e22d3bd27dcd0f72728c`), section 5.1 and 5.2: its plan to split its monolithic driver into a port driver, `WUPORT.SYS`, that holds the one core, and one miniport per controller type registering with it; read as a design, not checked as built.
- The UHCI and OHCI specifications are not tracked and are recorded in `docs/references/README.md`; their sections are cited below as rdc-usb-core's cores cite them ("UHCI 1.1", "OHCI 1.0a"), to be checked against the text.

## Decided

- **Phase 21 in the first release** (maintainers: "In"), asked first as whether Phase 21, put as the UHCI and OHCI WDM drivers for Windows 98 to 10, is in the first release; then asked again with question 499's answer beside it, and answered (maintainers: "NT/95 only (Recommended)"), which replaces the first answer: the UHCI and OHCI WDM drivers are in the first release for Windows NT 3.1 to 4.0 and Windows 95, on rdc-winwdm, as question 499 says; on Windows 98 SE to 10 Windows' own UHCI and OHCI drivers stay, and Phase 21 for those systems stays beyond the goal, after the first release.
- **Question 499** (maintainers: "Wait for winwdm; include (Recommended)"): the order "improvements to the host controller drivers wait until the shim loads and runs a driver" waits for task 25.4's first reading, and Phase 21's UHCI and OHCI drivers are in the goal for Windows 95 and NT 3.1 to 4.0, after task 25.1 (ticked).
- From Phase 25, as they bear on this record: the host controller drivers `rdcuusb.sys` (`src/nt`) and `RDCUHCD.VXD` (`src/vxd`), which run the UHCI and OHCI cores today, are to be retired (question 493); the drivers' service keys on NT are written by this project's installer in the form `WDMHOST.SYS` expects (maintainers: "rdc-usb-windows installer writes them (Recommended)"); on Windows 95 `WINWDM.386` loads this project's drivers on every release, bypassing the USB supplement's `NTKERN.VXD` (maintainers: "Bypass: own loader (Recommended)"); rdc-winwdm's bridge to WINUSB's NT driver and a hosted host controller driver: either, never both on one controller (maintainers: "Either, never both on one controller (Recommended)"); on NT the host reports WDM 1.10 (maintainers: "Report 1.10 (Recommended)").

## 1. What this record settles, and what it leaves open

It proposes:

- the drivers' form: the UHCI and OHCI cores built into `rdcuehci.sys` beside the EHCI core, one image and one host of the core's interim seam, the controller types it drives on a system set by the devnodes it is bound to (section 3; question 1053);
- the systems: NT 3.1 to 4.0 and Windows 95 through rdc-winwdm; on Windows 98 SE, ME, 2000 and XP the image binds to EHCI alone, as now (section 4; question 1054);
- what the host gains: port I/O for UHCI, the start's port resource, the settings the two cores read, the root hub ids by type (section 5);
- the companions on these systems, all of whose controllers are this project's (section 6; questions 1057 and 1058);
- the build, the import list and the INF lines (sections 7 and 8);
- the tests and the order of work (sections 9 and 10).

It leaves open: the packages for the older systems and the installer there (task 25.7); what binds above the devices on these systems (task 25.5); interrupts, which the image does not connect yet on any controller type (section 5.5).

## 2. What there is now

- **The cores.** rdc-usb-core's UHCI core (`src/uhci/hcuhci.c`, 1,486 lines at `99a6075`) and OHCI core (`src/ohci/hcohci.c`, 2,146 lines) run on the same interim seam as its EHCI core (`usbos.h`, `usbnt.h`). Their operations tables, `UhciOps` and `OhciOps`, fill the start, stop, root port, device, pipe, transfer, poll, interrupt, release, halt, firmware hand-back (`BiosReturn`) and interrupt step entries; `Retained`, `Suspend` and `Resume` are NULL (`EhciOps` fills all three). For a table without the suspend pair the core stops the controller at a suspend and answers `USB_ERR_LOST` at the resume (`usbdisc.c`; rdc-usb-core record 0042, section 3.4).
- **The register windows.** Discovery (`AddControllerAt`, `usbdisc.c`) reads a UHCI's registers as I/O ports from its base address register at 20h, masked to `FFE0h`, and the core reaches them with `OsIn8/16/32` and `OsOut8/16/32`; an OHCI's, as an EHCI's, as memory from the register at 10h, mapped by `OsMapMmio` (4 KB).
- **One core instance for an EHCI and its companions.** Discovery links each UHCI or OHCI to the EHCI of the same PCI device (`LinkCompanions`, and the pass after the scan); `UsbPortPoll` (`usbenum.c`) skips a companion's ports while its EHCI sleeps, so that a device is not enumerated by a second owner; `UsbInit` starts by type, xHCI, EHCI, UHCI, then OHCI; `UsbBiosReturnAll` gives companions back before their EHCI. Each of these holds only among the controllers of one core instance.
- **Hosts that build them today.** `src/nt` (`rdcuusb.sys`, WINUSB 1.4's NT host) builds `hcuhci.c` and `hcohci.c` (`src/nt/sources`) and serves port I/O with `READ_PORT_*` and `WRITE_PORT_*` (`ntos.c`); `src/vxd` (`RDCUHCD.VXD`) builds the UHCI, OHCI and EHCI cores (record 0003, section 14) with its own port I/O (`rdcuos.c`), read in emulators on Windows 95 OSR2, the first release and OSR2 with the USB supplement (`testing/rdcuhcd-ehci-ohci.md`). Both hosts are to be retired (question 493).
- **`rdcuehci.sys`.** A WDM host of the same seam, x86, built with the Windows 2000 DDK and MSVC 6.0 (record 0015, section 3.3; `src/wdm/ehci/README.md`). It builds the EHCI core alone: `rdcu_ehci_none.c` gives the UHCI, OHCI and xHCI tables a refused start; its `OsIn*` and `OsOut*` answer all ones and write nothing; its start takes a memory resource only (`rdcu_ehci_pnp.c`); its `OsPciRead` keeps every function but its started EHCI controllers from the core (`RdcuEhciIsOwned`, class `0C0320h` and a memory BAR at 10h). Its device layer (`usbdi.c`, `rdcu_ehci_tree.c`) serves `USB_DEV` and `USB_PIPE` of the shared layer, whatever the controller type. It polls: no interrupt is connected (`README.md`, "Limits of this image").
- **rdc-winwdm.** On NT, `WDMHOST.SYS` chooses a device's function driver by its ids in rank order among the hosted drivers' INF models lines, class-code ids among them (`PCI\CC_0C0330`; its record 0003, section 3.3). On Windows 95, `WINWDM.386` owns a devnode whose software key names `DevLoader` `*WDMKIT` and `NTMPDriver` `<file>.sys`, and one image serves every devnode that names it, with one driver object (its record 0004, section 3.11); the drivers' Windows 95 packages write `*WDMKIT` (its question 40). Task 25.1's study found no import of `rdcuehci.sys` missing on Windows 95 with stage 2's names, and `HalSetBusDataByOffset`, `KeTickCount` and `ZwWaitForSingleObject` missing on NT 3.1 (`roadmap.md`, task 25.1).
- **Port I/O on these systems.** `READ_PORT_UCHAR`, `_USHORT`, `_ULONG` and `WRITE_PORT_UCHAR`, `_USHORT`, `_ULONG` are given by `WINWDM.386` on Windows 95's three releases, by `hal.dll` on NT 3.1, 3.5, 3.51 and 4.0 (the file's column "NT 4.0 SP1"), and by `ntkern.vxd` on Windows 98 first edition (`gap-analysis/winwdm-names.csv`, their six rows).

## 3. The form (question 1053)

**Proposed: one image.** The UHCI and OHCI cores are built into `rdcuehci.sys` beside the EHCI core, replacing `rdcu_ehci_none.c`'s UHCI and OHCI tables (its xHCI table stays). One host, one device layer, one core instance per system. The controller types the image drives on a system are the types of the devnodes it is bound to: its start admits a function to the core only when the function's FDO has started (`OsPciRead`'s gate, widened in section 5.1), and the INF a system reads names the class codes that system gets (section 4). So on 98 SE, ME, 2000 and XP, where its INF names `PCI\CC_0C0320` alone, no UHCI or OHCI FDO is made, no UHCI or OHCI is ever admitted, and the image behaves as it does now; the code of the two cores is present and not reached. This is an inference from the gate's code, to be held by the host suite (section 9.1) and read on the guests of record 0015 again at the next round (section 9.3).

Why one image:

- **The companions.** On NT 3.1 to 4.0 and on Windows 95 every controller of a USB 2.0 PCI device is this project's: the EHCI (Phase 25 names `rdcuehci.sys` among the drivers rdc-winwdm loads) and its UHCI or OHCI companions. The core's companion rules (section 2: the link, the poll's guard while the EHCI sleeps, the hand-back order) hold only within one core instance. In two images, two core instances would each see half of the device.
- **What is there already.** The two older hosts (`rdcuusb.sys`, `RDCUHCD.VXD`) build every type into one image, and the second was read so with an EHCI and its UHCI companions on Windows 95 (`testing/rdcuhcd-ehci-ohci.md`). WINUSB 1.4-pre's split plan keeps one core too: its miniports register with one port driver that holds it (`docs/SPLIT-DESIGN.md`, sections 5.1 and 5.2).
- **One host to keep.** The seam's services, the device layer, the power path, the hand-back and the user-mode interfaces (record 0020) are written once, with the type-dependent parts of section 5.8.

Options considered (question 1053):

- (b) A second image built from the same host files, UHCI and OHCI only, `rdcuehci.sys` unchanged: two core instances on one USB 2.0 device on these systems; the companion rules above lost across the two.
- (c) One image per type: as (b), three instances.
- (d) WINUSB 1.4-pre's split form, an export driver holding the core and one miniport per type: on Windows 95 task 25.1's study found that `WINWDM.386` resolves no module but `ntoskrnl.exe` and `hal.dll`, so a miniport importing a port driver does not load there as read; and nothing of the split is built here.

What (a) costs: `rdcuehci.sys`, which Phase 24 puts in the goal on 98 SE to XP, changes image; its readings there were of the image without the two cores. The change at run time there is nil by the gate's code; the readings of section 9.3 confirm it.

## 4. The systems (question 1054)

| System | Loaded by | The image binds to | Read from |
|---|---|---|---|
| NT 3.1, 3.5, 3.51, 4.0 | `WDMHOST.SYS` (rdc-winwdm) | UHCI, OHCI, EHCI | The INF of the older systems' packages (section 8), its undecorated models section as `HOSTCTL` records it; the service key this project's installer writes |
| Windows 95, its first release, OSR2, OSR2 with the USB supplement | `WINWDM.386` stage 2 (rdc-winwdm) | UHCI, OHCI, EHCI; with the supplement, section 6.3 | The same INF, `DevLoader` `*WDMKIT` (rdc-winwdm question 40) |
| 98 SE, ME, 32-bit 2000 and XP | `NTKERN`, or as a kernel service | EHCI alone, where offered (record 0015) | `rdcuehci.inf`, unchanged |
| 98 first edition, Vista to 10, 64-bit Windows | - | nothing new | Phase 21 for 98 to 10 stays beyond the goal ("Decided"); 98 first edition is Phase 20 and 25.8's, beyond the goal |

Windows' own UHCI and OHCI drivers keep every controller on 98 SE to 10: nothing of this record matches a UHCI or OHCI there. On Windows 98 first edition nothing changes either: it has its own `uhcd.sys` and `openhci.sys`, and Phase 21 there stays beyond the goal with Phase 20.

## 5. What the host gains

### 5.1 Which functions the core may see

The gate (`RdcuEhciIsOwned`) is widened from one type to three, each by its class code and its register window:

| Type | Class code (08h, top three bytes) | Register window | Window kind |
|---|---|---|---|
| UHCI | `0C0300h` | base address register at 20h, I/O space (bit 0 set), masked to `FFE0h` | port |
| OHCI | `0C0310h` | base address register at 10h, memory (bit 0 clear) | memory |
| EHCI | `0C0320h` | base address register at 10h, memory | memory, as now |

The table of reachable controllers (`RDCU_EHCI_OWNED`) records each row's window kind beside its raw start, so that a port window and a memory window of the same number are never confused. Everything else of the gate stays: a stopping controller reachable until the core's stop and fence are done, then hidden; every other function answering `OS_PCI_ID_HIDDEN` (rdc-usb-core record 0014).

### 5.2 Port I/O

`OsIn8/16/32` and `OsOut8/16/32` become `READ_PORT_*` and `WRITE_PORT_*` on the port, as `src/nt/ntos.c` has them, for a port inside the I/O window of a row the table holds as reachable; outside every such window a read answers all ones and a write writes nothing, as now, and the first such access is logged. The import list gains the five calls not on it (`READ_PORT_UCHAR`, `_USHORT`, `_ULONG`, `WRITE_PORT_USHORT`, `_ULONG`; `WRITE_PORT_UCHAR` is there for the qemu flavour's log), each registered on every system of section 4 (section 2, "Port I/O on these systems").

### 5.3 The start's resources

The controller FDO's start takes the first memory resource, as now, and where there is none the first port resource (`CmResourceTypePort`): an OHCI or an EHCI decodes memory alone and a UHCI ports alone (section 2). A port's translated form must be a port at the raw address; on the x86 HALs of these systems an I/O port is expected to translate to itself (an inference, read in the start's log on each system, section 9.2). A translated port given as memory, a raw port above `FFFFh`, or no resource of either kind is refused with `STATUS_DEVICE_CONFIGURATION_ERROR` and a log line, as a missing memory window is now. The FDO's controller type is the type of the controller the core added at its window (`USB_HC`'s `Type`), which section 5.6 reads; the start needs no type before that.

**Translated memory on VMM.** Windows 95, 98 SE and ME can truncate a
physical address passed to VMM's `MmMapIoSpace`. When the raw memory
address is usable and the translated address is at or above 4 GB, refuse
the window on VMM with the existing high-address verdict and
`STATUS_DEVICE_CONFIGURATION_ERROR`. Record the translated window with
`RDCU_SFR_STEP_RES_NO_MEMORY` (record 0261). Raw-address refusals,
NT memory selection, port selection and the Tree wording stay as before.
The host suites exercise the VMM and NT picks and check the failure
record before the start reaches the core. See the
[host test record](../testing/rdcuehci-vmm-translated-window.md).

### 5.4 The settings

The one list of settings the host reads (`RDCU_EHCI_SETTING_NAMES`, `rdcu_ehci_pure.h`) gains the one name the two cores read that it does not have: `RdcUsbOhciOutPackets` (`hcohci.c`; rdc-usb-core record 0009, QEMU's OHCI; default 0). By `AGENTS.md` it is written by the INF that installs the image where it is read and documented in `docs/using/` (`settings-ehci.md`, a row). `rdcuehci.inf` for 98 SE to XP writes it too, at its default, since the image reads its list on every system. `RdcUsbUseInterrupts`, which the three cores read, stays off the list, as it is now for the EHCI core: a name not on the list is answered by the core's default, 0 (`RdcuEhciSettingAnswer`), so no registry value turns on a core's interrupt steps in an image that connects no interrupt (section 5.5).

### 5.5 Interrupts

None: the image polls every controller type, as it polls the EHCI now. `RdcUsbUseInterrupts`, answered 0, keeps each core's interrupt steps off (`usbnt.h`, `USB_IRQ_PCI_ON`). The interrupt of record 0015, section 5.6, when it comes, serves all three types, UHCI's PIRQ enable in `LEGSUP` (the core's `USB_IRQ_PCI_ON` step) among them.

### 5.6 The root hub ids and the names Windows shows

The root hub's PDO (`RootHubId`, `rdcu_ehci_pnp.c`) takes its id by its controller's type: `USB\RDCUUHCI_ROOT_HUB`, `USB\RDCUOHCI_ROOT_HUB`, and `USB\RDCUEHCI_ROOT_HUB` as now (question 1055). The hubs and composite parents behind any of them keep `USB\RDCUEHCI_HUB` and `USB\RDCUEHCI_COMPOSITE`: they are the image's, not the controller's. The names Device Manager shows are approved by the maintainers (roadmap question 30), with the suffix ` (RDC)`: "USB Universal Host Controller (RDC)", "USB Open Host Controller (RDC)", "USB Root Hub (RDC)" for the two new root hubs.

### 5.7 What stays

The device layer (`usbdi.c`, `rdcu_ehci_tree.c`), which serves the shared layer's devices whatever the controller, but for the root parent's lookup of section 5.8; the power path, a suspend of a UHCI or OHCI taken by the core as a stop and its resume as `USB_ERR_LOST`, the start and enumeration again that the image already makes after a lost EHCI (`README.md`, "Limits of this image"); the clock, the DMA, the lock, the events and the log; the SMBus answer, which only the EHCI core asks for.

### 5.8 What the host must learn of the type

These parts of the host read EHCI's registers by name or assume a memory window, and change with the type in step 2:

- **The function's lookup at the start** (`CoreAdd`, `rdcu_ehci_pnp.c`; `RdcuEhciLocate`, `RdcuEhciFindController`, `rdcu_ehci_pure.c`): the start finds its PCI function by the raw address of its window through `RdcuEhciIsOwned`, EHCI's predicate, and adds nothing to the core where none is found. The lookup takes the window's address and kind and uses the three-type predicate (`RdcuEhciHcIsOwned`), reading the register at 20h for a UHCI. Host cases: each type found; a port window and a memory window of the same number told apart.
- **The register mapping** (`OsMapMmio`, `rdcu_ehci_os.c`): it maps the first reachable row whose raw address equals the core's. It takes memory rows alone. Host case: a port row before a memory row of the same raw address, the memory row's translated address mapped.
- **The root parent of a device on a root port** (`ParentOf`, `rdcu_ehci_tree.c`): it finds the controller's FDO by `Dev->Hc->MmioPhys` (`RdcuEhciFdoAt`), which a UHCI does not set (the core gives it `IoBase`, `usbdisc.c`). The FDO is found by its core controller (`USB_HC *`, held in the FDO as `Hc`). Host case: a device on a UHCI's root port given that root hub as its parent.
- **The user-mode answers of record 0020** (`GET_HUB_CAPABILITIES`, `GET_HUB_CAPABILITIES_EX`): they give every root hub `HubIs2xCapable` 1 and the high-speed capable and high-speed bits (record 0020, its table of hub requests). A UHCI's or an OHCI's root hub answers `HubIs2xCapable` 0 and clears those two bits, the root bit kept; an EHCI's as now. Host cases for the three types.

- **Register-window probe** (amendment): after mapping and before giving the window to the core, read the OHCI revision and port count or the EHCI capability and operational registers named below. A PCI BAR can match the assigned window even when the host bridge decodes the range as RAM. After a valid OHCI revision, read HcRhDescriptorA up to five times and take the first read that passes the mask check and has a port count of 1 to 15. Check reserved bits 23:13 with mask 00FFE000h so that valid POTPGT values in bits 31:24 are accepted (OpenHCI 1.0a, section 7.4.1). For the AMD-756 (PCI 1022:740C), use mask FC0FE000h as Linux OHCI read_roothub does for the root-hub register read erratum. If the reads fail the identity checks, log and record a capability-stage start failure and unmap without writing to the window. UHCI port starts keep their existing path. For an EHCI (issue 0122; EHCI 1.0, sections 2.2 and 2.3), CAPLENGTH is at least 0Ch and a multiple of four, the byte at 01h is zero, HCIVERSION is 0001h to 01FFh; HCSPARAMS has 1 to 15 ports and bits 6:5 and 19:17 zero (bits 31:24 are not judged, since controllers with an embedded transaction translator use them); HCCPARAMS and USBSTS are not all ones; FRINDEX has bits 31:14 zero; CONFIGFLAG is not all ones (its reserved bits are not judged); the window holds every port's register; and the three capability registers read the same again. The whole check is made up to four times, so that one read that went wrong refuses no controller. HCHalted is not used as a sign that the range is right. The function's memory decode is not turned off for a comparison, since firmware or a debug port may be using the registers. Host tests cover valid register values, invalid capability fields, RAM-like reads, short windows, and OHCI reads that recover or exhaust the retry limit.
- **The configuration header at D0** (`PowerAtStart`, `HeaderCheck`, `RdcuEhciHeaderCheck`, `rdcu_ehci_pnp.c` and `rdcu_ehci_pure.c`): the start saves the base address register at 10h and the Command register, and at D0 checks and restores that register and Memory Space Enable. For a UHCI the window is the register at 20h and the enable I/O Space Enable (Command bit 0): the saved register, the comparison, the restoration and the enable checked become the type's. Host cases: a changed register at 20h, I/O Space Enable cleared, a restoration that does not hold. A restoration that does not hold on a function that still answers is not a controller that is gone, and is handled as record 0015, section 5.4.4.1, says.
- **The hand-back to the firmware** (record 0015, section 5.3.1; `RdcuEhciHandBack`, `rdcu_ehci_pure.c`): its gate reads `HCSPARAMS`, which the start reads from the controller's memory at offset 4 (`CoreAdd`, `rdcu_ehci_pnp.c`) and otherwise leaves all ones. So a UHCI would be judged to have companions and refused, and an OHCI judged by its `HcControl` register, which sits at that offset. The companion rule applies to an EHCI alone; a UHCI's or an OHCI's hand-back is decided by the core's own preflight (`BiosReturn`; rdc-usb-core record 0043), `HCSPARAMS` neither read nor used for it. Host cases: neither type judged through `HCSPARAMS`, an EHCI as now.

## 6. The companions on these systems

### 6.1 Every controller this project's

On NT 3.1 to 4.0 and on Windows 95 without the USB supplement no other USB stack is installed: the EHCI and its companions are all this image's, one core instance (section 3). At the EHCI's start the core writes `CONFIGFLAG` 1 and takes every port; full- and low-speed devices are handed to the companion by `PortOwner` (EHCI 1.0, sections 4.2.1 and 4.2.2), now to a companion the same core runs. At the EHCI's stop every port goes back to the companions (`EhciStop`).

### 6.2 The start order (question 1058)

The core's own order, EHCI before its companions, holds only where the core starts every controller in one pass (`UsbInit`). Under Plug and Play each FDO's start reaches the core on its own, in the order the loader gives, `WDMHOST.SYS`'s and `WINWDM.386`'s (CONFIGMG's); neither order is read for this record. On QEMU's ICH9 set a companion sits at a lower function than its EHCI (a UHCI at 00:1d.0, the EHCI at 00:1d.7, `testing/rdcuhcd-ehci-ohci.md`), so a walk by function number would reach the companions first: an inference, to be read in the log (section 9.2). Then a full- or low-speed device plugged at boot is enumerated by its companion, leaves it when the EHCI's start routes the port to the EHCI, and is handed back and enumerated again: one unplug and plug at each start of the system, as record 0015's section 5.2 has it on 98 SE to XP (question 169).

Proposed: (a) accepted as it comes, the core's handoff carrying the device back. Option (b), each companion's start held until the EHCI of its PCI device has started or a time has passed, saves the unplug and plug, at the price of a wait in the start and a rule over two devnodes the host does not order; it may be taken later as an improvement, after task 25.4's first reading (question 499's order).

### 6.3 Windows 95 with the USB supplement (question 1057)

The supplement's own USB drivers, on its `NTKERN.VXD`, may hold the companions (its driver was installed on the three UHCI of QEMU's ICH9 set in `testing/rdcuhcd-ehci-ohci.md`; its files not named here, not read for this record); no EHCI driver of the supplement's is recorded in this repository. The rule decided for rdc-winwdm's bridge (maintainers: "Either, never both on one controller (Recommended)") gives each controller one stack. Proposed: (a) one stack per PCI device: the EHCI and its companions go together, all to this project's drivers or all to the supplement's; where the installer leaves the companions to the supplement it leaves their EHCI alone too, as `RDCUHCD.VXD` does by default ("EHCI 00:1d.7 left alone: its companion 00:1d.0 has a driver", `testing/rdcuhcd-ehci-ohci.md`; questions 80 and 100). Option (b), per controller as on 98 SE (record 0015, section 5.1: the EHCI this project's, the companions the system's), is not taken here: in the readings of `RDCUHCD.VXD` with the supplement serving the companions no device on those ports was seen working (the same record, "Not seen"). Which stack a device gets is the installer's (task 25.7); this image refuses nothing by itself: `WINWDM.386` never takes a devnode that has a driver registered (rdc-winwdm record 0004, section 3.11).

## 7. The build and the import list

`scripts\build-ehci.ps1` stages rdc-usb-core's `src/uhci` and `src/ohci` beside `src/include`, `src/common` and `src/ehci` from the checkout `core.commit` pins (record 0018's one staging); `sources` gains `hcuhci.c` and `hcohci.c`; `rdcu_ehci_none.c` keeps the xHCI table alone. x86 only, the Windows 2000 DDK and MSVC 6.0, both flavours, as now. `scripts\imports\rdcuehci.sys-x86.allow` gains the five port calls of section 5.2, each with the systems that register it. The arrival and settings checks read the new rows. No file arrives from WINUSB 1.4 or xHCI98 for this: the host code is written here; the cores are rdc-usb-core's, built from its checkout.

## 8. The INF lines

The older systems' packages are task 25.7's, with the INF rdc-winwdm's loaders read there (Windows 95: `*WDMKIT`). For this image that INF carries, in its undecorated models section: `PCI\CC_0C0300`, `PCI\CC_0C0310` and `PCI\CC_0C0320` to the controller section, each type its own description; `USB\RDCUUHCI_ROOT_HUB`, `USB\RDCUOHCI_ROOT_HUB`, `USB\RDCUEHCI_ROOT_HUB`, `USB\RDCUEHCI_HUB` and `USB\RDCUEHCI_COMPOSITE` to the root hub section; the setting of section 5.4 at its default; and nothing decorated for 98 SE and later, which read `rdcuehci.inf`. `rdcuehci.inf` stays as it is but for the settings row of section 5.4.

## 9. Tests

### 9.1 The host suite

`tests/host/test_ehci.c` (with `rdcu_ehci_pure.c`) gains: the widened gate, each type by its class code and window, a UHCI whose BAR at 20h is memory or zero refused, an OHCI whose BAR at 10h is I/O refused, a port row and a memory row of the same number kept apart, a row's kind kept from its add to its sweep; the port window check of section 5.2 (inside, at each edge, outside, a stopping row, a swept row); the start's choice of resource (memory first, else a port; a translated port given as memory, a port above `FFFFh` and no resource refused); and the settings list's new name answered from the registry and by default, `RdcUsbUseInterrupts` still answered by default alone. Each with an altered copy that the suite fails, as the repository's mutants do.

### 9.2 Emulator readings, the older systems

Every reading an emulator reading, written to `GUESTJOBS.txt` and the shared guest queue, none run before the end (code first; nothing in sections 3 to 8 needs a guest's fact to be written). On QEMU's `piix3-usb-uhci`, `pci-ohci` (with `RdcUsbOhciOutPackets` 32, as `RDCUHCD.VXD` was read) and the ICH9 set (`ich9-usb-ehci1` with `ich9-usb-uhci1` to `3`):

- NT 4.0, then NT 3.1, 3.5 and 3.51, under `WDMHOST.SYS`: each controller started, its root hub's node made, a hub and a device behind it given their nodes; on the ICH9 set a high-speed stick on the EHCI and a full-speed keyboard handed to a UHCI, the start order of section 6.2 seen in the log; a stop and restart of each controller; the shutdown.
- Windows 95 OSR2, then the first release and OSR2 with the USB supplement, under `WINWDM.386` stage 2: the same, as far as stage 2 is read there (task 25.2); with the supplement, the cases of section 6.3.
- What binds above the devices (a keyboard, a mouse, a stick working) is task 25.5's, read with rdc-usb-class-drivers' drivers there.

These wait for rdc-winwdm: stage 2 on Windows 95 beyond OSR2's start (task 25.2) and, on NT 3.1, the three names of section 2.

### 9.3 The systems where nothing should change

98 SE, ME, 2000 and XP with `rdcuehci.inf`: Phase 24's readings again on the changed image at the next round (record 0015, section 9.2): no UHCI or OHCI touched (their drivers' devices working as before, the image's log naming no UHCI or OHCI), the EHCI as before.

## 10. The order of work

1. **The pure parts** (section 5.1, the window check of section 5.2, the start's choice of resource of section 5.3): in `rdcu_ehci_pure.c` and `.h` (`RdcuEhciHcWindow`, `RdcuEhciHcIsOwned`, `RdcuEhciPortInWindow`, `RdcuEhciPickWindow`), held by `test_ehci.c` with altered copies; in the image's source, called by nothing until step 2, which also gives the table of reachable controllers its kind per row. Host suite only.
2. **The host** (sections 5.2 to 5.5, 5.7 and 5.8): the gate, port I/O, the start's resources, the lookup, the mapping, the root parent, the header at D0, the hand-back, the hub capability answers and the settings in `rdcu_ehci_os.c`, `rdcu_ehci_pnp.c`, `rdcu_ehci_tree.c` and the user-mode request code; the two cores in `sources` and the staging; the import list, `rdcuehci.inf`'s row, `settings-ehci.md`. Built in both flavours; the import and settings checks.
3. **The root hub ids and names** (section 5.6), in `rdcu_ehci_pnp.c` and `rdcu_ehci_pure.h`, with their host test.

   Steps 1 to 3 are built (`testing/rdcuehci-uhci-ohci.md`; section 13), not read yet in a guest.
4. **The INF lines of section 8**, with task 25.7's packages.

   Step 4 is written: `src/wdm/ehci/rdcuehcw.inf`, for the package folder `winwdm\` (design record 0053, section 11), its checks run on the build host (`testing/older-systems-infs.md`); the package is made by the whole build of the batch that takes it; not read yet in a guest.
5. **The readings of section 9.2**, after rdc-winwdm's steps they need; then section 9.3's at the next round.

Steps 1 to 3 depend on nothing outside this repository and rdc-usb-core's pinned checkout. Task 21.1 is ticked for the first release when steps 1 to 4 are built and section 9.2's readings are recorded (question 1059).

## 11. Provenance

Written new for this repository. The cores are rdc-usb-core's, built from its pinned checkout as the EHCI core is; nothing of them is copied here. `src/nt/ntos.c`'s port I/O is the pattern for section 5.2: four lines of kernel calls, written again here, not copied. WINUSB 1.4-pre's split design was read as a reference for the form, not used as source. xHCI98 has no UHCI or OHCI code.

## 12. Questions for the maintainers

Each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option taken, not the maintainers' own choice; an independent review agreeing. The words in brackets stand in for a name in the instruction as given.

- **Q1. The drivers' form** (roadmap question 1053). (a) The UHCI and OHCI cores built into `rdcuehci.sys` with the EHCI core, one image, its types on a system set by the devnodes it is bound to. (b) A second image from the same host files, UHCI and OHCI only. (c) One image per type. (d) A port driver holding the core with one miniport per type, as WINUSB 1.4-pre's split plan. Recommended: (a): on these systems an EHCI and its companions are all this project's, and the core's companion rules hold only within one core instance; one host to keep; the older hosts already build every type into one image. (d) does not load on `WINWDM.386` as read: it resolves no module but `ntoskrnl.exe` and `hal.dll` (task 25.1's study).
- **Q2. Where the image binds to UHCI and OHCI** (roadmap question 1054). (a) NT 3.1 to 4.0 and Windows 95 through rdc-winwdm alone, by the older systems' INF; `rdcuehci.inf` for 98 SE to XP unchanged, EHCI alone. (b) Also Windows 98 first edition. Recommended: (a): it is the maintainers' answer ("NT/95 only (Recommended)"); 98 first edition has its own UHCI and OHCI drivers (`uhcd.sys`, `openhci.sys`; `gap-analysis/facts.md`) and stays beyond the goal with Phase 20.
- **Q3. The root hub ids** (roadmap question 1055). (a) One per controller type, `USB\RDCUUHCI_ROOT_HUB` and `USB\RDCUOHCI_ROOT_HUB` beside `USB\RDCUEHCI_ROOT_HUB`; the hub and composite ids unchanged. (b) `USB\RDCUEHCI_ROOT_HUB` for every type. Recommended: (a): Windows' own stack gives a USB 2.0 root hub an id of its own (`USB\ROOT_HUB20` beside `USB\ROOT_HUB` among XP's `usbport.sys` strings, `gap-analysis/facts.md`), the root hub's description can then say which it is, and the USB Tree and Device Manager tell the three apart by id. The maintainers approved the inventoried root hub and controller descriptions (roadmap question 30).
- **Q4. The image's and folder's names** (roadmap question 1056). (a) Kept: `rdcuehci.sys` in `src/wdm/ehci`, a UHCI or OHCI controller served by it named so in the user documents. (b) Renamed now, the image and the folder (a name such as `rdcuhc2.sys`, a draft). Recommended: (a): the name is in Phase 24's records, import list, INF, packages, installer and readings; a renaming is a change of its own if the maintainers want one, and Device Manager shows the INF's descriptions, not the file name.
- **Q5. Windows 95 with the USB supplement** (roadmap question 1057). (a) One stack per PCI device: an EHCI and its companions all this project's or all the supplement's. (b) Per controller, as on 98 SE: the EHCI this project's, the companions the supplement's. Recommended: (a): the readings of `RDCUHCD.VXD` with the supplement's driver serving the companions saw no device working on their ports, and (a) keeps the device in one core instance; it is the default `RDCUHCD.VXD` was read with.
- **Q6. The start order of an EHCI and its companions under Plug and Play** (roadmap question 1058). (a) As the loader gives it, the core's handoff carrying a full- or low-speed device back to its companion: one unplug and plug at each start of the system. (b) Each companion's start held until its EHCI has started or a time has passed. Recommended: (a): no wait in a start and no rule across devnodes the host does not order; the same cost record 0015's question 169 accepted on 98 SE to XP; (b) may come later as an improvement, after task 25.4's first reading.
- **Q7. When task 21.1 is ticked** (roadmap question 1059). (a) For the first release, when steps 1 to 4 are built and the emulator readings of section 9.2 on NT 3.1 to 4.0 and Windows 95 are recorded, its line saying it is ticked for those systems; Phase 21's exit and tasks 21.2 to 21.4 on 98 SE to 10 stay beyond the goal, open. (b) A new task for the older systems, 21.1 left for 98 to 10. Recommended: (a): task 21.1's text names the code, which is one for every system, and the maintainers put it in the first release for these systems; a second task would hold the same code twice.

## 13. At the code step

Steps 1 to 3 are built on the branch that writes this section (`testing/rdcuehci-uhci-ohci.md`): both flavours linked, the import and settings checks passed, the host suite and its altered copies run; nothing has run in Windows, and section 9's readings wait for step 4 and rdc-winwdm (section 9.2) and for the next round (section 9.3). What the code settled that this record left open, the two choices among them roadmap questions taken under the maintainers' standing instruction:

- The table's kind (section 5.1): `RDCU_EHCI_OWNED` holds each row's kind beside its raw start, from its add (`RdcuEhciOwnedAddKind`) to its sweep, which clears it; `RdcuEhciOwnedReachableKinds` gives the reachable rows with their kinds, a free row none; `RdcuEhciOwnedAdd` adds a memory row, as every row was before. The gate (`IsOwned`, `rdcu_ehci_os.c`) reads the register at 20h beside the one at 10h and asks `RdcuEhciHcIsOwned`.
- Port I/O (section 5.2): each access takes the table's spin lock for the window check, so the core's `OsIn*` and `OsOut*` run at `DISPATCH_LEVEL` or below; the first refused access of the run is logged, once.
- The start's window (section 5.3): the first 16 descriptors of the start's lists are read into `RdcuEhciPickWindow`; a refusal names its reason in the log.
- The function's lookup (section 5.8): `RdcuEhciFindHc`, `RdcuEhciFindController`'s walk with each header read to 24h and the window matched by address and kind; the FDO takes the found function's type (`RdcuEhciHcType`). Before it is found, and when it is not, the FDO is taken for its window's type, a port window's a UHCI and a memory window's an EHCI, as every FDO was before this record (question 1213); its root hub's ids and name follow that type.
- The hand-back (section 5.8; question 1212): a UHCI's or an OHCI's is made at the points an EHCI's is (the S5 stop, the remove of a present controller, after a failed start) and never after a stop made as gone, `HCSPARAMS` neither read nor used (`RdcuEhciHandBackHc`); what is given back is the core's preflight's.
- The hub capability answers (section 5.8): the root hub's kind by its controller's type (`RdcuEhciRootKind`): a UHCI's or an OHCI's root hub answers `HubIs2xCapable` 0 and the flags 10h, root alone; an EHCI's 1 and 13h, as before.
- The root hub's name for a UHCI or an OHCI (section 5.6): "USB Root Hub (RDC)", approved by the maintainers (roadmap question 30); the controllers' descriptions are step 4's INF lines.
- The import list (section 5.2): of its five new rows and `WRITE_PORT_UCHAR`, the images import four: the cores at the pinned commit call neither `OsIn8` nor `OsIn32`, which the linker leaves out, so `READ_PORT_UCHAR` and `READ_PORT_ULONG` are allowed and not imported.
- `RdcUsbOhciOutPackets` (section 5.4) is written by `rdcuehci.inf` at its default 0 and documented in `docs/using/settings-ehci.md`.
