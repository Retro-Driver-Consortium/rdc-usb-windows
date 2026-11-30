# Test plan

Release 1 covers Windows 98 SE, ME, 2000, XP and Server 2003 (x86/x64), Vista, 7, 8, 8.1 and 10 (x86/x64), including every x64 target the kit supports. The retained Windows 95, NT 3.1 to 4.0 and rdc-winwdm rows are for later releases (question 2032). Windows 98 first edition rows, including ordinary USB, USB system-disk boot and NDIS 5, are for release 2 (questions 2033 and 2034). All USB boot readings are for release 2 (question 2036), including the Windows 98 SE and ME handoff and integrated conversion (question 2035), Windows Setup driver media and the F6 floppy.

**Agreed by the maintainers in its form as written** (task 0.8; roadmap question 25; maintainers: "Agree both (Recommended)"). It says on which systems, editions, service packs and machines each phase is to be read. Nothing here has been read: no reading is taken yet, and nothing in this plan is described as tested. Where it proposes something the maintainers have not decided, it says so.

## Rules for every reading

From `AGENTS.md`, "How work is done", and the exits of the roadmap:

- **A record says what was read.** What was run, on what, and what was observed: the build's commit, the system with its edition, service pack, language and the variant of its USB support (below), and the machine or the emulator.
- **A reading on an emulator is called that,** naming the emulator, its version and the controller model it presented. **A single reading is called single.** Nothing is described as tested that was not.
- **An emulator may stand for a machine** (roadmap question 653; maintainers: "Yes, for everything"): emulator readings, custom QEMU models and usb4-emu included, may close any hardware exit, each saying so; a reading on a real machine is extra evidence, not a requirement. Where an exit asks for a reading "on each system" or on "the machines the test plan names", an emulator reading meets it as an emulator reading, and the record says so. The rule this replaces, kept as history: "An emulator does not stand for a machine. Where an exit asks for real hardware or for \"the machines the test plan names\", an emulator reading does not meet it."
- **Machines are named by model and controller,** with the controller's PCI ids and its firmware version where they matter, never by a host name.
- **Media are named by file.** A record names the install image the system was installed from, as `docs/references/README.md`, "Install media", lists it, and every service pack or update added after.
- **Guests can be rebuilt.** A record names the guest's settings (machine type, processor model and count, memory, controller models, disk), so a fresh clone with its own media can set up the same guest.
- **No date.** A record names the commit and the versions it read, not when (`AGENTS.md`, "Maintainers decide").

## Where readings are taken

### Emulators

| Emulator | What it gives | Known limits |
|---|---|---|
| QEMU | Guests of every system here. USB controller models, as `qemu-system-x86_64 -device help` lists them: UHCI (`piix3-usb-uhci`, `piix4-usb-uhci`, `ich9-usb-uhci1` to `6`), OHCI (`pci-ohci`), EHCI (`usb-ehci`, `ich9-usb-ehci1` and `2`), xHCI (`qemu-xhci`, `nec-usb-xhci`) | As xHCI98 recorded for `qemu-xhci` (its `docs/contributing/target-standing.md`): no SuperSpeed hub, no link faster than 5 Gbit/s, no Low-Speed device and no High-Speed hub. What needs those is read on a machine |
| `usb4-emu` under QEMU | The Thunderbolt 3 and USB4 controllers xHCI98's connection manager was read on where no real host was held (xHCI98's `target-standing.md`) | Available (roadmap question 27, maintainers: "Yes, and rdc may request usb4-emu changes"), as an optional dependency (`build-and-test.md`, "usb4-emu"); each record names the usb4-emu commit, the QEMU-tree commit and the executable's SHA-256. A model by the author of the connection manager it is read with: not proof of hardware (timing, link training, the silicon behind the tunnel and real firmware are not modelled). First readings: `usb4emu-readings.md` |
| 86Box | Period machines, for the older systems | Read (`86box-usb-controllers.md`): its machines present a USB controller as a register stub only, UHCI on the PIIX3, PIIX4, PIIX4E and VIA southbridges and OHCI on ALi's, SiS's, SMSC's and STPC's, no EHCI and no xHCI. A UHCI controller reset never completes (OHCI's `HostControllerReset` is cleared by the stub's code, `src/usb.c` lines 176 to 182); no frame runs and no device is present on either, nothing is read from memory and no device can be attached (no stick, no keyboard), so no driver's start, enumeration or transfer can be read on it. Whether a machine shows the function depends on its BIOS settings and its machine definition; a 386 or 486 machine with a controller and no time stamp counter does not exist in it (the one 486-class machine with a controller, the STPC Atlas, has RDTSC). It is for what a machine shows without a driver: the PCI function list, CPUs with and without CPUID and RDTSC, the APM installation check, and the ACPI power-off that ends it |
| DOSBox-X | Windows 3.x and Windows 95 guests | The same: not checked |

**Guest setup to start from.** xHCI98 at 3.6.0.0 sets up its QEMU guests with `scripts/setup-qemu.ps1` and one script per system: `setup-qemu-win2k.ps1` (`-machine pc,acpi=off -cpu pentium3,-apic`, one processor), `setup-qemu-win2k-smp.ps1` (ACPI and APIC, `-smp 2`), `setup-qemu-win2k-xonly.ps1`, `setup-qemu-winxp.ps1`, `setup-qemu-winxp64.ps1`, `setup-qemu-vista.ps1`, `setup-qemu-vista-x64.ps1`, `setup-qemu-win7.ps1` and `setup-qemu-win7-x64.ps1`; its `scripts/vm-matrix` boots each guest and walks the USB device models QEMU presents. The parity guests here start from those settings (proposed). xHCI98's scripts name the install media by their former file names; the media here are named as `docs/references/README.md`, "Install media", lists them, and an image is identified by its SHA-256. xHCI98's scripts are not changed for this (maintainers: "Leave xHCI98 alone"). No guest image is tracked or shared through the tree.

### Real machines

**This project's machines, as optional extra evidence** (roadmap question 27; maintainers: "Optional extra (Recommended)"). The five below, the machines xHCI98's readings were taken on (its `target-standing.md`, "The machines", and `test-equipment.md`, "Machines with Thunderbolt 3"), by model and controller, are named as this project's machines for readings the maintainers choose to take later. No phase waits for them: since question 653 emulator readings may close the exits that name machines, and a reading on one of these is extra evidence, not a requirement. The columns "Real machines" below say where such a reading would be taken.

| Machine | USB controllers | Thunderbolt | xHCI98 read there |
|---|---|---|---|
| Lenovo B490 | Intel Panther Point HM77 (7-series) PCH xHCI 1.0 (`8086:1E31`), with EHCI beside it | None | Windows 98 SE: the Intel port switchover |
| HP EliteBook 8470p | Intel Panther Point QM77 (7-series) PCH xHCI 1.0 (`8086:1E31`), with EHCI beside it | None | Windows XP x64 |
| Dell Latitude E7250 | Intel Wildcat Point-LP (9-series) PCH xHCI 1.0 (`8086:9CB1`), with EHCI beside it | None | Windows XP x64 and 7 x64: interrupts, the switchover, XP x64 Setup |
| Lenovo ThinkPad E460 | Intel Sunrise Point-LP (100-series) PCH xHCI 1.0 (`8086:9D2F`), no EHCI | None | Windows 98 SE; 32-bit Windows 7 once |
| Lenovo ThinkPad P14s Gen 1 (Intel) | Intel Comet Lake PCH-LP (400-series) xHCI 1.1 (`8086:02ED`); the Thunderbolt controller's own xHCI (`8086:15C1`) | Intel JHL6240 Alpine Ridge LP, Thunderbolt 3 (NHI `8086:15BF`) | Windows 98 SE, Thunderbolt 3 with an NVMe enclosure |

xHCI98's record also says that Windows 2000 Setup bugchecked on both real machines it tried, so its Windows 2000 readings are all from virtual machines. Machines and setups reported by others to xHCI98 are not candidates here, as no one here holds them.

**For the older systems no machine is known.** Not required for any exit since question 653; each, if the maintainers name one, is extra evidence:

- A multiprocessor machine for Windows NT 4.0 ("Learned from WINUSB and WINUSB 1.4": WINUSB 1.4's documents say it was not tested on multiprocessor NT).
- Real hardware for each controller type, UHCI, OHCI, EHCI and xHCI, on which Windows 95 and Windows NT 3.1, 3.5, 3.51 and 4.0 install and run. The 7- and 9-series candidates above carry EHCI beside xHCI; whether the older systems install on them is not read.
- A Thunderbolt 3 host and a USB4 host for the older systems (Phase 18).
- Real hardware for Windows 3.0 and 3.1x in 386 enhanced mode (Phase 23). Dropped by question 141: carried by rdc-usb-dos's Phase 7.

## Systems, editions and variants

Each level of USB support a system can start from is a test target (`architecture.md`, "USB support already on the system"). Every edition and service pack the maintainers hold media for is read, earlier ones included (roadmap questions 25 and 26; maintainers: "Every edition held"); where a row below says "if the maintainers ask for them", the answer is that they do, for each one held. "Media" says whether the maintainers' media hold an install image (`docs/references/README.md`, "Install media").

| System | Editions and service packs | USB support variants | Media | Read on |
|---|---|---|---|---|
| Windows 3.0, 3.1, 3.11 and Windows for Workgroups 3.11, 386 enhanced mode | Each as released | rdc-usb-dos's 386 enhanced mode driver or WINUSB installed or not (never together with this project's, rdc-usb-dos question 5; the startup gate, design record 0010, section 7) | Floppy sets of 3.0, 3.1, 3.11 and Windows for Workgroups 3.11 held, with MS-DOS 6.22 floppies and FreeDOS 1.4 to install them on; not yet read | QEMU guests; real machine to be named No longer applies since question 141: this repository has no Windows 3.x driver, so there is nothing here to keep apart from rdc-usb-dos's 386 enhanced mode driver. |
| Windows 95 | OSR2 (4.00.950 B); the first release, OSR1 and OSR 2.5 if the maintainers ask for them | With and without the OSR 2.1 USB supplement and its `NTKERN.VXD`; rdc-usb-dos's Windows 95 driver installed or not (never together, task 19.8) | OSR2: CD image and floppy set. The first release (OEM), OSR 2.5 and the OSR 2.1 USB supplement: held, not yet read. OSR1: to be obtained | QEMU guests; real machines per controller type to be named |
| Windows 98 first edition | As released | Without NUSB; with NUSB | Held (retail) | Release 2. QEMU guests (Phase 20, tasks 14.4 and 25.8) and the parity candidates |
| Windows 98 Second Edition | As released; a second language (a Czech OEM image is held) for the NUSB profiles' language variants (task 11.22) | Clean absence of NUSB; each supported NUSB profile; partial and conflicting installs; NUSB before and after this project (tasks 11.21 to 11.27); with xHCI98 3.6.0.0 installed, where the installer stops and asks for its uninstall (task 11.17); since the upgrade from xHCI98, with xHCI98 3.6.0.0, 3.0.0.0 and 2.3.1.0 installed, where the installer upgrades it in place, with NUSB and with xHCI98's storage files (tasks 11.31 to 11.34) | Held | QEMU guests; the parity candidates |
| Windows ME | As released | Its own USB drivers and mass storage driver; with xHCI98 3.6.0.0 installed, where the installer stops (task 11.17) | Held | QEMU guests; the parity candidates |
| Windows NT 3.1 | As released; Service Pack 3 held, not yet read | No USB support of its own | CD image and floppy set held | QEMU guests; real machines per controller type to be named |
| Windows NT 3.5 | As released; Service Pack 3 held, not yet read | None of its own | CD image and setup floppies held | The same |
| Windows NT 3.51 | As released; Service Pack 5 being downloaded, not yet complete | None of its own | CD image and setup floppies held | The same; WINUSB 1.4's documents say NT 3.51 in QEMU needs a particular setting (`roadmap.md`, "Learned from WINUSB and WINUSB 1.4") |
| Windows NT 4.0 Workstation | Service Pack 1 as integrated in the held image; Service Pack 3 (the NDIS 4.1 level, `architecture.md`) and the last, Service Pack 6a, held, not yet read | None of its own. One processor and several (Phase 15, exit) | SP1 image held | QEMU guests with one and two processors; a multiprocessor machine to be named |
| Windows 2000 | SP4; the first release and Service Packs 1 to 3 for the USB differences `architecture.md` names | Its USB support by service pack; high speed (EHCI) with Service Pack 4 (`docs/gap-analysis/facts.md`, F2); with xHCI98 installed, where the installer stops (task 11.17) | SP4 (Professional) held; the first release (retail), SP1 (OEM) and SP3 (OEM), Professional, held, not yet installed (read as files only, `docs/gap-analysis/facts.md`, F2); SP2 not held, to be obtained | QEMU guests, one processor and two, as xHCI98's; a real machine on which its Setup completes to be named |
| Windows XP, 32-bit | SP3; SP2 and SP1 and the first release for the USB differences `architecture.md` names | Its USB support by service pack; EHCI with Service Pack 1 | SP3 held (two images); the SP2 image held is not original media (customised with nLite, with an unattended answer file: `docs/references/README.md`) and does not serve as a clean reading of SP2; an original SP2 image, SP1 and the first release to be obtained | QEMU guests; the parity candidates |
| Windows Server 2003, 32-bit | Standard RTM media held | Native NT Setup, conversion and recovery (Phase 11) and the applicable package and installer exits | User-mode exports read from the media as files | QEMU guests |
| Windows XP x64 SP2 and Server 2003 x64 SP2 | As xHCI98's release notes list them | The test-signed 64-bit drivers (Phase 8) | XP x64 SP2 held; Server 2003 Standard x64, the first x64 release (5.2.3790.1830), held; its Service Pack 2 to be obtained | QEMU guests; the HP EliteBook 8470p and the Dell Latitude E7250 as candidates |
| Windows Vista SP2, 32-bit and x64 | SP2 | x64 in test-signing mode | Both held | QEMU guests; the parity candidates |
| Windows 7 SP1, 32-bit and x64 | SP1 | x64 in test-signing mode; with Windows' own UAS driver carried back (Phase 5) | Both held | QEMU guests; the Dell Latitude E7250 and the ThinkPad E460 as candidates |
| Windows 8 and 8.1, 32-bit and x64 | As released; the 8.1 x64 image held includes its update | The USB drivers ticked and not ticked (opt-in, as xHCI98); x64 in test-signing mode | All four held | QEMU guests; the parity candidates |
| Windows 10, 32-bit and x64, builds below 22000 | 22H2; other releases and Server 2016 to 2022 if the maintainers ask for them | The same as 8 and 8.1 | 22H2 held, both architectures; the others to be obtained | QEMU guests; the parity candidates |

## Phases: what is read where

The exits are the roadmap's; this table says where each is to be read. "Parity systems" are those of `roadmap.md`, "The goal"; "the Phase 2 systems" are 98 SE, ME, 2000 SP4, XP SP3, and 32-bit Vista SP2 and 7 SP1.

| Phase | Systems | Emulator | Real machines | Not available yet |
|---|---|---|---|---|
| 0, 1 | None: the build from a fresh clone | None | None | None |
| 2 | The Phase 2 systems; 98 SE with NUSB and without it | QEMU, `qemu-xhci` and `nec-usb-xhci`, with QEMU's HID, storage and audio devices | One reading per system on a parity candidate where the system installs | A composite audio device for the real reading (xHCI98's `test-equipment.md` lists the ones it held) |
| 3 | The Phase 2 systems | QEMU, for the Full-Speed hub it models | A USB 2.0 (High-Speed) hub on a parity candidate: QEMU models none | The hubs to be named |
| 4 | The Phase 2 systems | QEMU, a SuperSpeed stick on a root port | A USB 3 hub, and 10 and 20 Gbit/s devices on ports of those rates: QEMU models neither | A controller with 10 and 20 Gbit/s ports and such devices; whether a candidate has those ports is not read |
| 5 | The Phase 2 systems; 8 to 10; 7 with Windows' own UAS driver carried back | QEMU, UAS with streams at SuperSpeed and without at High Speed | A UAS drive and a dual-transport bridge on a candidate; a controller that cannot stream | A controller that cannot stream |
| 6 | The machines named here only | None meets this exit | The 7- and 9-series candidates for the switchover (B490, 8470p, E7250); every candidate for the event delivery modes it allows | None beyond the naming |
| 7 | The Phase 2 systems | QEMU, where the guest can sleep and return. The [Windows 2000 SP4 controls](power-standby-2000.md) entered S3 with PIIX4 S3 enabled but did not complete the resume | Standby and hibernation on a candidate | None beyond the naming |
| 8 | Each applicable release 1 system; Setup from integrated media (8.4-R, deferred to a later 0.1.x update); Vista x64 to 10 x64 in test-signing mode | QEMU guests | None | Server 2003 x64 Service Pack 2 |
| 9 | Each parity system | `usb4-emu` under QEMU, under the driver's own connection manager | The ThinkPad P14s Gen 1, Thunderbolt 3 under the firmware's connection manager | A USB4 host; a Thunderbolt 3 dock and a USB4 NVMe enclosure to be named |
| 10 | Two parity systems, and one computer running Linux | Not known whether an emulator reading is possible | Two Thunderbolt or USB4 computers joined by one cable, and a Linux computer | The second machine and the cable |
| 11 | Each release 1 system; 98 SE through every branch of task 11.27; on a machine with xHCI98 3.6.0.0 installed, the installer stops and asks for its uninstall, from each front end (tasks 11.17 and 11.19), and installs after that uninstall (task 11.18); since the upgrade from xHCI98, on such a machine each front end upgrades it in place or stops where task 11.17 says, the end state compared with xHCI98's own uninstall and a fresh install, with the rollback and the interruptions of task 11.34 | QEMU guests: the 98 SE matrix of task 11.27; the guests with xHCI98 3.6.0.0 installed, and with 3.0.0.0 and 2.3.1.0 on 98 SE and XP; a machine with a Thunderbolt or USB4 host interface for xHCI98's part of it | One install, update and uninstall per system on a candidate | NUSB packages of each supported profile |
| 12 | Each applicable release 1 system | QEMU guests | A stick and a tunnelled drive stopped for unplugging on a candidate | As Phase 9 |
| 13 | Every row of the feature-parity table on each system it covers. For 13.5-R, read the 98-up wizard navigation, Components rows and boot switch refusals | As the phases it gathers | As the phases it gathers | As the phases it gathers |
| 14 | Streams in release 1; older-system facts and NDIS 5 in release 2 | QEMU, older-system readings in release 2 | None | See the roadmap and the later-release reading list |
| 15 | NT 3.1, 3.5, 3.51 and 4.0; 4.0 on one processor and on several | QEMU guests; NT 4.0 with one and two processors | A multiprocessor NT 4.0 machine | The machine; later service packs |
| 16 | Windows 95 with and without the OSR 2.1 USB supplement | QEMU guests | A machine per the first controller type | The machine (the USB supplement is held, not yet read) |
| 17 | NT 3.1 to 4.0 and Windows 95 | QEMU, its serial and network devices, or a real adapter passed through | A USB serial adapter and a USB network adapter on the older systems' machines | The adapters and machines to be named |
| 18 | Windows 95; NT 3.1, 3.5, 3.51 and 4.0 | QEMU, each of its UHCI, OHCI, EHCI and xHCI models; `usb4-emu` | A machine for each of UHCI, OHCI, EHCI and xHCI; a Thunderbolt 3 and a USB4 host | Every machine of this row |
| 19 | Windows 95; NT 3.1, 3.5, 3.51 and 4.0 | As Phases 15 to 18 | As Phases 15 to 18 | As Phases 15 to 18 |
| 20 | Windows 98 first edition (release 2) | QEMU guests | A parity candidate | None beyond the naming: the media are held, not yet read |
| 21 | 98 to 10 on UHCI and OHCI (EHCI is Phase 24's since roadmap question 166) | QEMU, its UHCI and OHCI models | UHCI and OHCI machines to be named | The UHCI and OHCI machines |
| 22 | As each improvement's design record says | As the record says | As the record says | As the record says |
| 23 | Windows 3.0, 3.1, 3.11 and Windows for Workgroups 3.11, 386 enhanced mode, on this project's VxD host (design record 0010) | QEMU guests | A machine to be named | Design record 0010 agreed (task 23.1); the machine (the floppy sets are held, not yet read) Dropped by question 141: carried by rdc-usb-dos's Phase 7. |
| 24 | 98 SE with no EHCI stack, ME, 2000 before SP4 (SP3 first), XP's first release, where `rdcuehci.sys` is offered; 98 SE with NUSB, 98 SE with another USB 2.0 stack, 2000 SP4 and XP SP3, where it is not; a 2000 SP3 guest updated to SP4 and an XP first-release guest updated to SP1 (design record 0015, section 9.2) | QEMU, `ich9-usb-ehci1` with `ich9-usb-uhci1` to `3` as its companions, and `usb-ehci` alone; QEMU models no USB 2.0 hub | The 7- and 9-series candidates, with a USB 2.0 hub and a full-speed and a low-speed device behind it | A 98 SE guest with no EHCI stack and a 2000 SP3 guest (media held, not installed); XP's first release and the standalone 2000 SP4 and XP SP1 installers, to be obtained |

The integration guide ships under task 8.4. The 8.4-R reading is deferred to a later 0.1.x update. The roadmap defines its scope as "integrate the applicable controller, class and UAS drivers with nLite, NTLite and DISM on the systems each supports. Start Windows Setup from the integrated media, verify the intended controller and devices in Setup where supported, and verify the integrated driver bindings and device I/O after the first start."

**The NT 3.1 to 4.0 compiler, read on NT 3.1 first.** WINUSB 1.4's code is built here with MSVC 6.0 and the NT 4.0 DDK (maintainers: "MSVC 6.0 + NT 4.0 DDK"; `build-and-test.md`). Before that build is relied on for Phase 15, a driver so built is read in an NT 3.1 guest first (maintainers). NT 3.1 is the earliest system it must load on.

**The 32-bit INF's split of Windows 2000 from XP** (maintainers: "Split 2000 from XP in the INF"). `src/wdm/rdcuxhci.inf` gives Windows 2000 the undecorated models section and its `Xhci.Dev.NTx86` sections, which write `RdcUsbResumeKeepBot` at `1`, and XP and later 32-bit NT 5.x the models section decorated `NTx86.5.1` and its `Xhci.Dev5.NTx86` sections, which write it at `0`. To be read on a Windows 2000 guest and a 32-bit Windows XP guest: which models and install section each takes (`setupapi.log`), and the value each writes in the controller's driver key. Read once in each flavour, emulator readings (`rdcuxhci-helper-and-32bit-nt.md`): 2000 took `[Xhci.Dev.NTx86]` and wrote `1`, XP took `[Xhci.Dev5.NTx86]` and wrote `0`.

**The first controller type** (tasks 15.2, 16.2 and 23.5: "the controller type the test plan names first"). Decided (roadmap question 25; maintainers: "Agree both (Recommended)"): xHCI, on QEMU's `qemu-xhci`, because the parity phases bring the xHCI core first (Phase 2), so the first reading of each shim needs no second core, and xHCI98's guest readings were taken on that model.

## Not yet available

**Install media, held and not yet read.** The maintainers now hold these; their SHA-256 values are recorded in `docs/references/README.md`, "Install media", and none has yet been installed or read in a guest for this plan. Several have been read as files, nothing run, for the gap analysis (`docs/gap-analysis/`) and the names check (`docs/names-to-avoid.md`):

- Windows 98 first edition, retail: `win98fe-retail.iso`.
- Windows 95, the first release, OEM: `win95-rtm-oem.iso`; OSR 2.5: `win95-osr2.5-4.03.1216-en.iso`; the OSR 2.1 USB supplement: `win95-osr2.1-usbsupp.exe`.
- Windows 2000 Professional: the first release, retail, `win2k-pro-5.00.2195.1-retail-en.iso`; with Service Pack 1, OEM, `win2k-pro-sp1-5.00.2195.1620-oem-en.iso`; with Service Pack 3, OEM, `win2k-pro-sp3-oem.iso`.
- Windows 3.0, 3.1, 3.11 and Windows for Workgroups 3.11: floppy sets.
- MS-DOS 6.22 floppies and FreeDOS 1.4, to install the Windows 3.x guests on.
- Windows 1.04 and 2.03 floppy sets: no driver here runs on them; they are rdc-usb-dos's systems.
- Windows Server 2003 Standard RTM x86: `en_windows_server_2003_standard.iso` (user-mode exports read as files for `docs/gap-analysis/`).
- Windows Server 2003 Standard x64, the first x64 release: `ws2003-std-x64-en.iso`.
- Windows NT 3.1 Service Pack 3 and NT 3.5 Service Pack 3: the folders `winnt31-sp3`, `winnt35-sp3`; Windows NT 4.0 Service Pack 3 and Service Pack 6a: the folders `winnt40-sp3`, `winnt40-sp6a`; a USB support patch for NT 4.0: the folder `winnt40-usb-support-patch`.

**Install media, to be obtained:**

- Windows 95 OSR1, if it is to be read.
- Windows NT 3.51: Service Pack 5 (downloading, not yet complete); the other service packs of NT 3.1, 3.5 and 3.51 if they are to be read.
- Windows 2000: Service Pack 2.
- Windows XP: the first release and Service Pack 1; an original SP2 image.
- Windows Server 2003 x64 SP2.
- Windows 10 releases other than 22H2, and Server 2016 to 2022, if they are to be read.
- The NUSB packages of each supported profile (task 11.22), never carried or tracked; xHCI98 3.6.0.0's release package, for the baseline readings of parity (design record 0001, E0 and E5) and the reading of the installer's stop on a machine with xHCI98 installed (task 11.17), not for any reading side by side, which is dropped.

**Kits and tools, to be obtained** (`build-and-test.md`, `tools/README.md`): the NT 3.5 DDK. The 32-bit `usbdex.lib` is held, from the Windows 11 22H2 kit, as the current kit carries no x86 library (`docs/media-and-kits.md`).

**Machines, to be named by the maintainers:**

- Which of the parity candidates above this project uses.
- A multiprocessor machine for NT 4.0.
- A UHCI, an OHCI, an EHCI and an xHCI machine on which Windows 95 and NT 3.1 to 4.0 run.
- A USB4 host; a second Thunderbolt or USB4 machine and a cable for Phase 10, and a Linux computer.
- A machine on which Windows 2000 Setup completes.
- A machine for Windows 3.x in 386 enhanced mode.

**Devices, to be named:** a Thunderbolt 3 dock and a USB4 NVMe enclosure; a USB 2.0 hub (single and multiple transaction translators) and a USB 3 hub; 10 and 20 Gbit/s devices; a controller that cannot stream; a UAS drive and a dual-transport bridge; a composite audio device; a USB serial adapter and a USB network adapter. xHCI98's `test-equipment.md` lists the hubs and devices it held; they are candidates.

## Open for the maintainers

Carried in `roadmap.md`, "Open questions", 25 to 27.

- Answered: this plan's form is agreed as written (roadmap question 25; maintainers: "Agree both (Recommended)").
- Answered: the first controller type is xHCI, on QEMU's `qemu-xhci` (roadmap question 25, the same answer).
- Answered: which editions of Windows 95 are read, besides OSR2 with and without the USB supplement, and which service packs of NT 3.1 to 4.0, 2000 and XP: every edition and service pack the maintainers hold media for, earlier ones included (roadmap questions 25 and 26; maintainers: "Every edition held"). The table "Systems, editions and variants" lists them with the media held; an edition or service pack not yet held is read when its media are obtained. Much more guest time.
- Answered: the five machines above are this project's, as optional extra evidence (roadmap question 27; maintainers: "Optional extra (Recommended)"). Who names the older systems' machines stays open, and no phase waits for it (question 653).
- Answered: `usb4-emu` is available to this project (roadmap question 27).
