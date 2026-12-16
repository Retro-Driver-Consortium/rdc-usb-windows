# 0227 - Windows 95 and NT 3.1 to 4.0: what the installer offers on each release

Status: proposed. Later release: nothing here ships in 0.1.3.0. Everything stays behind the later-release gating that exists (the installer's `INST_FAM_WW` family, the staged `winwdm` development folder, and the notice on `docs/using/install-winwdm.md`).
Scope: roadmap Phases 15 to 19, 21.4 and 25; rdc-winwdm's roadmap task 7.8 (the release 2 end gate).
Extends records 0052, 0053, 0054, 0057, 0071, 0082 and 0097; they stay as written.

## 1. What this record is

The maintainers decided that the rdc-usb-windows side of Windows 95 and NT 3.1 to 4.0 is started now, so that it is ready when rdc-winwdm's release 2 lands, and that it is not part of 0.1.3.0 (maintainers). They also decided that USB on these systems runs under rdc-winwdm's driver host (`WDMHOST.SYS` on NT, `WINWDM.386` on 95), not under native drivers, and that a narrow native boot fallback is kept for a measured failure only (maintainers).

Most of the route is built already, one record at a time. This record gathers it into one map per release, says what rdc-winwdm supplies and what is missing, and adds the one piece the map needed in code: the installer's own table of releases and what each is offered. It changes no install behaviour.

## 2. The releases and how the installer tells them apart

`inst_wwdm_kind` (record 0054) says whether rdc-winwdm is needed: Windows 95 is 4.00 in every release, NT 3.x is major 3, NT 4.0 is 4.00. `inst_wwdm_system` (this record) says which release, from the version triple Windows reports (the build's low word):

| Release | Version | Notes |
|---|---|---|
| Windows 95 | 4.00, build 950 | First release and its service pack 1. No USB support of its own, no `NTKERN.VXD`. |
| Windows 95 OSR2 or later | 4.00, build 1111 and later | OSR2, OSR2.1 and OSR2.5. Builds 1212 to 1214 are stamps of the OSR 2.1 components and OSR2.5 may report 1111 (the repository's OSR2.5 guest read `4.00.1111`), so the three are not told apart by build. USB comes with the OSR 2.1 USB supplement or, in OSR2.5, in the box, with `NTKERN.VXD`. |
| Windows NT 3.1 | 3.10 | Console and script installer only; the Setup window does not load. |
| Windows NT 3.5 | 3.50 | The same. |
| Windows NT 3.51 | 3.51 | |
| Windows NT 4.0 | 4.00 | |

An NT 3.x with another minor, an NT 4.x with a minor other than 0, and every other system are "none" here: the rules of `inst_wwdm_kind` still decide whether rdc-winwdm is looked for, and nothing changes for them. The OSR 2.1 supplement is not a build number: it is found by its files, which is the existing check of record 0057, question 1194 (section 5, item 4): any Windows 95 with `NTKERN.VXD` in the Windows folder's `SYSTEM\VMM32` is stopped before any change, whatever its edition.

## 3. The map: what the installer offers, by release

"Offered" is what the install of record 0057 (sections 6 and 7) and records 0071, 0082 and 0097 already make; `inst_wwdm_offer` is the table, and `tests/host/test_wwdm.c` holds it.

| Piece | Windows 95 (any release) | NT 3.1, 3.5 | NT 3.51, 4.0 | Image and INF |
|---|---|---|---|---|
| USB 3 controllers (xHCI) | offered | offered | offered | `rdcuxhci.sys`, `rdcuxhcw.inf` |
| USB 2, and UHCI, OHCI | offered | offered | offered | `rdcuehci.sys`, `rdcuehcw.inf` (its models list class `0C0300`, `0C0310`, `0C0320`) |
| Thunderbolt and USB4 | offered (with the optional `RDCUPFW.VXD`) | offered | offered | `rdcucm.sys`, `rdcucmw.inf`; on NT the tunnel filter `rdcucmf.inx` |
| `usbd.sys` where none is there | offered | offered | offered | `rdcuusbd.sys` placed as `usbd.sys` (record 0024; question 498) |
| Keyboard, mouse (HID) | offered | offered | offered | `rdcuhdu.sys`, `hidclass.sys`, `rdcuhdu.inf` |
| USB disks | offered | offered | offered | `rdcumsc.sys`, `rdcumscw.inf`; on 95 `rdcumsio.pdr`, `rdcumsio.inf` |
| USB serial adapters | offered | offered | offered | `rdcuser.sys`, `rdcuserw.inf` |
| Printer transport | offered | offered | offered | `rdcuprn.sys`, `rdcuprnw.inf`; on 95 `rdcuprmn.dll` |
| Audio and MIDI (optional) | offered (`audio95\`) | offered | offered | `rdcuaud.sys`, `rdcumidi.sys`; NT INFs `rdcuauwn.inf`, `rdcumdwn.inf`; 95 INFs `rdcuau95.inf`, `rdcumd95.inf` |
| USB4 networking (optional) | offered | offered | offered | `rdcunet.sys`, `rdcunetw.inf`, on rdc-winwdm's NDIS layer |
| NT text-mode Setup driver disk | no | offered | offered | `BOOT\SETUP-NT\NT31` for NT 3.1, `NT35` for NT 3.5 and 3.51, `NT4` for NT 4.0 (and the `X` sets for xHCI) |
| Console and script installer | offered | offered | offered | `INSTALL /console`, `RDCUINST.EXE`, `RDCUSCR.EXE` |
| The Setup window | no (question 1327) | no (record 0057, section 15) | offered (shows the plan) | |

Every row is conditional on the package: the class sets are carried when the class-drivers build has made them and each set is complete or absent (record 0071, section 4; the printer set is three files on NT and Windows 95 alike, the monitor `rdcuprmn.dll` installed on 95 alone), and USB4 networking needs rdc-winwdm's optional NDIS component and is off on a new install (`docs/using/install-winwdm.md`).

Not offered on any of these releases, because this repository ships no driver for them there: USB video and cameras, UAS disks (a Bulk-Only disk is served), smart cards, and USB network adapters (Ethernet, wireless). The external, nonfree LAN builds rdc-winwdm's end gate reads are not shipped by rdc-usb-windows.

## 4. What rdc-winwdm supplies, and what is missing

From rdc-winwdm's design records 0003, 0004, 0024, 0026, 0035 and 0056 and its test records, as they stand on its `dev`. Each is read there as emulator readings, single. This repository claims nothing more.

| Release | Supplied | Missing or open |
|---|---|---|
| NT 3.1, 3.5, 3.51, 4.0 (`WDMHOST.SYS`) | Bus drivers hosted unchanged; the PCI walk, resources and DMA; children of a bus driver with their own stacks; stop, remove, surprise removal and shutdown; WDM 1.10 answered; a `usbd.sys` file before its own table (record 0024); the boot provider and a bounded wait for the USB tree at start (record 0035); the hosted controller inventory (record 0056); WINUSB's NT driver kept beside it, either one on a controller (record 0026). | A USB disk plugged in after the system's start reaches `disk.sys` only through `rdcumsc.sys`'s late class load (the driver disk's text says `disk.sys` finds its ports once at its start); on NT 3.5 and 3.1 `rdcumsc.sys` has refused the version string of its disk class load (section 5, item 1); `rdcuxhci.sys` in interrupt mode 4 is refused at msi4nt's claim on every NT 3.x and 4.0 because the driver hides `IoReportResourceUsage` (item 3); a held `IRP_MJ_SHUTDOWN` ends the shutdown pass never. |
| Windows 95 and OSR2 (`WINWDM.386`; OSR2.5 has no reading of its own here) | A stage 2 loader on VMM: CONFIGMG devnodes, resources, interrupts through VPICD, DMA, timers; `rdcuxhci.sys` loaded and started on OSR2, its root hub and a tablet's devnode; standby, resume, veto and critical suspend. | On the first release the set-up did not reach the devnode (stage 2 read as far as its start); stop, removal and restart read by host test; the shutdown with a held request does not end (retail and OSR2); with the OSR 2.1 supplement no reading is recorded and a child whose INF writes `*NTKERN` is not read (question 1109). |

Not supplied by rdc-winwdm, so supplied here: the controller drivers, the hub and class drivers, `usbd.sys`, the INFs and the installer.

## 5. What the installer does about what is missing

1. **The disk letter on NT 3.5 and 3.1.** A USB disk that starts after the system gets its drive letter when `rdcumsc.sys` rescans an existing disk class or, with none, loads the inbox disk class late. On NT 3.5 and 3.1 the load refused the CurrentVersion strings. rdc-usb-function-drivers' record 0091 takes both onto the 3.51 route. That change is in the class repository's `wt/prep95nt-fd` branch; the class commit this repository pins (`src/wdm/class.commit`) does not carry it until the pin is moved, and the NT 3.5 and 3.1 packages built from the earlier pin keep the refusal. Emulator readings of the change (single, QEMU, rdc-winwdm's `WDMHOST.SYS` and its xHCI stick case; the image, its hash and the jobs are in rdc-usb-function-drivers' `docs/testing/storage-nt-side.md`, "Guest readings on NT 3.50 and NT 3.1"): NT 3.50 and NT 3.1 each end with a drive letter, a read and a write; NT 3.51 and NT 4.0 are unchanged and pass. NT 3.1 needed a second change, in the same record: its disk class returns a partition number of zero for the first partition. The installer's table marks NT 3.1 and NT 3.5 `WWL_DISK_LATE` until the pin carries both changes; until then the stick is to be plugged in before Windows starts (the boot-start route of record 0068; rdc-winwdm record 0035).
2. **Windows 95 without USB (build 950).** The table marks it `WWL_NO_USB_OWN`: Windows 95 can expose a controller only by the generic USB class code, so a controller is bound where an INF hardware identifier matches its programming interface (record 0057, section 12, questions 1333 and 1380), and the class drivers' INFs make the HID class key where the system has none (record 0053, section 11). No other difference from the later releases is recorded.
3. **The native boot fallback.** Kept for a measured failure only (maintainers). The measured candidates are the hosted `rdcuxhci.sys` in mode 4 under `WDMHOST.SYS` (the `msi4nt` claim refused) and the USB disk at a boot start before `SCSIDISK`'s `DriverEntry`. Neither is measured as a failure of the hosted route to start a boot disk, so no native boot driver is started here.
4. **The OSR 2.1 supplement.** The installer still stops before any change when the supplement's `NTKERN.VXD` is found (record 0057, question 1194), until the reading of question 1109 shows a hosted bus driver's children keep working beside it. The maintainers' decision that `WINWDM.386` bypasses the supplement's loader stands; the stop is the safe state until it is read.

## 6. What the installer does, in code

All of it exists except the table of section 3:

- Family detection: `inst_family` names the three Windows families; the older systems are `INST_FAM_WW`, directory `winwdm`, only in builds without `RDCU_SCOPE_98UP` (the release packages are built with the 98-up release scope, `RDCU_SCOPE_98UP`, which leaves all of it out).
- The check for rdc-winwdm (record 0054): `inst_wwdm_check` reads `Services\WDMHOST` and its file on NT and `Services\VxD\WDMKIT`'s `StaticVxD` on 95, and refuses before any change, saying where rdc-winwdm comes from (its `NT3` folder on NT 3.1 to 3.51, its `DESKTOP` folder on 95 and NT 4.0).
- The INFs: `src/wdm/class` holds `rdcuhdu.inf`, `rdcumscw.inf`, `rdcuserw.inf`, `rdcuprnw.inf`, `rdcuauwn.inf`, `rdcumdwn.inf`, `rdcuau95.inf`, `rdcumd95.inf`; `rdcuxhcw.inf`, `rdcuehcw.inf`, `rdcucmw.inf`, `rdcunetw.inf` are beside their drivers. `scripts/check-wwinf.ps1` checks them.
- The package: `scripts/make-packages.ps1` builds the `winwdm` folder from the installer's `instPkgFiles` table. No change is needed there for this record.
- New here: `inst_wwdm_system`, `inst_wwdm_system_name`, `inst_wwdm_offer`, `inst_wwdm_limits` and `inst_wwdm_system_line` in `rdcu_inst_wwdm.c`; the route writes the release to the log (`winwdm: system Windows NT 3.5`) once the check has run: on NT whether or not rdc-winwdm is found, on Windows 95 only where it is (the missing-host refusal returns first). The plan, the messages and the refusals do not read the table yet.

## 7. Tests

- `tests/host/test_wwdm.c`: the release of every version triple (including the neighbours that must be "none"), the names, the offered pieces (every release gets controllers, `usbd.sys`, HID, storage, serial and the console; the driver disk only on NT; the window only on 3.51 and 4.0), the limits, and the log line cut to its buffer.
- The suite is built with MSVC 6.0 by `tests/run-host-tests.ps1` and with GCC (`-std=c89 -Wall -Wextra -pedantic -Werror`, sanitizers).

## 8. Owed readings

- Moving the class pin (`src/wdm/class.commit`) to a commit that carries record 0091, then the same readings with the packaged driver on NT 3.1 and 3.5, a second stick and a replug. Until then the packages keep the version refusal on those two releases.
- rdc-winwdm task 7.8: the released package installed whole on 95, NT 3.1, 3.5, 3.51 and 4.0, a keyboard, a mouse, a stick behind a hub and a USB network adapter. It is that repository's gate and the end of this record's work.
- Question 1109's reading (OSR2 with the supplement).

## 9. Questions

- **Q2110. Lifting the OSR 2.1 supplement stop.** (a) Keep the stop until question 1109's reading passes, then lift it in the same change as the reading's record. (b) Lift it now, as the bypass decision reads. Recommended: (a): the decision says the loader bypasses the supplement; no reading shows a hosted bus driver's children keep working there. Delegated: taken as recommended, for the maintainers to confirm.
- **Q2111. User wording of the per-release limits.** (a) Print `WWL_DISK_LATE` and `WWL_NO_USB_OWN` to the user at the plan, as one drafted sentence each. (b) Keep them in `docs/using/install-winwdm.md` and the log only. Recommended: (b) while the later-release gate is closed; new strings are drafts until the maintainers approve them. Delegated: taken as recommended.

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
