# 0146. Move xHCI98 UAS bindings during the upgrade

External drivers removed in 0.1.2.0 (maintainers). See [design record 0137](0137-single-release-download.md).

Status: Agreed for Windows 0.1.2.0.

A USB device with a serial number can keep its instance and driver key
when its controller changes drivers. A Windows 7 x64 emulator reading
with xHCI98 3.6.0.0 and RDC Setup 0.1.1.0 kept xhciuas on the UAS parent,
enumerated a disk under XHCIUAS, and rolled back because xhciuas still ran.

When the upgrade replaces xHCI98 UAS, read all bindings, including
registry-only instances. Present xhciuas parents plan as updates. Save
the original INF and driver-key values in the upgrade journal before
moving each parent, then move the parents before the controllers. A UAS
replacement is part of the upgrade even on Windows 8 through 10, where
ordinary installs leave UAS to Windows. The upgrade includes the replacement
even with /nouas. On NT, select the compatible driver from the staged
rdcuas INF on each specific instance. For registry-only entries call
DIF_INSTALLDEVICE with DI_DONOTCALLCONFIGMG. On Windows 98 SE and ME,
use the helper for a present parent and clear the verified old Enum Driver
value for a registry-only parent. Keep that value in the upgrade journal. The
DevicePath entry for the staged UAS package must be in place before
clearing. [Record 0173](0173-win9x-late-uas-rediscovery.md) adds the
journalled reinstall request for the retained instance.

Rollback uses the saved xHCI98 INF and driver-key copy. On 98 SE and ME
an absent parent can have its original Driver value restored directly.
The post-restart check verifies the journalled parent bindings and keeps
the check that xHCI98 services are idle. Disk and IOS child IDs are
created by the parent driver. Keep the old entries through rollback
and remove stale XHCIUAS entries during stage 2 after the check. Leave
Stor98's own files, configuration and other devices as in record 0002.

The upgrade does not support Windows booting from a UAS disk through
xHCI98: rdcuas is demand-start (the controller move's boot limit is Q40).

Record 0126 still covers repair of disconnected stale bindings outside
the upgrade. The upgrade uses its read and clear mechanism with the
upgrade journal as the undo record. Windows XP's unsigned-driver Warn
policy and consent are unchanged. Download guidance that names xHCI98
archives names the archive containing each validated set, as described below.

Host fixtures exercise the journal with present and registry-only
parents for 98 SE and ME, 2000 and XP, and Vista through 10 on x86 and
x64. Cover the forward and failure paths, and run mutations against the
UAS stage and the download text. A guest rerun must check actual driver
selection, restart, old-child cleanup and disk availability.


## Follow-up b

- F1. xHCI98: handled by forced hardware-ID updates for present UAS
  devices and per-instance DIF_INSTALLDEVICE with DI_DONOTCALLCONFIGMG
  for registry-only ones (xhciinst/inst_eng.c:10578-10581,12042-12049).
  Its uninstall removes old UAS units first, including XHCIUAS units
  irrespective of their binding on 9x, and resumes deferred removal after
  restart (xhciinst/inst_eng.c:17060-17080,19325-19330,19600-19611).
  Keep the exact-instance selection for this transaction because one
  hardware ID can include instances outside its undo records. Remove
  old unit entries after validating the replacement bindings and filters.
  Wait for restart if a removal is deferred or the old UAS service
  remains running after device cleanup.
- F2. xHCI98: handled by leaving Windows' signing questions to the user
  (docs/contributing/design/23-install-upgrade-tool.md:1927-1931,1989-1992).
  Document XP Warn consent per unsigned driver in unattended runs.
- F3. xHCI98: handled by naming its own downloads
  (xhciinst/inst_core.c:12905-12929, xhciinst/inst_eng.c:33620-33623).
  The FREE and NONFREE readers still validate the exact xHCI98 3.6.0.0
  manifests and layout. The historical RDC 0.1.1.0 external archive held
  EXTDRV, a separate layout. From 0.1.2.0 that set is outside the RDC
  download under record 0137. Say where to find the historical archive
  for manual installation and keep the maker address.
- F5. xHCI98: handled by removing its installer programs and helper
  job and result files (xhciinst/inst_eng.c:38825-38841,39095-39135),
  then removing its folder when empty (xhciinst/inst_eng.c:8005-8022).
  The 98 SE emulator reading in record 0131 accepted C:\XHCI98 and
  planned XHCITR.EXE and the package list's files, then kept the
  nonempty folder and InstallDir. In the shipped 0.1.1.0 RDCUFIN.EXE,
  MSVC 6 /O2 turned plan_folder's combined table index into a byte
  offset starting at -124. The first probe was XHCITR.EXE. The unsigned
  loop test then compared -120 with 40 and exited. The package list
  supplied the other planned names. xHCI98 copies its installer
  programs outside that list (xhciinst/inst_eng.c:38919-38921).
  Scan each known-name table with its own zero-based loop. The
  journalled finish plan takes the installer programs, helper files
  and retired benchmark files inside validated xHCI98 folders.
  Check the wizard's version resource and the helper text's format
  before planning and again before removal. Run the host fixture
  with MSVC 6 /O2 and a 98 SE folder containing the recorded package
  entries and the off-list installer programs. Verify that finish
  plans and removes the programs, then removes the empty folder
  and its InstallDir value.
  DIJOB.TXT is shared by name with RDC Setup. A job file at the root
  of a drive is outside these folders. Remove InstallDir after the
  folder is gone. Other files keep the folder, and a recorded folder
  with old tools alone is a leftover.
- F6. xHCI98: handled by checking INF ownership before removing staged
  copies (xhciinst/inst_eng.c:17147-17159,19875-19879). Use the shared RDC
  provider check before identifying a foreign staged INF, including when
  an RDC INF mentions an old identifier.
- F7. xHCI98: n.a. for a cross-package rollback. Same gap for an
  explicit legacy helper devnode removal. Its uninstall reads the full
  NT device set and uses global DIF_REMOVE for ranked devices
  (xhciinst/inst_core.c:5170-5207, xhciinst/inst_eng.c:19000,19088-19101,
  17060-17080). The ownership predicate does not rank xhcihlpr
  (xhciinst/inst_core.c:801-805), and service retirement uses
  DeleteService (xhciinst/inst_eng.c:17440-17450). For XP undo select
  directly from the saved INF on the
  recorded controller and check the saved material and binding. New
  journals save controller file hashes on NT too and use the verified
  installed files. Older NT controller journals use the saved INF with
  ordinary file copying. Remove
  the matching legacy helper through global DIF_REMOVE once its service
  is gone or marked for deletion, even if its stale node reports started.
- Settings check. xHCI98: n.a. for this repair journal and checker.
  The StaleUsbBindings value name is a Windows device instance ID.
  Use the settings check's device-id data-name entry and preserve the
  records already on disk.

Host fixtures cover a retained folder and RDC-staged INF on 98 SE, ME
and XP, restart with a journal still open, and the upgrade and undo
routes. Guest readings are needed for SetupAPI and SetupX return values,
XP rollback and legacy helper removal, and late disk arrival. On
98 SE, ME and XP, list C:\XHCI98 after finish and check InstallDir
and the subsequent RDC uninstall.

## Installer checks

- Allow excluded models for the exact-instance upgrade and rollback
  selections. Ordinary NT refresh keeps the exclusion policy. The selected
  model must come from the staged RDC or journalled original INF.
- Leave started or unread NT UAS units for a retry. When a successful
  DIF_REMOVE leaves the restart flags unreadable, require a restart and
  enumerate again. If the legacy-node list fills, stop removal before it
  changes any device.
- Retain the 9x staged-INF marker through a failed commit or rollback.
  Retry the driver-index refresh if rollback restored the INF but could
  not refresh the index. Preserve a pending boot marker when a removal
  asks for another restart and making the marker fails.
- Check the download names and both SHA256.TXT pins against the same
  release fixture. Host checks exercise file restoration and retry,
  restart state, selection flags and index readiness.

## Late UAS arrival after a separate xHCI98 uninstall

xHCI98 3.6.0.0 has the same gap. Its 9x Setup supplies DevicePath and
preplaces the image, then explicitly instructs the user to finish New
Hardware when a UAS disk arrives later (xhciinst/inst_eng.c:14238-14242,
15396-15407). The controller excludes UAS from the opt-in SilentClasses
mechanism (src/hcd_pdo.c:725-753). The NT SetupCopyOEMInf route does
not serve Windows 98 SE or ME (xhciinst/inst_eng.c:14-38).

Use the 9x pre-copy procedure in Microsoft KB 324409 (BLDDRV readme,
steps 1-4, and BLDDRV.cpp, DiBuildDriverIndex(FALSE)). Keep the original
INFs in the shared DevicePath folder. With the images placed or queued
for restart, publish the parent INF under the RDC OEM name in INF\OTHER.
Use an INF with no CopyFiles in the matching 9x install section for
both the parent and the IOS child in Windows INF search. The package
copies retain their CopyFiles directives for manual installation.
Reuse the record 0126 staged-INF journal for the parent and the bridge
journal for the child, and ask the Win16 helper to refresh the index.
Keep and report a newer owned OEM INF and refresh the index. A rollback
that restores or removes the parent INF rebuilds the index again and
reports if that refresh fails. An index failure while replacing xHCI98
UAS fails the upgrade and rolls back the staged parent. Cancelling
an upgrade before its commit also rolls back the staged parent.

A registry-only stale xhciuas parent can be cleared through the existing
protected, journalled repair after xHCI98 is removed separately. Do that
clear only after publication, index refresh and commit. When the active
upgrade replaces xHCI98 UAS, its own journal handles those bindings.
The general repair still offers to clear other verified stale bindings
during upgrades and failed runs that reach the repair. Report when the
install stops before that repair after the upgrade or driver work starts,
or when a cancellation skips it at the repair step.

Uninstall uses the existing owned INF sweep and bridge removal. Selection
withdrawal also removes the owned parent INF at its fixed OEM path and
its PNF before deleting rdcuas.sys, even if the private INF is missing or its
hash differs from the OEM copy. Failure to verify or delete the OEM
copy stops withdrawal.
The function driver in rdc-usb-function-drivers, commit
ed39bc441930a9c79db48326c42ab758d42fb8ec (src/wdm/class.commit),
reports SilentInstall on its 9x IOS child
(src/basic/storage/rdcumsiv.c:1323), whose disk ID is RDCUUAS\IosDisk
(src/basic/storage/rdcumsib.h:41). The staged child model names that ID
and loads RDCUASIO.PDR through IOS.

Host fixtures check the no-device route on 98 SE and ME, the published
match for both IDs, withdrawal with a missing private INF or a changed
OEM copy, preservation of a newer owned INF, and the index refresh after rollback.
They also check repair after commit, general repair during upgrade and
failure, and the failed-index upgrade rollback.
A guest reading must check the index, actual enumeration without the
wizard, the parent and IOS bindings, a letter and a file read.


## Windows 98 SE upgrade and rollback readback

The tf4 UAS disk and UAS device emulator legs each moved the live
xhciuas parent through SetupX before the controller move. The controller
reported a pending restart and its USB subtree no longer appeared in
the live scan. The UAS parent still had its RDC driver key on disk.

SetupX had published the staged, media-qualified UAS INF at the same
OEM path used by the late-arrival step. Setup must accept that exact
projection of the package INF as an owned source for replacement.
Compare it using the same media-path calculation as the private copy.
Publish the no-copy INF through the existing journal and refresh the
index. Keep the ownership and newer-INF checks and require the index
refresh before committing the upgrade.

Undo uses the saved class key after restoring the binding.
inst_upg_key_put already sorts the saved and read-back value lists
by case-insensitive name before comparing their serialized bytes.
Use signed indexes in inst_upg_copy_sort so MSVC 6 /O2 executes the
backward insertion loop. Restore the saved types and bytes using the
existing journal format, remove extra values, and flush the key.
The same sort handles copies saved in registry enumeration order.
Issue 0068 records the exact unsigned bound emitted by MSVC 6 /O2.

Use signed indexes for the same backward insertion shape in the
leftovers planner's plan_sort. The plan holds at most LEFT_MAX (700)
items. Keep kind order and discovery order within a kind. Use the
existing MSVC 6 /O2 test_left suite to exercise insertion at index zero
and the order of two items of the same kind.

xHCI98 places its 9x UAS image before binding and directs later arrivals
through the hardware wizard (xhciinst/inst_eng.c:14238-14242,
15387-15401). It has no cross-package class-key undo journal. Its
machine-wide controller setting writer writes values directly and
checks the result of RegSetValueExA (xhciinst/inst_eng.c:6111-6127).

Exercise the exact media-qualified OEM case and an altered copy in
the 98 SE and ME host fixture. Run the key fixture with MSVC 6 /O2
and restore a saved key whose value order differs from the readback.
The guest rerun must check the index, restart, disk availability and
the original bindings on an induced rollback.
