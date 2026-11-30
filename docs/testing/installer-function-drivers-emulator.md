# Installer function-driver emulator readings

Task 11.30-R is begun. The `tests/guests/fdset` rig booted fresh QEMU
overlays with the packaged x86 installer from `wt/wi1130-fix` at
`e5f51117fed8f8b480779cb4c43c57e19676132d`. The package `RDCUINST.EXE`
SHA-256 for all eight initial legs was
`6483b23f0a0f89867b2c4cf1675ca73afd27cb0f9b2569ef6206d1f402fbf3b8`.
The initial rig recorded the package hash. Each passing leg is a
single QEMU emulator reading. In each leg the installer exited 3
(restart pending), the post poll in a separate boot-check exited 0, and
QEMU exited 0.
The host ended the final boot of the stock 98 SE leg after the guest's
shutdown stalled. The decisions below appear in the console Summary
and the installer log before automatic confirmation and the installer's
first writes. Log numbers are lines in each leg's `logs/install-log.txt`.

| Leg | Emulator result |
|---|---|
| `xp-uas-r2` | Pass, WHPX. The `/usb` xHCI choice selected UAS without `/uas`. Log 110 records copy, stage and bind before confirmation at 126. Setup published `rdcuas.inf` as `oem1.inf` (140). After restart, RDC xHCI and `FDUAS01` were started with problem 0, and the fixture used `rdcuas` with a UAS disk child enumerated. |
| `7-uas-r2` | Pass, WHPX. The `/usb` xHCI choice selected UAS without `/uas`. Log 115 records copy, stage and bind before confirmation at 135. Setup published `rdcuas.inf` as `oem3.inf` (149). After restart, RDC xHCI and `FDUAS01` were started with problem 0, and the fixture used `rdcuas` with a UAS disk child enumerated. |
| `xp-basic-own-r3` | Pass, TCG with the QEMU `usb-ufi` model. The read-only `/list` plan skipped the served Basic row. With `/nouas` and the row explicitly selected, log 105 names `FDOWN.INF` and plans copy-only before confirmation at 131. `rdcuflpn.inf` appeared in `CLASS` with no publication in Windows INF. The same `FDUFI01` devnode remained started through `FDOWN.INF` and XP's `USBSTOR` service on UHCI before and after the install. The rig supplies `FDOWN.INF` on the overlay to match the generic CBI fixture using XP's stock USBSTOR sections. |
| `xp-basic-none-r2` | Pass for the passing-reading gate, WHPX with the QEMU `usb-ufi` model. On the stock INF inventory with `/nouas`, log 101 says copy-only because there is no passing reading, before confirmation at 127. `rdcuflpn.inf` appeared in `CLASS` with no publication in Windows INF, and the live `FDUFI01` on RDC xHCI remained unbound (problem 1). Basic staging and binding were unobserved. |
| `xp-nouas-r3` | Pass, WHPX. With `/usb /nouas`, log 111 leaves UAS unselected before confirmation at 127. RDC xHCI started, `FDUAS01` was live and unbound (problem 1, no service or driver key), and the RDC UAS install copy, image and INF publication were absent. |
| `7-nouas-r2` | Pass, WHPX. With `/usb /nouas`, log 116 leaves UAS unselected before confirmation at 136. RDC xHCI started, `FDUAS01` was live and unbound (problem 28, no service or driver key), and the RDC UAS install copy, image and INF publication were absent. |
| `10-no-uas-r2` | Pass for RDC exclusion on Windows 10 x86, TCG. With `/usb` and no `/nouas`, log 114 excludes RDC UAS as inapplicable before confirmation at 148. RDC xHCI started and the RDC UAS install copy, image and INF publication were absent. `FDUAS01` was assigned inbox `uaspstor` and `uaspstor.inf`, but had problem 10 and no disk child. The retained SetupAPI excerpt has no section for that devnode. Inbox UAS operation remains unverified. |
| `98se-uas-r4` | Pass on a second test machine running QEMU under TCG, without hardware acceleration. The run used the verified stock `w98se-nonusb.qcow2` base. The wizard showed xHCI, UAS and storage selected. Its Summary and the console Summary planned copy, stage and bind for UAS and Bulk-Only storage. The wizard was cancelled after preview and the console performed the install. The installer log records NUSB cleanly absent (118), the Bulk-Only and UAS decisions (164 and 173), both IOS bridges (180-181), and the stock storage decision (186), all before automatic confirmation (197) and staging. The controller wizard restarted Windows and binding resumed on the same overlay. The bind poll saw only the RDC root hub. The fixture disks were attached for the separate boot-check, where the post poll saw all four storage nodes at problem 0. The after-state shows `FDUAS01` bound to `rdcuas.sys` with its `rdcuasio.inf` / `rdcuasio.pdr` IOS disk child and `FDBOT01` bound to `rdcumsc.sys` with its `rdcumsio.inf` / `rdcumsio.pdr` IOS disk child. |

These are selection, publication and binding observations. The NT UAS
legs did not exercise disk I/O. The XP UAS disk child was enumerated
without the started status bit in the captured tree.

## First NT OEM stage

The first XP and Windows 7 runs with default UAS on package commit
`7c3a2474e4153518973ef530c2a8ac1716f85a6c` published xHCI but stopped
with installer exit 2 before the UAS SetupAPI call. The log showed
error `0x00000000`. The host reproduction established that a missing
hash-scoped `Staged` registry record on a fresh transaction was treated
as unreadable. The fix merged as `7ba2ac64`. It reads a missing record
as absent, writes and reads back the pending record before
`SetupCopyOEMInf`, and still refuses denied or invalid records. The two
default-UAS passes above verify the fresh NT path on XP and Windows 7.
See [issue 0054](../issues/0054-nt-uas-fresh-stage.md) and
[design record 0104](../design/0104-nt-oem-first-stage.md).

## Windows 98 SE completion

The earlier `98se-uas-r2` run captured both storage bindings and
passed the evidence checks. Its runner returned 1 because the final
guest shutdown stalled. It is excluded from the eight passing legs.

The rerun `wi1130-r4.wi1130.wi1130-98se-uas-r4` again stalled during
shutdown after `serial-boot-check.log` recorded `E0 EXIT post 0`,
`E0 END` and `E0 POWEROFF` in order at lines 3, 118 and 119.
The 60 s and 300 s samples showed the guest still in real mode. After
the shutdown wait the rig saved the final screen, received a reply to
its QMP quit command and observed QEMU exit 0. `result.json` records
`exit_before_cleanup: null` and `host_ended: true` for the final boot.
All 15 evidence checks passed, and the runner and queue recorded exit 0.
The cause of the guest shutdown stall remains undetermined. The post poll
and after-state verified binding and disk enumeration for both storage
paths. Disk I/O was outside the run.

## Lifecycle and x64 UAS catalog readings

Each of the eleven legs below is a single QEMU emulator reading on a
fresh overlay. The XP update, untick and uninstall legs, the Windows
98 SE uninstall leg, and the XP recovery resume boot ran the pinned
`RDCUINST.EXE` with the SHA-256 above. The XP update package carried the
same executable. The cut boot also launched from the pinned package,
as traced below. The six x64 catalog legs ran `RDCUIN64.EXE` from the pinned
packages at the same source commit, SHA-256
`6fba59029bb37fad9292001008d839a60a11f9485be5efff500a30e9ab3891e9`.
The catalog-present legs staged that binary in the guest. The four
refusals stopped before staging it. Numbered log references are to the
saved guest logs. The serial exit codes agree with the installer logs
for completed installer invocations.

| Lifecycle leg | Decision and observed result |
|---|---|
| `xp-update-r6` | Windows XP x86, WHPX. The seed Summary and log planned UAS copy, stage and bind (seed-log 110, confirmation 126). Before the update, the installed image and its completed Selection matched the original package hash. The update Summary and log reported replacement of the outdated image (change-log 98, 113, confirmation 125, installed image replaced at 146-147). After restart the installed image and completed Selection matched the replacement hash, and `FDUAS01` started on `rdcuas` with problem 0. The identical repeat planned a check for missing staged drivers (repeat-log 124-125), verified reuse of `oem1.inf` (137-138), and exited 0 with no UAS copy, replacement or new OEM publication. The repeat's before and after inventories matched, as did the post-update and final reboot inventories. The per-driver Summary still used its generic copy/stage/bind wording on the repeat (112). |
| `xp-untick-r6` | Windows XP x86, WHPX. The seed installed UAS and copied the Basic `rdcuflpn.inf` to `CLASS` (seed-log 101, 111, confirmation 127). With `/nouas /nodrv:rdcuflpn`, the Summary and log showed Basic as unselected and UAS as planned for removal (change-log 104, 114, confirmation 127). The Basic copy and Selection disappeared. The installer kept `oem1.inf` because a device used it, logged that UAS was kept with recovery remaining (151-154), and exited 4. After reboot the UAS INF, CLASS copy, installed image, service, Selection and binding remained. RDC xHCI stayed started and the captured Windows USB inventory was unchanged. |
| `xp-uninstall-r6` | Windows XP x86, TCG. The seed planned the Basic copy and UAS install (seed-log 101, 111, confirmation 127), and UAS was bound after restart. The removal warning preceded unattended consent (change-log 43-48). Setup removed `oem0.inf` and `oem1.inf` (58-59), deleted the UAS image and service (62-63) and asked for a restart (exit 3). After restart the captured files, OEM INF publications, services, CLASS tree and ownership records contained no RDC remnants. Windows-supplied `usbd.sys` appeared during the seed install and kept its hash through uninstall, along with the inbox INF hashes. |
| `98se-uninstall-r6` | Stock Windows 98 SE, TCG. The seed Summary and log planned UAS and Bulk-Only storage copy, stage and bind, both IOS bridges, and the selected Realtek card reader stage (seed-log 165-182, confirmation 198). A bind retry started the xHCI root hub, then the installed boot showed both storage bindings and IOS children at problem 0. The Realtek CLASS subtree and its staging record were present. The removal warning preceded unattended consent (change-log 40-44). Setup deleted the UAS and Bulk-Only files, INFs and bridges and removed the Realtek path from `DevicePath` (288-294, 338-343). The uninstall exited 3. After restart the captured RDC files, INF publications, services, CLASS subtree and ownership records were absent, `DevicePath` matched stock, and the Windows USB inventory, including the `USBD.SYS` seen in the installed boot, was retained. The installed and result boots both wrote their end and power-off markers before guest shutdown stalled and the host ended QEMU. |
| `xp-recover-r6` | Windows XP x86, WHPX. The cut boot planned UAS copy, stage and bind before confirmation and copying (cut-log 110, 126, 135). The installer was suspended during the UAS row and the VM was cut at `E0 CUT UAS INTENT`. The rebooted disk showed a durable Intent and no completed UAS Selection. Before the next displayed plan, Setup logged recovery and removed the interrupted `oem1.inf` staging (resume-log 74-75, new UAS decision 119, confirmation 132). The new run republished `oem1.inf` and completed the row (146, 167). The following boot had the package image, a completed Selection with no Intent, and `FDUAS01` started on `rdcuas` with problem 0. |

The rig verified the pinned release manifest and staged the package
once in `medium/PKG`. Both boot command lines attached that directory
through the virtual FAT disk. For the cut, the rig's suspend helper
launched `E:\PKG\TOOLS\RDCUINST\RDCUINST.EXE`, as recorded in
`cut-log.txt` (line 5). The clean snapshot had no resident tools.
The cut log reports successful copies from the package root to
`C:\RDCUSB` (173-175). The installer compares each copy to its source
before reporting success. The rig stopped QEMU upon receiving the
cut marker, before guest shutdown.

The next boot's `resume-before-snap.txt` (10-12) recorded the hashes
below. For each tool, hashing a zero-filled buffer of the exact
length of its saved package file reproduced the full SHA-256. The
resident file names and lengths survived the cut. Their contents
read back as zeros, consistent with the tool data writes being lost
at the cut.

| Resident tool after the cut | Package bytes | SHA-256 of that many zero bytes |
|---|---|---|
| `RDCUINST.EXE` | 1015808 | `a16009432ec1c64eaf538167a07a31b8cbbdcbee4458ad1b8110915d839f3156` |
| `RDCUWIZ.EXE` | 1122304 | `b8a42f2e2f204dd64673e70042a4cea7b245954903e7271600eadaf18f475b4f` |
| `RDCUSCR.EXE` | 995328 | `b63322dc5218bc7fc550c5f71580715126c6862cd513aa7d163c047d5f2f03e9` |

The staging manifest, saved media and logged executable path identify
the cut build as the pinned x86 installer above. The reboot snapshot
measured the resident copies on the interrupted disk. The UAS Intent
survived. The resume invocation launched from the same package path
and copied all three tools again (resume-log 162-164). Their hashes in
`resume-after-snap.txt` and `result-snap.txt` match the saved package
files and release manifest. The reading covers recovery from this one
cut point, including repair of the resident tools.

The rig checks the host package manifest and evaluates the installer
outcome and guest state. Installer provenance was checked separately
by comparing each logged executable path and the available resident
tool hashes in the guest snapshots with the saved package media and
manifest. For the four catalog refusals, the verification used the
logged path and package hash. All three guest snapshots in each
refusal leg showed that the resident installer was absent.

The XP update's original and replacement `rdcuas.sys` SHA-256 values
were respectively
`3ec94a46731530549dbf0d6e99f49ab724ec4c40e541436542ac57427c1b4acf`
and
`6a212ccc43b2c89d1d6170fb6b107612ec78a7ee135bdd24e4027980ab4da027`.
Each uninstall captured a package-level warning before consent. The
per-driver removals were logged during execution. Both post-uninstall
snapshots retained the empty `Software\RdcUsb` and
`Software\RdcUsb\Class` registry containers.

On each x64 guest, the three input packages differed only in
`nt-x64/rdcuas.cat`. Windows 7 x64 booted with test signing confirmed
in all three legs. For each refusal the log named `rdcuas.cat` as
missing or unreadable (seed-log 20), before confirmation or product
writes, and the installer and serial log both gave exit 1. The before,
after and rebooted product inventories matched, with no UAS image,
local UAS copy or published target INF.

These readings used the earlier flat catalog path. Current packages carry
the catalog at `USBDRV/uas/nt-x64/rdcuas.cat`.

| x64 catalog leg | Observed result |
|---|---|
| `764-cat-present-r6` | Windows 7 x64, WHPX. With the signed catalog present, the Summary and log planned UAS copy, stage and bind (seed-log 102, confirmation 125). Setup published `oem3.inf` (138) and exited 3. After restart the installed image and completed Selection matched the package, and `FDUAS01` started on `rdcuas` with problem 0. |
| `764-cat-missing-r6` | Windows 7 x64, TCG. Missing catalog, with the logged pre-change refusal and equal inventories through reboot. |
| `764-cat-empty-r6` | Windows 7 x64, WHPX. Zero-byte catalog, with the same logged pre-change refusal and equal inventories through reboot. |
| `xp64-cat-present-r6` | Windows XP x64, TCG. With the signed catalog present, the Summary and log planned UAS copy, stage and bind (seed-log 97, confirmation 115). Setup published `oem1.inf` (128) and exited 3. After restart the installed image and completed Selection matched the package, and `FDUAS01` started on `rdcuas` with problem 0. |
| `xp64-cat-missing-r6` | Windows XP x64, TCG. Missing catalog, with the logged pre-change refusal and equal inventories through reboot. |
| `xp64-cat-empty-r6` | Windows XP x64, TCG. Zero-byte catalog, with the same logged pre-change refusal and equal inventories through reboot. |

## Windows 2000 OEM INF withdrawal

A single QEMU TCG reading on Windows 2000 SP4 (2000-uninstall-r10c)
used the combined r10c test package, built from installer source
34187462a5da14c2027459ee8571725c5594e960.
The pre-uninstall snapshot lists oem1.inf with the hash of the owned
rdcuas.inf and shows its Selection and Staged records. The uninstall
log records that SetupUninstallOEMInfA was unavailable, that oem1.inf
was removed, and that Setup exited 3 and asked for a restart.
The immediate and post-restart snapshots show oem1.inf and the UAS
records gone. The Windows USB files and services were retained.

## Windows 98 SE with NUSB 3.3

The `98se-nusb-kept` leg passed all 18 checks in a single QEMU TCG
emulator reading. Queue run
`wi1130-r9c.wi1130.wi1130-98se-nusb-kept-r9c` used the package
from commit `49949dfaa32735329fe27468b8f7369f9b40737e`. The
wizard captured Components and Summary in order, then the console
performed the install. Both previews showed the kept line without a
storage choice. The console exited 3 and the post-restart poll exited 0.

| Fixture node | Registry values in before-state and after-state |
|---|---|
| Bulk-Only parent `USB\VID_46F4&PID_0001\FDBOT01` | Service `usbstor.sys`, InfPath `usbstor.inf` |
| Bulk-Only disk `USBSTOR\DISK&VEN_QEMU&PROD_QEMU_HARDDISK&REV_2.5+\FDBOT01&0` | InfPath `usbntmap.inf`, PortDriver `usbmphlp.pdr` |

Both nodes were started with problem 0 before Setup on inbox UHCI
and after restart with the fixture on RDC xHCI. The RDC Bulk-Only files,
INFs and binding were absent, and the separate UAS device and its IOS
child started on `rdcuas.sys` and `rdcuasio.pdr`.

## Readings still owed

Both r10d TCG cut phases on the stock Windows Me base reached the
1050 s deadline after `E0 CUT launch` without cut proof, a cut-error
block, or POWEROFF. The r10c helper returned `COM1: 5` and its batch
sent cut-error and POWEROFF by 298 s. The helper had a 180 s
notification wait and was coded to exit on timeout.
In r10d the helper waited indefinitely after a verified cut. The
serial trail leaves the point at which reporting stopped unobserved.
The first `cut-end.png` shows an RDCUINST taskbar button without a
visible dialog. The retry screen shows a black screen and cursor, so
Setup's state is less clear. The first prime needed host termination
after POWEROFF. The retry prime switched off by itself.

The Windows 2000 recovery reading reached the cut marker and verified
durable Intent. On the stock Me base, the r10d update stopped during
E0 setup. The later r10d2 update and the r10d untick completed with the
ordinary Setup launch and batch serial reporting.
Both r12 Me attempts used the same FDSNAP binary, the r10d release
payload and fresh overlays. Both primes switched off. Both cuts again
stopped reporting at `E0 CUT launch` for about 1040 s, even with the
helper changed to stage proof and return on either result. Both initial
cut screenshots show the Add New Hardware Wizard before dismissal.
The final screens are black at 720 by 400, one with a text cursor.
Debugcon is empty. Those artifacts leave helper entry, suspension,
staging and return unobserved.
[Design record 0122](../design/0122-me-cut-report.md) now uses an
asynchronous launch and serial checkpoints for the next Me reading.

Task 11.30-R stays open. The Windows 98 SE owned-update and identical
repeat reading is owed pending the installer fix. Foreign-image
refusal and successful update withdrawal of unused UAS remain unread. The
other applicable combinations of owned update, untick, uninstall,
interruption recovery and storage bridge failure paths remain owed.

The remaining per-driver defaults, served-function cases and explicit
choices include Basic staging and binding where eligible, other Class
and Manufacturer choices, and external drivers with zip 2 present and
absent. The remaining system and front-end combinations include other
98 SE cases with coherent NUSB, ME, 2000, Vista, the other XP x64
and Windows 7 x64 cases, the rest of the applicable Windows 8/8.1/10
cases, and the older-system no-INF Basic choices on Windows 95 and NT
3.1-4.0.
Present and later-plugged devices and retention of Windows drivers
remain to be read in applicable combinations beyond those recorded here.

The x64 packages in these readings omitted EXTDRV. Question 1865's
external-driver catalog trust and INF membership decisions, including
the changed RTL8157 INF with and without confirmed test signing, remain
owed under
[design record 0002, section 9.7](../design/0002-installer-and-tree-adaptation.md#97-the-function-drivers-page-in-three-groups-and-the-external-drivers-offered-per-package-roadmap-tasks-119-and-1130-change-set-30).
