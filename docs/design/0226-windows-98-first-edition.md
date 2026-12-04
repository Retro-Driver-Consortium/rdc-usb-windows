# 0226. Windows 98 first edition: ordinary USB and EHCI

**Status: Proposed.** Agreed under the maintainers' blanket decision once an
independent review agrees. The maintainers pulled Windows 98 first edition (4.10.1998)
into this release for ordinary USB and EHCI (roadmap tasks 20.1 to 20.3,
24.13 and 24.13-R). USB system-disk boot on the first edition (task 11.43) is
not in this record. Questions 2100 to 2109 are this record's.

## 1. What changes, what stays

- Setup, the console installer, the script installer and the wizard accept
  4.10.1998 and treat it as the 98 family (`98-me` package folder), as they
  treat 98 SE (4.10.2222) and ME (4.90.3000). Before this record they refused
  it, in the scoped build with "supported from release 2" and in the full
  build with "planned for release 2". Windows 95 stays refused in the scoped
  build.
- The device install helper `RDCUDI.EXE` runs on 4.10.1998. Record 0002,
  section 8.4, named "a route of its own" for the first edition; this record
  tries the helper first (section 4) and keeps that route only if a reading
  shows the helper cannot serve the edition.
- `rdcuehci.sys` is offered on the first edition by the rule of record 0015,
  section 2.3, as on 98 SE with no NUSB: the first edition has no EHCI driver
  of its own and NUSB does not install there (section 5).
- The first edition's own mass storage is this project's driver
  (`rdcumsc.sys` with the storage bridge `rdcumsio.pdr`, and `rdcuas.sys` with
  `rdcuasio.pdr`), as record 0002, section 7.0, says; nothing of NUSB is
  relied on.
- Nothing changes in any driver image. No driver source is touched by this
  record.
- Not changed: the USB boot converter (`src/bootconv`) refuses the first
  edition as before; `rdc-winwdm` is not required on the first edition
  (question 494, its later answer) and its NDIS 5 study stays with task 14.4.

## 2. What differs on the first edition

Each item is read from the install media and the tables of
`docs/gap-analysis/`, as data, unless it says a guest reading.

**Imports.** Every `ntoskrnl.exe`, `hal.dll` and `ndis.sys` name each shipped
x86 image imports is registered by the first edition's `NTKERN.VXD` and its
companions (`wdm9x.csv`, column "98 FE"), checked row by row over the lists
of `rdcuxhci.sys` (77 rows), `rdcuehci.sys` (75), `rdcucm.sys` (68),
`rdcunet.sys` (46), `rdcumsc.sys` (61), `rdcuas.sys` (62) and the class
drivers `rdcuaud`, `rdcumidi`, `rdcupad`, `rdcuprn`, `rdcuser`, `rdcuuac1` and
`rdcuvdu`: no row is missing. `scripts/imports/systems-9x.list` now names
"98 FE" for `rdcuehci.sys`, `rdcucm.sys`, `rdcunet.sys` and `rdcuas.sys` as it
already did for `rdcuxhci.sys` and `rdcumsc.sys`, so the build holds them to it.

**`usbd.sys`.** The first edition's has 29 names against 98 SE's 30: five
only it has (`_USBD_FreeDeviceMutex`, `_USBD_GetSuspendPowerState`,
`_USBD_SetSuspendPowerState`, `_USBD_WaitDeviceMutex` and the undecorated
`USBD_RegisterHcFilter`) and six only 98 SE has (`_USBD_RegisterHcFilter`,
`USBD_FreeDeviceMutex`, `USBD_GetSuspendPowerState`, `USBD_QueryBusTime`,
`USBD_SetSuspendPowerState`, `USBD_WaitDeviceMutex`). No x86 image of this
project imports one of the six: `rdcuxhci.sys`, `rdcuehci.sys` and the
function drivers import none of `usbd.sys`'s names at all, or only names both
editions have (`usbd.csv`, read over every list).

**`rdcupfw.sys`.** Its four imports the first edition lacks
(`KeNumberProcessors`, `IoInitializeRemoveLockEx`, `IoAcquireRemoveLockEx`,
`IoReleaseRemoveLockEx`) do not matter: `rdcupfw.sys` is the Windows 2000 to
32-bit 10 filter (its list says so, "one image for all of them, so nothing
2000 SP4 does not export") and is never installed or loaded on a Windows 9x
system. The first edition's static VxD is `RDCUPFW.VXD`, which calls five VMM
services only (`scripts/imports/rdcupfw.vxd-x86.allow`); the installer stages
it only with the connection manager (Thunderbolt), as on 98 SE. No fix is
needed. The installer's own x86 programs hold to the 98 SE and ME export
tables as before.

**Class framework files.** The first edition has `stream.sys`, `ks.sys`,
`portcls.sys`, `hidclass.sys`, `hidparse.sys`, `hidusb.sys`, `usbcamd.sys`,
`usbaudio.sys`, `wdmaud.sys` and `sysaudio.sys` (4.10.0.1998), but
`ks.sys` exports 101 names where 98 SE's exports 186, and `portcls.sys` 39
where 98 SE's exports 48 (`framework-exports-systems.csv`). Every name the
shipped images import from `portcls.sys` (`rdcuaud` 8, `rdcumidi` 6,
`rdcuuac1` 8), `hidclass.sys` (`rdcupad` 1) and `stream.sys` (`rdcuvdu` 4) is
exported by the first edition's file; no shipped image imports `ks.sys`
directly. So the INFs need no change for imports; whether an audio or video
stack built on the first edition's older frameworks works is a reading
(section 8). The first edition has no `usbser.sys`, no `usbstor.sys`, no
`usbccgp.sys` and no `ntmap.sys`; the project's own drivers stand in where
they apply.

**INF syntax.** The `98-me` INFs are read by the same 4.10 Setup engine
(`SETUPX.DLL`, `SETUPAPI`-less) on both editions. The one reading of section 8
that depends on a difference is the hardware wizard's use of `DevicePath`.

**The IOS and PDR side.** `rdcumsio.pdr` and `rdcuasio.pdr` call IOS
(`IOS_Register`), VMM (`Get_DDB`, `_CopyPageTable`), CONFIGMG
(`_CONFIGMG_Get_Parent`, `_CONFIGMG_Read_Registry_Value`) and NTKERN
(`_NtKernCreateFile`, `_NtKernClose`, `_NtKernDeviceIoControl`). Record 0214
read `_NtKernDeviceIoControl` at ordinal 5 on the first edition. The other
services are read by the storage reading of section 8.

**The NT stub.** The first edition's `NTDLL.DLL` is a 20480-byte stub with
version 4.10.0.1998 (SHA-256
`d6f6f766ab7b638918be1799849a96bd06f25351a0f06d168c424ac0ab0bc890`, from
`WIN98_38.CAB` of the first edition's retail CD) and no `NtClose`, as 98 SE's
(its SHA-256 differs); record 0115's gate against a lied 9x report on NT
therefore passes the first edition.

**NUSB.** Neither NUSB installer installs on the first edition
(`docs/testing/nusb-98-first-edition.md`), so the classifier's input is the
first edition's own USB drivers: `usbd.sys`, `usbhub.sys`, `uhcd.sys` and
`openhci.sys` of 4.10.0.1998 (SHA-256 in `docs/gap-analysis/frameworks.csv`).
The classifier took any other bytes of those four files for another vendor's
stack; the first edition has no `ntmap.sys`, so a copy of one is not the
system's. Section 3.

## 3. The installer

- `inst_os_kind`, the engine's gate (`rdcu_inst_eng.c`) and
  `rdcu_release_refusal` accept a 4.10 build of 1998 or later in both scopes.
  `boot_family` keeps its 2222 floor, so the wizard offers no boot conversion
  and `/boot:convert` is refused on the first edition, whose converter
  (`rdcubio.c`) also still refuses it.
  The scoped refusal stays for Windows 95, NT before 5.0 and 4.10 builds below
  1998 (none exists).
- `inst_stk_ehci_family` still gives the first edition its own family
  (`STK_EF_98`, from the build the engine reads: it used to pass 2222 for every
  4.10); `inst_stk_ehci` no longer ends it with `STK_E_LATER`, and the engine
  no longer skips its reading, so the EHCI box follows the 98 SE rules
  with the NUSB parts absent: offered and ticked where an EHCI controller has
  no driver, left alone where another stack is bound (record 0015, section
  2.3). `STK_E_LATER` is kept in the header as a value nothing produces.
- `RDCUDI.EXE`'s system list (`di_system_index`) gains "4.10.1998" after
  Windows 95's two and 98 SE's and ME's entries, so `di_system_95` stays false
  for it. A reading of section 8 says whether the helper does its work there.
- The NUSB classifier takes the first edition's four USB drivers as the
  system's own (`NUSB_INPUT.Fe`, `se_hash`), so that a first edition with no
  NUSB reads "cleanly absent", which is what lets the storage front end stage
  `rdcumsc.sys` (record 0072, section 3).
- Names the installer says ("98 SE" where it means the edition family) are
  user-visible strings and stay the maintainers' wording until approved;
  question 2101.

## 4. Questions

- **Q2100. The helper on the first edition.** (a) `RDCUDI.EXE` accepts the
  first edition and serves it as it serves 98 SE (section 3; read in section
  8). (b) A route of the first edition's own (record 0002, section 8.4's
  "later"). Recommended: (a), the edition shares `SETUPX.DLL`'s device
  installer, and (b) only if the reading fails. Taken for the work, under the
  standing instruction.
- **Q2101. User-visible wording.** The installer's lines say "Windows 98 SE"
  and "98 SE and ME" where the first edition now applies; the README and
  installation documents list it. (a) Keep the existing wording and add "98
  first edition" in the system lists only. (b) Reword each line. Recommended:
  (a). Taken for the work; the lines stay drafts.
- **Q2102. Which drivers the first edition is offered.** (a) The 98 SE offer
  as it stands (the `98-me` folder's basic and class drivers) with each limit
  the readings find written in the user documents. (b) A first edition
  variant of the package that leaves out what the first edition cannot carry.
  Recommended: (a).

- **Q2103. `usbui.dll` on the first edition** (issue 0080). (a) Document Skip
  File in the installation guide; leave `rdcuxhci.inf` alone. (b) Setup stages
  an INF for the first edition without the copy and the property-page values.
  Decided (maintainers): (b). Setup stages a first edition copy of
  `rdcuxhci.inf` without the `Xhci.CopyUI` copy and without the
  `EnumPropPages32` values, so the install needs no click; 98 SE and ME
  keep the original INF. The copy is made by the package build from the
  same source INF by removing exactly those items, and is chosen only on
  build 1998.

## 5. The EHCI offer on the first edition

The EHCI box rule of record 0015, section 2.3, reads, for the first edition:
no EHCI driver of its own (facts F3), no NUSB, so the controller type's first
state is "no driver": offered and ticked. Setup leaves a third-party EHCI
stack's binding in place by the same detection that gives 98 SE's "another
EHCI driver is installed" line (`inst_stk_ehci`, the `STK_E_OTHER` and
`STK_E_STAGED` outcomes). The class `PCI\CC_0C0320` binds `rdcuehci.inf`
through `rdcudi`, as on 98 SE. The helper's reading and the unticked case
are task 24.13-R's.

## 6. Tests

Host: `tests/host/test_di.c` (the helper's system list), `test_inst_scope.c`
(the scoped build compiles the gates: the first edition passes the five of
them and Windows 95 is still refused; both builds hold the version policy), `test_stk.c` (the EHCI family and state), `test_nusb.c` (the
classifier with the first edition's drivers is clean, and is not clean when
the same bytes are read as 98 SE's), `test_btm.c` and `rdcu_setup.c`'s
self-test (eligibility). The import check holds the four lists to the
first edition's tables (`scripts/check-imports.ps1`).

Guests: `tests/guests/w98fe`. The first edition cannot be driven like 98 SE:
its Run box opens only seconds after it is asked under `-icount shift=1` (the
setting its NDIS needs, `docs/testing/ntwdm-win98-reference.md`) and its
Welcome window takes the focus, so the rig types nothing; a Startup file runs
the start's job from the medium and the host answers the hardware wizards and
plugs the devices a job asks for. The base the first edition was installed on
was installed on a machine whose ACPI tables the first edition's Setup
rejected ("ACPI BIOS on this computer is not compatible with Microsoft
Windows", `DETLOG.TXT`), so it found no PCI bus and enumerated no PCI device
at all: no USB controller was ever seen. Without ACPI
tables (`-machine pc,acpi=off`) the machine is accepted but the first edition
still enumerates no PCI device: its Add New Hardware detection finds only the
IDE controller, and the "Plug and Play BIOS" device stays at problem 24. What
works is choosing "PCI bus" by hand once in the wizard (System devices,
(Standard system devices), "PCI bus"); the first edition then finds each PCI
device and its New Hardware wizards run. The readings are on a copy of the
base made so, `w98fe-pci`, with its hardware wizards finished; every start is
on an overlay of it. Real hardware with a Plug and Play BIOS that lists the
PCI bus does not need this step, so it is a limit of the emulated machine, not
of the edition.

## 7. What the first edition cannot carry

Written as limits in the user documents (task 20.3) from the readings of
section 8; this record keeps the list: no `usbser.sys` of its own (the
project's serial driver stands in, 98 SE's rules), no `usbstor.sys` (the
project's storage drivers), `ks.sys` and `portcls.sys` with fewer exports than
98 SE's, USB boot (task 11.43, not in this record), NUSB (does not install),
and the later NDIS 5 work of task 14.4.

## 8. Readings

See `docs/testing/w98fe-readings.md`. Read: setup facts, the installer gate, the unattended install (no Insert Disk dialog), both controllers binding with problem 0, a Bulk-Only stick (write, read back, hot-unplug), a high-speed stick on EHCI, the USB keyboard alone (strong), the Tree's `/devices` and `/eject` (one Enter sent by hand), and the uninstall. Read weakly: the mouse (enumerated, no movement shown). Not read: the UAS disk (three attachment configurations; the bridge never produced a disk, see the test record), class drivers beyond storage. Whether the UAS disk on the first edition is a release 1 requirement or a recorded limit is the maintainers' question.
