# 0077 - The feature-parity rows on Windows 95 and NT 3.1 to 4.0, per system

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the older-systems parity rows.** The merged decision at `62a7cb30` names this record and record 0095 for rows 9 and 12 (the roadmap note to task 19.1).

**Roadmap:** tasks 19.1 (each row of the feature-parity table attempted on Windows 95 and on each of NT 3.1, 3.5, 3.51 and 4.0) and 19.7 (the list, per system, of every row it cannot carry and why, in the user documents, each with its feasibility record; audio and video stand there until the stand-ins planned later in rdc-usb-function-drivers exist). Section 1 gives the per-system table. Section 2, "Carrying and limits", gives the evidence for selected rows and records their limits. Section 3 records the guest readings made and still owed. The user document that carries this to users is `docs/using/older-systems.md`.

**What it was written from.** The feature-parity table in `docs/roadmap.md`
supplies the row order. The Windows task lines include 5.4 to 5.8 (storage
and UAS), 6.8 (HID polling), 9.2 and 9.3 (connection managers), 16.3,
17.1, 17.2, 18.3 to 18.6, 19.1 to 19.7, 21.1 to 21.3, 25.3, 25.5 and
25.7. The Windows design sources are records 0001, 0009 (sections 13.1
and 13.2), 0014, 0017 (section 3.5 and the mark service), 0020 (section 7),
0029, 0032 (section 15), 0052 (sections 4 and 9), 0053 (sections 2, 3, 7, 10
and 11), 0057 (sections 3, 5 to 7, 11, 12, 14 and 15), 0061 (sections 2,
3, 5, 7 and 13), 0064, 0065 (sections 4 to 7), 0066 (sections 4 to 8 and
11), 0067 (sections 3, 4, 5.1, 5.2 and 6), 0068 (section 7), 0071
(section 8), 0074 (sections 1.1, 5 and 8),
[0079, the storage transport and link-speed record](0079-rdcuehci-storage-transport-and-link-speed.md)
(including section 8), 0082, 0083 and 0095. The accompanying Windows documents
are `docs/architecture.md` ("Class frameworks"),
`docs/using/install-winwdm.md` and `docs/using/controller-coexistence.md`.

The class sources are from rdc-usb-function-drivers at
`ff11b3296a373f40a273272a12ade2299b640ff1`, the commit in
`src/wdm/class.commit`. They include records 0023 (section 2.6), 0057
and 0058, the printer test record in section 2.4 and the import and
storage sources in sections 2.1 and 2.8. The host framework sources
are rdc-winwdm tasks 5.1 to 5.3, record 0025 (section 3.6), record 0033
and their test records. Sections 2 and 3 identify the evidence for the
individual limits and readings.

## 1. The rows, per system

The rows of `docs/roadmap.md`, "The feature-parity table", are numbered
here 1 to 69. The columns give the merged paths and feasibility limits
for Windows 95 and for NT 3.1, 3.5, 3.51 and 4.0. A part outside a route
has its reason and evidence here or in the cited record. A row specific
to a different system is marked not applicable. Carried paths include
the limits of their hosted implementation. Guest readings are in
section 3. The Windows 95 cells describe the hosted installation; the
OSR 2.1 USB supplement causes Setup to stop before any changes (0061 s4.4).

| # | Row (shortened) | Windows 95 | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 |
|---|---|---|---|---|---|---|
| 1 | One 32-bit driver (98 SE to 7) | Carried (25.3; 0053 s2): one x86 image | Carried (25.3; 0053 s2) | Carried (25.3; 0053 s2) | Carried (25.3; 0053 s2) | Carried (25.3; 0053 s2) |
| 2 | A 64-bit build | Not applicable (x64 row; the five are x86) | Not applicable (x64 row) | Not applicable (x64 row) | Not applicable (x64 row) | Not applicable (x64 row) |
| 3 | Windows 8 to 10: USB when ticked, Thunderbolt and USB4 by default | Not applicable (Windows 8 to 10 row) | Not applicable (Windows 8 to 10 row) | Not applicable (Windows 8 to 10 row) | Not applicable (Windows 8 to 10 row) | Not applicable (Windows 8 to 10 row) |
| 4 | xHCI controllers, vendors' quirks, xHCI 0.96 | Carried (25.3, 21.1; quirks and limits 18.6, 0067 s4) | Carried (25.3, 21.1; 18.6, 0067 s4) | Carried (25.3, 21.1; 18.6, 0067 s4) | Carried (25.3, 21.1; 18.6, 0067 s4) | Carried (25.3, 21.1; 18.6, 0067 s4) |
| 5 | USB 2.0 and 1.1 devices at true speed, under Windows' own class drivers | Carried in part (25.3, 25.5, 16.3, 17.1; true speed with hosted class drivers; native USB class drivers, s2.6) | Carried in part (25.3, 25.5, 16.3, 17.1; true speed with hosted class drivers; native USB class drivers, s2.6) | Carried in part (25.3, 25.5, 16.3, 17.1; true speed with hosted class drivers; native USB class drivers, s2.6) | Carried in part (25.3, 25.5, 16.3, 17.1; true speed with hosted class drivers; native USB class drivers, s2.6) | Carried in part (25.3, 25.5, 16.3, 17.1; true speed with hosted class drivers; native USB class drivers, s2.6) |
| 6 | Composite devices split into their functions | Carried (25.3; 0053 s3) | Carried (25.3; 0053 s3) | Carried (25.3; 0053 s3) | Carried (25.3; 0053 s3) | Carried (25.3; 0053 s3) |
| 7 | A cancelled transfer's status, an unplugged device's transfers ended | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) |
| 8 | The driver's log, its levels, the copy to DebugView | Carried (25.3; log, levels, hosted DbgPrint sink and combined export, 0064 and s2.6) | Carried (25.3; log, levels, hosted DbgPrint sink and combined export, 0064 and s2.6) | Carried (25.3; log, levels, hosted DbgPrint sink and combined export, 0064 and s2.6) | Carried (25.3; log, levels, hosted DbgPrint sink and combined export, 0064 and s2.6) | Carried (25.3; log, levels, hosted DbgPrint sink and combined export, 0064 and s2.6) |
| 9 | USB 2.0 hubs, each with its own Device Manager entry and Power tab | Carried (18.4, 0067 s3; hosted hub devnodes and Device Manager Power provider, 0095 and s2.6) | Carried in part (18.4, 0067 s3; hubs and USB Tree; no Device Manager entry or Power tab, s2.6) | Carried in part (18.4, 0067 s3; hubs and USB Tree; no Device Manager entry or Power tab, s2.6) | Carried in part (18.4, 0067 s3; hubs and USB Tree; no Device Manager entry or Power tab, s2.6) | Carried in part (18.4, 0067 s3; hubs and USB Tree; no Device Manager entry or Power tab, s2.6) |
| 10 | A device keeps its entry when moved, by its serial number | Carried (25.3; the device layer) | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) |
| 11 | The USB device interface on every device | Carried (25.3; 0014, 0053) | Carried (25.3; 0014, 0053) | Carried (25.3; 0014, 0053) | Carried (25.3; 0014, 0053) | Carried (25.3; 0014, 0053) |
| 12 | The controller's Advanced tab and the hubs' Power tab | Carried (0095; s2.6: Advanced with logging and estimated periodic bandwidth, and hub Power) | Carried in part (19.4 and 19.3; settings and USB Tree; no Device Manager pages, s2.6) | Carried in part (19.4 and 19.3; settings and USB Tree; no Device Manager pages, s2.6) | Carried in part (19.4 and 19.3; settings and USB Tree; no Device Manager pages, s2.6) | Carried in part (19.4 and 19.3; settings and USB Tree; no Device Manager pages, s2.6) |
| 13 | SuperSpeed and SuperSpeedPlus devices and hubs | Carried (18.4, 0067 s3) | Carried (18.4, 0067 s3) | Carried (18.4, 0067 s3) | Carried (18.4, 0067 s3) | Carried (18.4, 0067 s3) |
| 14 | The BOS descriptor of a USB 2.1 device | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) |
| 15 | A device whose SuperSpeed link keeps failing moved to USB 2.0 | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) | Carried (18.4; rdc-usb-core) |
| 16 | UAS with streams, and without them at USB 2.0 | Carried (18.4, 0079 s8; xHCI streams where supported and streamless USB 2.0; rdcumsc.sys, function-drivers 0057) | Carried (18.4, 0079 s8; xHCI streams where supported and streamless USB 2.0; rdcumsc.sys, function-drivers 0057) | Carried (18.4, 0079 s8; xHCI streams where supported and streamless USB 2.0; rdcumsc.sys, function-drivers 0057) | Carried (18.4, 0079 s8; xHCI streams where supported and streamless USB 2.0; rdcumsc.sys, function-drivers 0057) | Carried (18.4, 0079 s8; xHCI streams where supported and streamless USB 2.0; rdcumsc.sys, function-drivers 0057) |
| 17 | Bulk-Only on usbstor.sys, with its own entry | Carried in part (25.5, 0079; rdcumsc.sys for Bulk-Only, separate instance id where selected; native usbstor.sys, s2.6) | Carried in part (25.5, 0079; rdcumsc.sys and separate instance id where selected; no native usbstor.sys or Device Manager entry, s2.6) | Carried in part (25.5, 0079; rdcumsc.sys and separate instance id where selected; no native usbstor.sys or Device Manager entry, s2.6) | Carried in part (25.5, 0079; rdcumsc.sys and separate instance id where selected; no native usbstor.sys or Device Manager entry, s2.6) | Carried in part (25.5, 0079; rdcumsc.sys and separate instance id where selected; no native usbstor.sys or Device Manager entry, s2.6) |
| 18 | A UAS-only drive on a controller that cannot stream | Carried (5.4, 0079; USB 2.0 UAS through rdcumsc.sys; xHCI redirects to USB 2.0 where possible, else refuses) | Carried (5.4, 0079; USB 2.0 UAS through rdcumsc.sys; xHCI redirects to USB 2.0 where possible, else refuses) | Carried (5.4, 0079; USB 2.0 UAS through rdcumsc.sys; xHCI redirects to USB 2.0 where possible, else refuses) | Carried (5.4, 0079; USB 2.0 UAS through rdcumsc.sys; xHCI redirects to USB 2.0 where possible, else refuses) | Carried (5.4, 0079; USB 2.0 UAS through rdcumsc.sys; xHCI redirects to USB 2.0 where possible, else refuses) |
| 19 | UAS drives under Windows' own UAS driver | Not applicable (Windows 8 and later, or carried back to 7) | Not applicable (Windows 8/7 row) | Not applicable (Windows 8/7 row) | Not applicable (Windows 8/7 row) | Not applicable (Windows 8/7 row) |
| 20 | A UAS drive kept across a SuperSpeed link drop and recovery | Carried (5.5, 18.4 and 0079 s8; xHCI recovery for an identified drive and the rdcumsc.sys UAS path) | Carried (5.5, 18.4 and 0079 s8; xHCI recovery for an identified drive and the rdcumsc.sys UAS path) | Carried (5.5, 18.4 and 0079 s8; xHCI recovery for an identified drive and the rdcumsc.sys UAS path) | Carried (5.5, 18.4 and 0079 s8; xHCI recovery for an identified drive and the rdcumsc.sys UAS path) | Carried (5.5, 18.4 and 0079 s8; xHCI recovery for an identified drive and the rdcumsc.sys UAS path) |
| 21 | The stream checks after a cancelled command, the Intel 7 Series case | Carried (5.6, 0079 s8; xHCI stream check and Intel avoidance settings in rdcuxhcw.inf; rdcumsc.sys UAS recovery) | Carried (5.6, 0079 s8; xHCI stream check and Intel avoidance settings in rdcuxhcw.inf; rdcumsc.sys UAS recovery) | Carried (5.6, 0079 s8; xHCI stream check and Intel avoidance settings in rdcuxhcw.inf; rdcumsc.sys UAS recovery) | Carried (5.6, 0079 s8; xHCI stream check and Intel avoidance settings in rdcuxhcw.inf; rdcumsc.sys UAS recovery) | Carried (5.6, 0079 s8; xHCI stream check and Intel avoidance settings in rdcuxhcw.inf; rdcumsc.sys UAS recovery) |
| 22 | A UAS drive's own settings: ATA and SMART, the faster reset | Carried (0079 s8; rdcumsc.sys reads the two per-drive values written by rdcumscw.inf) | Carried (0079 s8; rdcumsc.sys reads the two per-drive values written by rdcumscw.inf) | Carried (0079 s8; rdcumsc.sys reads the two per-drive values written by rdcumscw.inf) | Carried (0079 s8; rdcumsc.sys reads the two per-drive values written by rdcumscw.inf) | Carried (0079 s8; rdcumsc.sys reads the two per-drive values written by rdcumscw.inf) |
| 23 | The largest UAS command, a controller setting | Carried in part (5.8 and 19.4; xHCI reads RdcUsbMaxTransferKB; the hosted UAS adapter has its own limit, s2.8) | Carried in part (5.8 and 19.4; xHCI reads RdcUsbMaxTransferKB; the hosted UAS adapter has its own limit, s2.8) | Carried in part (5.8 and 19.4; xHCI reads RdcUsbMaxTransferKB; the hosted UAS adapter has its own limit, s2.8) | Carried in part (5.8 and 19.4; xHCI reads RdcUsbMaxTransferKB; the hosted UAS adapter has its own limit, s2.8) | Carried in part (5.8 and 19.4; xHCI reads RdcUsbMaxTransferKB; the hosted UAS adapter has its own limit, s2.8) |
| 24 | USB storage on 98 SE (NUSB 3.3's files) | Not applicable (98 SE row) | Not applicable (98 SE row) | Not applicable (98 SE row) | Not applicable (98 SE row) | Not applicable (98 SE row) |
| 25 | Event delivery: line interrupt, message-signalled interrupts, polling; the x86 helper | Carried in part (25.3; line and polling; mode 4 becomes automatic, no x86 helper, s2.7) | Carried in part (25.3 and 0009 ss13.1-13.2; conditional xHCI mode 4 as well as line and polling; no separate x86 helper, s2.7) | Carried in part (25.3 and 0009 ss13.1-13.2; conditional xHCI mode 4 as well as line and polling; no separate x86 helper, s2.7) | Carried in part (25.3 and 0009 ss13.1-13.2; conditional xHCI mode 4 as well as line and polling; no separate x86 helper, s2.7) | Carried in part (25.3 and 0009 ss13.1-13.2; conditional xHCI mode 4 as well as line and polling; no separate x86 helper, s2.7) |
| 26 | The message-signalled interrupt on 2000 and XP (mode 4, msi4nt) | Not applicable (2000 and XP row) | Not applicable (2000 and XP row) | Not applicable (2000 and XP row) | Not applicable (2000 and XP row) | Not applicable (2000 and XP row) |
| 27 | The Intel 7, 8 and 9 series port switchover | Carried (25.3; the driver carries it, the USB Tree says whether connectors moved: 19.3) | Carried (25.3; 19.3) | Carried (25.3; 19.3) | Carried (25.3; 19.3) | Carried (25.3; 19.3) |
| 28 | The controller quirks taken from Linux, the fixes for particular controllers | Carried (18.6, 0067 s4; the core's pin) | Carried (18.6, 0067 s4) | Carried (18.6, 0067 s4) | Carried (18.6, 0067 s4) | Carried (18.6, 0067 s4) |
| 29 | The data path: staging through the driver's memory, two pieces at once, the event ring's size | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) |
| 30 | Recovery from transfer, port and controller faults | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) | Carried (25.3) |
| 31 | A HID device's polling rate from hidusbf, and above 1000 Hz | Carried in part (s2.5: HCD interval and xHCI fast modes; no hosted lower filter or supplied Setup) | Carried in part (s2.5: HCD interval and xHCI fast modes; source and import checks for hosted filtering; supplied workflow unavailable) | Carried in part (s2.5: HCD interval and xHCI fast modes; source and import checks for hosted filtering; supplied workflow unavailable) | Carried in part (s2.5: HCD interval and xHCI fast modes; source and import checks for hosted filtering; supplied workflow unavailable) | Carried in part (s2.5: HCD interval and xHCI fast modes; manually hosted NoPatch filter attaches; supplied Setup cannot load) |
| 32 | Standby and hibernation, devices kept across a resume, selective suspend | Carried in part (19.6, 0067 s6; shutdown and APM standby/suspend; xHCI USB 2.0 selective suspend on client request and opt-in; no hibernation) | Carried in part (19.6, 0067 s6; shutdown; xHCI USB 2.0 selective suspend on client request and opt-in; no system sleep) | Carried in part (19.6, 0067 s6; shutdown; xHCI USB 2.0 selective suspend on client request and opt-in; no system sleep) | Carried in part (19.6, 0067 s6; shutdown; xHCI USB 2.0 selective suspend on client request and opt-in; no system sleep) | Carried in part (19.6, 0067 s6; shutdown; xHCI USB 2.0 selective suspend on client request and opt-in; no system sleep) |
| 33 | The drivers' settings, per controller and for every controller at once | Carried (19.4, 0057 s14) | Carried (19.4, 0057 s14) | Carried (19.4, 0057 s14) | Carried (19.4, 0057 s14) | Carried (19.4, 0057 s14) |
| 34 | The install and update by hand from Device Manager | Carried (19.2/25.7; Device Manager and the hosted INF for supported controllers) | Carried in part (19.2/25.7, 0057 s6; console installer stands in for Device Manager, s2.6) | Carried in part (19.2/25.7, 0057 s6; console installer stands in for Device Manager, s2.6) | Carried in part (19.2/25.7, 0057 s6; console installer stands in for Device Manager, s2.6) | Carried in part (19.2/25.7, 0057 s6; console installer stands in for Device Manager, s2.6) |
| 35 | The F6 floppy for 2000 and XP Setup and the Recovery Console | Not applicable (2000 and XP row; the older systems' driver disk is 19.5, 0068) | Not applicable (2000/XP row; 19.5) | Not applicable (2000/XP row; 19.5) | Not applicable (2000/XP row; 19.5) | Not applicable (2000/XP row; 19.5) |
| 36 | Integration into install media (nLite, NTLite, DISM) | Not applicable (2000 and later tools) | Not applicable (2000 and later tools) | Not applicable (2000 and later tools) | Not applicable (2000 and later tools) | Not applicable (2000 and later tools) |
| 37 | The 64-bit test signature | Not applicable (x64 row) | Not applicable (x64 row) | Not applicable (x64 row) | Not applicable (x64 row) | Not applicable (x64 row) |
| 38 | Thunderbolt 2 and 3, and USB4 under its firmware's connection manager | Carried (9.2, 18.5; firmware-managed tunnel path in 0066; hot plug limits in row 41) | Carried (9.2, 18.5; firmware-managed tunnel path in 0066; hot plug limits in row 41) | Carried (9.2, 18.5; firmware-managed tunnel path in 0066; hot plug limits in row 41) | Carried (9.2, 18.5; firmware-managed tunnel path in 0066; hot plug limits in row 41) | Carried (9.2, 18.5; firmware-managed tunnel path in 0066; hot plug limits in row 41) |
| 39 | USB4 hosts with no firmware connection manager: the driver builds the tunnels | Carried (9.3, 18.5, 0066; rdc-usb-core builds the tunnels; row 41 for hot plug) | Carried (9.3, 18.5, 0066; rdc-usb-core builds the tunnels; row 41 for hot plug) | Carried (9.3, 18.5, 0066; rdc-usb-core builds the tunnels; row 41 for hot plug) | Carried (9.3, 18.5, 0066; rdc-usb-core builds the tunnels; row 41 for hot plug) | Carried (9.3, 18.5, 0066; rdc-usb-core builds the tunnels; row 41 for hot plug) |
| 40 | USB3 tunnels, lane bonding, USB4 version 2, Gen 4 link recovery, the ASM4242 handover | Carried (9.3, 18.5, 0066; shared rdc-usb-core tunnel and link paths; row 41 for hot plug) | Carried (9.3, 18.5, 0066; shared rdc-usb-core tunnel and link paths; row 41 for hot plug) | Carried (9.3, 18.5, 0066; shared rdc-usb-core tunnel and link paths; row 41 for hot plug) | Carried (9.3, 18.5, 0066; shared rdc-usb-core tunnel and link paths; row 41 for hot plug) | Carried (9.3, 18.5, 0066; shared rdc-usb-core tunnel and link paths; row 41 for hot plug) |
| 41 | Tunnelled devices found and removed on plug and unplug, docks and daisy chains | Carried in part (18.5, 0066 ss6-7; start discovery and hot plug where the CONFIGMG and PCI placement paths allow it) | Carried in part (18.5, 0066 ss5 and 7; W1/W2 publish eligible OHCI, EHCI and xHCI inside reserved windows; port and HAL limits) | Carried in part (18.5, 0066 ss5 and 7; W1/W2 publish eligible OHCI, EHCI and xHCI inside reserved windows; port and HAL limits) | Carried in part (18.5, 0066 ss5 and 7; W1/W2 publish eligible OHCI, EHCI and xHCI inside reserved windows; port and HAL limits) | Carried in part (18.5, 0066 ss5 and 7; W1/W2 publish eligible OHCI, EHCI and xHCI inside reserved windows; port and HAL limits) |
| 42 | The approval setting | Carried (18.5, record 0066 section 11 the installer installs the connection manager; the setting 19.4) | Carried (18.5; 19.4) | Carried (18.5; 19.4) | Carried (18.5; 19.4) | Carried (18.5; 19.4) |
| 43 | Safe removal of tunnelled devices; the mark service on 2000 to 10 | Carried in part (18.5 and 19.3; removal through the USB Tree; mark service outside these systems, s2.6) | Carried in part (18.5 and 19.3; child marks and USB Tree removal; mark service outside these systems, s2.6) | Carried in part (18.5 and 19.3; child marks and USB Tree removal; mark service outside these systems, s2.6) | Carried in part (18.5 and 19.3; child marks and USB Tree removal; mark service outside these systems, s2.6) | Carried in part (18.5 and 19.3; child marks and USB Tree removal; mark service outside these systems, s2.6) |
| 44 | The PCI-port filter on 2000 to 7; bridge windows; bridges and devices with no interrupt on 98 SE and ME | Carried in part (18.5, 0066 ss6 and 11; guarded CONFIGMG and PCI placement; no NT bridge filter) | Carried in part (18.5, 0066 ss5 and 7; hosted bridge filter and firmware-reserved windows; eligible published controllers can poll without a HAL interrupt vector) | Carried in part (18.5, 0066 ss5 and 7; hosted bridge filter and firmware-reserved windows; eligible published controllers can poll without a HAL interrupt vector) | Carried in part (18.5, 0066 ss5 and 7; hosted bridge filter and firmware-reserved windows; eligible published controllers can poll without a HAL interrupt vector) | Carried in part (18.5, 0066 ss5 and 7; hosted bridge filter and firmware-reserved windows; eligible published controllers can poll without a HAL interrupt vector) |
| 45 | XHCIPFW: bridge windows above 4 GB closed, the 98 SE and ME IRQ freed | Carried (winwdm carries the static VxD; Setup installs it with Thunderbolt / USB4 support, s2.9) | Not carried (early bridge-window repair; image and hosted-start attempts, s2.9) | Not carried (early bridge-window repair; image and hosted-start attempts, s2.9) | Not carried (early bridge-window repair; image and hosted-start attempts, s2.9) | Not carried (early bridge-window repair; image and hosted-start attempts, s2.9) |
| 46 | Standby and hibernation with tunnelled devices | Carried in part (19.6, 0067 s6; APM path and shutdown, no hibernation; resume with tunnels owed) | Not carried (0067 s6; no system sleep; shutdown in row 32) | Not carried (0067 s6; no system sleep; shutdown in row 32) | Not carried (0067 s6; no system sleep; shutdown in row 32) | Not carried (0067 s6; no system sleep; shutdown in row 32) |
| 47 | NVMe drives behind a tunnel | Not carried (0029 and s2.9; no NVMe driver offered; question 2020 removes the former Windows 95 helper) | Not carried (0029 and s2.9; no NVMe driver offered; NVMENT is external) | Not carried (0029 and s2.9; no NVMe driver offered; NVMENT is external) | Not carried (0029 and s2.9; no NVMe driver offered; NVMENT is external) | Not carried (0029 and s2.9; no NVMe driver offered; NVMENT is external) |
| 48 | Thunderbolt networking (USB4 networking here), with its settings | Carried (0032 s15; this record s2.2; hosted NDIS 5 miniport, connection-manager option and settings) | Carried (0032 s15; this record s2.2; hosted NDIS 5 miniport, connection-manager option and settings) | Carried (0032 s15; this record s2.2; hosted NDIS 5 miniport, connection-manager option and settings) | Carried (0032 s15; this record s2.2; hosted NDIS 5 miniport, connection-manager option and settings) | Carried (0032 s15; this record s2.2; hosted NDIS 5 miniport, connection-manager option and settings) |
| 49 | The Setup wizard: pages, components, settings, help | Carried in part (19.2/25.7, 0057 s11; console/script install; wizard directs to console) | Carried in part (19.2/25.7, 0057 ss5 and 15; console/script install; no wizard) | Carried in part (19.2/25.7, 0057 ss5 and 15; console/script install; no wizard) | Carried in part (19.2/25.7, 0057 s6; console/script install and unattended Setup; wizard displays the plan and directs interactive installs to the console) | Carried in part (19.2/25.7, 0057 s6; console/script install and unattended Setup; wizard displays the plan and directs interactive installs to the console) |
| 50 | Another manufacturer's driver left in place unless ticked, and given back | Carried (18.3, 21.3, 0061 s2 and s3; the boxes 19.2/25.7) | Carried (18.3, 21.3, 0061) | Carried (18.3, 21.3, 0061) | Carried (18.3, 21.3, 0061) | Carried (18.3, 21.3, 0061) |
| 51 | The update that keeps changed settings, and the uninstall | Carried (19.2/25.7, 0057) | Carried (19.2/25.7, 0057) | Carried (19.2/25.7, 0057) | Carried (19.2/25.7, 0057) | Carried (19.2/25.7, 0057) |
| 52 | One Setup run at a time; no newer release replaced unless asked; the Tree's settings held | Carried in part (0057 s11 and s2.10; run guard, ordinary install and forced helper request; no general release-version check) | Carried in part (0057 ss6 and 7 and s2.10; run guard and hosted update; no general release-version check or per-device Tree setting lock) | Carried in part (0057 ss6 and 7 and s2.10; run guard and hosted update; no general release-version check or per-device Tree setting lock) | Carried in part (0057 ss6 and 7 and s2.10; run guard and hosted update; no general release-version check or per-device Tree setting lock) | Carried in part (0057 ss6 and 7 and s2.10; run guard and hosted update; no general release-version check or per-device Tree setting lock) |
| 53 | Setup with a device whose driver entry was deleted by hand | Not applicable (2000 and later, 98 SE and ME row) | Not applicable (2000+/98 SE/ME row) | Not applicable (2000+/98 SE/ME row) | Not applicable (2000+/98 SE/ME row) | Not applicable (2000+/98 SE/ME row) |
| 54 | On 98 SE and ME: the device install and the silent install | Not applicable (98 SE and ME row) | Not applicable (98 SE/ME row) | Not applicable (98 SE/ME row) | Not applicable (98 SE/ME row) | Not applicable (98 SE/ME row) |
| 55 | Setup's checks: Secure Boot, memory integrity, Windows 11 | Not applicable (Windows 8 and later, and 11, checks) | Not applicable (Windows 8+/11 checks) | Not applicable (Windows 8+/11 checks) | Not applicable (Windows 8+/11 checks) | Not applicable (Windows 8+/11 checks) |
| 56 | The class drivers of xHCI98's free pack: audio, MIDI, webcams, serial, network, game pads, floppy drives, printing | Carried in part (17.1, 17.2, 25.5, 0071; serial, network, USB floppy; printer transport and monitor s2.4; class gaps s2.1; CD/DVD upper side NT only) | Carried in part (17.1, 17.2, 25.5, 0071; serial, network, USB floppy; printer transport and local port s2.4; class gaps s2.1) | Carried in part (17.1, 17.2, 25.5, 0071; serial, network, USB floppy; printer transport and local port s2.4; class gaps s2.1) | Carried in part (17.1, 17.2, 25.5, 0071; serial, network, USB floppy; printer transport and local port s2.4; class gaps s2.1) | Carried in part (17.1, 17.2, 25.5, 0071; serial, network, USB floppy; printer transport and local port s2.4; class gaps s2.1) |
| 57 | libusb-win32, a driver written by others | Carried in part (0083, s2.3; optional exact image, selected instance; application needs the gateway) | Carried in part (0083, s2.3; optional exact image, hosted model binding; application compatibility is separate) | Carried in part (0083, s2.3; optional exact image, hosted model binding; application compatibility is separate) | Carried in part (0083, s2.3; optional exact image, hosted model binding; application compatibility is separate) | Carried in part (0083, s2.3; optional exact image, hosted model binding; application compatibility is separate) |
| 58 | The makers' and other authors' drivers | Carried in part (0083, s2.3; selected-device route; both FTDI images excluded for the reasons recorded there) | Carried in part (0083, s2.3; exact FTDI bus image for selected model, without its serial upper driver; D2XX DLL compatibility is separate) | Carried in part (0083, s2.3; exact FTDI bus image for selected model, without its serial upper driver; D2XX DLL compatibility is separate) | Carried in part (0083, s2.3; exact FTDI bus image for selected model, without its serial upper driver; D2XX DLL compatibility is separate) | Carried in part (0083, s2.3; exact FTDI bus image for selected model, without its serial upper driver; D2XX DLL compatibility is separate) |
| 59 | The install log | Carried (19.2/25.7) | Carried (19.2/25.7) | Carried (19.2/25.7) | Carried (19.2/25.7) | Carried (19.2/25.7) |
| 60 | The console installer's scripted install | Carried (19.2/25.7) | Carried (19.2/25.7) | Carried (19.2/25.7) | Carried (19.2/25.7) | Carried (19.2/25.7) |
| 61 | The console's device list, eject, setting of a value, and showing what an install would do | Carried in part (19.2 and 19.4 for plan and settings; 19.3 for list and eject through USB Tree, s2.6) | Carried in part (19.2 and 19.4 for plan and settings; 19.3 for list and eject through USB Tree, s2.6) | Carried in part (19.2 and 19.4 for plan and settings; 19.3 for list and eject through USB Tree, s2.6) | Carried in part (19.2 and 19.4 for plan and settings; 19.3 for list and eject through USB Tree, s2.6) | Carried in part (19.2 and 19.4 for plan and settings; 19.3 for list and eject through USB Tree, s2.6) |
| 62 | The controller names in Device Manager, by manufacturer and product | Carried (controller-names.md; supported controllers named by vendor and product) | Carried in part (controller-names.md; names in the installer and USB Tree; no Device Manager, s2.6) | Carried in part (controller-names.md; names in the installer and USB Tree; no Device Manager, s2.6) | Carried in part (controller-names.md; names in the installer and USB Tree; no Device Manager, s2.6) | Carried in part (controller-names.md; names in the installer and USB Tree; no Device Manager, s2.6) |
| 63 | The USB Tree: controllers, hubs, devices, tunnels, descriptors, storage modes, PCI configuration | Carried in part (19.3, 0065 s4; Tree without device resources) | Carried in part (19.3, 0065 ss4 and 6; one-shot modes only; no device resources) | Carried in part (19.3, 0065 ss4 and 6; one-shot modes only; no device resources) | Carried in part (19.3, 0065 s4; Tree without device resources) | Carried in part (19.3, 0065 s4; Tree without device resources) |
| 64 | The USB Tree: safe removal and restarting a controller | Carried in part (19.3, 0065 s5 the safe removal; restarting a controller not offered, 0065 s4) | Carried in part (19.3, 0065 s5; restart not offered, 0065 s4) | Carried in part (19.3, 0065 s5; restart not offered, 0065 s4) | Carried in part (19.3, 0065 s5; restart not offered, 0065 s4) | Carried in part (19.3, 0065 s5; restart not offered, 0065 s4) |
| 65 | The USB Tree: settings and logging level | Carried (19.3, 0065 s4: read from each device's driver key) | Carried in part (19.3, 0065 s4: not offered on NT, no driver key read there) | Carried in part (19.3, 0065 s4: not offered on NT, no driver key read there) | Carried in part (19.3, 0065 s4: not offered on NT, no driver key read there) | Carried in part (19.3, 0065 s4: not offered on NT, no driver key read there) |
| 66 | The report, the snapshot, the quick save; the firmware tables on 98 SE and ME | Carried (19.3; report, snapshot and quick save; 98 SE/ME firmware tables outside this system) | Carried in part (19.3, 0065 ss4 and 6; report and snapshot; no window for quick save and no driver keys in report) | Carried in part (19.3, 0065 ss4 and 6; report and snapshot; no window for quick save and no driver keys in report) | Carried in part (19.3, 0065 s4; report, snapshot and quick save; no driver keys in report) | Carried in part (19.3, 0065 s4; report, snapshot and quick save; no driver keys in report) |
| 67 | The notification-area icon and its notices | Carried in part (19.3, 0065 s6; tray icon, its own pop-ups in place of shell balloons) | Carried in part (19.3, 0065 s6; one-shot modes; no tray or Tree window) | Carried in part (19.3, 0065 s6; one-shot modes; no tray or Tree window) | Carried in part (19.3, 0065 s6; Tree window under Program Manager, no notification area) | Carried in part (19.3, 0065 s6; tray icon, its own pop-ups in place of shell balloons) |
| 68 | XHCIQUAL, the DOS check of a machine's controller | Not applicable (a DOS program, run outside these systems) | Not applicable (a DOS program) | Not applicable (a DOS program) | Not applicable (a DOS program) | Not applicable (a DOS program) |
| 69 | The user documents: release notes, settings, controller names | Carried (19.7; older-systems.md, release notes, settings and controller names; this record) | Carried (19.7; older-systems.md, release notes, settings and controller names; this record) | Carried (19.7; older-systems.md, release notes, settings and controller names; this record) | Carried (19.7; older-systems.md, release notes, settings and controller names; this record) | Carried (19.7; older-systems.md, release notes, settings and controller names; this record) |

## 2. Carrying and limits

These subsections give the evidence and limits for selected rows. The table cites the other records that supply evidence. Audio and video stand here until the stand-ins planned later in rdc-usb-function-drivers exist (maintainers).

### 2.1 Audio, MIDI, webcams and game pads (row 56, in part)

**Audio, MIDI and webcams.** At the selected class pin, the x86 import lists
rdcuaud.imports and rdcumidi.imports require PORTCLS.SYS, and rdcuvdu.imports
requires four STREAM.SYS routines. rdc-winwdm supplies a PortCls library on
Windows 95 (its task 5.1 and record 0025, section 3.6), and records PortCls
and KS client exercises on the four NT systems (its task 5.2). Its stream
class is merged and host-tested for both backends (its task 5.3 and record
0033). These are framework readings. The older packages and installer
tables in this tree offer no audio, MIDI or webcam bindings. The
maintainers deferred those class routes to rdc-usb-function-drivers
(Phase 17); the host libraries alone do not supply the package's class
installation or an application-facing reading of these drivers.

**Game pads.** The hosted HID class stand-in (task 25.5) accepts a game pad minidriver's start by design. The package supplies no game pad route to applications: the stand-in reads and drops a top-level collection the HID core does not take, a game pad's among them, logged once, until a HID-client interface and a game-controller upper side are made (rdc-usb-function-drivers, design record 0023, section 2.6). That limitation, not a missing class framework, is what keeps game pads out of release 1; it is separate from the audio and video deferral above. Serial, storage and hosted USB network adapters are already carried (17.1, 25.5, 17.2).

### 2.2 Thunderbolt networking (USB4 networking) on the older systems (row 48)

Maintainers' decision: Thunderbolt networking (USB4 networking, Phase 10) is attempted on Windows 95, 98 first edition and NT 3.1 to 4.0, as part of task 19.1. What carries it on Windows 95 and NT 3.1 to 4.0: the x86 miniport `rdcunet.sys` (NDIS 5.0, its NDIS imports held to rdc-winwdm's WKNDIS exports, `scripts/imports/wkndis.exports`) with `rdcunetw.inf`, carried in `winwdm\` and installed by the installer's NT route (a `Services\WDMHOST\Drivers\rdcunet` key) and Windows 95 route (`INF\OTHER`, loaded through `*WDMKIT` and `NTMPDriver`), beside the connection manager `rdcucm.sys` (task 18.5, record 0066); design record 0032, section 15, question 1882. rdc-winwdm's NDIS component (WKNDIS and its translator) is installed first, by rdc-winwdm's own installer. The Windows 95 route installs the connection manager `rdcucmw.inf` and `rdcucm.sys` and takes its `/set` values, beside the networking pair (record 0066, section 11; record 0032, section 15). The E1 legs (`tests/guests/installer/old_tbnet.py`; E1 is INF acceptance and staging, record 0032) install the connection manager with its network child enabled and the miniport on each system and require the network child in the tree and the miniport's `DriverEntry` answered by the host.

Where the package carries the pair now: `winwdm\` gave way to `95\` and `nt3-4\` (design record 0053, section 13), and `rdcunetw.inf` and `rdcunet.sys` are in `95\cm\tbnet\` and `nt3-4\cm\tbnet\` (roadmap task 18.10; design record 0053, section 14).

What was read and what remains owed:

- **NT 4.0**: read in QEMU on a q35 machine with the USB4 host interface model: `WDMHOST.SYS` hosted `rdcucm.sys` on the host interface, enumerated the child `RDCUCM\TBNET`, and `rdcunet.sys`'s `DriverEntry`, `AddDevice` and start each answered 0 (an emulator reading). Traffic over a linked pair (E2) is a reading of its own, not made.
- **NT 3.1**: the single emulator run shows installation text, the network child and successful driver entry, add and start. Its two command-exit captures failed, leaving E1 incomplete. **NT 3.5** stopped at boot; **NT 3.51** was refused by the model without APIC. No install or driver reading was reached on those two. See [usb4-net-older.md](../testing/usb4-net-older.md) for the corrected reruns still owed.
- **Windows 95**: the code is carried and the installer installs the connection manager and the networking pair (above); the reading is not made, because no Windows 95 guest is established on the q35 machine the USB4 host interface model needs: Windows 95 OSR2 stopped there at "While initializing device IOS: Windows protection error", and the first release was not tried. That is a limit of the emulated machine, not of the system, so the part is not listed as not carried; the reading stays owed.
- **Windows 98 first edition**: the release installer refuses it (record 0057), so the leg installs by hand: it preplaces the connection manager's and the miniport's INFs, enables `RdcUsbCmNet`, cold-starts and lets Setup bind the network child. Not read yet. The package does not install on 98 first edition in release 1 (question 1880).

E1 covers INF acceptance and staging (record 0032). None of the older-system runs exchanged traffic with a linked peer.

### 2.3 Drivers written by others (rows 57 and 58)

Design record 0083 is the feasibility record and selected-device installation design for these rows. The import attempt is complete for libusb-win32 0.1.13.1, as rebuilt in usb-wdm-free, and FTDI's Windows 2000 bus driver and Windows 98 serial image. The exact PE imports are in `docs/testing/older-external-imports.csv`, with image hashes and the actual host-table supplements in record 0083. The merged older installer routes implement explicit opt-in, exact-image checks and recorded ownership. A conflict skips the selected driver alone.

libusb's driver imports are answered on Windows 95 and all four NT systems. The pinned rdc-usb-external-drivers collection contains no libusb image, so the optional separately supplied image has its own source repository, commit and hash. No download pin or release contents change follows from this attempt. The Windows 95 application route is the host's gateway; installing a driver does not adapt an existing libusb DLL or application.

FTDI's Windows 2000 bus driver imports PsGetVersion, answered on NT by hkernel2.c and absent from the Windows 95 backend. That image is therefore not offered on Windows 95. On NT the original FTDIBUS.INF is parsed and every id except the selected 0403:6001 model is cleared from the hosted plan; every instance of that model is in scope. Its D2XX interface is the part attempted. The installer adds no serial upper driver. The Windows 98 vendor INF selects ftserial.sys with ftsenum.sys, VCOMM VxDs and a child port INF; installing ftdibus.sys alone would not be that vendor stack. Its Windows 95 attempt is separate and is not offered by the new installer route. Images outside these offers need individual import, framework and application checks. The FTDI Windows 95 start failure remains open in [older-external-ftdi.md](../issues/older-external-ftdi.md). The separate hidusbf attempt is recorded in section 2.5.

The single emulator libusb readings succeeded on NT 4.0 (native link open, application exit 0) and Windows 95 OSR2 (gateway open observed). NT 4.0 also loaded and started FTDI's bus image: a separate direct client wrote four bytes, application exit 0, and the USB sink received RDCU. The supplied D2XX client stopped at SETUPAPI's missing CM_Get_Device_ID_ExA. The Windows 95 vendor stack resolved its imports and returned success from DriverEntry and AddDevice, then the host faulted during start before the application ran. [older-external-drivers.md](../testing/older-external-drivers.md) separates successful function readings from incomplete stages. NT 3.1, 3.5 and 3.51 have source and import checks only. The emulator results above are for explicit driver setup and direct clients; the merged installer route still owes guest readings of selection, binding, conflict handling and uninstall.

### 2.4 Printing (row 56, in part)

The pinned rdc-usb-function-drivers source implements printer transport
on all five systems (`docs/design/0058-printer-older-systems.md`). The
merged installer and package paths of record 0082 carry rdcuprnw.inf,
rdcuprn.sys and rdcuprmn.dll in winwdm and install their upper routes.
Windows 95 uses the port monitor and WDMKIT gateway. NT uses the system
local port monitor and named USBPRN devices, numbered in start order.
NT installs the .NT service and the two protocol ids without the monitor.

The class repository's test record describes an earlier NT 4.0 transport
reading and a Windows 95 OSR2 attempt that stopped at an instance mismatch.
[The follow-up transport record](../testing/older-printer-transport.md)
records one passing final-image emulator run on each of Windows 95 OSR2
and NT 4.0. The Windows 95 run uses the corrected serial-instance
fixture. Both runs pass the printer-class requests and both bulk directions.

On NT 4.0 one spooler job was read: a printer added on the custom port
`\\.\USBPRN1` (the local port list in the registry, the spooler restarted)
with NT 4.0's own "Generic / Text Only" driver and the `RAW` data type, one
1000-byte job, which the simulated printer received on its bulk OUT endpoint
byte for byte ([the NT 4.0 readings](../testing/older-nt4-parity-readings.md)).
NT 3.1, 3.5 and 3.51 and Windows 95 first-release transport, spooler jobs on
the other systems, printed output, the NT spooler's retry behaviour, and
unplug or reconnect (and Windows 95 sleep) during a job remain owed. Guest
installation, update and uninstall through the release installer remain owed.
See [the installer host evidence](../testing/older-printer-install-host.md).

### 2.5 HID polling intervals (row 31)

Question 1950 takes the existing HCD and core path on every older system.
`rdcuxhcw.inf` already writes `RdcUsbFastPollFsLs` as four binary bytes on
Windows 95 and as a DWORD through its NT section. Both older installer
routes already accept `/set RdcUsbFastPollFsLs=0`, `2`, `3` and `4`, write
it under `Services\RdcUsb`, and retain it across an update. No default or
controller algorithm changes here.

`rdcu_hcd_ctl.c` reads the machine-wide value first, then the controller's
key, accepting a four-byte DWORD or binary value without an OS gate.
`rdcu_hcd_cfg.c` supplies the caller's configuration and composite parent's
record to the core. The pinned core's `xhci_cfgctl.c` takes a changed
`bInterval` from the caller, then the parent record, then the device; its
`xhci_pipe.c` applies the fast mode without an OS branch. No HCD read of a
hidusbf registry key is needed: the filter changes the descriptor in the
select request. This is the Phase 6, task 6.8 path, brought with record
0001 and moved to the core under its record 0071, section 3.7.

The carried part is the HCD's interval override and fast modes, on all five
systems. A filter or client must supply the changed descriptor; setting
`RdcUsbFastPollFsLs` alone does not supply a changed descriptor or rate code.
The separate attempt with hidusbf itself is recorded below.

Modes 2 and 3 translate the slow interval choices to 2000/4000 and
4000/8000 Hz for a Low- or Full-Speed root-port interrupt endpoint. Mode 4
takes codes 128 to 143 at any speed or route. The controller may refuse an
interval outside the specification; the existing fallback remains. These
are requested bus intervals, not a promise of a measured report rate.
`rdcuehci.sys` keeps the ordinary descriptor interval through `usbdi.c`'s
pipe open; it has no xHCI fast-mode setting. Low- and Full-Speed traffic on
that path remains frame based; xHCI's above-1000-Hz extension is not an
EHCI, UHCI or OHCI extension.

The older installer host suites, INF check and core pipe checks are
recorded in [older-hid-polling.md](../testing/older-hid-polling.md).
On NT 4.0 the setting was read in the guest for values 2, 3 and 4
([the NT 4.0 readings](../testing/older-nt4-parity-readings.md)): written
by the console installer, listed, kept over the restart, taken by the HCD
(`fastpoll.mode` equal to the value) and removed by the uninstall. Guest
measurements of the requested bus intervals and report cadence remain owed,
and so does every other system.

#### hidusbf installer, program and filter

The pinned rdc-usb-external-drivers commit
`18838de2e83b8f166c2e2b81d14a9bb0a074dd47` contains no hidusbf files. This
attempt used the local test reference for task 6.8, SweetLow's hidusbf
from the [LordOfMice/hidusbf repository](https://github.com/LordOfMice/hidusbf).
The reference archive is `hidusbf.zip`, 616769 bytes, SHA-256
`f895c5935c6363afa00b20557b6096cef2b29daa97c1b399dceb85e5af855229`.
The extracted images and original INF were used byte for byte. The x86
NT image was the author's NoPatch variant.

| Archive member | SHA-256 |
|---|---|
| `DRIVER/HIDUSBF.INF` | `9f98870ba3cbf2b992c848bc7447685b70c0a06d2dd31975cbd8ce3e8235e5a5` |
| `DRIVER/Setup.exe` | `b8be2152d9e22d68fc4996320b861d96764d3d073bb308a3a2fa02872aff185e` |
| `DRIVER/98ME/hidusbf.sys` | `b14d9d4946a70259038e9b284fd9e9423e95d2cc048d46665e090b4bfb5c73f5` |
| `DRIVER/NTX86/nopatch/hidusbf.sys` | `a3cba51dc28b10f7be1a232be0d6cec6d734b6753ab7054169a04ce22335f7d8` |

**Imports.** The 98/ME image has 19 named kernel imports and the NT
NoPatch image has 18. Both have one USBD import. The kernel names match
`docs/gap-analysis/winwdm-names.csv` apart from two entries accounted for
in rdc-winwdm at `ccba1c61d0a97b8fcbc61ff7f5363407703df1c0`. Its
`kernel/vxd_sehx.c` and `host/hkernel.c` supply `_except_handler3`,
marked missing in the matrix. Its `kernel/vxd_wdm.c` and `host/hwdm.c`
supply `IoReleaseRemoveLockAndWaitEx`, omitted from the matrix and used
by the NT NoPatch image. The omitted USBD import,
`_USBD_ParseDescriptors@16`, is exported by this project's
`src/wdm/usbd/rdcu_usbd.def` and by rdc-winwdm's NT `host/hksusb.c` table.
The matrix supplemented by those paths accounts for every fixed filter
import on the systems in the table. The Setup executable separately
imports six Configuration Manager functions from `CFGMGR32.DLL` and
thirteen device-installation functions from `SETUPAPI.DLL`.

**Attachment.** The 98 SE procedure documented by xHCI98 at
`044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`,
`docs/using/release-notes.md`, "A mouse's polling rate (hidusbf)", puts
`LowerFilters` and `bInterval` on the device's hardware and driver keys.
The filter sits under the HID function driver or under the USB composite
driver when Setup's "Process Parent" is used. It changes the configuration
descriptor in a select request on its way to the HCD. On the older RDC
stack the filter would attach below `rdcuhdu.sys` and above the USB PDO,
whose requests reach `rdcuxhci.sys`. In rdc-winwdm,
`host/hbus.c` reads `LowerFilters` on NT and attaches those hosted filters
before the function driver. Windows 95's `kernel/vxd_pnp.c` finds the
single function image through `NTMPDriver`; that path has no equivalent
`LowerFilters` attachment step. The supplied INF copies the 98/ME image
on the Chicago route and uses an NT service section for Windows 2000 and
later. It has no rdc-winwdm registration for either older route.

**NT 4.0 hosted filter.** In two boots of an emulator with an xHCI
controller and a USB mouse (0627:0001), a small hosted INF registered the unchanged NoPatch
image as a lower filter and set the mouse driver key's `bInterval` DWORD
to 2. The host's USBD routines resolved the decorated import. The filter
returned 0 from `DriverEntry` and from its lower-filter `AddDevice`.
The driver tree showed `rdcuhdu lower:hidusbf` on the started mouse.
The HCD completed its select-configuration request and the registry export
read back `bInterval=2` and `LowerFilters=hidusbf` on the corresponding
hosted keys. This was the seeded value, equivalent to requesting 2 ms on
a Full-Speed endpoint. The rig did not time reports or log the programmed
interval. NT 3.1, 3.5 and 3.51 have source checks alone. The attachment is now
also a rig reading on the 0.1.4.0 package (`inst_ntfilt.py`, a test INF kept in
`tests/guests/installer/fixtures`): both HID nodes start on `rdcuhdu` with
`lower:hidusbf`, with the NoPatch image and with the 2khz-4khz and 4khz-8khz
images, and the HCD reads `RdcUsbFastPollFsLs` 2, 3 and 4 beside them. With the devices made Full-Speed and an eligible interval seeded (16 ms for modes 2 and 3, the code 128 for mode 4), the filter's seeded interval makes the HCD open both interrupt pipes in the fast mode (fastpoll.opened 2 in each; in modes 2 and 3 a High-Speed device, the QEMU default, is never offered fast polling, while mode 4 accepts an eligible descriptor code at any speed, so its earlier zero-open readings came from the seeded interval carrying no code, not from the speed; record in [the NT 4.0 readings](../testing/older-nt4-parity-readings.md)).

**Supplied installer and Setup.** The original INF's default-install
entry was invoked on both emulators. Neither invocation gave a separate
installation result, and the original INF provides no hosted filter
registration. In Windows 95 OSR2, the supplied `Setup.exe` stopped
because `SETUPAPI.DLL` was absent. In NT 4.0, it stopped because
`SETUPAPI.DLL` did not export `SetupDiGetDeviceInterfaceDetailA`.
These loader errors were observed before either application could
select the mouse or change its polling rate.

**Windows 95 OSR2 hosted mouse.** A single emulator reading with the
unchanged 98/ME image present used preseeded `LowerFilters` and `bInterval` on both the
mouse hardware key and the `Class\USB` driver key. The host loaded
`rdcuhdu.sys` and started the mouse with status 0. The log shows only
the HID minidriver in the mouse stack, matching the single-function
attachment path in the source. The seeded values were present on the input medium. The guest
export produced no file, so the Windows 95 value was not read back.
The package offers the HCD interval path on all five systems. On Windows
95 the preseeded attachment attempt and host source show that the filter
needs a lower-filter path in WINWDM.386. On NT 3.1, 3.5 and 3.51 the
hosted attachment path and filter imports were checked in source. The
system media checks in record 0065, section 2, also found no SETUPAPI.DLL
in their setup media or in the Windows 95 first-release and OSR2 cabinets.
On NT 4.0 the separate hosted INF establishes filter attachment only.
The supplied installer does not register the filter with either host
and Setup cannot supply the workflow on these systems. Question 1966
counts this as an attempted third-party route with the HCD path carried.

### 2.6 Hosted devices and the user interface (rows 5, 8, 9, 12, 17, 34, 43, 61 and 62)

Records 0014 and 0020, section 7, identify the property page registrations
and provider entry points used by the later systems. Record 0053, section
11, compared the hosted INFs with the regular INFs and omitted both
EnumPropPages registrations. The hosted hub IDs remain in rdcuxhcw.inf
and rdcuehcw.inf. NT 3.1 to 4.0 lack a Device Manager for hosted nodes:
record 0057, section 6, installs hosted keys instead, and record 0065,
section 4, reads the host's tree, separate even from the native NT 4.0
configuration manager. The console, settings and USB Tree supply the
older interfaces for installation, configuration, listing and ejection.
Windows 95 uses the native SETUPX EnumPropPages callback on each device's
driver key. The older-systems xHCI and EHCI INFs register the provider
from record 0095. Advanced shows estimated periodic USB bandwidth and
edits the existing controller logging level. Power reads the hub's
status and connected devices' requested current through rdc-winwdm.
The Power and Advanced values depend on the gateway and available hub
and endpoint data. The Advanced estimate uses open pipes and descriptor
data. It does not show the scheduler's reservations (0095 s2).

The controller log uses its common drain and DbgPrint sink
(`src/wdm/rdcu_hcd_log.c`, record 0064). On the older systems that
call enters the host's debug output. On Windows 95 WINWDM.386 writes
to the emulator debug port; an independent capture by the DebugView
application is not established. On the four NT systems the sink is
WDMHOST.SYS's DbgPrint. The guest capture was read on NT 4.0 (`RdcUsbLogDebugView`
0 then 1 across a restart: the host's lines alone, then the controller's own 88 note
lines beside them; [the NT 4.0 readings](../testing/older-nt4-parity-readings.md));
Windows 95 and NT 3.1, 3.5 and 3.51 remain unread.

On NT the Tree cannot resolve hosted driver keys, so its per-controller
settings rows and logging controls are absent. The older installer and
registry carry the [machine-wide settings](../using/settings.md).
On NT 3.1 and 3.5 the Tree's one-shot report is the inspection path.

The hosted class INFs and storage front end (0053, 0071 and 0079) take
the place of the later native USB class bindings, including usbstor.sys.
The stand-alone mark service belongs to the 2000-to-10 installation
(record 0017); the older removal routes are in records 0065 and 0066.

### 2.7 Hosted interrupt mode 4 (row 25)

Record 0009, sections 13.1 and 13.2, supersedes the NT hold. The merged
x86 xHCI image used the msi4nt 1.0.0 publication candidate at 3596f53.
The source pins msi4nt 1.0.0 at `9cf07c86`. Its header
matches the date refresh recorded in record 0009, section 13.7.
On NT 3.1 to 4.0 the image uses the host's resolver, with no separate
x86 NT 5 helper. The unsupported test mode (since 0.2.0.0: using MSI4NT) requires a qualifying host,
HAL and processor arrival, and an explicit strategy 1 with a physically
private line.
Strategy 0 cannot claim a spare line on these systems. Windows 95 takes
the VMM policy and mode 4 runs as automatic. The controller guest
readings are owed under 25.3-R; library sample readings do not cover them.

### 2.8 UAS command size (row 23)

The hosted xHCI INF writes RdcUsbMaxTransferKB and the controller reads
it into its transfer policy. At the pinned rdc-usb-function-drivers
commit,
`docs/design/0057-uas-in-the-storage-driver-on-95-and-nt.md`, sections 2
and 3, describes the storage front end's choice of UAS and its use of
the WDM URB adapter. `scripts/build-msfe.ps1` links that adapter into
`rdcumsc.sys`. The adapter's `RdcuClDevQuery` in `src/adapt/rdcuclaw.c`
answers `RDCUCL_Q_MAX_TRANSFER` with `RDCUCL_AU_MAX_TRANSFER`
(64 KiB in `src/adapt/rdcuclau.h`). The engine in
`src/basic/uas/rdcuasxp.c` uses that answer
for its command limit. The controller's setting therefore does not
set the hosted storage driver's command size on these five systems.

### 2.9 The bridge-window fix and tunnelled NVMe (rows 45 and 47)

Design record 0017, section 3.5, and [rdcupfw-win95.md](../testing/rdcupfw-win95.md)
record the above-4-GB bridge fault and a single OSR2 emulator reading
of the VxD fix with its 0400h stamp. The IRQ pass had no Thunderbolt or
USB4 controller in that reading.

Questions 710 and 711 use the common 0400h image and allow offering it
once there is a Windows 95 release driver. Now that Setup supports the
hosted driver, stage the same flavour of the VxD in winwdm. On Windows
95 reuse Setup's 98 SE and ME static-VxD path, including its version
and ownership checks, restart and uninstall. Keep the existing
Thunderbolt / USB4 choice and its /rdcupfw and /nordcupfw switches.
An older package without the VxD can still be installed. The NT
installer does not use the VxD. Build and check both VxD flavours and
Setup, run the host suites and read the high-window OSR2 setup.

The Windows 95 DDK's INC32/VMM.H (SHA-256
64a129ac1d08cd22a4ecd258404016a8891f8edb56827294dcbf347f5e597639)
puts all five service calls from the built image's allowlist in its
WIN40SERVICES table. Counting the VMM_Service entries from Get_VMM_Version
(service 0, line 1235) gives 0148h to 014Ah for the open, close and
create calls (2046 to 2048), and 0151h and 0152h for the query and set
(2055 and 2056). The OSR2 running table and the actual calls were also
read in the earlier emulator run. The image required no code change. The OSR2 package-layout reading
in rdcupfw-win95.md records Setup registering the image and four
windows closed on the next cold start.

**NT 3.1, 3.5, 3.51 and 4.0.** Built the existing native release image
with scripts/build-pfwsys.ps1, using the Windows 2000 DDK. The image
(SHA-256 3de786267c506c91cc78a8185f2a88ee30a7babd0233f169994e17b22b58ad71)
passes its 30-import build check. Comparing its PE imports by module
and name with the x86 NTOSKRNL.EXE and HAL.DLL exports of the four
systems gives these missing counts:

| System | NTOSKRNL.EXE (of 25) | HAL.DLL (of 5) |
|---|---|---|
| NT 3.1 | 13 | 2 |
| NT 3.5 | 11 | 0 |
| NT 3.51 | 10 | 0 |
| NT 4.0 | 8 | 0 |

Every kernel lacks the image's InitSafeBootMode and
MmGetSystemRoutineAddress imports, used by the entry role itself.
The native PE loader resolves the imports of both roles before
DriverEntry. Selecting the entry role cannot hide the filter imports.
In one NT 4.0 emulator run, winold-tick2-pfwnt4, installing the image
as a native demand-start service succeeded. Starting it with NET START
showed Windows' Driver Entry Point Not Found dialog for
InitSafeBootMode in ntoskrnl.exe. The dialog stopped the script before
its completion marker, so the harness timed out.

The hosted route was checked against rdc-winwdm at
eb540d4ad1ae8ab27f1e7d5e1caca391fe98b725. In src/host/hpnp.c,
WhPnpStartAll walks and configures the inventory before WhNodeStart
sends the first hosted start. Later starts reuse that inventory.
Installing rdcucmf.inx can arrange a filter only for the tunnel bridge
IDs in that file. It cannot move a bridge-window operation before the
walk, and its placement in record 0066, section 5.6, works inside
the firmware's existing windows. A start-time change could invalidate
resources already computed for children. In the NT 4.0 emulator run
winold-tick2-pfwnt4-hosted-r2, using QEMU 11.1.0 (e470268ff4), HOSTCTL
registered the same RDCUPFW image and rdcucm with the unmodified
rdcucmf.inf before WDMHOST started. The host logged RDCUPFW's unresolved
ntoskrnl.exe!InitSafeBootMode (c000007a). It loaded rdcucm and matched
the filter to the rig's 1B36:0001 bridge at 00:08.0. The host tried
HalAssignSlotResources and fell back to firmware resources before the
filter's AddDevice and the node's start succeeded. This is a single
emulator reading of the load and ordering, with one bridge and no
tunnel endpoint. The host image SHA-256 was
ebf3af98619e0fda8240c4e3402f40745b58a69596c3b5e9533b4b067978d6e1.

The hosted HAL config-write
path in hpnp.c also delegates to the native HAL when it owns the bus.
The native RDCUPFW entry role deliberately uses guarded configuration
mechanism 1 instead, since the HAL path cannot be assumed to write
the Type 1 window registers (src/wdm/pfw/rdcu_pfw_nt.c, file header).

A hosted DriverEntry can run before WDMHOST's first walk during boot,
but hmain.c also calls it during an ordinary later HOSTCTL start. The
driver is given no pre-walk or exclusive PCI-access contract in that
entry point. A repair on these systems would need a verified native
early-boot path, or a host-owned hook before the first inventory with
a verified bridge-window write and exclusion contract. The existing
NT image, tunnel filter and hosted node start do not supply that
route. The older package retains the tunnel placement support from
record 0066.

Record 0029 follows the NVMe side through the separate NVMENT driver
and the former Windows 95 speed layer. The tunnel exposes PCI functions;
this package does not supply an NVMe storage driver for them. Question
2020 removes the speed layer from this installer; NVMENT owns its own
Windows 98 SE and ME layer.

### 2.10 The older installer's update guard (row 52)

Record 0057, sections 6, 7 and 11, gives the separate guarded install
routes. The Windows 95 controller install in `rdcu_inst_w95w.c` passes
the force choice to the selected-INF helper. That helper checks which
INF was selected and Windows 95's DRIVER_NODE has no DriverDate member
(`src/installer/di/rdcu_di_sys.c`). The older controller plan does not
run the later Setup path's package-version comparison. The narrow
usbd.sys version check is for USBD ownership and replacement only.

On NT 3.1 to 4.0, `inst_ntw_run` holds the run guard and the hosted
route plans and copies the package's driver images and writes the
hosted keys (`src/installer/rdcu_inst_ntw.c`). The older NT dispatch passes no force flag. This path works on
hosted records and files without native USB device-driver version
ranking. It does not apply the later Setup release-version policy.
The Tree checks for running Setup before settings writes
(`set_setup_running` in `src/tree/rdcutree.c`); on older NT the
per-device settings controls are already unavailable (0065 s4).
A general downgrade or same-version policy for the hosted routes
would need a separate package-version comparison.

## 3. Readings

What has been read in a guest, and what is owed.

Readings already made, each an emulator reading recorded in rdc-winwdm or this repository:

- The USB side under rdc-winwdm, record 0053, section 2: NT 4.0 under `WDMHOST.SYS` with `rdcuxhci.sys` started on two controllers and its root hubs read, and Windows 95 OSR2 under `WINWDM.386` with `rdcuxhci.sys` started and a device node made. Not read there: `rdcuehci.sys` and `rdcucm.sys`, NT 3.1, 3.5 and 3.51, Windows 95's first release, and a device with a function driver.
- The USB system disk, record 0074, section 1.1: NT 3.51 and NT 4.0 with the system volume on a USB disk behind `qemu-xhci`, the WDM route ready before `disk.sys` starts, the boot case passing 13 of 13.
- Network, task 17.2: read once on Windows NT 4.0 on `qemu-xhci` (pings, an unplug and a replug).
- USB4 networking, section 2.2: [usb4-net-older.md](../testing/usb4-net-older.md) records the single E1 emulator readings: NT 4.0 passes the staging checks and starts the network child; NT 3.1 records the same child and driver start with only the two install-exit captures failing; NT 3.5 stops at boot, NT 3.51 is refused by the model without APIC, and first edition is refused for its IDE bus ordering. The four corrected reruns are queued and paused, not read. Windows 95 and linked-pair traffic remain unread.
- Printer transport, section 2.4: [older-printer-transport.md](../testing/older-printer-transport.md) records one passing final-image emulator transport run each on Windows 95 OSR2 and NT 4.0.
- Windows 95 property pages, section 2.6: [win95-usb-property-pages.md](../testing/win95-usb-property-pages.md) records the OSR2 emulator readings, including the controller's logging level read back from its software key.

What is owed, each the roadmap's own reading task, named by its number:

- 19.2-R (the installer), 19.3-R (the USB Tree), 19.4-R (the settings), 19.5-R (the driver disk), 19.6-R (power, the Windows 95 APM standby and suspend with `rdcuxhci.sys` and `rdcuehci.sys`, and the shutdown on NT 3.1 to 4.0 and Windows 95), 17.1-R (serial), 17.2-R (network on Windows 95 and NT 3.1, 3.5 and 3.51, and through `rdcuehci.sys`), 18.4-R (hubs, SuperSpeed and UAS), 25.3-R (the USB side and `usbd.sys`), 25.5-R (keyboard, mouse and storage), 25.7-R (the installer and the USB Tree), 16.3-R (Windows 95 keyboard, mouse and stick), 21.1-R (the older systems' INFs) and 25.4 (the test driver's first reading).
- The connection manager's readings are grouped under 18.5-R (record 0066, section 8). The separate USB4 networking E1 and E2 readings are in section 2.2.
- Hosted mode 4 is under 25.3-R (section 2.7). The storage front end's UAS readings are under rdc-usb-function-drivers task 5.7-R, alongside this repository's hub and stream work under 18.4-R and the transport, link recovery and stream checks of 5.3-R, 5.5-R and 5.6-R.
- 19.1-R covers the remaining readings specific to the parity assessment:
  hosted debugger capture, Windows 95 property pages on EHCI and outside
  the recorded OSR2 xHCI case, Windows 95 bridge-window cases beyond the
  recorded OSR2 cases, polling intervals and NT filter readings, USB4
  networking staging and linked-peer traffic, printer transport and
  spooler operation, and the external-driver installation and client
  readings. See sections 2.2 to 2.7 and 2.9 and
  [untested-release-1.md](../testing/untested-release-1.md).
- Task 19.7's user list uses the same evidence as 19.1. The Windows 95
  guard-dependent results and other per-system guest confirmations
  are covered by 19.1-R and the existing reading tasks above.

## Amendment for rdc-winwdm 1.4

The maintainers dropped the Windows 95 and Windows NT 3.1 to 4.0 USB4
networking route before release. rdc-winwdm 1.4 has no NDIS host. The
hosted miniport INF and package parts described here are retired.
USB4 networking requires Windows 98 SE or later. The connection manager
still serves Windows 95 and Windows NT 3.1 to 4.0.

Setup removes the old miniport files on upgrade using the installed
file records and the existing ownership checks. The hosted connection
manager settings that enabled the miniport are retired. Verify that
the older Setup routes no longer offer networking, that an upgrade
removes the recorded files, and that the native routes still carry
and offer the miniport.
