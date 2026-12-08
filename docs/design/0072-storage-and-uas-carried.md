# 0072 - The storage and UAS drivers carried, and the storage driver installed where NUSB is absent

**Status: Agreed under the maintainers' decision in roadmap question 2029.** The requested independent review checked and agreed the storage staging and UAS package rules against the installer and packaging code. Roadmap questions 1787 to 1792 and 1808 record the delegated choices (section 5). Task 11.30 describes the installer UAS path.

**Why.** A read-only review of the last batch found two tasks set back to unticked. Task 8.9: the family folders still carried the six INF-only packages of rdc-usb-class-drivers and the test set, while the storage front end `rdcumsc.sys`, which `scripts/build-class.ps1` builds, stayed outside the folders for want of its INF and pin integration. Task 11.21: the engine hardcoded `NUSB_HAVE_DRIVER` to 0 and changed no storage binding, so a clean Windows 98 SE without NUSB got no storage driver. Task 11.26's installer half (the UAS bridge row of `instPdr` and its staging, design record 0063, section 7) is already written and tested; what is missing is the build and the packaging of the UAS driver.

**Package check (design record 0002, section 9.1).** The class build can
produce UAS files independently of the installer's `INST_CARRIES_UAS`
declaration. The package carries the UAS files only when the installer build
carries the UAS part (`INST_CARRIES_UAS`, task 11.30). The base download check
verifies the staged contents against the same declaration.

**What it was written from.** This repository at the branch head: `scripts/build-class.ps1`, `scripts/make-packages.ps1`, `src/installer/rdcu_inst_eng.c`, `rdcu_inst_core.c`, `rdcu_inst_nusb.c` and `.h`, design records 0002 (sections 4.2, 7 and 9.1), 0012 (section 11) and 0063. rdc-usb-class-drivers at the pin `src/wdm/class.commit` names, read only: `scripts/build-msfe.ps1` (makes `rdcumsc.sys` x86 and amd64, and `rdcumsio.pdr`), `scripts/build-uasfe.ps1` (makes `rdcuas.sys` x86 and amd64, and `rdcuasio.pdr`), `src/basic/storage/rdcumsc.inf` and `rdcumsio.inf`, `src/basic/uas/rdcuas.inf` and `rdcuasio.inf`, and its `scripts/imports` lists.

## 1. What changes, and what stays

- **Changes.** `scripts/build-class.ps1` builds the UAS image `rdcuas.sys` (x86 and amd64) and the UAS port driver file `rdcuasio.pdr` by that repository's `build-uasfe.ps1`, and copies beside the storage and UAS images the INFs that repository carries, each with the build's DriverVer date where it carries the token. `scripts/make-packages.ps1` carries the storage front end's pair and bridge in `98-me\`, and carries the UAS driver and bridge in the folders of the systems each serves only when the installer build carries the UAS part (`INST_CARRIES_UAS`, task 11.30). The checks of design record 0012, section 11.4 hold the carried files. The engine's `NUSB_HAVE_DRIVER` stops being a constant: it is 1 where the package carries the storage front end's INF and image, read at the package check, and the storage row, the box and the switch take it. Where the outcome is cleanly absent and the package carries the driver, the installer stages the storage front end; where NUSB's storage is coherent it is kept and this project's driver is left for the box's migration; an unknown or inconsistent install is left untouched and said so.
- **Stays.** NUSB's files are never carried, copied, bound, replaced or removed (design record 0002, section 7). The 98/ME bridges and their transaction (`instPdr`, `rdcu_inst_pdr.c`) are unchanged: they already stage `rdcumsio.pdr`/`rdcumsio.inf` and `rdcuasio.pdr`/`rdcuasio.inf` when the family folder carries both (design record 0063). The migration itself, the mode remembered, drift and both orders are release 2 (design record 0002, section 7.8; tasks 11.23 to 11.25) and are not written here. The installer's UAS driver of task 11.30 (`rdcuuas` in the arrived code, to become `rdcuas`) is not changed here.

## 2. The packaging

### 2.1 What `scripts/build-class.ps1` makes (question 1787)

The [earlier function-driver pin `39f5a0cf`](../testing/function-driver-pin-770293e6.md#earlier-release-1-pin)
supersedes the description of `rdcumsc.inf` below. Its template now carries
`DriverVer=@DRIVERVER_DATE@,0.1.0.0`. The class build stages it with the cut
date, copying the already-stamped INF when the function-driver build
supplies the storage receipt.

The storage front end already builds `rdcumsc.sys` (x86 and amd64) and `rdcumsio.pdr` (x86) into `out\class\msc`, each beside its import list. It now also copies the two INFs beside them: `rdcumsc.inf`, which carries no `DriverVer` line, copied as it is; `rdcumsio.inf`, whose `DriverVer` carries the token, written with the build's DriverVer date (`driverver.ps1`). The UAS driver is built the same way into `out\basic\uas`: `rdcuas.sys` (x86 and amd64) with `rdcuas.imports` and `rdcuas.amd64.imports`, `rdcuasio.pdr` (x86), and the INFs `rdcuas.inf` and `rdcuasio.inf` written with the date. A pin without the UAS script builds no UAS driver and says so, as the storage front end already does for its script. The INFs are read from the pinned rdc-usb-function-drivers checkout and written beside their images, as the webcam driver's INF is. Design record 0144 describes the UAS build paths. The pin's storage front end also serves Windows 95 under WINWDM.386; Windows 95's carry is design record 0071's (task 16.3), not this branch's.

### 2.2 Where each file goes in the family folders (question 1788)

From 0.1.5.0 the table below is the download's layout again (maintainers: "I would like the UAS driver, instead of being placed in USBDRV in the release, to be placed together with the HCD folders."): the UAS driver, its 98 SE and ME bridge and the pinned amd64 catalog `rdcuas.cat` are in `98-me\`, `nt-x86\` and `nt-x64\` beside `rdcuxhci.inf`, as Q2 (a) below first had it, and the download has no `USBDRV\uas\`. From 0.1.1.0 to 0.1.4.0, design record 0012, section 11.3 had them in `USBDRV\uas\<family>\`. The Bulk-Only set stays flat in `98-me\`. Section 2.4 says what the return changes and what it keeps.

The package carries the UAS files only when the installer build carries the UAS part (`INST_CARRIES_UAS`, task 11.30).

| File | `98-me\` | `nt-x86\` | `nt-x64\` | Serves |
|---|---|---|---|---|
| `rdcumsc.sys` | Yes (x86) | - | - | 98 first edition and 98 SE where task 11.21 finds no storage driver |
| `rdcumsc.inf` | Yes | - | - | the same |
| `rdcumsio.pdr` | Yes | - | - | the storage bridge (design record 0063) |
| `rdcumsio.inf` | Yes | - | - | the same |
| `rdcuas.sys` | Yes (x86) | Yes (x86) | Yes (amd64) | 98 SE, ME, 2000 to 7 |
| `rdcuas.inf` | Yes | Yes | Yes | the same |
| `rdcuasio.pdr` | Yes | - | - | the UAS bridge |
| `rdcuasio.inf` | Yes | - | - | the same |

The storage front end is x86 alone and 98 SE's alone (design record 0012, section 11.3); the amd64 image that `build-msfe.ps1` makes for the four-toolchains' rule is carried in no folder. The UAS driver is one x86 image for `98-me\` and `nt-x86\` and the amd64 build for `nt-x64\`, as `rdcuxhci.sys` is.

### 2.3 The checks

The function-driver pin `39f5a0cf` supersedes the date exception below.
`scripts/check-driverver.ps1` checks the staged `rdcumsc.inf` against the
same cut date as the other packaged INFs.

Each carried file is held to the checks design record 0012, section 11.4 names: the 8.3 name, no name twice in a folder (against this repository's files and the other class files), each INF's `[SourceDisksFiles]` file present in its folder (`rdcumsc.sys`, `RDCUMSIO.PDR`, `rdcuas.sys`, `RDCUASIO.PDR`), each image the build's bytes compared after the copy, the INF's SPDX and copyright lines kept, and the import check against the lists copied from rdc-usb-class-drivers' checkout. The INFs already carry their `DriverVer` date from `scripts/build-class.ps1`, so the packaging's `Set-DriverVerDate` pass over the checkout's INFs (which the INF-only packages use) is not applied to them; `scripts/check-driverver.ps1` holds them to the one date. `rdcumsc.inf` has no `DriverVer` and is not held to a date.

### 2.4 The UAS set in the family folders again (amendment)

**What changes.** The download only. `scripts/make-packages.ps1` stages the UAS rows in the family folders and holds the staged tree to them: a UAS file anywhere else, `USBDRV\uas\` included, stops the packaging and the download check ("unexpected UAS part file"), and `scripts/verify-downloads.py` takes the layout from the archive's version: from 0.1.5.0 it requires all nine UAS files in the family folders and refuses a UAS file anywhere else, while the 0.1.1.0 to 0.1.4.0 downloads keep `USBDRV\uas\` and, read by version without a scope, are taken in the 98-up scope their recorded inventories show (only those four versions). The function-driver inventory `scripts/class-release-files.sha256` gives the nine pinned UAS files their family-folder destinations, and its download check maps `uas/<family>/` of the pinned release there. The trust digest `FN_TRUST_UAS_CAT_SHA256` is held to `nt-x64/rdcuas.cat`. Setup reads the set from the family folder: its package table keeps `USBDRV\uas\<family>\` for each file, and `inst_pkg_src_rel` (`rdcu_inst_core.c`) gives the download path, `<family>\<file>`, wherever Setup opens a package file.

**What stays.** Everything Setup writes. The table's `USBDRV\uas\<family>\` names remain the install folder's names: on 98 SE and ME the selected set is copied to the shared `USBDRV\98-ME\` folder under the install folder, journaled in its offer list and put on `DevicePath` as before; the manual Have Disk copy still goes to `USBDRV\uas\<family>\` under the install folder, as the maintainers decided; on 2000 to 10 the local copy holds `rdcuas.inf`, `rdcuas.sys` and `rdcuas.cat` at its root, as it did. A system set up from a 0.1.4.0 download therefore has the same local files, journals, staged INFs and `DevicePath` entries an update from a 0.1.5.0 download expects, and the update and the uninstall take the same paths. The pinned bytes and signatures are unchanged, and the shared certificate stays at `USBDRV\rdc-usb-function-drivers.cer` beside the other signed sets.

**What was checked for the shared folders.**

- Names: no UAS file has the name of another file of its family folder (`98-me\`: `rdcuxhci`, `rdcuehci`, `rdcumsc`, `rdcumsio`, `RDCUMSBT.TXT`; `nt-x86\`: `rdcuxhci`, `rdcuhlpr`, `rdcuehci`, `rdcuflpn`; `nt-x64\`: `rdcuxhci`, `rdcuflpn`, `rdcutest.cer`), which `tests/host/test_parts.c` holds against the whole package table.
- Two signers in `nt-x64\`: Windows ties a catalog to an INF by that INF's own `CatalogFile` key (`rdcuas.inf` names `rdcuas.cat` by `CatalogFile.NTamd64`, `rdcuxhci.inf` names `rdcuxhci.cat`) and checks each driver package's signature on its own, so a folder holding the packages of two signers is two packages; Setup's own local copy on 2000 to 10 already held both catalogs at its root in 0.1.4.0. Have Disk on `nt-x64\` lists the models of every INF of the folder that match the device: for a UAS device only `rdcuas.inf` (`USB\Class_08&SubClass_06&Prot_62`), for a USB 3 controller only `rdcuxhci.inf`. The test signing (`scripts/sign-test.ps1`), which makes and signs a catalog for every INF of `nt-x64\` and signs every image there, now leaves the pinned set out of its plan; without that it would re-sign `rdcuas.sys` and rebuild `rdcuas.cat` under this repository's key. It reserves the UAS set's three paths in every plan, refuses a UAS file anywhere in its walk but the three (a copy left in `USBDRV\uas\nt-x64\` included), requires the three inventory rows of a pinned release whose package carries UAS or holds any of the set, holds such a package to all three pinned files, refuses another INF of the folder that names `rdcuas.cat` or covers a pinned file, and checks the pinned bytes again after signing. `scripts/fill-sign-win.py` refuses a copy of the release signing script that does not hold its preservation guard verbatim (the relocated `$protectedFdPath` line, `Confirm-PreservedFd` and its two call lines, each once and whole on its line), names a UAS file outside the pattern, or lists a protected file in its `$images` or `$catalogs` (names read without case, catalog members resolved in their folder); the copy is the maintainers' own, so this guards against drift. The authoritative check is `--check-signed`, which the release cut runs on the signed download as its signed-fd-check step: the release record and the recorded gates of a signed cut need its PASS.
- 98 SE and ME: `rdcumsc.inf` matches protocols 50, 00 and 01, `rdcuas.inf` protocol 62 alone, and their bridges match different child ids (`RDCUMS\` and `RDCUUAS\`), so no device finds both in one folder. The bus gives a storage interface one transport and presents only that transport's class ids (rdc-usb-core `xhci_xport.c`, `XhciXportId`: the class, subclass and protocol, then the class and subclass, then the class), so a drive offering both forms and presented as UAS shows `Prot_62` and no `Prot_50`, as 0.1.4.0 relied on. An INF Windows installs is copied to its INF folder in any case.
- Uninstall: unchanged, since the install folder is unchanged; Setup never writes to or removes from the extracted download.

**How it is tested.** `tests/host/test_parts.c` (`uas_download_layout`) and `tests/host/test_ext_eng.c` (`test_uas_download_layout`, and the package fixtures and the signed x64 UAS cases with the set in the family folder) fail on the parent. `tests/test-checks.ps1` adds a staged tree with the set left in `USBDRV\uas\98-me\`, refused, and the test signing of a package whose `nt-x64\` holds the pinned set, left out of the plan and refused when changed. The test signing cases also cover another INF naming the pinned catalog or covering the pinned image, an inventory without the catalog row and a UAS package without the set. `tests/test-release-cut.py` reads a 0.1.4.0 download with `USBDRV/uas/` and refuses a 0.1.5.0 download that lacks a UAS file or holds one elsewhere; `tests/test-cut-run.py` refuses a signing script copy with the earlier pattern or a listed UAS file, and a signed download with a changed, missing or misplaced UAS file. `tests/test-boot-package.py`, the guest packager `tests/guests/installer/make_pkg.py` and the guest rigs that read a candidate package (fdset, power, stress, treefreeze, x98sim) follow the layout; x98sim reads an earlier package's `USBDRV/uas/` too, and the rigs' readings of installed systems and of earlier downloads keep their paths.

### 2.5 The storage set of Windows 95 and NT 3.1 to 4.0 beside the controller drivers (amendment)

**Why.** Roadmap task 18.7 (maintainers: "yes add to roadmap for next release") asks for the UAS driver of Windows 95 and NT 3.1 to 4.0 to sit beside the controller drivers in `95\` and `nt3-4\`, as 0.1.5.0 placed it in `98-me\`, `nt-x86\` and `nt-x64\` (section 2.4). On these two systems the UAS driver is the storage front end `rdcumsc.sys` itself: rdc-usb-function-drivers' record 0057 (a decision of the maintainers, who preferred it to giving `rdcuas.sys` the two upper sides) runs a drive the bus presents as UAS through the UAS engine inside `rdcumsc.sys`, and runs it through Bulk-Only where the engine cannot open it. Up to 0.1.5.0 that set was in `USBDRV\storage\95\` and `USBDRV\storage\nt3-4\` (design record 0071).

**What changes.** The download only. The package table's fourth and fifth paths for `rdcumscw.inf` and `rdcumsc.sys`, and the fourth for `rdcumsiw.inf` and `rdcumsio.pdr`, name the family folder (`rdcumscw.inf` in place of `USBDRV\storage\95\rdcumscw.inf`, and so on), so `scripts/make-packages.ps1`, which places each older-systems file where the table says (`Get-OlderPlaces`), puts the four files in `95\` and the two in `nt3-4\`, and the Windows 95 and NT routes, which find every package file through the same table (`rel95` in `rdcu_inst_w95w.c`, `pkg_path` in `rdcu_inst_ntw.c`), read them there. The set rule of design record 0071 (question 1807: all four or none on Windows 95) and every other packaging check stand unchanged, and the download check (`Test-NormalTree` in `scripts/make-packages.ps1`, which reads the staged package again) holds the set at its new place too: whole or absent in `95\` (its four files) and in `nt3-4\` (the INF and the image), the port driver pair not in `nt3-4\`, no member in a folder below either, the set's own INFs (`rdcumscw.inf`, `rdcumsiw.inf`) nowhere else in the package, and nothing in `USBDRV\storage\95\` or `USBDRV\storage\nt3-4\`; and the release download's verifier (`check_storage_layout` in `scripts/verify-downloads.py`) holds the same in the archive from 0.1.6.0 on, reading a 0.1.5.0 download in either layout, never both, each whole, and refusing the two INF names outside the layout it reads in any download (only the 0.1.5.0 inventory among the published ones names them, in `USBDRV\storage\95\` and `USBDRV\storage\nt3-4\`); the packaging's fallback without the installer's source already put these files in `95\` and `nt3-4\`. No file of the set has the name of another file of those folders.

**What stays.** Everything Setup writes and the bytes: on Windows 95 the INFs in `INF\OTHER`, the image in `SYSTEM32\DRIVERS` and the port driver file in `SYSTEM\IOSUBSYS`; on NT the image, its keys and the copy of `rdcumscw.inf` that the NT route's INF step (`NTI_ST_INFS` in `rdcu_inst_ntw.c`, which finds the package's INF through the same table) keeps in the install folder and records for removal. Each installed file keeps its installed place and name. An update of a 0.1.5.0 installation reads the incoming INF and image from the new download's `95\` or `nt3-4\` and writes them to the same installed places, and the uninstall works from those installed places and the recorded state, not from the download's paths, so both leave the same installed layout as before. `USBDRV\storage\98-me\` (the Realtek readers' INF and its copy of the image) is unchanged. No `rdcuas.sys` is carried for Windows 95 or NT 3.1 to 4.0.

**How it is tested.** `tests/host/test_parts.c` (`pkg_rows`) holds the six older-systems paths of the set (four in `95\`, two in `nt3-4\`) to the family folders and the other families' columns as they were, and fails on the parent. `tests/test-checks.ps1` packages a fixture with the real table and finds the four files in `95\`, the two in `nt3-4\` and no `USBDRV\storage\95\` or `USBDRV\storage\nt3-4\`; its download check then refuses a storage file put back in `USBDRV\storage\95\`, the whole set moved into a folder below `95\` or below `nt3-4\` or its four Windows 95 files moved to `backup\95\`, and a set made partial after staging (`95\rdcumsiw.inf` without `rdcumsio.pdr`); `tests/test-boot-package.py` (`test_storage_layout`) holds the verifier to both layouts and refuses a partial set, the port driver pair in `nt3-4/`, a set below `95/`, the earlier places in a 0.1.6.0 download and the new ones in a published download read without a version. The guest installer legs read the package as staged (`tests/guests/installer/inst_w95.py` and `inst_ntw.py` copy `95\` and `nt3-4\` whole), and rdc-usb-function-drivers' UAS readings of task 18.7 install through Setup from such a package.

## 3. The engine (task 11.21, release 1)

### 3.1 `NUSB_HAVE_DRIVER` from the package (question 1789)

The constant `NUSB_HAVE_DRIVER` (0) is replaced by a value read at the package check: 1 where the running family folder holds both `rdcumsc.inf` and `rdcumsc.sys` (`pkg_path`, which is `instPkgFiles`-based and so 0 outside 98 SE), else 0. It is read before any change, with the rest of the package check, and passed to `inst_nusb_note`, `inst_nusb_short` and `inst_nusb_box`, which already take the `haveDriver` parameter and are held by `test_nusb` for both values. On NT it is 0: the storage driver is not for those systems.

### 3.2 The storage front end staged where NUSB is absent (question 1790)

Where the outcome is cleanly absent and the package carries the driver, the installer stages the storage front end: `rdcumsc.sys` to `SYSTEM32\DRIVERS` and `rdcumsc.inf` to the INF folder, so that a Bulk-Only device plugged in later is bound by the hardware wizard through `rdcumsc.inf`, whose `[DestinationDirs]` copies the image, and its child `RDCUMS\GenDisk` is bound by the already-staged `rdcumsio.inf` (design record 0063). The front end is staged by the install run's own copy (`own_put`), beside the bridges, and the uninstall removes both by name with the `.PNF` beside the INF, as it removes the bridges. The pair is never in the package copy (`package_files` skips it), so no DevicePath names `rdcumsc.inf` before the bridge is in place; the install copies it from the package only after the bridge is staged, so a failure at the copy's recording, the upgrade or the bridge leaves nothing published. Where the outcome is coherent or NUSB's storage left by its own uninstall, the front end is not staged and NUSB's storage keeps the drives; where the outcome is unknown or inconsistent, nothing is staged and nothing of storage is changed. A device bound to the staged front end reads as this project's own (`rdcumsc.sys` through `rdcumsc.inf`, its child `rdcumsio.pdr` through `rdcumsio.inf`; design record 0002, section 7.8.1), and a system whose only storage binding is that reads cleanly absent (roadmap question 1808), so an update or repair stages the front end again; a mix of NUSB's binding and this project's reads unknown or inconsistent, as before. The order and the uninstall are held by a host suite over the same file operations as the bridges'.

### 3.3 The box and the switches (question 1791)

Question 2037 supersedes the complete-NUSB release 1 choice below. The
supported and coherent outcome shows the information line and keeps
NUSB storage in service. The choice to move drives belongs to release 2.
See design record 0002, "Release 1 storage display on Windows 98 SE".

`inst_eng_stor_state`, the window's storage box, now takes its offered and first state from `inst_nusb_box` with the package's `haveDriver`: cleanly absent, offered and ticked; coherent or NUSB's storage left by its own uninstall, offered and unticked; unknown or inconsistent, not offered until the list is confirmed (which the confirmation element of release 2 unlocks). The user's choice goes through `inst_eng_stor_choose` and is said in the log and the Summary: a tick over NUSB's storage is the migration of task 11.25, not made in release 1; a tick over cleanly absent installs the front end as section 3.2. The console's question and the plan take the same box and say what a tick does. `/storage` and `/nostorage`, already parsed and refused, are refused only where the package has no driver; where it has one they are accepted as the explicit request of design record 0002, section 7.8.5, and the run says what each asks for, no binding changing in release 1. `/storage` on an unknown install that cannot be confirmed stays refused before any change.

### 3.4 What is said

The log keeps every input and the outcome's line (design record 0002, section 7.7), and adds the package's carrying the driver, the front end's staging or its being left, and every decision before any change. The Summary's storage line and the note say the same in `inst_nusb_note`'s and `inst_nusb_short`'s words, now with `haveDriver` true where the package carries it, and each takes the run's whole decision, the USB drivers' inclusion among it. The Steps-page advice is shown only where the front end was not staged and says the RDC storage driver was not installed where the package carries it.

## 4. How it is tested

- **Host.** `tests/host/test_nusb.c`: the classifier's box and texts with `haveDriver` 1, which the existing cases already cover for both values; read from `rdcu_inst_eng.c` that the engine's `nusbHaveDriver` is read from the package's two files before any change and passed to the box and the texts, and that the front end's staging and its uninstall name the two files and the INF's `.PNF` and go through the same operations as the bridges. `tests/host/test_cls.c` and `test_pdr.c`: unchanged, since the bridges are not changed. `tests/test-checks.ps1` checks that the storage files are carried, that built UAS files are absent with a disabled declaration, and that all eight UAS paths are staged with an enabled declaration. Removing the amd64 build output stops staging, and removing a staged UAS file stops a download-only run. `tests/test-boot-package.py` checks that the download paths reject an unexpected UAS file and that the guest packager refuses `--uas` with a disabled declaration and stages the UAS files with an enabled declaration.
- **Build.** `scripts/build-class.ps1` at the pin (the UAS image and port driver file, the four INFs dated), `scripts/make-packages.ps1` (the files in their folders and no others), and `scripts/check-imports.ps1` over `out\class`. The whole build is the batch's.
- **Guests.** In the single [`98se-uas-r4` emulator reading](../testing/installer-function-drivers-emulator.md) on stock Windows 98 SE, the installer logged NUSB cleanly absent and staged the storage front end. After restart, the Bulk-Only fixture bound to `rdcumsc.sys` and its IOS disk child through `rdcumsio.inf` and `rdcumsio.pdr`, both at problem 0. The [Windows 98 SE NUSB matrix](../testing/nusb-matrix-98se.md) records the emulated stick cases for task 11.27. A physical stick and the UAS drive letter remain unread in `98se-uas-r4`. The migration, its record and drift are release 2 (design record 0002, section 7.8).

## 5. Questions

An independent review checked and agreed this design, including the delegated choices below (roadmap question 2029).

- **Q1 (1787). How the INFs reach `out\class\`.** (a) `scripts/build-class.ps1` reads them from the pinned checkout and writes them beside the images, dated with the build's DriverVer date, as it does the webcam driver's INF. (b) `scripts/make-packages.ps1` reads them from the checkout and dates them there. Recommended: (a): the build makes every class file at one place, and the packaging then treats the storage and UAS drivers as it treats the webcam driver.
- **Q2 (1788). Where the UAS driver goes.** (a) `rdcuas.sys` and `rdcuas.inf` in `98-me\`, `nt-x86\` and `nt-x64\` (the amd64 image in `nt-x64\`), and the bridge `rdcuasio.pdr`/`rdcuasio.inf` in `98-me\` alone, as design record 0012, section 11.3's table and design record 0063, section 7 have it. (b) The driver in `98-me\` alone until task 11.30 installs it. Recommended: (a): the folders are where the driver serves, whatever the installer does with them yet.
- **Q3 (1789). `NUSB_HAVE_DRIVER`.** (a) Read at the package check from the family folder's carrying `rdcumsc.inf` and `rdcumsc.sys`, 0 elsewhere. (b) A build-time constant flipped by the packaging. Recommended: (a): one engine reads any package, as design record 0002, section 7.8.4 says ("`NUSB_HAVE_DRIVER` becomes the package's carrying it").
- **Q4 (1790). Where the front end goes where NUSB is absent.** (a) `rdcumsc.sys` to `SYSTEM32\DRIVERS` and `rdcumsc.inf` to the INF folder, so the wizard binds a device through it on the first plug, and the uninstall removes both by name with the INF's `.PNF`. (b) The pair only on the install folder's DevicePath. Recommended: (a): the INF is where the device installer searches on its own, and the image where its `[DestinationDirs]` puts it.
- **Q5 (1791). The box and switches.** (a) The storage box takes its state from `inst_nusb_box` with the package's `haveDriver`, and `/storage`/`/nostorage` are refused only where the package has no driver. (b) The row stays a report until release 2. Recommended: (a): the rule of task 11.21 asks the migration to be offered as an explicit choice, and the box and switches already exist.
- **Q6 (1792). The UAS name.** (a) The package carries the files under rdc-usb-class-drivers' names (`rdcuas`, `rdcuasio`), and the installer's arrived `rdcuuas` naming stays until task 11.30 renames it. (b) The package carries both names. Recommended: (a): one name, the class pin's, and the arrived path is one branch's rework, not this one's.

Q5's complete-NUSB recommendation is historical. Question 2037 sets
the release 1 display described in section 3.3.

Task 11.30(a) renames the installer UAS path in `rdcu_inst_core.c`, `rdcu_inst_core.h`, `rdcu_inst_eng.c`, `rdcu_inst_parts.c`, `rdcu_inst_parts.h` and `rdcuwiz.c`, with the installer readme, Tree names, host suites and installation guide following it: the files are `rdcuas.inf` and `rdcuas.sys`, and the service is `rdcuas`, as rdc-usb-function-drivers at commit `6dd749aa` declares. No release installed `rdcuuas`, so no compatibility path is added. At that rename-only pin, the INF has no CatalogFile line; `scripts/sign-test.ps1` makes no catalog for an INF that names none, and the package rows carry only the INF and image. The rename-only installer therefore had no UAS catalog row or x64 catalog requirement. The packaging check separately rejects an amd64 image INF without a catalog declaration; resolving that declaration is outside this rename. The bridge child ids `RDCUUAS\IosDisk` and `RDCUUAS\IosCdRom` and the second `instPdr` row stay unchanged. Host checks hold the package names in all three family folders and the service predicate.

Task 11.30 enables UAS carriage with the later class pin. All three
family folders carry the same INF: Setup checks the models selected for
that family, and checks the image architecture separately. Every carried
amd64 UAS package needs a nonempty rdcuas.cat beside its INF, even when
the INF has no decorated catalog declaration. If the INF declares
CatalogFile.NTamd64, it must name rdcuas.cat. The signing step makes it
from the INF and image. On 98 SE and ME
the package check also requires both UAS bridge files.

The pinned image has no version resource. Identical package bytes
satisfy the image check. Other bytes can be replaced if their hash
matches a completed owned UAS selection or the 9x placement record.
Force leaves this ownership check in effect. Setup logs the refusal of
an unversioned image whose ownership it cannot verify. On NT the stale-file
replacement queues the verified image at restart when needed. On
98 SE and ME the resident-file path handles replacements, and a
WININIT.INI source is checked against the package by bytes. An
already-bound 9x device with a current or owned older image can keep
its binding. Keep the previous image hash with the completed
selection while the replacement is pending. Reuse requires the recorded
CLASS INF and image to match their recorded hashes as well as the
package. The pre-install Summary makes staging and binding conditional
on replacing or queuing a stale image. If neither succeeds, Setup
reports that it kept the image. A failed
UAS parent recovery keeps its bridge out.

Recovery can change files or journal values before planning. The
first-wait refusals describe why Setup stopped, and the final outcome
accounts for recovery. Explicit choices to leave out a row are
accepted when its recovery is blocked. Realtek retirement retains the
record across an unreadable old file so a later run can retry; a
readable mismatch leaves the files in place and clears the record.

Read the pinned INF for the x86 and amd64 package checks, with and
without the amd64 catalog. Exercise current and older owned UAS
bytes, foreign bytes, and queued replacement in both system families.

The one-date rule above is superseded for Windows release packaging by
design record 0113. The storage and UAS INFs preserve the pinned
function-driver release's bytes and DriverVer.
