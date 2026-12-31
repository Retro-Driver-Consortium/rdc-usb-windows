# scripts

Build, check and packaging scripts. They run under Windows PowerShell 5.1 and need git on the path; their Python checks need Python 3 (`RDCU_PYTHON`, else `python`), with the standard library alone.

## The build

`build-all.cmd` is the one command: it runs `build.ps1`, which runs, in order, and stops at the first failure with a non-zero exit (with `-Jobs N` the steps that do not depend on one another run at the same time and the log and exit code are the same: `scripts\stepsched.ps1`, and `docs\build-and-test.md`, "Steps on several processes"):

1. the checks' self-tests, `tests\test-checks.ps1` (left out with `-SkipSelfTests`, which the self-tests use on their scratch trees; a build that skips them prints a warning first and ends `BUILD PASSED, SELF-TESTS SKIPPED`, never a bare `BUILD PASSED`);
2. the text check, the lists check and lint (`check-lists.ps1`), the suites check (`check-suites.py`), the source DriverVer and release version checks and, for `-ReleaseScope full` only, the F6 check (`check-f6-oem.py`);
3. the arrival snapshot evidence, installer guard and live manifest checks;
4. the platform and settings checks, then rdc-usb-core's host tests;
5. each folder's build, `src\vxd`, `src\wdm`, `src\installer`, `src\bootconv` and `src\tree`, each with its own toolchain (roadmap task 0.1), then the test driver where present, the pinned class drivers, RDCUQUAL and packages and base downloads;
6. the import check, over what the builds put in `out\`.
7. the names check, over what the builds put in `out\` and the INFs and `.def` files of the connection manager's parts and of USB4 networking.
8. the path check, over the images under `out\`.
9. the key check, over the tracked files and those not yet added, everything under `out\` and the `.log` files under `obj\`.

For a release 1 cut, run `scripts\build-all.cmd -CoreDir <core-checkout> -ReleaseScope noboot`
from the repository root. `build.ps1` builds both flavours of `RDCUPFW.VXD`
through `build-vxd.ps1` and, when the commit pinned by `src\wdm\core.commit`
contains `rdcuqual\hardware-testing.md`, builds `RDCUQUAL.EXE` with the core's
`scripts\build-rdcuqual.ps1`. The program is written to
`out\rdcuqual-build\rdcuqual\rdcuqual.exe` under the selected core.
`make-packages.ps1` puts that program, the guide as `RDCUQUAL.TXT` and the
pinned commit's `rdcuqual/QUALREP.BAT` (written with CRLF line ends) in
`tools\rdcuqual`; a pin that holds the guide but not a non-empty `QUALREP.BAT`
stops the packaging.
RDCUQUAL uses `RDCU_WATCOM`, then `WATCOM`, then the Windows tree's
`tools\watcom` if present, and otherwise the core script's kit detection.
If the pin contains the guide, the core checkout must contain both the guide
and its build script. A missing required guide or builder, or a failed binary
build, stops the build before packaging (design record 0099). The build
creates the package and base download for each flavour.

`src\wdm`'s build, `build-wdm.ps1`, makes `rdcuxhci.sys` for x86 and amd64 and, after each x86 flavour, the x86 helper `rdcuhlpr.sys` from `src\wdm\hlpr` with WDK 7.1's `WXP` environment, held to that toolchain by `check-helper-build.ps1`; each package folder `out\wdm\<arch>\<flavour>\` is checked to hold every file its INF's `[SourceDisksFiles]` names. Before publishing an image, `check-build-warnings.ps1` requires zero compiler or linker warnings for xHCI, the connection manager and both USB4 networking miniports. The core's files come by the one staging every build here takes them by (`common.psm1`, `Get-CoreStageFiles`; design record 0018, section 3): from the core's checkout, the C files and headers of its `src\xhci` and `src\include`, staged flat, with duplicate names refused. Its `-CoreDir` is the core's checkout, its root, else `RDCU_CORE_ROOT`, else `..\rdc-usb-core` (`Resolve-CoreRoot`), and so for `build-installer.ps1`, `build-tree.ps1` and `tests\run-host-tests.ps1`. `build.ps1 -CoreDir <dir>`, or the environment variable `RDCU_CORE_ROOT`, names the same checkout's root for the settings check and the builds, as from a worktree whose sibling folder is not the core; `RDCU_CORE_DIR` is retired (question 720).

The builds written are `src\wdm`'s (`build-wdm.ps1`, and `build-ehci.ps1` for `src\wdm\ehci` and `build-usbd.ps1` for `src\wdm\usbd`), `src\vxd`'s (`build-vxd.ps1`) and, for `tests\ntwdm`'s test driver and program, `build-ntwdm.ps1`, which `build.ps1` runs where that folder holds them. For a folder listed by the build that lacks a build step, only a folder holding nothing but its README passes. What a folder holds is read from the disk, hidden files included, not from git's list, so a file `.gitignore` or `.git\info\exclude` hides still stops it; only what is under an output folder (`obj`, `objchk`, `objfre`, `out`) is not counted.

`build-rdcunet-nt.ps1` builds the NT NDIS 3.0 miniport, rdcunet.sys. Use `-LookupOnly` to build the x86 object for `check-rdcunet-nt-exports.py`.

`build-ntboot.ps1 -Winwdm <flat folder of the package's nt3-4\ files> -Out <folder> [-ProviderSet Full|Ehci|Xhci]` builds `src\ntboot`, `rdcuboot.sys`, the NT 3.1 to 4.0 driver disk's boot piece under rdc-winwdm (design record 0068). It builds and runs the key list generator from the installer's INF reader, generates the resource script from that folder's hosted images and key list, then builds the piece with MSVC 6.0 and the NT 4.0 DDK; a warning fails the build. Its kits are `RDCU_MSVC6` and `RDCU_NT4DDK` (or `-Msvc`, `-Ddk`). The output holds `rdcuboot.sys`, `txtsetup.oem`, `rdcuboot.tag` and `rdcukeys.txt`. When assembling BOOT, `make-packages.ps1` builds all three provider sets per flavour from privately staged images and INFs (the package's `nt3-4\` and its `USBDRV\<class>\nt3-4\` files, flat). Full is the standalone default and serves installed conversion. Each Setup set carries its named controller, storage and USB HID support with keys generated for that set.

`check-ntboot.py` holds the boot piece's import list to NT 3.1, 3.5, 3.51 and 4.0 SP1's kernel exports in `docs/gap-analysis/usbnt-exports.csv`, and checks `txtsetup.oem` and `rdcuboot.reg`. `--built <built-folder> --winwdm <package-winwdm-folder>` also checks the built piece's imports, resources and key list against that folder. `--disk <disk-folder>` checks the disk. Both check that the provider's resource section is non-discardable and nonpaged. `--self-test` checks altered inputs.

`check-f6-oem.py` holds the two F6 `txtsetup.oem` files (`src\wdm\txtsetup.oem`, `src\wdm\txtsetup-amd64.oem`) to the import copies and Start declarations xHCI98's "files from CD" option fixes its issues 10 and 16: the default option is the one that carries usbd.sys, hidclass.sys and hidparse.sys on disk d2, usbstor.sys beside them, each on a `driver` line of the exact `d2, file, service` triple, with `[Config.usbd]`, `[Config.hidclass]` and `[Config.hidparse]` each `Start 3`, and `d2` declared with tag `\usbd.sy_` and root directory `\`; the other option and the 64-bit file's single option keep the limitation and carry none. `--package <folder or zip>` checks a package or download (question 2259, task 8.14): `nt-x86\txtsetup.oem` and `nt-x64\txtsetup.oem` present and equal to the two templates (`--root` names the source tree), ASCII with CRLF, the 32-bit default `RDCUXW2K` and the 64-bit `RDCUXHCI`, the `[Disks]` d1 tag file and every d1 file beside each, the effective AMD64 catalog `nt-x64\rdcuxhci.cat` and a nonempty `nt-x64\rdcutest.cer` by default, and no other `txtsetup.oem`, no `USBD.SY_`, `HIDCLASS.SY_`, `HIDPARSE.SY_` or `USBSTOR.SY_`, no image and no `rdcuboot` file (with `--release-scope full`, the `BOOT` tree's own are allowed). For pre-signing kits, pass `--allow-unsigned` to allow an absent certificate and report a missing catalog as a note when the certificate is absent. `make-packages.ps1` runs it on each base download tree before the zip is written, and `verify-downloads.py` runs its checks on every download from 0.1.9.0 on. `--version <version>` with `--package` or `--image` names the release the files belong to: before 0.2.1.0 the 64-bit `txtsetup.oem` may name its image `rdc-usb-f6-2kxp-x64`, and without the option only the name in an image's own file name tells the release. `--image <img> --folder <family folder or zip>` checks one F6 floppy image's FAT12 root against its folder (the same files byte for byte, the `[Disks]` tag file, label `RDCU_F6`; for the 32-bit image none of the four CD files and at least 128 KiB and four root entries free). From 0.1.9.0 each release has two such images beside its zip, not in it, `rdc-usb-f6-2kxp-x86-<version>.img` (from `nt-x86`, made with `make-f6-floppy.ps1 -NoCdFiles`) and `rdc-usb-f6-xp-x64-<version>.img` (from `nt-x64`; `rdc-usb-f6-2kxp-x64-<version>.img` up to 0.2.0.0, because Windows 2000 has no 64-bit version), each with a `.sha256` file; their names come from `repack-release.py` (`f6_image_names`, by release version) with the zip's. `verify-downloads.py`, `repack-release.py` and `release-cut.py` pass the release version to these checks: a package of a release before 0.2.1.0 may carry `nt-x64\txtsetup.oem` with its one comment line naming `rdc-usb-f6-2kxp-x64-<version>.img`. `make-packages.ps1` writes a kit's pair under `out\dl\f6\<flavour>\` (named with the version of `src\include\rdcu_version.h`), the cut makes the release pair from the signed base after signing, and `verify-downloads.py` checks them and allows only the full scope BOOT images inside the zip (question 2259). Versioned ZIPs before 0.1.9.0 omit the two family OEM files. `fill-sign-win.py --make-images` checks the signed ZIP against the cut's verified unsigned ZIP, checks the INF date and version, and verifies Windows x64 Authenticode signatures against the approved signer thumbprint before it builds the release images. `--check-signed` also verifies those signatures before checking the images. `--self-test` exercises altered source templates and packages.

`build-ehci.ps1` builds `src\wdm\ehci` into `rdcuehci.sys`, the EHCI driver
for Windows 98 SE, ME and 32-bit 2000 and XP (design records 0015 and 0016).
It uses the Windows 2000 DDK and MSVC 6.0 for the x86 release and qemu
flavours. It stages rdc-usb-core's `src/include`, `src/common`, `src/uhci`,
`src/ohci` and `src/ehci`, plus the selected composite and storage transport
files found by name in `src/xhci`. `src\wdm\ehci\core.commit` pins those
inputs. The image and INF go to `out\ehci\x86\<flavour>\`.

Before building, `check-ehci-inf.ps1` checks that the `NTx86.6.0` models
section is present and empty, that `PCI\CC_0C0320` is the sole PCI id
(record 0015, section 6.2), and that both controller install sections
copy `usbd.sys` from the Windows source without overwriting it (section
3.2). Use `-Ddk` or `RDCU_W2KDDK` to select the kit. The core checkout
comes from `-CoreDir`, `RDCU_CORE_ROOT` or `..\rdc-usb-core`, in that order.
`build.ps1` runs this build after `build-wdm.ps1` and passes `-CoreDir`.

`build-pfwsys.ps1`, run by `build-wdm.ps1` when x86 is asked for and also alone, builds `src\wdm\pfw`, `RDCUPFW.SYS` (design record 0017, section 3.5), release and the test build, with MSVC 6.0 and the Windows 2000 DDK (`RDCU_W2KDDK`, or `-Ddk`) and nothing of rdc-usb-core, into `out\wdm\x86\<flavour>\pfw\`, the step read from `src\vxd\pfw`; `pfw\check-pfwsys.ps1` holds each image (a native i386 driver, the imports listed and no others, the stamp, the flavour marker, no debug port in the release image).

`build-mark.ps1`, run by `build-wdm.ps1` and also alone, builds `src\wdm\mark`, the safe-removal mark service (design record 0017, sections 3.6 and 3.9): `RDCUMARK.EXE` with MSVC 6.0 and `RDCUMK64.EXE` with WDK 7.1's amd64 compiler (`-Arch` either or both), as xHCI98's `xhcimark\build.cmd` builds them, with the pure half `src\wdm\rdcu_mark_core.c` and the installer's files it links, staged as the installer's programs are, into `out\wdm\mark\<arch>\`. Each image the build host can run is held to xHCI98's `selftest.cmd`: `-selftest` prints its `<n> checks, 0 failures` line and exits 0, an unknown switch and `-selftest` with another are refused with exit 1; an image that fails is not left.

`build-usbd.ps1` builds `src\wdm\usbd`, `rdcuusbd.sys`, this project's `usbd.sys` for NT 3.1 to 4.0 and Windows 95 (design record 0024), with MSVC 6.0 and the NT 4.0 DDK, and holds it: its header against the USB headers of the Windows 98 SE, 2000 and WDK 7.1 kits, its PE form, its twelve exports and their argument bytes, its version resource. `build.ps1` calls it after `build-ehci.ps1`. `tests\usbd\mutants.py` is its mutation run. It links the staged image as usbd.sys to match the export file, then publishes it as rdcuusbd.sys.

`build.ps1` runs `build-vxd.ps1` for `src\vxd`. The script takes no core and no NASM, and removes `out\vxd` of an earlier run first. The Windows 95 host `RDCUHCD.VXD`, which this folder once held, was retired (roadmap question 493, task 25.9); with it went `vxdsvc.py` and `fixvxd.py`, its service numbers and its link fix, and `arrival-vxd\`. `src\vxd` holding source without `build-vxd.ps1` stops the build. It runs `build-pfw.ps1`, which also runs alone: `src\vxd\pfw`, `RDCUPFW.VXD` of 98 SE and ME (design record 0017, section 3.5), release and the test build, with Open Watcom 2 and the Windows 98 SE DDK's `LINK.EXE` 5.12 (held to its SHA-256; the kit's cabinets flattened or its files placed by its INFs, alone of the kit's builds, `tools\win98ddk` its default when there is no `tools\win98ddk-extracted`), nothing of rdc-usb-core and no NASM, into `out\vxd\x86\RDCUPFW.VXD` and `out\vxd\x86\qemu\RDCUPFW.VXD`; `pfw\` holds the checks of that link (design record 0135). Watcom emits i386 COFF with `-eoc`. LINK writes `RDCUPFW.VXD` in the flavour's work folder, with one code object and one data object. `callcheck.py` verifies the segment map and checks the COFF relocations against the linked calls and LE fixups. `check-pfw.ps1` checks the DDB entry in the data object, the services in the code object, the stamp, the fixups, and the release debug-port rule. The build disassembles the objects with `wdis` and checks port instructions starting at the first COFF function in each code unit.

`build-installer.ps1` and `build-tree.ps1` build `src\installer` and `src\tree` as they arrived from xHCI98, with xHCI98's toolchains for them, into `out\installer\` and `out\tree\`, with the Tree's icons that `make-icons.ps1` generates from `icons\tree-icons.txt` (`src\tree\README.md`, "The icons"); `build-programs.psm1` holds what they share with `tests\run-host-tests.ps1` (the kits, the stage, a program built from a table of its steps, each unit compiled on its own so that what does not compile is named). `build.ps1` runs both steps. The snapshot plans, permitted regions and strings register preserve how the installer, Tree and host suites arrived. `arrival-installer\check-guard.py` checks the installer guard against the expected guard-name inventory in every build.

`build-class.ps1` builds the binaries of rdc-usb-function-drivers this repository takes, from the checkout at the commit `src\wdm\class.commit` names, by that repository's own build scripts, into `out\class\`, each with that repository's import list beside it: the test set's `uac1`, which the packages carry (design record 0012, section 11.10); where the pinned commit makes them, the storage front end `rdcumsc.sys` (x86 and amd64) and the HID class stand-in `hidclass.sys` for Windows 95 and NT 3.1 to 4.0, which no family folder of 98 to 10 carries (section 11.12; roadmap questions 1270 and 1271; the stand-in goes to `95\` and `nt3-4\`, question 1263), and the HID minidriver for the older systems (design record 0053, section 10). When the pin builds the hosted audio and MIDI set, the script stages `rdcuauwn.inf`, `rdcumdwn.inf`, `rdcuaud.sys` and `rdcumidi.sys` in `out\class\ntav` with the class commit stamp (design record 0097). Where the class pin holds `scripts/build-video.ps1`, the class build runs `check-video-inf.ps1` on the source `rdcuvdu.inf` before building the webcam driver.

`make-packages.ps1` makes the packages, one folder per Windows family (roadmap task 8.1; design record 0012): for each flavour, `out\pkg\<flavour>\98-me\` (the x86 `rdcuxhci.inf` and `rdcuxhci.sys`), `nt-x86\` (those and `rdcuhlpr.sys`) and `nt-x64\` (the amd64 INF and image); and the basic drivers beside `rdcuxhci.inf`. Offered drivers from rdc-usb-function-drivers go under `USBDRV\<kind>\<family>\` (tasks 8.8, 8.9 and 8.13; design record 0012, sections 11.2 to 11.4): six offered INFs from its `src/class/inf`, `rdcuflp9.inf`, `rdcuflpm.inf`, `rdcuprnm.inf` and `rdcuptpm.inf` under `USBDRV\floppy\98-me\`, `USBDRV\printer\98-me\`, and `USBDRV\ptp\98-me\` for 98 SE and ME, and `rdcucdc.inf` and `rdcurnds.inf` under `USBDRV\cdc\` and `USBDRV\network\` for both NT families, with the Basic `rdcuflpn.inf` flat in both NT family folders and the manufacturer set's `rdcucdcm.inf` in `USBDRV\cdc\nt-x86\` and `rdcurtsm.inf` with `rdcumsc.sys` in `USBDRV\storage\98-me\`, taken from that repository's checkout (`-ClassDir`, else `RDCU_FUNCTION_DIR` (`RDCU_CLASS_DIR`, its name before the repository became rdc-usb-function-drivers, is still read for one more release, with a deprecation notice), else `..\rdc-usb-function-drivers`) at the commit `src\wdm\class.commit` names, which it holds to that pin as `build-class.ps1` does, by one table in the script that alone names that repository's paths and gives each file its folders and its set (basic, class or manufacturer). Each name is held to 8.3 and to one file of that name in its folder, whichever repository each comes from, each file an INF names held to its folder, each class INF to the SPDX and copyright lines its provenance records it as keeping, and each copy compared with its source; each folder held to the signature's folder rule (design record 0049): an INF or INX of `98-me\` or `nt-x86\` (or a folder below) that names a catalog for x86 stops the packaging, naming the file (question 44), as does one of `nt-x64\` (or below) that names a `.sys` in `[SourceDisksFiles]` or `[SourceDisksFiles.amd64]` and names no catalog for amd64, an INF that copies no `.sys` naming none (question 182). Packaging runs `check-ehci-inf.ps1` on both staged copies of `rdcuehci.inf` and rejects a packaged `usbd.sys` in either family folder. When it stages the webcam pair, packaging runs `check-video-inf.ps1` in `USBDRV\video\98-me` and `USBDRV\video\nt-x86`. The connection manager's parts go to a `cm\` folder in each family folder, each part when its source is in the tree (task 9.14; design record 0017, section 7.2): `rdcucm.inf` and `rdcucm.sys` in each, the filter INF as `rdcucmf.inx` in the two NT folders, `RDCUPFW.VXD` in `98-me\cm\`, `RDCUPFW.SYS` and a second copy of `rdcuhlpr.sys` in `nt-x86\cm\` (question 1181); USB4 networking goes to `cm\tbnet\` in each family folder when `src\wdm\net\ndis5\sources` is in the tree (design record 0032, section 7.2): from `out\wdm\<arch>\<flavour>\net\`, the INF of the family's architecture as `rdcunet.inf` and `rdcunet.sys` in each, and `rdcunet6.sys` in `nt-x86\` and `nt-x64\` alone (98 SE and ME read only the INF's undecorated section, so a `rdcunet6.sys` in `98-me\cm\tbnet\` is a fault); each `cm\tbnet\` folder is held to its INF as the `cm\` folder is; each `cm\` folder, `cm\tbnet\` with it, is held to its INFs and to the installer's table `instPkgFiles`, read from `src\installer\rdcu_inst_core.c`: every file of the folder a row of the table for its family, and every row under `cm\` in the folder but the catalogs, which must be those the INFs of their folder name, and the rows of a part not in the tree (section 7.3). The mark service's two images go to `tools\rdcumark\` with `src\wdm\mark\README.TXT`. RDCUQUAL goes to `tools\rdcuqual\` (`RDCUQUAL.EXE`, its field guide as `RDCUQUAL.TXT` and `QUALREP.BAT`, from the core at `src\wdm\core.commit`, task 13.6) only once that core carries the field guide, `rdcuqual\hardware-testing.md`; until then the script says it is not made (question 1183); once the commit `src\wdm\core.commit` names holds the guide, a package without all three files, or with any empty, stops the packaging; and `build.ps1` builds RDCUQUAL with the core's `scripts\build-rdcuqual.ps1` only then. Windows 95 and NT 3.1 to 4.0 under rdc-winwdm get `95\` and `nt3-4\`, beside `98-me\`, `nt-x86\` and `nt-x64\` (maintainers: "95\ and nt3-4\ (Recommended)"; they replace the one folder `winwdm\`; the class files are in `USBDRV\<class>\95\` and `USBDRV\<class>\nt3-4\`, each system's files where the installer's table, `instPkgFiles`, puts them; design record 0053, section 11; questions 1258 to 1263): the older systems' INFs `src\wdm\rdcuxhcw.inf`, `src\wdm\ehci\rdcuehcw.inf` and, with the connection manager's source, `src\wdm\cm\rdcucmw.inf`, each with the `DriverVer` date of that flavour's built `rdcuxhci.inf` written in, the x86 images they install, `rdcuusbd.sys` from `out\usbd\x86\`, and rdc-usb-function-drivers' `rdcuhdu.inf` and its image from `out\class\hidmini` together with `hidclass.sys` from `out\class\hidclass`, the minidriver only when the class build has made them both (it imports `HidRegisterMinidriver` from the stand-in); each name held to 8.3 and to one file in the folder, each file an INF names held to the folder, and each image of this repository there to a row of `imports\systems-winwdm.list`. The connection manager's files (`rdcucmw.inf`, `rdcucm.sys`, and `rdcucmf.inx` for NT 3.1 to 4.0) go in `95\cm\` and `nt3-4\cm\` (roadmap task 18.10). When `out\class\ntav` carries the complete pinned set, the script checks the images' imports and stages all four files in `USBDRV\audio\nt3-4\` and `USBDRV\midi\nt3-4\` for NT. It puts the same two images in `USBDRV\audio\95\` and `USBDRV\midi\95\` with `rdcuau95.inf` and `rdcumd95.inf` stamped with the package's `DriverVer` date. `check-wwinf.ps1` holds the older systems' INFs to their form (design record 0053, question 1108, and section 11): the class INFs of `src\wdm\class`, and the three of this repository's images, each also held to its Windows 98 INF id by id and value by value; `build-class.ps1` runs it. `build.ps1` runs `make-packages.ps1` after `src\wdm`'s build. `sign-test.ps1 -Package out\pkg\<flavour> [-Pfx <file>]` test-signs the 64-bit folder (task 8.6; design record 0049): every `.sys` in `nt-x64\`, the folders below it, and the `USBDRV` amd64 offers that use Windows package signing are signed with WDK 7.1's SignTool by this project's test key, and every catalog an `.inf` or `.inx` there names made with WDK 7.1's MakeCat over that INF and the files its `[SourceDisksFiles]` sections name, and signed (`rdcuxhci.sys` and `rdcuxhci.cat`; by the same rule `nt-x64\cm\`'s `rdcucm.sys`, `rdcucm.cat` and `rdcucmf.cat`, which `docs/testing/cm-packages.md` records as not yet signed in a run, and `nt-x64\cm\tbnet\`'s `rdcunet.sys`, `rdcunet6.sys` and `rdcunet.cat`, not yet signed in a run either, `docs/testing/usb4-networking-packages.md`); the certificate's public half written as `rdcutest.cer`; then the key check over the package. The pinned x64 Audio, gamepad and MIDI offers, and their shared certificate at USBDRV\rdc-usb-function-drivers.cer, keep their release bytes. It stops, signing nothing, where an INF names a file not in its folder or in a subfolder, or a catalog is named twice or by no INF. The key is a password-protected `.pfx` kept outside the repository (`-Pfx`, else `RDCU_TESTSIGN_PFX`; a path inside the repository is refused); `sign-test.ps1 -Create -Pfx <file>` makes one. The password is read at run time and passed on no command line: from the console, or, with `-PasswordFile <file>`, from a file the caller made (roadmap questions 1344 and 1345; design record 0012, section 5), for this project's test key alone; release signing never uses it and stays the maintainers' own step by hand. The password file holds the password alone, printable ASCII, at most 1,024 bytes, with at most one line end after it, and is held to the `.pfx`'s rules: outside the repository where the filesystem resolves it, a file, one hard link, neither the `.pfx` nor its `.cer` by name or by the object each is; it is opened when the password is needed, the handle checked to be the object those checks were made on, read unbuffered into one buffer of the script's own, its bytes put into a `SecureString` and the buffer zeroed, and no message shows them. `tests/test-sign-test.ps1` holds its cases. It is not part of the build.

## Cutting a release

Run scripts\release-cut.ps1 with -Tag <tag>, -ReleaseDate <yyyy-MM-dd>,
-Out <empty folder>, -CacheDir <persistent folder>, -GateEvidence <folder>
and -Readme <approved readme.txt>. -Version, when supplied, must agree with
src\include\rdcu_version.h. -ReleaseScope defaults to 98-up, but from 0.1.5.0
the cut refuses any scope but the one the version is bound to
(`EXPECTED_SCOPE` in release-cut.py; noboot from 0.1.5.0 on) unless
-AllowScopeStrip and -ScopeStripReason <text> are given (the reason travels in
RDCU_SCOPE_STRIP_REASON, not on the command line), the reason being
recorded in the release README section. Full scope
requires the BOOT inputs described below. -CoreDir and -ClassDir select
local Git repositories. Use the existing RDCU kit
variables for toolchains. -Previous selects the snapshot to compare with.
It defaults to the latest earlier version under releases\.

Choose -Sign Release, Test or None. Release prompts once at startup and
uses the certificate under -ReleaseKeyDir. Test uses -TestPfx and
-TestPasswordFile, or RDCU_TESTSIGN_PFX and RDCU_TESTSIGN_PASSWORD_FILE.
A rehearsal takes -Commit <40-hex> -DryRun. It reports failed checks
and audits, continues through the signing and record steps, and exits 1
if any step failed. It can finish with undecided gate evidence.

A real cut signs the final cut first and needs no gate evidence: with none
the gates are recorded as GATES PENDING (the cut report row says WARN
(PENDING)). Evidence that is given but stale, incomplete or for another
commit or payload, and any failing suite, still refuse the cut. After the
guest gates have run on the signed ZIP, scripts\release-cut-gates.ps1
-Out <Out> -GateEvidence <folder> (release-cut.py record-gates) judges the
evidence against the cut commit, the unsigned payload hash and the signed
ZIP's SHA-256. PASS rewrites <Out>\record to say the gates passed on that
download (the earlier record stays as record-pending); any other result
exits 1: recut. There is no waiver of gates.

Before a signed cut writes its release record, the signed-fd-check step runs
`python -I -B scripts\fill-sign-win.py --check-signed <signed zip> <Out>`.
Every protected function-driver file of the signed download (the audio, gamepad and
MIDI sets under USBDRV\, the UAS set in nt-x64\ and the shared certificate)
must have its pinned bytes, and no UAS file may sit outside the family
folders (design record 0072, section 2.4). It is the authoritative check of
what the signing left; the record step and record-gates refuse a signed cut
whose report has no signed-fd-check PASS row. When preparing a copy of the
release signing script, fill-sign-win.py also requires its preservation
guard verbatim (the $protectedFdPath line, Confirm-PreservedFd and its two
call lines) and refuses a protected file in its $images or $catalogs lists.

The cut, `--make-images` and `--check-signed` default to the approved release
certificate named in `releases/README.md`. For a rehearsal with another
certificate, pass its 40 hexadecimal SHA-1 digits with `--signer-thumbprint`
(`-SignerThumbprint` in PowerShell). Verification checks each Windows-owned
x64 driver and catalog signature against that thumbprint. A signing return
whose integration guide directs users to `nt-x64/rdcutest.cer` must include
that public certificate, and the certificate must match the signer.

scripts\release-run.ps1 is the one release script (roadmap tasks 13.15,
13.17 and 13.18). It takes the release-cut.ps1 inputs plus -Site, -Queue and
-PreviousZip and runs the cut, then scripts\release-guest-gates.ps1 (python
release-guest-gates.py) on the signed ZIP: the tests\guests stress, upgrade
and install suites are submitted together through guestq as release-blocking
rounds, collected, held to every required leg (and, with --previous, to the
native upgrade legs over the previous release), copied to <Out>\gate-evidence
and recorded with record-gates. The checks, the shipped-variant build and the
host suites run in parallel inside the cut; with -Sign Release the cut stops
after them and asks for the key password, so the maintainers sign. The
recorded gates add docs/testing/release-install-<version>.md (archive, guest
Windows version and architecture, install path, result for each install leg)
to the record patch and link it from the release's section of
releases\README.md. -DryRun plans the guest suites and queues nothing.
RELEASE-RUN-REPORT.txt gives each phase's seconds. Fixtures:
tests\test-release-guest-gates.py and tests\test-release-cut.py.

Every PE image of the shipped build is stamped from the commit's time
(scripts\stamp-pe.py, run on each target's outputs by build-release.py;
SOURCE_DATE_EPOCH overrides), so any build of a commit gives the same
payload. stamp-pe.py --check <folder> reports what a build would change.

The verified rdc-usb-windows-<version>.zip and its SHA-256 sidecar are under
<Out>\downloads. The proposed release snapshot, README section and patch
are under <Out>\record. Check <Out>\CUT-REPORT.txt for step results,
including the location of each log. Review and apply the patch separately.

The shipped build is also available through scripts\build-release.ps1
-CacheDir <folder> -Jobs <count>. Set RDCU_DRIVERVER_DATE first. It
takes -ReleaseScope and the same local kit and repository inputs, and
expects a clean Windows checkout and matching core and function-driver pins.
Its release package inputs are under out\dl and its logs are under
obj\release-build-*. Use build.ps1 for the developer flavours and rig
collection. Run the release tooling fixtures with
python -I -B tests/test-release-cut.py and tests/test-stamp-pe.py.

## The DriverVer date

The Windows release version is in `src/include/rdcu_version.h`. Source
files and resources use its macros. The build fills
`@RDCU_WINDOWS_VERSION@` in staged Windows INF and application manifest
files. Pinned dependencies keep their own version numbers.

The build fills `@DRIVERVER_DATE@` with the local build date or
`RDCU_DRIVERVER_DATE` (`MM/dd/yyyy`), which can be set once for a release
cut. The date variable is shared by name with rdc-usb-function-drivers'
scripts. A value that is not a date stops the build. Packaging uses the
staged host INF's date for Windows-owned INFs and INX files. Function-driver
INFs keep the release date and version supplied by their pin. Packaging
copies the selected function-driver files from the pin's flat `releases/`
tree and checks their bytes against `class-release-files.sha256`. Update
that inventory from the pinned `releases/MANIFEST.md` and the cut date in
`driverver.ps1` when moving to a new function-driver release pin.

`check-driverver.ps1 [-Path <folder> ...] [-Date <MM/dd/yyyy>] [-Release] [-Source]`
checks staged INFs and INXs (default `out\pkg`) for unresolved tokens,
malformed or differing Windows dates and any Windows date other than `-Date`, if given. The default package scan also verifies the pinned function-driver INF bytes.
With `-Release`, supply `-Date` or set `RDCU_DRIVERVER_DATE` to the cut date.
A missing or invalid cut date gives exit 2. `-Source` checks
the date token in the source forms (default `src`).
Both `build.ps1 -Rc` and `make-packages.ps1 -Release` require
`RDCU_DRIVERVER_DATE` (MM/dd/yyyy). Set it before building so the INFs,
Tree build stamp and ZIP entry timestamps use the same day. A developer
build without the variable uses the local build date for INFs and ZIPs
and the compiler date and time for Tree.

`make-nt-setup-disk.ps1 -Package <build-ntboot-output-folder> -Winwdm <rdc-winwdm-release-folder> -Out <disk-folder>` makes NT 3.1 to 4.0's driver disk folder from the standalone build's `rdcuboot.sys`, `txtsetup.oem` and `rdcuboot.tag` and the user's own `WDMHOST.SYS`. For a packaged NT Setup source, use -BootFamily with NT31, NT35 or NT4 for EHCI, or NT31X, NT35X or NT4X for xHCI, and omit -Winwdm. This standalone route requires a host with the provider name. `-Image <file>` also calls `make-f6-floppy.ps1` to write a 1.44 MB image where it fits; the disk need not fit a floppy (question 1761). `make-f6-floppy.ps1` takes the tag file named by `d1` as well as the files the option names.

## The download

The UAS basic-set build uses `obj\basic\uas` and stages its files
in `out\basic\uas` (maintainers, design record 0144). Package staging
follows `INST_CARRIES_UAS` in `src/installer/rdcu_inst_parts.c`
(design record 0002, section 9.1). When it is 1, the package requires
`rdcuas.inf` and the matching architecture's `rdcuas.sys` in the family
folder `<family>\`, beside `rdcuxhci.inf`, with the bridge pair in `98-me\` and the
pinned amd64 catalog `rdcuas.cat` in `nt-x64\` (design record 0072, section 2.2). When it is 0, both the
driver and the bridge are omitted, even when `out\basic\uas` holds a
complete build. `-CheckDownloads` checks the ordinary package against
that declaration as well as comparing the base download to its contents.

`make-packages.ps1` makes the build's download input for each flavour (roadmap task 13.5). The download starts as a tree under `out\dl\`, made anew:

| Set | Tree | Holds |
|---|---|---|
| base | `out\dl\base\<flavour>\` | The separate BOOT tree and the contents of `out\pkg\<flavour>\` (`98-me\`, `nt-x86\`, `nt-x64\`, `95\` and `nt3-4\` in full scope, the `cm\` folders, root `SETUP.EXE` and `INSTALL.BAT`, and `tools\` including `tools\rdcuinst\README.TXT` and the two RDC USB Tree images and readme under `tools\rdcutree\`). The basic drivers are flat in the family folders. The offered class and manufacturer drivers supplied by the function-drivers pin are under `USBDRV\<kind>\<family>\` (task 8.13). The UAC1 test set is in `USBDRV\test\uac1\98-me\`. |

xHCI98 3.6.0.0 makes three downloads, each a superset of the one before (`scripts\package\package-common.ps1`, `$script:DownloadKindTable`): `xhci98-<version>.zip` (the family-layout package with `readme.txt`, `LICENSE`, `SETUP.EXE`, `INSTALL.BAT`, `INTEGRATE.TXT` and `tools\`, and `USBDRV\NUSB33\`), `xhci98-<version>-free.zip` (with `USBDRV\FREE\`, the usb-wdm-free drivers) and `xhci98-<version>-nonfree.zip` (with `USBDRV\NONFREE\` too). `USBDRV\FREE\` and `USBDRV\NONFREE\` each carry `STAGE.TXT` and `SHA256.TXT`, the latter one `<sha256, lower case>  <path>` line per other file of the folder, '/'-separated, in ordinal order, CRLF.

WINUSB 1.4, its NT line as it stood at 1.3 (https://github.com/ages2001/USBNT), packages one archive, `USBNT-1.3.zip` (SHA-256 `4998fa5f1f60523a3df27f442e3f7af83cd3fa5f85d95f9ee2c6f4880a6afdc6`): at its root the x86 `usbnt.sys`, the tools (`usbinst.exe`, `usbtree.exe`, `usbmon.exe`, `usbeject.exe`, `usbcam.exe`, `wheeltst.exe`, `usbntcap.dll`), three 1.44 MB floppy images (`USBNT2K.IMG`, `USBNTNT.IMG`, `USBNT64.IMG`), the documents and `MANIFEST.json`; `2kxp\` holds the INFs and `i386\` and `amd64\` images; `OEMDISK\2KXP\`, `OEMDISK\NT\` and `OEMDISK\XP64\` hold the text-mode Setup files. `MANIFEST.json` lists every other file's `bytes` and `sha256`. No file of either release is copied into this repository.

The following decision records the layout for 0.1.1.0.

The maintainers' answer (design record 0012, section 11.14): "TWO zips. Zip 1: the Windows host drivers (rdc-usb-windows), plus function-drivers' basic drivers installed by default, plus the optional manufacturer drivers the user can choose to install. Zip 2: the optional external drivers (rdc-usb-external-drivers). There is no separate drivers-only zip."

From 0.1.2.0 the release carries one archive (maintainers).
The build writes `out\dl\rdcu-<flavour>.zip`. The cut repacks the release
flavour as `rdc-usb-windows-<version>.zip` with `readme.txt` at its root
and a `.zip.sha256` sidecar. The ZIP contains `SHA256.TXT` with the
payload hashes. Entries use forward-slash paths in ordinal order.
QEMU build archives serve guest tests.

`-Download base` remains accepted. `-DownloadsOnly` copies the existing
package and assembles BOOT in full scope when complete inputs are supplied.
Base assembly and checking use the pinned function-driver inventory.
`-CheckDownloads` checks the ZIP names and hashes against the tree, the
tree against its manifest and package, and BOOT separately. It rejects
`EXTDRV\` paths in the tree, manifest or ZIP.

Installer host tests use synthetic legacy package receipts to check that
upgrades preserve existing publications and uninstall removes owned items.

Base packaging takes `-BootInputs <folder>` (or `RDCU_BOOT_INPUTS`). In full scope the folder supplies `README.TXT`, `CONVERT\RDCUBOOT.EXE` and its `X86` and `X64` workers, `W9X\SETUP.EXE`, `W9X\RDCUMSBV.VXD`, `OWN.JSON` from the pinned standalone Own build, and `WDMHOST.SYS` with its pinned release notice. Packaging takes `W9X\RDCUMSBV.INF` from `src/vxd/msbv/RDCUMSBV.INF`. See `docs/legal-provenance.md` for the host pin. Missing or stale inputs stop the base zip. The package builds the NT provider from a private copy of the hosted inputs. Each Setup folder and image has an explicit inventory, a checked catalog and exact file hashes in the download sums. `-NoFloppy` selects developer staging and `rdcu-<flavour>-partial.zip` for base. A complete release refuses that switch.

Release 1 uses `-ReleaseScope noboot`. Its base download omits BOOT, carries the older systems' folders `95\` and `nt3-4\`, and uses the complete base zip name. The narrower developer scope `-ReleaseScope 98-up` also omits the older systems' folders. Every scope carries `nt-x86\txtsetup.oem` and `nt-x64\txtsetup.oem`; the deny lists allow these two paths and no other `txtsetup.oem` (question 2259). Packaging reports that it ignores
`-BootInputs` (or `RDCU_BOOT_INPUTS`), `-NoFloppy`, `-CdI386` and
`-BootSignedX64` when supplied in either scoped build.
The native installer and package completeness checks run during base
assembly and `-CheckDownloads`. Check extracted package trees with
`check-ntboot.py --release-scope noboot --package <folder>` or the same
arguments to `check-f6-oem.py`.

For local media, `make-f6-floppy.ps1 -BootFamily X86 -Package <ready X86 folder> -CdI386 <target I386>` takes `-LocalFolder <new folder>`, `-Out <image>`, or both. `-BootTarget w2k|xp|w2003` checks the selected target, and `-FullOem` can supply the standalone full template. The default template is `src\wdm\txtsetup.oem`. Base packaging with `-CdI386` writes a local image under `out\local\f6`. `make-nt-setup-disk.ps1 -BootFamily NT31|NT35|NT4|NT31X|NT35X|NT4X -Package <ready folder> -Out <new folder>` accepts `-CdI386` and `-Image` independently.

For explicit X64 BOOT test signing, first make the unsigned base download. Copy its `BOOT\SETUP-NT\X64` folder to a separate location and pass that copy to `sign-test.ps1 -BootX64 -Package <copy>` with the usual test-key arguments. To carry signatures in the ordinary package too, sign `out\pkg\<flavour>` with `sign-test.ps1 -Package out\pkg\<flavour>`. Make the signed base download with `make-packages.ps1 -DownloadsOnly -Flavour <flavour> -BootInputs <inputs> -BootSignedX64 <copy>`; repeat `-BootSignedX64 <copy>` with `-CheckDownloads`. The same signed ready folder can be used with the matching unsigned ordinary package. Packaging makes the X64 floppy from the signed ready files and checks signer presence separately from catalog membership.

`build-rc.ps1` is the release candidate step (`build.ps1 -Rc` runs it after the last check, or run it by itself after a whole build): it builds the rig programs the guest readings use and no package carries, `rdcuusbt.sys` and `rdcuabst.sys` (`tests/guests/winwdm-usbd/build-rdcuusbt.cmd`), `E0CM.EXE` (`tests/guests/build-e0cm.cmd`), `RDCUMSG.EXE` (`tests/guests/startprog/build-rdcumsg.cmd`) and `RDCUDEV.EXE`, x86 and amd64 (`tests/guests/rdcu-nt/build-rdcudev.cmd`), into `out\test\`, with the kits through the `tools\` fallback (`tools\MSVC600`, `tools\nt4ddk`, `tools\ntddk`, `tools\WinDDK71`, or `RDCU_MSVC6`, `RDCU_NT4DDK`, `RDCU_W2KDDK`, `RDCU_WDK71`; explicit `-Msvc`, `-Nt4Ddk`, `-W2kDdk`, `-Wdk` take precedence); and it collects in `out\rc\` the package flavours the final round takes: `release\` and `qemu\` (`out\pkg\`), `usbd\x86\` (`rdcuusbd.sys`), `pkg-cm\` and `pkg-cm-qemu\` (`tests/guests/installer/make_pkg.py --cm --tbnet` over the same `out\`), `tool\` (RDCUDEV) and `test\` (`winwdm-usbd\`, `e0cm\` and `rdcumsg\` from `out\test\`), `wdm-qemu\` (`x86\`, `amd64\` and `rdcutest.cer`, the qemu flavour's driver package of the NT guest readings, by `tests/guests/rdcu-nt/make-package.ps1` with its own throwaway certificate), the base tree for each flavour at `dl\base\<flavour>\` and its ZIP directly under `dl\`, and `MANIFEST.txt` with each file's name, size and SHA-256. `build.ps1 -Rc -RcDownload base` selects that base tree. Its signing hook, `rc-sign-hook.ps1`, runs `sign-test.ps1` over copies of `release\` and `qemu\` as `pkg64\release` and `pkg64\qemu` when `-PasswordFile` (and `-Pfx`) name the test key's files, and signs nothing without them; the manifest's second line says which.

A full-scope candidate built without BOOT inputs collects
`rdcu-<flavour>-partial.zip` for each base download. For standalone
`build-rc.ps1` over a full-scope build made with BOOT inputs, pass
`-BootInputs` or set `RDCU_BOOT_INPUTS` as for the build. The 98-up
candidate collects `rdcu-<flavour>.zip`.

For a standalone candidate collection, build the inputs with the pin
and pass the same `RDCU_DRIVERVER_DATE` to `build-rc.ps1`. The signing
hook passes `-Release` to `sign-test.ps1`, which requires the pin and
Python (`RDCU_PYTHON` or `python`) to stamp ordinary package catalogs
before signing.

Before its first step, `build-rc.ps1` creates and immediately removes a throwaway code-signing certificate with the guest packager's parameters in `Cert:\CurrentUser\My`, its private key and its public CA copy. If creation, store access or cleanup fails, it exits 1 with one message naming the cause and saying to run the `-Rc` step in an interactive session. Run this collection in an interactive session over the whole build's existing `out\` folder; after the whole build has passed, run `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-rc.ps1` with the same kit and checkout arguments as needed. `-PreflightOnly` runs only the certificate check and exits before kit or input checks and output changes. `tests/test-rc-preflight.ps1` exercises success and failure with mocked certificate commands in child processes, without real certificates or a build.

`build-bootconv.ps1 [-Out <folder>] [-ReleaseScope full|98-up]` builds the installed-system USB boot
converter (design record 0002 section 9.8). It checks the export evidence
first, then checks the PE headers and imports before publishing the x86
launcher, the x86 and amd64 workers, and W9X SETUP.EXE. The tools are
MSVC 6.0 and WDK 7.1 (`RDCU_MSVC6` and `RDCU_WDK71`). The default
output is `obj\bootconv` for full and `obj\bootconv\98-up` for 98-up. The full build runs this step for `src/bootconv`. See `scripts/imports/README.md` for the maps.

## Scripted release cut

Use `build-release.ps1 -ReleaseScope 98-up -CacheDir <folder> -Jobs <count>`
for a shipped-only build. Set `RDCU_DRIVERVER_DATE` and supply the pinned
core and function-driver checkouts. Explicit kit paths enable
cross-session target reuse. The runner hashes the source roots, pins, tool
files, shared repository inputs, resolved PATH tools and build-related
environment. To diagnose a miss, compare key-manifest.json for the same
target in both entries under the cache's targets folder. Its normalized
input names and per-input hashes show what changed. After workers join it
checks the publication inventory before assembling the release download.

`release-cut.ps1` runs the build alongside source checks, host tests and
sharded check self-tests verified against the script's case inventory. The
developer `build.ps1` keeps its two flavours, existing skip advisory and
default stage paths. Windows host suite caching
uses source stamps. Core host caches use the pinned tree and toolchain.
Use `tests/test-release-cut.py` for the targeted toolchain-free fixtures.

`cut-run.ps1 -DryRun -WindowsDir <release checkout> -CoreDir <core>
-ClassDir <function drivers> -Out <empty folder> -CacheDir <cache>
-WorktreeParent <scratch parent> -HeavyLock <slot script>` freezes the three
local release branches (default `0.1.4.0`). It checks checkout cleanliness,
pin ancestry and freshness, the function-driver inventory and versions. On a
version-named branch the header must match the branch version.
It then runs the installer host tests and the source checks. It runs the
xHCI host tests when xHCI inputs changed since the published release or
when the comparison commit is unavailable. The detached unsigned 98-up
rehearsal always uses `release-cut.ps1 -DryRun -Sign None`. It waits up to
30 minutes for a LOCALHEAVY slot and runs the whole check suite alongside
the build. Its output checks cover imports, paths, dates, package contents
and warnings.
`CUT-RUN-REPORT.txt` records timings, exits and log paths. Independent
checks continue after failures. Failed, undecided and malformed cut
status rows fail the runner. The detached preflight clones are removed.
Use `-Readme` for the approved download text and `-ReleaseDate` to set the cut
date. The runner's `-DryRun` uses the release head and discards the cut's
source copies. Omit it to retain those copies or select an ancestor of the
release head with `-Commit`. Set `RDCU_PYTHON` to an interpreter executable.
`-KeepCandidate` saves the unsigned base ZIP for guest testing, its SHA-256 sidecar, payload inventory and build metadata, plus both unsigned F6 images and their sidecars from 0.1.9.0, in `<Out>/candidate/`, even if the cut fails after building the ZIP or uses `-DryRun`.

`-BumpClassPin` refreshes the pin, mapped manifest hashes, function-driver
release date and Setup's certificate and catalog digests. It also refreshes
the arrival hash for the Setup source when those digests change.
`-BumpCorePins` refreshes both core pins. These modes test the
edits against the frozen heads and leave them for review in the launcher's
checkout, or discard them with `-DryRun`. The unsigned cut requires a
committed candidate.

To rehearse with a function-driver payload built from source, stage it as a
flat `releases/` tree with its `MANIFEST.md` in a scratch function-driver
clone. Include the signed x64 sets and their public certificate before
hashing the files. Keep the destination mapping in
`class-release-files.sha256` aligned with the payload's paths. Commit the
tree on the selected local branch in that clone. Run `cut-run.ps1
-BumpClassPin` from a scratch Windows checkout with `-WindowsDir` pointing
to that checkout and `-ClassDir` to the scratch function-driver clone. Commit
the edits in the scratch Windows checkout, then run `cut-run.ps1 -DryRun
-KeepCandidate` with the same checkout paths and a fresh output folder.
All three input checkouts must be on the selected branch at its local head.

`-FillSignWin <copy.ps1>` fills the signing copy's metadata from the verified
unsigned download, checks the protected function-driver bytes and writes an
adjacent diff. It parses the copy without running it. The cut runner fixtures
also run directly with `python -I -B tests/test-cut-run.py`.
`-FillSignWin` requires omitting `-DryRun` so the copy's source tree is retained.

The warning audit replays build logs from cache hits. It accepts the exact
kit defaults in `release-kit-defaults.json` once per matching command after
verifying their provenance.
The list and its provisional decision are documented in
[design record 0129](../docs/design/0129-release-cut.md). Repository warning
flags, nonempty diagnostic sidecars and unexplained build.exe summaries
fail the audit. WDK 7.1 PATH cleanup notices account for the corresponding
part of the summary.
The shipped names check uses -ReleaseOnly. The import, path and key checks
scan the release outputs without a vendor exclusion inventory.

A dry run records guest FAIL and UNDECIDED as FAIL and WARN respectively.
It continues through independent checks and reports the number of failed
and warning steps. Download checks require the populated package inventory.
A real cut signs without gate evidence (GATES PENDING); see above.

## Release scope

`build.ps1 -ReleaseScope full|98-up` defaults to full. It passes the
selected scope to `build-installer.ps1`,
`build-class.ps1`, `make-packages.ps1`, `check-imports.ps1` and
`build-rc.ps1`. Use the same option when calling those scripts directly.
The full scope keeps USB boot for release 2 development. The 98-up build skips the boot converter and its checks. The 98-up class build skips the WinWDM class outputs. Its RC step skips
the NT 4.0 DDK, `usbd\x86`, and the winwdm-usbd and RDCUMSG rigs.

The installer defaults to `out\installer` for full,
`out\installer-98-up` for 98-up or `out\installer-noboot` for noboot (the
older systems under rdc-winwdm as in full, no USB boot as in 98-up). For a standalone scoped build with an
explicit `-Out`, pass the actual folder to `make-packages.ps1` as
`-ScopedInstallerOut`, including for download verification. Relative installer
output paths are resolved against the repository root by the build and
packaging scripts. The installer README and batch help use named scope
sections rendered during packaging.

- `verify-downloads.py` extracts the base ZIP and validates its SHA-256
  manifest and tree. Use `--version <version>` for a versioned ZIP and
  `--build-version <version>` for an unversioned build archive. Published
  verification, including `make-packages.ps1 -CheckReleaseZip`, requires
  `releases/<version>/INTEGRATE.TXT` for versions 0.1.5.0 through 0.1.8.0.
  For a freshly packed versioned ZIP, add `--candidate` to compare
  `INTEGRATE.TXT` with the packer's `docs/using/integrate.txt` from 0.1.5.0 on.
  `make-packages.ps1 -ReleaseZip`, final cut verification and the signed
  return check use this mode.
  `--root <source checkout>` selects the checkout supplying guides and the
  F6 templates under `src/wdm/`. By default the verifier uses its own
  checkout. For published ZIPs from 0.1.9.0 on, it uses the snapshot when
  present and the source guide otherwise. A signed versioned ZIP from
  0.1.9.0 on must contain `nt-x64/rdcutest.cer`. Add `--allow-unsigned`
  for a pre-signing kit whose x64 F6 catalog is absent.
  Use `--release-scope 98-up` or `noboot` for scoped archives. The check
  rejects a retired external ZIP beside the base ZIP and any `EXTDRV\`
  archive member.
- `release-cut.py prepare` checks, before it builds, that the release readme
  (`readme-scope`) and, after packaging, the package's `.txt`, `.bat`, `.cmd`
  and `.md` files, `USBDRV\` texts included (`package-text-scope`) agree with the scope.
  Every folder path with a backslash that the text names is matched against the
  scope's deny list (`release-scope-deny.txt`, `release-scope-deny-noboot.txt`,
  read from the file, so the two cannot drift), and a sentence that claims
  Windows 95, NT 3.1 to 4.0 or USB boot while the deny list strips that
  family's folders fails the step, naming each one. A sentence saying the
  system is outside the release, not supported or for release 2 is no claim; a sentence
  mixing that with a real claim passes (a known limit of this tripwire). A path may use
  either slash.
  Paths on Windows media (`<media>\boot\bcd`, `efi\...`) are not package
  folders. `tests/test-release-cut.py` holds the cases.
- `release-scope-deny.txt` holds the path pattern that
  `make-packages.ps1` and `verify-downloads.py` apply to reject
  excluded payload in 98-up packages and downloads.
  `release-scope-deny-noboot.txt` is its noboot counterpart: the USB boot
  folders and media alone, the older systems being carried.

## The checks

Each runs on its own as well, against the repository or, with `-Root`, against another tree.

- `check-text.ps1` (roadmap task 0.4): every file git tracks, and every file not yet added that `.gitignore` does not exclude, is ASCII with CRLF line endings, with no control byte other than TAB, CR and LF (`AGENTS.md`). Documents count as source (maintainers: "Docs count as source"). The working tree's bytes are read.
- `check-lists.ps1` (`-Check`, the default, `-Fix`, `-Lint [-Strict]`, `-SelfTest`): the roadmap is two files, `docs/roadmap.md` (release 1, with its final section "Superseded") and `docs/roadmap-release-2.md`, and the check reads both. Every task line `- [ ] N.M` or `- [x] N.M` is in the two files once, and a number in both files or twice in one fails; a phase's numbers run from N.1 to its last, and a number missing fails; a reading task `- [ ] N.M-R` follows its task N.M (or another reading task of it) directly, in the same file, or fails. Every sentence "Tasks a, b and c are ticked" in `docs/roadmap.md` and `AGENTS.md` names exactly the tasks either roadmap file ticks (`- [x] N.M`), in numeric order; `-Check` reports a stale one with the sentence it should be and exits 1, `-Fix` rewrites it in place with its CRLF kept, and a "begun" list that names a ticked task is reported too (it is not rewritten). The check also rejects duplicate four-digit Markdown filename prefixes within `docs/issues` and within `docs/design`. `-Lint` warns, exit 0 unless `-Strict`, of a phrase that calls a question open ("Adopted for the work, open to the maintainers", "Stays the maintainers'", "proposed, not decided", "(proposed; roadmap question N)") in the entry of an Open question the roadmap marks decided (a line of its entry holds "Decided" or "Answered"), text inside double quotes skipped. Its 49 self-test cases run on every invocation, before anything is read. The build runs it after the text check, the check stopping the build and the lint only warning.
- `md2txt.py --root <tree> --out docs/using/settings.txt [--check]` generates the repository's full plain-text reference from `docs/using/settings.md` and `docs/using/settings-ehci.md`. It wraps prose at 76 columns, writes table rows as blocks of labelled values, keeps link text and drops comments. `--check` verifies the generated reference and checks that the hand-written `docs/using/settings-download.txt` names exactly the settings found in both Markdown pages, including comments. The download file uses ASCII with CRLF, keeps each paragraph on one line and omits source references. Source checks and the cut run `--check`. The repack ships the hand-written file as `SETTINGS.TXT` at the zip root from 0.1.9.0. `verify-downloads.py` and `make-packages.ps1 -CheckReleaseZip` require that entry. For candidate archives, `verify-downloads.py` compares that entry byte for byte with its source.
- `check-draft-markers.ps1 [-Root <tree>] [-Readme <file>] [-PackageDir <folder>]` checks user and package text for inline wording status, regardless of case. The cut checks the selected download readme during preparation and the package files after staging. The draft register stays under `docs/design`.
- `check-driverver.ps1` (see "The DriverVer date" above): Windows-owned INFs of the packages carry one date and none the token. The default scan checks the function-driver INF hashes; `-Source` holds the tracked INFs to the token.
- `check-version.ps1` checks release version bindings in the header, resources, INF and INX templates, and RDC application manifests. It includes tracked files and untracked files Git does not ignore. Run `check-version.ps1 -ReleaseFiles` once the base download is in `releases/<version>/` to check its readme against the version header and the release notes and to read the version resources of `SETUP.EXE` and `tools/rdcuinst/RDCUINST.EXE`. A missing or empty folder, or a folder holding only `.gitkeep` or `README.md` files, is skipped. A subdirectory counts as payload even when empty.
- `check-video-inf.ps1` (design record 0062, section 6) checks that only the Windows 9x install section queues `stream.sys` from Windows media with the no-overwrite flag and that the package copy contains only `rdcuvdu.sys`. Use `-Path` to check a staged INF.
- `check-suites.py`: the host suites' registration. Every `tests\host\test_*.c` has its row in the suite table of `tests\run-host-tests.ps1`, and that row names the suite file itself among its sources; every source file a row names is in the stage a run makes (where PowerShell and a core checkout are, the runner itself is asked with `-CheckStage`, which stages as a run does, prints the rows of its `$suites` table as PowerShell evaluates them and each file a row names that the stage lacks, and builds and runs nothing; otherwise the table is read as text and the files looked for in the tree's and the core's folders, which counts a file the stage does not carry as there, and the check says so); and every suite a README lists is a row or that README declares it not carried. Each suite `Name` may appear only once in the table. A row in a comment or outside the table is no row: the table is the one PowerShell evaluates (in the fallback, read as text with its comments left out). The READMEs read are `tests\README.md` and every `README.md` under `src\`; a suite there is a backticked `test_x` or `test_x.c`. One with no row must be declared on a line of that README beginning "Not carried:", which declares every suite name on that line and holds for that README alone; a phrase elsewhere exempts nothing, and a declared suite that has a row, or a declaration naming no suite, is a fault. A row's paths are the stage's: a bare name is `tests\host`'s, `..\X\...` is `src\X`'s or the folder the stage makes of it (`..\pfw\`, `..\include\cm\`), and a file only the core has comes from its `src\xhci`, `src\include` or `src\usb4`. The core's files are checked where `--core`, else `RDCU_CORE_ROOT`, else `..\rdc-usb-core` finds a checkout; without one they are counted as not checked, and the check says so. Every invocation first runs self-tests that read the suite table as text. These include altered copies of the runner with a row naming a `src\wdm` file the stage does not carry, a removed row, a commented-out row and a repeated suite `Name`. The build runs it after the lists check.
- `check-irql.py` (design record 0060, step W1; task 2.10): the IRQL and lock tag gap of `src/wdm/rdcu_hcd_*.c`, of `src/wdm/rdcu_usbid.c`, and of `UsbdiQueryId` in `src/wdm/ehci/usbdi.c`, the function there that calls it (design record 0251). Every function definition's comment above it must hold the word IRQL and a lock statement ("no lock", or a verb of holding, as held, takes or lets go, within a clause of a lock noun, as lock, a name ending in Lock (matched with its case, so block, clock and a name ending in Locked are none), spin lock or gate; a bare "held" or "lock" elsewhere, or "any lock" with no verb, does not count); the comment is the nearest one, a preprocessor line between it and the function ending the look back; a function whose comment holds neither or one is a gap, counted per file and per definition (two definitions of one name are two). `--list` also names the gap functions, each with its line. Exit 1 while a gap remains, or a file or scoped function it reads is missing, so the first count is recorded now and falls to 0 as the files are tagged.
- `check-surface.py` (design record 0060, step W1; task 2.3): the contract surface of `rdcuxhci.sys`. It reads the COFF object files the build made (the driver's below `--driver`, the core's below `--core`) and holds every external name a driver object takes from a core object (a common or an absolute symbol defining its name) to `--allow` (the declarations of `rdcuhost.h` and the xHCI part's list); a taken name is listed as it stands or, taken by an x86 object, undecorated (an x86 object's `_Name`, `_Name@n` and `@Name@n` are the C name `Name`, the form rdc-usb-core's `scripts/rules/xhci-part-entries.txt` holds; an amd64 object's names are C names already); an object may be a regular COFF one or a `/bigobj` one, and one compiled with `/GL` (the WDK's amd64 build does so unless `FORCENATIVEOBJECT=1` is set) holds no symbol table and fails the check, saying so; without `--allow` it lists the taken names. A directory that does not exist or holds no `.obj` file fails the check, so a wrong build path or a missing core build cannot pass as an empty surface. No image is built in a lane, so its count is the batch build's.
- `check-state.py` (design record 0060, step W1; task 2.3): the state inventory of `rdcuxhci.sys`. Every access to a field of the controller, the core, a device, a pipe or a transfer record, or of a host part, through any name, nested fields and arrays included, is marked read or write (an assignment, plain or compound, or an increment is a write). The source's lines are joined at each backslash-newline and it is cut into C tokens (a literal an operand whose contents are not read), the preprocessor runs line by line as C runs it (each `#define` and `#undef` at its line, an `#include` of a `src/wdm` header by a quoted name read in at its place, once, macros expanded with variadic arguments, `#` and `##` (empty arguments as C has them), the hidden names of a call's replacement as C takes them, `#pragma push_macro` and `pop_macro` kept, rescanned with what follows), the declarations are read from the expanded tokens with their scopes (every declarator of a record type, storage words, calling conventions and `__declspec(...)` before or after the type and after a declarator (a struct's too), typedefs of one, struct members, and functions, function pointers, their arrays, members and typedefs returning one; a parameter's scope its function's body, a function returning a function or array pointer included), and a small walker parses the expressions with C's precedence, so a root behind parentheses, a cast, a subscript on either side of `[]` with an index of any depth, a dereference, an address, pointer arithmetic, an assignment or an increment, and a record function's call however reached, reads as the plain form (`(hc->Core)->UsbCmd`, `b[index[i]]->Core->UsbCmd`, `((HCD_CONTROLLER (*))p)->Core`, `CONTAINING_RECORD` of a typedef, `((OFFSET) + hc)->Core` (a parenthesised name before a sign read both as a cast and as a sum), `(*(get + 1))()->Core`, `(hc++)->Core`, `(get)()->Core`, `s->get()->Core`); `PHCD_CONTROLLER a, b;` makes both `a` and `b` roots. Not followed: a call of a function not declared to return a record type, a cast to another type, a variable, member or parameter not declared with a record type (an alias, a pointer to a part of a record kept in one included), and a macro of a header outside `src/wdm`; a header's code (a static function's body) is read for declarations and macros alone; a member root is known by its name; a root's name is not hidden by an inner declaration of another type (an access through it counts as the record's); `#if` lines are not evaluated: every branch is read (expressions side by side in parentheses, as branches leave them, each carried; branches that are not each whole elsewhere, splitting an expression or each opening a block the code after `#endif` closes, read joined for their accesses, a designation or a declaration's kind through them not carried), the text once with every `#define` and `#undef` in order and once with each state that the ones inside conditionals (an include guard is none) leave a macro in, none of them taken among the states unless each branch of a conditional with an `#else` holds one (macros met in one statement combined, every state of each with every state of the others, each statement's apart; macros met only in different statements not combined), an access kept as many times as the read that found it most often, and a name or a typedef declared again in one block, as only the branches of a conditional allow, of each kind and form it is declared with; where a pointer cannot be told from an integer (a plus of two fields, a subscript of a base that designates nothing by a field) both are kept, so the inventory errs towards more paths, never fewer. Forms of C these rules do not name (a declarator, a cast or a preprocessor construct `src/wdm` does not use) are not promised to be read; the self-test cases are the forms held to. A pointer to a part of the core's state that the core holds by value (`PXHCI_EXTENSION` at `Hc`, `PXHCIHC_COUNTERS` at `Counters`, `PXHCI_TOL_RETRY` at `Hc.Retry` and the others of its `PART_PLACES`, design record 0060, step W6) is a core root whose paths begin at that place, a part held at two places giving a path at each. Without `--list` it prints the distinct (kind, field) pairs with their read and write counts, and with `--list FILE` it fails on a pair the list does not hold; with `--part-list FILE`, rdc-usb-core's `scripts/rules/xhci-part-state.txt`, it fails on an access to a field of the core's records that the part does not list, on a write of a field listed `r` and a read of one listed `w`, and on any field of a host part, the controller's own fields not held; `--file NAME`, once or more, reads those `rdcu_hcd_*.c` files alone. Each of the three runs its self-test cases on every invocation, before anything is read.
- `check-stack.py` (design record 0060, step W8; question 1414, section 9): the 98/ME frame-chain measure of `rdcuxhci.sys`. It reads the MSVC 6.0 `/FAs` (or `/FAc`) listings the build made (`.asm`, `.lst`, `.cod` under `--dir`, or `--files`), takes each function's frame from its prologue (4 for the return address, 4 for each saved non-volatile register, and the largest `sub esp`), builds the call graph from the direct calls, and reports, for each entry `--roots` names (default `HcdUrbIoRequest`, `hcdXferDone`, `HcdDevicePdoGone`), the deepest chain of live frames and its total; it holds each local frame to `--local-limit` (default 256, the record's per-local rule) and each chain to `--limit` (default 4096, the Windows 9x kernel stack; the record states no total). `--list` prints every function's frame. A `--dir` that is not there or holds no listing, a `--files` that names no listing or a file that is not there, and a listing set that holds no function fail rather than pass, so a wrong path or a build that made no listing is caught. Exit 1 while a local or a chain is over its limit, a root is not found, or an asked-for listing is not read, so the cutover's before and after listings are compared.
- `check-arrival-evidence.py` verifies first-arrival Git blob IDs and CRLF SHA-256 values from `docs/provenance/source-files.tsv` using local Git objects. It verifies the raw snapshot hash when the Windows copy has the recorded source blob ID. It checks the xHCI98 rows' permitted-region counts and the permitted line counts for `.rc` and `.manifest` rows against the installer and WDM permitted-differences inventories. It also checks that the WINUSB row in `src/wdm/ehci/ARRIVAL.tsv` records the number of `src/usbdi.c` permitted regions in `docs/provenance/ehci-permitted-differences.json`. It verifies the live msi4nt mirror against the Git blob and both SHA-256 hashes in its origin, and checks three local pin records against the expected commit. Verify the upstream branch pin separately.
- `check-arrival-sha.ps1` (roadmap question 540): every row of every arrival manifest, a file named `ARRIVAL*.tsv` anywhere among the source files (`src\wdm\ARRIVAL.tsv`, `src\wdm\ARRIVAL-mark.tsv`, `src\wdm\cm\ARRIVAL.tsv` and the other shared manifests), names a file that is there, and its `sha256_here` column is that file's SHA-256 as the working tree holds it. A file changed by hand after its row was made leaves the row stale; the check then names the manifest and the file and says to run `refresh-arrival-sha.ps1`. A manifest it cannot read as the scheme has it fails too: a byte outside ASCII, an ending other than CRLF, a header without exactly one `file_here` and one `sha256_here` (or naming any column twice), a row with another count of columns than the header, a path not from the root of the tree, a file listed twice. A manifest, and every file it lists, is read and written only through ordinary folders of the tree: a path any part of which is a reparse point (a junction or a symbolic link, which git and .NET both follow) fails, so that nothing outside the tree is hashed or written over. These containment checks assume a checkout that nothing changes while the script runs: a path is checked when the manifest is read and opened again to hash or write it, so a link put in between is not caught; they are not a defence against concurrent tampering. It needs no source repository.
- `refresh-arrival-sha.ps1 [-Manifest <path> ...]`: recomputes the `sha256_here` column of every arrival manifest, or of those named, from the files as the working tree holds them, and prints each row it changes as `<manifest>: <file> <old> -> <new>`. Every other column, the order of the rows and the header stay as they are, the file stays ASCII with CRLF endings, and a manifest whose rows all hold is not written. It writes nothing when a manifest cannot be read or a row's file is missing: edit the shared manifest directly to remove a retired file's row. Run it after changing an arrived file and commit the refreshed rows with the change. It verifies file identity by checksum. The adaptation records document which changes were made and why. `arrival-sha.psm1` holds what the two share.
- `check-imports.ps1` (tasks 0.3 and 0.10): each binary under `out\`, hidden files included, imports only what its list in `imports\` allows. For a PE image the import and delay import tables are read from the binary's bytes, with no dumper. For a VxD (an LE image) the VMM and VxD service calls are read from its code objects (below). For a 16-bit Windows (NE) image, its segments' relocation records by ordinal and by name (`imports\README.md`). A binary with no list, an image it cannot parse, and an LX image fail. The lists `imports\systems-9x.list` names are also held, row by row, to the export tables of Windows 95, 98 and ME in `docs\gap-analysis\wdm9x.csv` (task 2.4; `imports\README.md`, "Held to the systems' export tables"). The lists `imports\systems-winwdm.list` names are held the same way to what rdc-winwdm answers on Windows 95 and NT 3.1 to 4.0, `docs\gap-analysis\winwdm-names.csv` (design record 0053, section 5; `imports\README.md`, "Held to what rdc-winwdm answers"). `-Report` prints what an image imports and checks nothing, to draft a list. `imports\README.md` gives the format of the lists.
- `check-settings.ps1` (task 0.5): every setting a driver reads is written by that driver's own installation file, under a key the driver reads its settings from and on every target the file installs on, and documented in `docs\using\`, under the convention below; `settings\exemptions.allow` lists, each with its reason, the values a driver writes itself, those read on some targets only, those the test build alone reads, and the names a driver answers its embedded core from the machine rather than the registry (`settings\README.md`). Settings kept in INI files or an options string are not read yet (task 1.4). `-CoreDir` names rdc-usb-core's checkout, its root, as for `build.ps1` (default `..\rdc-usb-core`).
- `check-platform.ps1` (design record 0025): every mention of `IoIsWdmVersionAvailable` in the C sources and headers under `src\` is a row of `platform\wdm-version.allow`, by file, arguments and count; a new use fails, and a listed one that is gone fails until its row goes.
- `check-maker.py`: every program of the release download names its maker. It reads the version resource from the file itself, in PE, NE and LE (VxD) images, since Windows' own viewer shows none for a VxD on current systems, and wants CompanyName "Retro Driver Consortium", a FileDescription, a FileVersion equal to the fixed one, a ProductName and a Translation that names the string table. `maker\exempt.allow` lists the files let through with the reason; a listed file that passes fails the check. `build.ps1` and `build-release.py` run it over `out\dl\base\release`; `--self-test` runs it over made images.
- `vxd-version.py`: attaches a version resource to a linked VxD as the Windows 98 DDK's `ADRC2VXD.EXE` does (`build-pfw.ps1`), and with `--payload` writes the 16-bit form for `rdcupg.dll` and `RDCUDI.EXE` (`build-programs.psm1`, `New-Win16Version`). [The comparison](../docs/testing/version-resources.md).
- `check-names.ps1` (design record 0017, section 11.1, B2; design record 0032, section 11.1, B2): no string `xhci98`, `XHCI98`, `xhcicm`, `XHCICM`, `xhcipf`, `XHCIPFW`, `xhcimark`, `xhcinet` or `XHCINET`, matched in any case, is left in an image of the connection manager's parts or of USB4 networking (`rdcucm.sys`, `RDCUPFW.SYS`, `RDCUPFW.VXD`, `RDCUMARK.EXE`, `RDCUMK64.EXE`, `rdcunet.sys`, `rdcunet6.sys`, found by name under `src\` and `out\`), in one of their INFs (`rdcucm.inf`, `rdcucmf.inf`, `rdcunet.inf`, their `-amd64` twins, the packaged `rdcucmf.inx`) or in an `.inf`, `.inx` or `.def` of their source folders (`src\wdm\cm`, `src\wdm\pfw`, `src\vxd\pfw`, `src\wdm\mark`, `src\wdm\net`). An image's strings are its runs of printable ASCII, read as bytes and as UTF-16LE at both alignments; a text file's are its lines. `names\kept.allow` lists the strings kept, each a whole string in files of one name with its reason (record 0017, section 5.1); a row with no reason or whose string holds none of the names fails, and in a full scan so does a row matching nothing read (in a scan of `-Path` files, only a row whose file was among them is judged). A table in the script lists each part of B1 with the marker file that says it has arrived and the outputs its build makes: in a full scan every output of an arrived part must be there (today `rdcucm.sys`'s four flavours under `out\wdm`, `RDCUPFW.SYS`'s two there, `RDCUPFW.VXD`'s two under `out\vxd`, `RDCUMARK.EXE` and `RDCUMK64.EXE` under `out\wdm\mark`, and `rdcunet.sys`'s and `rdcunet6.sys`'s four flavours each under `out\wdm`), a part arrived with no outputs listed fails, and a listed output found while its part's marker is absent fails too. C sources are not read: an identifier the images do not carry stays there. Its detector's cases run on every invocation.
- `check-paths.ps1` (`docs/build-and-test.md`, "No build path in an image"): no image under `out\` but a stage's carries the tree's root, the core's or the user's folder, by name or by an 8.3 alias, or a path with a drive letter that ends as a source, header, object, library or `.pdb` does, read as bytes and as UTF-16LE at both alignments in any case. `paths\kept.allow` lists the ones let through, in test builds alone (none today); in a full scan a row that lets nothing through fails. `pe-paths.py`, which reads the images, runs its own cases first.
- `check-98me.ps1 -Root <package root> [-RequireOffers]` checks the Windows 98 SE and ME function-driver offers before packaging and during a release cut. It rejects repeated basenames regardless of case or contents, PE images other than i386, and INFs without a 9x signature in `[Version]`. It checks per-kind and test offers, including the separately staged Realtek offer, and skips offer READMEs. With `-RequireOffers`, it exits 1 if it finds no offer files. The release cut uses the switch, and packaging uses it when the pinned inventory lists an offer for 98 SE and ME. The archive checks verify the same payload bytes (design records 0002, section 9.11, and 0137).
- `check-keys.ps1` (roadmap task 8.6; design record 0049): no private key reaches a tracked file, a package or a log. It reads every file git tracks and every file not yet added that `.gitignore` does not exclude, every file under `out\` and every `.log` file under `obj\` (with `-Path <folder>`, every file under that folder instead), as bytes, and fails on a file named `.pfx`, `.p12`, `.pvk` or `.snk` and on any file holding a PKCS #12 file's start or key bag type, an unencrypted PKCS #8 RSA key, a PVK header, a CryptoAPI private key blob, a PEM private key block or a Base64 PKCS #12 file's start, the text forms read as bytes and as UTF-16LE at both alignments. A certificate, a signed image and a signed catalog pass. It sees no password and no key in another form. Its detector's cases run on every invocation.
- `compare-sections.py compare <before> <after>` (rdc-usb-core's design record 0051, section 8): the images of two builds of `out\wdm`, made by the same script in the same tree, compared section by section under masks located from each image's debug directory (each entry's time stamp, a CodeView record's signature and age where it lies in a section), the masks checked to be the same in both builds and each inside its structure, the CodeView records compared apart; `plant` writes copies with one byte changed outside the masks, the control's second half (`docs/testing/cm-move-steps.md`).
- `check-helper-build.ps1 -Log <log> -Image <image>`: a build of `rdcuhlpr.sys` is WDK 7.1's `WXP` target (the kit's `_NT_TARGET_VERSION SET TO WINXP` line in the log), links libraries from `lib\wxp\i386` alone but `lib\crt\i386\safecrtnt.lib`, and its header, read from the image's bytes, is subsystem Native 5.00, section alignment 0x80, checksum set. WDK 7.1 builds an unknown target for Windows 7 without stopping, and no header field shows it, so the log is read. Run by `build-wdm.ps1` after each helper link.

`common.psm1` holds what they share: the list of source files, from git. It is a module, loaded with `Import-Module`, rather than a script each check dot-sources: PowerShell refuses to dot-source a file whose language mode differs from the caller's, and a module may be loaded across that line. Under constrained language mode the checks still do not run, since they read bytes through .NET types that mode does not allow.

### How a VxD's service calls are read

A VxD calls VMM and other VxDs by `int 20h` (bytes CD 20) followed by a dword: the service number in the low word, the device id in the high word, bit 15 of the service word marking the jump form (VMMJmp, VxDJmp). VMM patches each into a direct call when it first runs, so on disk every call is intact.

The check reads the LE header, the object table and the page map, lays out each object as the loader would from its pages (a zero-filled page is zeros; an iterated, compressed, invalid or range page is refused, since its bytes are not the file's), and parses every page's fixup records. In every object, not only those flagged executable, it reports every CD 20 whose six bytes no fixup touches, as `vxd!DDDD.SSSS` (device and service in hex, the jump bit cleared); a call that straddles two pages of its object is seen, since the object is laid out whole. Every object is scanned because VMM maps a VxD's objects into one flat ring-0 space where any byte can run: code in an object flagged as data still calls what it calls. A CD 20 under a fixup is an address the loader relocates, which no service call carries, so it is not counted; and since a fixup can thus hide bytes, every record is validated before any byte is marked, and a malformed one refuses the image: a source type or flag the format does not define, an empty source list, a target that is not an object of the image (object 0 included) or lies past its size, or a field outside its page's object. An LE image that names modules in its import table, or has a fixup to an imported module or through the entry table, is refused.

A byte scan can match an operand or a constant inside a code object, so the list is a superset of the calls: a false match fails the build, and is then listed with a note saying it is not a call, or the scan is refined. A small table of device ids (from the Windows 98 DDK's `VMM.H` and `IFS.H`) gives a name for the output; the number is the identity.

### The settings check

A setting is a registry value named `RdcUsb` and the rest of the name (`AGENTS.md`). The check holds C source to this convention, and refuses what it cannot read rather than passing it. It is there to catch mistakes in honest code and to fail where it cannot be sure, not to stand against an author set on hiding a read; where a construct would need a clever analysis to read, it is refused outright with a message saying so.

What a driver reads:

- Every string the C source spells is read as the compiler reads it: lines spliced first (a backslash-newline inside a name or a literal joins it), adjacent literals joined (`L"Rdc" L"UsbX"` is `RdcUsbX`), escapes decoded (`L"Rdc\x55sbX"` is `RdcUsbX`), object-like macros defined as strings expanded. Comments are not read. Every branch of `#if` is read, `#if 0` included. C names (functions, macros, tables) are matched with their case, as C matches them.
- A string that is the prefix and a name is a setting read. A string that differs from the prefix only in case (`rdcusbX`), the bare prefix, or a fragment of it (`Rdc`, `RdcU`, `RdcUs`, as a macro holding part of a name would be) is refused: write each name out whole, with the prefix as it is spelt.
- Wherever a value name is handed to the registry, it must be one the check can read. The places are: the Name field of an `RTL_QUERY_REGISTRY_TABLE` (an assignment, or an initializer's third or `.Name` member); the value-name argument of `ZwQueryValueKey`, `NtQueryValueKey`, `NdisReadConfiguration` (a counted string), `RegQueryValueEx`, `RegGetValue`, `SHGetValue`, the VMM's `_RegQueryValueEx` (also under the name `PfwRegQueryValueEx`, `RDCUPFW.VXD`'s) and `CM_Read_Registry_Value`; and every function or function-like macro of the driver's own that passes one of its parameters on to such a place, followed to every caller. There the name must be a literal, a macro defined as one, an element of a table of literals, either arm of a conditional of those, or the enclosing function's own parameter. Anything else is refused (a name built with `swprintf` or `RtlAppendUnicodeToString`, or made by stringizing with `#`, among them), and so is a reader named other than in a call (its address taken), since its calls could not be followed. This is how xHCI98's drivers name their values (`#define HCD_VALUE_ISOLATION L"XhciDeviceIsolation"` passed to `hcdReadDword`, a table of literals in its `src\cm\cm_reg.c`).
- A value is taken at the value it has when it is read, so a variable that holds a name must not change. A counted string is followed to the `RtlInitUnicodeString`, `NdisInitUnicodeString`, `RTL_CONSTANT_STRING`, `NDIS_STRING_CONST` or `DECLARE_CONST_UNICODE_STRING` that sets it in the same function, and must be set there exactly once, from a name of the kinds above; any other assignment to it or to a member, a step, or its address handed to any call but a registry read, write or delete (or the driver's own function that passes it on to one) makes its name unknown, and the read is refused. A table of literals is an array initialized with literals alone; an element assigned or stepped, an address taken, or the table named whole anywhere but in `sizeof` or a count macro (`RTL_NUMBER_OF`, `ARRAYSIZE`), in any file, makes it no such table. A table of structures is read member by member: an array of a structure the file defines, each element braced, its members in order or as `.Member =`; a member every element gives as a literal, a macro defined as one, `NULL` or `0` is a table of those names, read at `name[i].Member` (WINUSB 1.4's `ntos.c`, `Config[k].WName`). That member of an element assigned, stepped or its address taken, an element or the table used whole but in `sizeof` or a count, makes its names unknown; the other members may change. A table declared `static` is held in its own file alone, since another file's name spelt the same is not it. A table of structures declared `const` may be handed on whole or have an element's address taken, since nothing can change it through what is handed on; its member is then read through a pointer too, `p->Member`, when `p` is declared in the reading function (a parameter or a local) as a pointer to the structure type and every object of that type the sources hold is a `const` table the check read: an object of the type that is no such table, a cast to a pointer to it, or `sizeof` of it (which an allocation would take) refuses the read, and so does a table of the type whose member an element gives as other than a literal (a table read in part). A function's own `static` array of literals (`static const char *const names[] = { "a", NULL };`) is read at `names[i]` in that function, whatever arrays of the name hold elsewhere; an element other than a literal, a macro defined as one, `NULL` or `0`, the array not `static`, or an element assigned, stepped, its address taken or the array named whole there but in `sizeof` or a count refuses it.
- A table may be filled by a list macro, as `{ XHCI_QK_VALUE_NAMES(HCD_QK_WIDE) }` is, the list in rdc-usb-core's `xhci_quirk.h`: its initializer is expanded as the preprocessor expands it (each function-like macro's body, its parameters replaced, `##` pasted, the result rescanned) and read as a table of the literals it makes, every element of it a name read at any element's read. A macro defined more than once, stringizing (`#`), a variadic macro, a paste that makes no single token or an element that is still no literal leaves it no table, and the read is refused.
- A folder with a `core.commit` builds against rdc-usb-core's files at that commit (`build-wdm.ps1`, `build-ehci.ps1`), so its names may be spelt through the core's macros. The check reads the core's headers at that commit (`git show`), from the folder that folder builds against: the core's `src/xhci`, and for `src\wdm\ehci` its `src/include`, so that two pins at different commits do not define one folder's macros twice; for their `#define` lines alone: their code and their literals are the core's, not reads of this driver's. Where the core's checkout or that commit cannot be read, the check fails rather than read the folder without them.
- A `.reg` file writes a setting under `HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb`, or under the `Parameters` key of the folder's own service: the base name of the image the folder's `sources` (`SOURCES`) builds, `TARGETNAME` (`src\wdm\ehci`'s `rdcuehci`), where an NT driver's parameters live. A value under another service's key, or under the service's key itself, is not written for the folder.
- A registry value read under a name without the prefix, by the same read (one call, or one table) as settings named with it, is refused: a setting is named `RdcUsb` and the rest. A read that names no setting is not a setting's, as the WDM driver's reads of Windows' own setup state, and is left alone.
- A string handed to the registry as a key's path is not a value's name. A literal run, or a macro whose whole body is one and which is defined once, every use of which hands it whole (through casts and parentheses) to a function at an argument that takes the path of a key or another named object, and never a value's name, is a key's name: neither read nor refused. Those functions are `RtlQueryRegistryValues`, `RtlCheckRegistryKey`, `RtlCreateRegistryKey`, `RtlWriteRegistryValue` and `RtlDeleteRegistryValue` (the path), `InitializeObjectAttributes` (the object's name, a counted string followed as at a read), `RegOpenKey`, `RegCreateKey` and their `Ex` forms and the VMM's, and every function of the driver's own that passes its parameter on to one. So `L"RdcUsb"` passed as the path relative to `RTL_REGISTRY_SERVICES` names `Services\RdcUsb`, and a key the driver creates by name is a key. A string also handed anywhere else, or among the names that reach a value read or write, is read as a value's name as before.
- A token paste (`##`) in a macro makes a name no token spells. A paste whose fixed parts can spell the name of a function or macro that takes a value name (a macro parameter standing for anything), as `#define QUERY RegQueryValue##ExW`, is refused: spell the call out. A paste that can make no such name (`L ## s`, `assert_##name`) is let through.
- In assembler source, data strings (`db` and the like, parts and numeric bytes joined) are read the same way, and a registry read service named at all (`_RegQueryValueEx`, `CM_Read_Registry_Value`, the `Get_Profile_` services) is refused: the name it is handed is a register's value. A setting a VxD reads is read in its C code.

Which installation file writes it: a driver is a folder. A source file belongs to the nearest folder at or above it, up to `src\`, that holds an installation file (`.inf` or `.reg`), and only the installation files in that folder write values for it; a folder with none is a driver where a `self-written` or `program-written` row of the exemption list names it (RDCUPFW.VXD, which the installer installs: `src\vxd\pfw`), and a value read there that no row names fails as one written by no installation file. Another driver's INF writes nothing for it, and a setting named in a file under no such folder (a shared header) fails: a setting's name is spelt in its driver's own folder.

The keys a driver reads its settings from, the convention a write is held to (as xHCI98's drivers read theirs: the driver key through `IoOpenDeviceRegistryKey` with `PLUGPLAY_REGKEY_DRIVER`, and one machine-wide key under `Services` relative to `RTL_REGISTRY_SERVICES`):

- the driver key: `HKR` with no subkey, in an AddReg named by the install section (`DDInstall`) or its `.CoInstallers` section;
- the hardware key: `HKR` with no subkey, in an AddReg named by its `.HW` section;
- the service's `Parameters` key: `HKR,Parameters`, in an AddReg named by an AddService's service install section;
- the key for every controller at once: `HKLM,"SYSTEM\CurrentControlSet\Services\RdcUsb"`, in any AddReg an install reaches, or that key in a `.reg` file.

For a driver's read, a write anywhere else (another root, another subkey, `HKR` in a section where it means another key, an event log or interface section, `[ClassInstall32]`) writes no setting, and the message names where it went. Which of these keys a read uses is not read from the source, since the key is a handle opened elsewhere: a read is satisfied by a write under any of them. For the NT NDIS 3.0 miniport, `oemsetup.inf` writes its setting to the adapter's `Parameters` key. The check reads the DWORD value list in `[FileConstants]` that `[InstallOption]` passes to `UTILITY.INF`'s `AddValueList` for that key.

What counts as written:

- In an INF, only AddReg sections an install reaches, on each target separately, as Setup selects them: Windows 9x (a `$Chicago$` or `$Windows 95$` signature) reads the undecorated models section and the undecorated install section; NT x86 reads the undecorated models section (Windows 2000 reads no decoration, and a later version that matches none falls back to it) and each models section decorated `NT` or `NTx86`, with or without an OS version, and takes for each install name `.NTx86`, then `.NT`, then the undecorated section, the first that exists; NT amd64 reads only models sections decorated `NTamd64`, never the undecorated one, and takes `.NTamd64`, then `.NT`, then the undecorated section. From each install section: its `.HW`, `.CoInstallers`, `.Services` (each AddService's service install and event log install sections) and `.Interfaces` (each AddInterface's install section) sections, and the sections `Needs` names. An INF that installs no device is read through `[DefaultInstall]` in its form for each target. `[Strings]` is substituted, in directives and in fields; a backslash at the end of a line continues it; a quoted field may hold a comma. Another INF named by `Include` is not followed, and an INF with no signature Setup reads installs nothing.
- In an AddReg row, the value name, the third field, and only when the flags write a value: a delete row (0x00000004), a key-only row (0x00000010, 0x00002000) and an overwrite-only row (0x00000020) write none. A subkey of the name is not the value. Flags the check cannot read as a number fail.
- In a `.reg` file, a value line (`"name"=data`) under the key for every controller, not a deletion (`"name"=-`) and not a line under a deleted key (`[-key]`). A `.reg` value counts on every target.

A value read must be written on every target its driver's INFs install on: on each target, some way one of them installs there writes it (a folder may hold an INF for each device its binary serves). A value read on some targets only is listed in `settings\exemptions.allow` with the targets and the reason; a value the driver writes itself and reads back is listed there with where it writes it, and a value the test build alone reads (`RdcUsbQemu...`) is listed there by name, and a name the driver answers its embedded core through `OsGetConfig` from the machine, reading no registry value of it (rdc-usb-windows' `rdcuehci.sys` and the core's `RdcUsbAmdSmbusRev`), is listed there with the one source file that answers it; each is then exempt from being written by the installation file, not from being documented. A row that matches no read, a self-written row whose source does not write the value, a test-build row whose value can be read by the release build, a host-answered row whose name reaches a registry read or is spelt outside its source file, and a row whose docs page does not document it all fail (`settings\README.md`).

[`scripts/settings/programs.list`](settings/programs.list) identifies the user-mode programs. A name a program's source spells is held to this instead of its folder's installation file: a driver's installation file somewhere in the tree writes it, a driver writes it itself (a self-written row of `settings\exemptions.allow`, its write held to the source as for any such row: the Tree reads the port switchover's record, `RdcUsbIntelPortSwitchResult`, so), or the program writes it and a driver in the tree reads it, or one program of the list writes it and another, of a different row, reads it (the installer writes the mark service's `RdcUsbMarkRestart`, which the service reads; roadmap question 706); and `docs\using\` documents it. On Windows 9x, an INF's AddReg write under `HKLM\SYSTEM\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)` counts only toward a user-mode program's setting name, because the USB printer port monitor stores its settings there. Two lists then let findings of the programs through, each by its own rule, and the build counts the rows of both on the line before its last:

- **The names of parts not yet arrived**, `settings\not-arrived.allow` (maintainers: "Merge with a listed, counted allowance"), put to them as: "The installer and Tree branch is at the point you set for coming back: all eight programs build, 16 host suites pass, and about 14,000 lines of mode 4, NUSB payload and Stor98 are removed. The strict settings check still stops the whole build on it, for three kinds of finding: 62 setting names of parts not yet arrived (connection manager, port filter, networking, UAS), 19 reads of registry values whose names are data rather than settings (device ids, INF and file names, BIOS value lists), and 2 mark-service names that will be renamed. How should the branch get into dev?" A row is `name | part | reason`; the part is one of `connection manager`, `port filter`, `networking`, `UAS`, `mark service` and `class package`, or `install record` for a row of the install's record that has a setting's form and is never a registry value (design record 0057, section 19). A row lets its name through, unwritten and undocumented, where a program's source names it, and in `src\include` outside every driver, where the connection manager's exchange headers are; a name without the prefix only as the mark service's, which is renamed when that part arrives (`AGENTS.md`: no setting name is shared with xHCI98, and a setting is named `RdcUsb` and the rest), and only where it is read beside settings in a program. A row never lets through a read in a driver folder. The check fails on a name that no row lists, on a row whose name no program and no such header names any more, and on a row whose name a driver's installation file in the tree now writes (its part has arrived: the row is removed, and the name is held to the rule of every setting).
- **The sites whose value names are data**, `settings\data-names.allow` (maintainers: "A stated rule for data names"), put to them as: "The 19 places where the installer and Tree read registry values whose names are data (a device id, an INF or file name, a BIOS value name), not RdcUsb settings: the settings rule was written for settings. How should the check treat them for good?" A row is `file | function | kind | why it is not a setting`, one row for each site in that function the check cannot read (a function with two such sites has two rows); the kind is one of `device id`, `device object name`, `INF or file name`, `SilentClasses entry`, `take record`, `install record`, `BIOS value name` and `Windows value name`. A site is a value name handed to the registry that the check cannot read, or a reader named other than in a call (the Tree hands `acpi_reg_value` to the ACPI walk as its reader). The file must be a program's source; a row for a driver's file is refused, and a driver's site is never let through. The check fails on a site of a function no row names, on a function whose sites and rows differ in number, and on a row whose function has no such site any more.

A value name that is the answer of a function whose whole body is one `return` is read through it: the names the returned expression can be, read in that function (the Tree's `tr_level_value_name`, which answers `RdcUsbLogVerbosity` or `RdcUsbCmLogVerbosity`, and `tr_pfw_name`, a member of the port filter's table of names). A function defined more than once or also a macro, one whose answer is no name the check can read, and one that answers with its own parameter are refused.

The EHCI driver uses `RDCU_EHCI_FLAVOUR_QEMU` in `src\wdm\ehci\sources` under the same rule, and the check recognises that macro too.

What the test build alone compiles: code in the first branch of `#ifdef XHCI_FLAVOUR_QEMU`, or of an `#if` whose condition is `defined(XHCI_FLAVOUR_QEMU)` alone or and'ed (`&&`) with anything, with no `|` or `?` in it; never an `#elif` or `#else` branch. `src\wdm\sources` defines `XHCI_FLAVOUR_QEMU` for the qemu flavour alone, and the check holds it to that: the macro is named in a folder's `sources` only inside its `!IF "$(BUILD_ALT_DIR)" == "chk_qemu"` branch, and no C source or header defines it.

Registry names are matched without case, as the registry matches them. What is documented is the name written out whole, with its case, in any `.md` or `.txt` file under `docs\using\`.

## The FDSNAP host check

Run `check-fdsnap.ps1 -Msvc6 <MSVC 6.0 path> -Out <scratch folder>` by hand
to build and run the FDSNAP C self-tests. It runs separately from `build.ps1`.

## Other folders here

`gap\` holds the scripts of the gap analysis, and `names\` those of the name collision check and the names check's kept list, `kept.allow`. `arrival-wdm\` holds the arrival of xHCI98's bus driver in `src\wdm` and the Windows side of the moves of controller logic into rdc-usb-core (roadmap task 2.11; `arrival-wdm\README.md`). The former NT-line comparison for `src\wdm\ehci\usbdi.c` is recorded in `docs\legal-provenance.md`, with its plan and permitted differences under `docs\provenance`. The arrival checksum check verifies its destination. `settings\` holds the settings check's exemption list.
