# 0142 - Select UAS Windows Map mode on Windows 98 SE and ME

Status: mode policy decided by the maintainers. Installer switch deferred in 0.1.2.0.
Tasks 11.47 and 11.47-R (question 2080). The driver contract is rdc-usb-function-drivers design
record 0082 (`docs/design/0082-uas-mapper-mode-9x.md`, tasks 4.10 and 4.10-R).

## Installer switch deferred in 0.1.2.0 (maintainers)

Setup uses own-IOS for UAS on Windows 98 SE and ME in 0.1.2.0. The
per-parent mode choice and journalled switch are deferred.
Windows Map remains a lab feature, bound by hand through Have Disk
using the `Uas.MapDev` model in rdc-usb-function-drivers'
`src/basic/uas/lab/rdcuasmp.inf`.
The installer-driven `Uas.MapDev` guest leg is no longer owed.

- The 98 SE NUSB pilot found `Removable` absent on both the RDCUUAS
  IOSDISK child and the ESDI disk below it. `IsArrived` in
  `rdcumsis.c` hides units of unknown type or with a failed inquiry.
  The published devnodes provide no affirmative evidence that the
  whole group contains only fixed disks.
- Quiescence across the SetupX binding change is unqualified
  ([design record 0002](0002-installer-and-tree-adaptation.md),
  section 7.8.4, question 1748). The existing upgrade journal's
  Windows adapter belongs to the xHCI98 upgrade and can remove the
  RDC package on recovery. The switch needs its own UAS recovery owner.
- The function-driver pin's released 98-me `rdcuas.inf` contains only
  `Uas.Dev`. For Windows Map lab binding, point Have Disk to
  rdc-usb-function-drivers' `src/basic/uas/lab/rdcuasmp.inf` and
  select "USB Attached SCSI Storage, Windows Map (RDC)".

The release ships the read-only groundwork for mode selection, including
the RDCUDI `SECTION` field, the ME classifier profile, RDC parent and
child recognition, and Setup plan reporting of the observed mode or why
a switch is withheld. The numbered sections below describe the design
for the deferred switch.

## 1. Mode policy

One `rdcuas.sys` serves both modes on Windows 98 SE and ME (maintainers).
Own-IOS is the default. Windows Map uses the installed Microsoft USB mapper.
Setup offers it as an explicit choice on the UAS row for each eligible
parent. The parent and its LUNs use one mode together (maintainers).
Separate UAS functions can make separate choices. Windows Map serves fixed
disks only in this release (maintainers). The driver advertises 64 KiB and
executes larger SRBs up to the 256 KiB mapper ceiling, further bounded by
bus, pipe and device limits. It logs the first 16 such SRBs per unit and
refuses requests above the effective ceiling before mapping (maintainers).
The ME optical pilot is later, under rdc-usb-function-drivers task 4.11
(maintainers).

The package carries one `rdcuas.inf` (maintainers). Its Windows Map hardware
section names `USBNTMAP.SYS` by file name only. Setup and the package never
ship, copy or track Microsoft or NUSB files for this mode (maintainers).
The existing Windows or user-installed stack supplies them. Bulk-Only and
controller selection, the 98 SE NUSB migration design, and NT UAS selection
keep their existing rules.

## 2. Parent and child bindings

In the 9x models, `Uas.Dev` is first and `Uas.MapDev` is second. Both match
`USB\Class_08&SubClass_06&Prot_62` and use `*NTKERN` and `rdcuas.sys`.
The Device Manager name for `Uas.MapDev` is
`USB Attached SCSI Storage, Windows Map (RDC)` (maintainers).
`Uas.MapDev.HW` writes these values to
the parent hardware key through the INF:

| Value | Type | Data |
|---|---|---|
| `upperfilters` | `REG_SZ` | `USBNTMAP.SYS` |
| `RdcUsbUasMapper` | `REG_BINARY` | `01,00,00,00` |

The driver latches the mode on first START for the life of the function
device object. Setup must recreate that object when switching modes.
Windows Map publishes RDC SRB disk children with these hardware IDs, in
order:

1. `RDCUUAS\Disk<ven8><prod16><rev4>`
2. `RDCUUAS\Disk<ven><prod>`
3. `RDCUUAS\Disk<ven>`
4. `USBSTOR\GenDisk`
5. `GenDisk`

The compatible ID is `RDCUUAS\Disk`. The effective `USBNTMAP.INF` matches
`USBSTOR\GenDisk` and binds the child through `*IOS` and `USBMPHLP.PDR`.
Own-IOS uses the RDC IOS children and the existing `rdcuasio` bridge.
NT keeps its existing models and child family.

To return to own-IOS, delete `upperfilters` only if it is exactly the
single `REG_SZ` value `USBNTMAP.SYS`, write `RdcUsbUasMapper` as four zero
bytes of `REG_BINARY`, then reinstall `Uas.Dev`. Keep the existing
`Uas.Dev` section as supplied. If the filter is a foreign or combined value,
preserve it and report drift. Decline the switch if it cannot produce the
own-IOS binding while preserving that value.

## 3. RDCUDI section selection

`di_sys_install` currently restricts the list to the requested INF with
`DI_ENUMSINGLEINF`. On `ERR_DI_DO_DEFAULT` it takes the lowest numeric
`Rank` and the first node among equals. Extend the RDCUDI install job with
an optional section field. For a job with that field, select a compatible
node from the requested INF whose `lpszSectionName` matches the requested
section by whole name, ignoring case. If there is no match, refuse before
`DIF_INSTALLDEVICE`. Keep the INF identity check and report the selected
section in the helper result. Jobs without a section keep the existing
dispatch and ranking. Every explicit UAS mode bind names its section,
including `Uas.Dev` on reversion. Windows ranking for an unsolicited new
plug is a separate guest reading.

## 4. Stack eligibility and classification

Setup reads the installed profile before offering Windows Map and checks
the evidence again before moving a group. File identity is by SHA-256.
Resolve the effective child INF under `INF` and `INF\OTHER`, including
renamed copies, using the effective model and live `InfPath` where a
binding exists. A matching file that loses to a conflicting binding does
not qualify the system. Reject missing, unreadable or inconsistent
evidence. The existing 98 SE NUSB rules continue
to supply the NUSB profile verdict. See [0002](0002-installer-and-tree-adaptation.md), sections 7.3 and 7.6.

- **Windows ME.** The new inbox profile requires the installed mapper trio
  below. The child model `USBSTOR\GenDisk` selects `USBMPHLP.Dev`, with
  `DevLoader=*IOS` and `PortDriver=USBMPHLP.PDR`. Check for conflicting
  effective models and live bindings. A file still in the CAB is not an
  installed component. Before normal Windows hardware setup has installed
  the trio, new UAS selections use own-IOS. The ME profile is for the UAS
  row only. A live Bulk-Only binding with the expected loader, INF and
  filter counts as inbox when USBSTOR.SYS has the Windows ME SHA-256 from
  the framework inventory and the effective USBSTOR.INF is the inbox
  INF. Its 7,476-byte member in the same cabinet as USBNTMAP.INF has
  SHA-256 9917c2476296cde348554ea5e7d8a4be469cc8eb23162d2cff8493987f51b818.
  A disk using the configured inbox mapper is the corresponding child. Live NUSB bindings disqualify the ME profile.
- **Windows 98 SE.** Require the existing classifier to find a supported
  and coherent NUSB 3.3 or 3.6 profile, with the matching effective
  `USBNTMAP.INF` and coherent mapper files and bindings. Unknown, mixed,
  clean, and other outcomes outside the coherent-profile gate offer only
  own-IOS for a new selection. A plain 98 SE `NTMAP.INF` match for
  `USBSTOR\GenDisk` does not qualify as the USB mapper.

| ME inbox file | Installed location | SHA-256 |
|---|---|---|
| `USBNTMAP.SYS` | `SYSTEM32\DRIVERS` | `d1595cdbfdc22925c4e47d1720f117fe6c9beda36417ba41a1fd7398878cc6e4` |
| `USBMPHLP.PDR` | `SYSTEM\IOSUBSYS` | `0cf971891bae64ee35e90181b3659da0a6a4dc0556ba09beaafb5790ebbca836` |
| `USBNTMAP.INF` | effective INF copy | `1f3c8bf9887db9d69a31ccecf3fdfcef5bb8082935ec251c69c5ea27d4956326` |

See [the framework inventory](../gap-analysis/frameworks.csv) for the
binaries and [the USB stack detection facts](../testing/usb-stack-detection-facts.md) for the installed binding shape.
The ME `USBMPHLP.PDR` hash differs from NUSB even though the reports give
the same version. The inbox INF is the 1,160-byte `usbntmap.inf` member of
`WIN9X\PRECOPY1.CAB` in `winme-4.90.3000-oem.iso` (SHA-256
`aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4`).
To reproduce the inventory in a scratch directory, extract the cabinet
with `7z e <iso> WIN9X/PRECOPY1.CAB`, extract the member with
`7z e PRECOPY1.CAB usbntmap.inf`, then run
`Get-FileHash -Algorithm SHA256 usbntmap.inf`.

`stor_read` in `rdcu_inst_eng.c` currently gates the classifier on 98 SE.
Extend its read path to ME for the UAS profile and make the evidence
available for UAS lifecycle checks, including uninstall. The existing
Bulk-Only row stays 98 SE only. Add UAS roles in `inst_stor_kind`
(`rdcu_inst_core.c`) and the classifier (`rdcu_inst_nusb.c` and `.h`). A
`Prot_62` parent on `rdcuas.sys` and its `RDCUUAS\Disk*` children have RDC
ownership. Recognize the full RDC identity before checking the generic
`USBSTOR\GenDisk` ID. Extend `stor_ours` to recognize the `rdcuas.sys` /
`rdcuas.inf` parent and `rdcuasio.pdr` / `rdcuasio.inf` IOS child bindings.
An RDC-owned Windows Map parent with the expected mapper filter and an
RDC child on the profile's `USBMPHLP.PDR` through the effective mapper INF
is a coherent hybrid. It contributes neither `UnitNusb` nor an unexpected
parent/child split. Preserve the existing unexpected-binding and failed-read
checks for genuine conflicts, including missing filters or an unexpected
child INF or port driver. Ownership alone cannot prove stack coherence.

The install plan omits the UAS assessment during uninstall. The ME
evidence read remains available to the uninstall lifecycle. When a UAS
parent binds for the first time the helper names Uas.Dev. Ordinary
reinstall and repair of an RDC parent name its current Uas.Dev or
Uas.MapDev section. If that section cannot be established, the helper
job is withheld. Its result must confirm the full requested section.
Renamed installed INFs can establish RDC ownership through the expected
provider and driver registry entry together with the current driver
file. Host checks exercise the job round trip, malformed section records,
both repair sections, binding evidence and the uninstall plan guard.

## 5. Eligibility of the whole parent

Offer Windows Map only if at least one unit is known and every unit under
the parent is readable and known to be a fixed direct-access disk
(maintainers). The driver publication rule in FD 0082 requires a successful
INQUIRY, peripheral qualifier zero, PDT `00h` or `0Eh`, and RMB clear.
Recognize optical siblings from `RDCUUAS\IosCdRom` or `RDCUUAS\CdRom`.
Recognize removable storage from the disk child's `Removable` flag or a
card-reader parent. A known fixed-plus-optical or fixed-plus-removable
group is declined as a whole and the plan gives the reason. Failed or
incomplete unit reads leave new selections on own-IOS. Never infer that
a group consists only of fixed disks from the subset already published in
Windows Map. An existing Windows Map parent stays in that mode if
unsupported siblings are found. Report the reduced set, including omissions
logged by the driver, and allow an explicit switch back under the
transaction rules below. The front end logs rejected LUNs from the engine
list. Failed INQUIRY probes are omitted from that list, so the front end
has no LUN number to log for them.

Draft wording is recorded in the [shared register](notes-installer-tree-strings.md#uas-windows-map-draft-wording).

## 6. Switch, recovery and ownership

1. Plan and report per parent. Compare the current profile, files, INF
   sections, filter values and bindings with the saved selection and report
   drift before offering or applying a move. Refuse an absent parent or
   a group holding a Windows or boot volume or any open handles. Require
   a successful quiescence check through handoff. An unreadable safety
   check refuses the move. The mapper INF writes a single filter value.
   Refuse entry to Windows Map if it would overwrite an existing foreign
   upper filter. Keep other filters and shared material in place.
2. Before the first change, durably write a group journal using the form
   of [0002, sections 6.6 and 6.7](0002-installer-and-tree-adaptation.md),
   `rdcu_inst_jrn.h` and `rdcu_inst_jrnw.c`. Use `JRN_K_VALUE` for the
   parent's `upperfilters` and `RdcUsbUasMapper`, holding absence or type
   and bytes. Capture the expected INF `.HW` writes before invoking the
   helper. Use `JRN_K_DEVICE` for the parent and each LUN, with the former
   and expected bindings. Track units by parent and LUN so new child
   instance IDs can be reconciled after re-enumeration.
3. Reinstall the parent with the requested section, restart and read back
   the parent and LUNs. Require a started parent with problem 0, the
   requested INF/section and hardware values, and the expected child family
   and bindings for the group. Check that children of the old family are
   no longer active. A group that disappears after the change keeps a
   pending journal until it can be checked or restored.
4. On failure or interrupted application, use the journal to restore the
   former values and device bindings, then restart and verify the restored
   group. Preserve foreign changes detected during recovery, report
   unresolved drift and retain the recovery record for retry. Do not mark
   the selection complete before readback succeeds.
5. Record the selected mode per parent beside `Class\Drivers\rdcuas`
   `Selection`, with the profile, hashes, source INF and section, former
   and selected filter values, and expected and observed parent and LUN
   bindings. Retain the baseline needed for uninstall across switches and
   updates. An update preserves each group's mode, checks drift and
   reuses the recorded section where it refreshes a binding. It does not
   silently switch a group. On uninstall, journal restoration of the prior
   binding and owned hardware values or removal of RDC-owned devnodes
   where there was no prior binding. Verify restoration or removal before
   retiring RDC files the group needs. Refusal or incomplete recovery keeps
   the required RDC files and record. All Microsoft and NUSB files, INFs
   and bindings outside RDC ownership, and all foreign filters stay.

## 7. Implementation order and checks

First add the section-qualified helper job and the read-only profile and
group rules. Then use a package containing the FD 0082 INF and driver to
wire the UAS row, journal, restart checks, update and uninstall. Correct
the old `rdcu_inst_core.h:354` comment and the UAS Code 2 diagnostic near
`rdcu_inst_eng.c:4568-4606` (symbols and line positions at the planning
base may vary). They assume every `rdcuas.inf` install names
`USBNTMAP.SYS`. Mapper prerequisite diagnostics belong to Windows Map.

Host tests cover the section selector, missing-section refusal and legacy
first-among-equals behavior, both INF sections and the value types, the ME
profile and both coherent NUSB profiles (including effective renamed
INFs), wrong hash or binding, missing files and unreadable and mixed
profiles. Cover RDC parent/child ownership and the verified hybrid,
unexpected split, every group eligibility outcome and the reduced-set
report. Exercise absent and busy groups, Windows and boot volumes, drift,
foreign-filter preservation, mode persistence, uninstall restoration,
failed restart and readback, unplug, and interruption at each journal
boundary. Verify the Code 2 path reports mapper prerequisites only for
the mapper route.

Planned guest matrix for the deferred installer switch (11.47-R):

- ME inbox before and after normal Windows storage setup, then a fixed
  UAS disk in Windows Map. Record the effective INF and section, both
  parent hardware values, the child binding and file hashes, and read and
  write data across restart. Check existing Bulk-Only still works.
- Windows 98 SE with coherent NUSB 3.3 and separately with 3.6. Repeat the
  binding and data checks and verify that NUSB material stays intact.
- Plain 98 SE defaults to own-IOS and reads and writes through the RDC
  bridge. Partial and mixed profiles decline Windows Map.
- Upgrade from own-IOS, select Windows Map, repeat the update with the
  choice kept, then switch back. Read rollback, refusal and interruption
  paths, including a multi-LUN parent with optical or removable siblings
  and the reduced set on an already-mapped parent.
- Uninstall from each mode and read restoration or owned removal,
  including refusal where a group cannot be moved. Compare Microsoft and
  NUSB files and foreign filters before and after.
- Plug in a previously unseen `Prot_62` function on each supported 9x
  system with both equal-ID models visible. Record the section Windows
  chooses and verify the expected `Uas.Dev` default. Also verify that an
  explicit RDCUDI job can select `Uas.MapDev` on a qualified group.

Record the build, guest and observations under `docs/testing/`, identifying
emulator readings as such. This record supplies the design and media file
evidence. Installer behavior and guest results remain to be read.
