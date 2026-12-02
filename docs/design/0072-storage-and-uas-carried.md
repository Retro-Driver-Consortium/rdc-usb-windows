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

For release 1, design record 0012, section 11.3 moves the UAS driver, bridge and amd64 catalog to `USBDRV\uas\<family>\`. The Bulk-Only set stays flat in `98-me\`. The table below records the earlier layout.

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
