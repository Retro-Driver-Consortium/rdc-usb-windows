# 0012 - The packages, the F6 floppy, the 64-bit test signature and the integration guide

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the package design.** The maintainers' two-archive answer is entered in section 11.14 (roadmap question 2028). Written for Phase 8, which the maintainers started (maintainers: "Start now (Recommended)"; `roadmap.md`, question 124). The layout of the packages is the roadmap's (task 8.1, as xHCI98's); the rest below, the F6 floppy's form, the test certificate and where its key is kept, the build's packaging step, is described in this record; the points of section 10 are answered (maintainers; roadmap questions 125 to 128). The certificate's subject is a user-visible string, the maintainers' (roadmap question 125). Section 11, the class drivers of rdc-usb-class-drivers in every package (the maintainers' decision, roadmap "The goal", "The class drivers always installed with the USB drivers"), is described in this record; its questions Q7 and Q8 are settled by the maintainers' statements on what is copied by default (roadmap questions 178 and 179), Q5, Q6 and Q9 to Q12 decided under their standing instruction (roadmap questions 176, 177 and 180 to 183), and Q13 is answered by the maintainers (roadmap question 184). Section 11.10, an amendment for rdc-usb-class-drivers' test set (its record 0015), has its question 593 decided under the maintainers' standing instruction. Its step 2 (section 11.9) is made for the six INF-only packages of the pin then (a seventh, the PTP minidriver's, came with a later pin): the pin, the table, the checks and the floppy's change, with roadmap questions 195 to 197 decided under the same instruction; no WDM class binary exists yet.

The release 1 package layout decision in roadmap question 2038 replaces Q5's earlier answer. Section 11.3 gives the file mapping and section 11.13 gives the download layout.

**Roadmap:** tasks 8.1 (the packages), 8.3 (the F6 floppy), 8.4 (the integration guide), 8.6 (the 64-bit test signature); readings for 8.5 (the 64-bit build, which exists since task 2.2). Section 11: tasks 8.8 (the pin of rdc-usb-class-drivers) and 8.9 (the class drivers in the packages), with the class drivers' side of 8.3 and 8.6 and the package side of 11.30. Not here: 8.2 (the install by hand, read for the 64-bit and 2000 packages in `testing/rdcuxhci-first-reading-nt-family.md`), 8.7 (Windows 8 to 10 opt-in, the installer's).

**What it was written from.**

- This repository at `e6d64bf` (`dev`): `AGENTS.md`; `roadmap.md`, Phase 8; design record 0001, sections 4.5, 6.1 and 6.3; `src/wdm/rdcuxhci.inf`, `rdcuxhci-amd64.inf`; `scripts/build-wdm.ps1`; `tests/guests/rdcu-nt/make-package.ps1`, whose throwaway signing this record's script follows.
- xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`: `src/txtsetup.oem` (git blob `fad52416540896f319c5f880f247da493eeef7d0`) and `src/txtsetup-amd64.oem` (blob `857e95b712766cae5b455bd41a1d63a50ba7d347`), which arrive; `scripts/package/package-common.ps1`, its table of family places (`$script:FamilyLayout`), and `scripts/package/make-testcert.ps1`, read for the layout and for xHCI98's way with its test key, not copied.

## 1. What this record settles

1. `txtsetup.oem` and `txtsetup-amd64.oem` arrive in `src/wdm` by the arrival method of design record 0001 (section 2).
2. A script makes the three family folders from the build, and the build calls it (section 3).
3. A script makes the F6 floppy image of each NT folder (section 4).
4. A script test-signs the 64-bit folder with a certificate of this project whose key is kept in a password-protected `.pfx` outside the repository (section 5; question 3).
5. `docs/using/integration.md` is the guide to the F6 floppy, nLite, NTLite and DISM (section 6).
6. Every family folder carries the class drivers of rdc-usb-class-drivers for its systems, pinned as rdc-usb-core is, and the installer always installs them where they apply (section 11).

## 2. The text-mode Setup descriptions

Both files arrive through `scripts/arrival-wdm/arrival.py` (two rows of its plan, `wdm-xhci98.json`; two rows of `src/wdm/ARRIVAL.tsv`), checked line by line as an INF is, their comment lines left out. The names are those decided in design record 0001, section 6.1, applied by rdc-usb-core's rename map, which already holds them: the text-mode Setup keys `XHCI98` and `XHCI98W2K` become `RDCUXHCI` and `RDCUXW2K`, the image and service `xhci98` become `rdcuxhci`, the helper `xhcihlpr.sys` `rdcuhlpr.sys`, the INF `rdcuxhci.inf`, and the four hardware ids `USB\RDCUXHCI_ROOT_HUB`, `_HUB`, `_HUB30` and `_COMPOSITE`. One line rule (`permitted-differences.json`) gives the disk and choice names the wording of record 0001, section 6.3 (inventoried wording approved in roadmap question 30): "xHCI98" replaced by "RDC" (`RDC USB 3 Driver Disk (32-bit)`, `RDC USB 3 Controller (32-bit Windows 2000/XP)`, `RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)`, and the x64 pair). A second line rule makes `RDCUXW2K` the 32-bit default (maintainers; roadmap question 128; section 4). Nothing else changes: the options, files, ids and `[Config.*]` sections are xHCI98's.

xHCI98 writes the comments of these files with `#`, which text-mode Setup reads as comments; the arrival tool read `.oem` files as INFs, whose comments start with `;`, so it now takes a `#` line of a `.oem` file as a comment too. The comments were rewritten after the arrival (maintainers: "Rewrite on arrival"): the technical reasons kept, xHCI98's task, record and gate names and a date removed.

## 3. The packages (task 8.1)

`scripts/make-packages.ps1` makes `out\pkg\<flavour>\` for each flavour from `out\wdm\<arch>\<flavour>\` and `src\wdm`:

| Folder | Files | Windows |
|---|---|---|
| `98-me\` | `rdcuxhci.inf`, `rdcuxhci.sys` (x86) | 98 SE, ME |
| `nt-x86\` | `rdcuxhci.inf`, `rdcuxhci.sys`, `rdcuhlpr.sys` (x86), `txtsetup.oem` | 32-bit 2000 to 10 |
| `nt-x64\` | `rdcuxhci.inf`, `rdcuxhci.sys` (amd64), `txtsetup.oem` (from `txtsetup-amd64.oem`); after section 5, `rdcuxhci.cat` and `rdcutest.cer` | XP x64, Server 2003 x64, 64-bit Vista to 10 |

and beside them the F6 floppies (section 4): `rdcu-f6-x64.img` always, `rdcu-f6-x86.img` when `make-packages.ps1` is given `-CdI386` (the build is not, so it makes the 64-bit one alone and says so). This is xHCI98's family layout for the files this project has so far: 98 SE and ME get no helper and no text-mode Setup file; the helper is x86 alone. The script holds every name to 8.3, every file an INF's `[SourceDisksFiles]` or a `txtsetup.oem`'s disk `d1` names to its folder (the helper excepted in `98-me\`, where only the INF's NT sections name it), and each image to the build's own bytes; each flavour's folder is made anew, so nothing of an earlier run stays.

The qemu flavour's packages are made too, for the guest readings; they are not for publishing (design record 0001, the flavours).

**The build's step.** `scripts/build.ps1` calls `make-packages.ps1` once every folder is built (it was called right after `src/wdm`'s build until the packages carried the script installer, `tools\rdcuinst\RDCUSCR.EXE` and `RDCUSC64.EXE`, both in every package, from `src/installer`'s build; design record 0002, section 9.3). The import check reads every binary under `out\`, and an image directly under a folder named for a flavour was that flavour's alone; a package's images are under `out\pkg\<flavour>\<family>\`, so the check now takes the nearest folder named for a flavour on the binary's path, which leaves `out\wdm\<arch>\<flavour>\` as it was.

## 4. The F6 floppy (task 8.3)

`scripts/make-f6-floppy.ps1 -Package <nt folder> -Out <image>` writes a 1.44 MB FAT12 image (2,880 sectors, the 3.5-inch high-density geometry; boot sector, two FATs of 9 sectors, 224 root entries) holding in its root `txtsetup.oem`, the files it names on its disk `d1` and the catalog each of those INFs names where the folder holds it, and no other file of the folder (section 11.6; roadmap questions 181 and 197; until the class drivers came into the folders it held every file of the folder, `rdcutest.cer` of the signed 64-bit folder included): text-mode Setup reads `txtsetup.oem` from the root of A: and finds the disk by its tag file, `\rdcuxhci.sys`. It is written byte by byte by the script, with no other tool; the label is `RDCU_F6` and every file's time the earliest a FAT entry holds, so a package always gives the same image. The boot sector holds no loader (INT 18h).

The 32-bit option `RDCUXW2K` needs Microsoft's `USBD.SY_`, `HIDCLASS.SY_` and `HIDPARSE.SY_` from the CD being installed, which no package carries (`AGENTS.md`); `-CdI386 <folder>` copies them from the user's own CD into the image. `RDCUXW2K` is the 32-bit default (maintainers; roadmap question 128), set by one line rule of the arrival (`[Defaults]`, `scsi = RDCUXW2K`; xHCI98's default is its first option): so `make-f6-floppy.ps1` refuses a folder whose `txtsetup.oem` has a disk `d2` without `-CdI386`, and no 32-bit floppy is made without the user's CD. `RDCUXHCI` stays in the list for a floppy a user makes by hand without the three files.

**A system put on a USB disk** (roadmap question 1196). `RDCUXW2K` carries a fourth file of the CD, `USBSTOR.SY_`, on a `driver` line of disk `d2` with no `[Config.usbstor]` section, so text-mode Setup makes the `usbstor` service `Start` 0 (group `SCSI miniport`) and the installed system loads `usbstor.sys` with `rdcuxhci.sys` at its start. Without it the service stays `Start` 3, the disk's device under the root hub is never started at the first start from the disk, and that start stops with STOP 0x7B, c0000034 (`testing/phase8-f6-install-usb-disk.md`). Like the other three, `USBSTOR.SY_` is Microsoft's: it is not tracked here and no package carries it; `make-f6-floppy.ps1 -CdI386` copies it from the user's own CD when the 32-bit image is made, and the image is not made without `-CdI386`. `RDCUXHCI` is unchanged, so a system it puts on a USB disk is expected not to start from it (inferred from the first reading, whose option had no such line; not read with `RDCUXHCI`). Graphical Setup's Installing Devices sets the service back to `Start` 3 (XP's `usbstor.inf`; the same record, reading 6), so this keeps the system on a USB disk starting only until graphical Setup installs the disk's device; what keeps it past that is question 1197, open.

The 32-bit set carries the helper on its `dll` line, as xHCI98's does: text mode copies the option's files to `%windir%\OemDir`, and graphical Setup installs the controller from `rdcuxhci.inf` with that folder as its source, so a file the INF copies and the set lacks leaves the controller without a driver (the comment of `src/wdm/txtsetup.oem`). It stays (maintainers; roadmap question 126; section 10, Q2).

## 5. The 64-bit test signature (task 8.6)

`scripts/sign-test.ps1 -Package out\pkg\<flavour> [-Pfx <file>]` writes `nt-x64\rdcuxhci.cat` with WDK 7.1's MakeCat over the folder's INF and image (its `OSAttr` 5.2 to 10.0), signs the image in place and the catalog with WDK 7.1's SignTool, SHA-1 (Vista and 7 without later updates read no SHA-256 signature), and writes the certificate's public half as `nt-x64\rdcutest.cer`; then it makes `rdcu-f6-x64.img` again. The 32-bit folders are not touched (task 8.6: the 32-bit INF names no catalog).

**The certificate and its key** (maintainers: roadmap questions 125 and 127). A self-signed code-signing certificate, RSA 2048, its subject `CN=rdc-usb drivers - test signing (not trusted)`, kept with its key in one password-protected `.pfx` outside the repository, as xHCI98 keeps its own: `-Pfx` names it, else the environment variable `RDCU_TESTSIGN_PFX`, and a path inside the repository is refused whether git ignores it or not. `sign-test.ps1 -Create -Pfx <file>` makes it: Windows makes the certificate and key in the current user's store, the script exports them to the `.pfx` under a password asked twice and deletes them from the store; it writes the public half beside the file as `<name>.cer` and prints the thumbprint, and never writes over a `.pfx` that is there. The password is read at run time (`Read-Host -AsSecureString`), never echoed, written or logged; unlike xHCI98's pvk2pfx and SignTool `/p`, it is passed on no command line: for the signing the script imports the `.pfx` into the current user's store, not exportable, SignTool reaches it there by the thumbprint, and the script deletes it from the store with its key when it ends, signed or not. Where the `.pfx` is, is decided by where the filesystem resolves it: the existing file, or for `-Create` the folder it is made in, and the repository root are resolved through junctions, links and drive or UNC aliases (`GetFinalPathNameByHandle`) and compared; a path that cannot be resolved is refused, and so is a `.pfx` with a second hard link. Before the import the script reads the `.pfx` without touching the store (`Get-PfxData`): it must hold one certificate with its private key and nothing else, and that certificate must not be in the current user's store already. One `finally` then removes that certificate alone, whatever stops the run, Ctrl+C included; `-Create` likewise removes only the certificate it made, by the thumbprint `New-SelfSignedCertificate` returned, from the user's My store and from its intermediate CA store, where `New-SelfSignedCertificate` puts a copy, each only where that thumbprint was not there when the run began (nothing when the run stops before the thumbprint is known); it compares the two passwords in their unmanaged copies, which it zeroes; writes both files with `-NoClobber`, deletes a `.pfx` it made when the `.cer` cannot be made, and refuses a `.pfx` named `.cer`.

**The password file, for the test key only** (maintainers; roadmap questions 1344 and 1345). The maintainers decided that the 64-bit test packages may be signed without anyone at the console: `sign-test.ps1 -PasswordFile <file>` reads the password from a file the caller made, for `-Create` as for the signing, in place of the console's prompt, and without the option the console asks as before. It is for this project's test key alone; release signing never uses it and stays a separate step the maintainers take by hand before the first release. The test key is made once with a password of 32 characters drawn from a cryptographic generator, and the key and its password file are kept together in a folder outside every repository and off any synchronised folder. The script holds the password file to the `.pfx`'s rules: resolved where the filesystem resolves it, through junctions, links and drive or UNC aliases, and refused when that lies inside the repository, when it cannot be resolved, when it is not a file or has a second hard link, or when it is the `.pfx` or its `.cer`, by name or by the object each is. It is opened when the password is needed, shared for reading alone, the handle checked to be the object those checks were made on, with one link, and closed once read. The file holds the password alone, printable ASCII, at most 1,024 bytes, with at most one line end after it; anything else is refused, the message naming the file and never its content. It is read unbuffered into one buffer of the script's own, its bytes go into a `SecureString` one at a time, and the buffer is then zeroed: the password is never made a managed string, never written to the output, a log or a transcript, and passed on no command line. `-Create` reads it once, where the console asks twice. `tests/test-sign-test.ps1` holds the cases (`testing/test-key-password-file.md`).

It is a test signature: 64-bit Vista and later load the package only in test-signing mode with the certificate in Root and TrustedPublisher. No real signing key is used or looked for; how releases are signed is the maintainers' (task 8.6).

What the script signs, every `.sys` and every catalog the INFs of `nt-x64\` and its subfolders name, and the key check over the tracked files, the packages and the logs, are design record 0049 (proposed).

## 6. The integration guide (task 8.4)

`docs/using/integration.md`: which folder for which Windows; the F6 floppy and its two 32-bit choices; nLite (text-mode driver from `txtsetup.oem`), NTLite and DISM (`/Add-Driver ... /ForceUnsigned`, for `install.wim` and `boot.wim`); test-signing mode and the certificate for 64-bit Vista to 10; Windows 8 to 10's own driver. It is a user document and says what the software does; what was read is in `testing/`.

## 7. What stays

The INFs, the images and the build of `src/wdm` are unchanged. The guest readings' own package script, `tests/guests/rdcu-nt/make-package.ps1`, stays as it is, with its throwaway certificate.

## 8. How it is tested

- The build: the full build makes both flavours' packages and floppies; `arrival.py check` passes with the two new rows; the import check's self-tests pass with its changed rule.
- The floppy: read back with a FAT reader other than the script's (QEMU's `vvfat` is not one; 7-Zip's FAT reader is), each file compared with the package's.
- Emulator readings (`testing/phase8-f6-and-test-signing.md`): Windows 2000 SP4 and XP SP3 text-mode Setup with the F6 floppy on QEMU's `qemu-xhci`, a USB keyboard and a USB stick, installing onto a disk behind the controller where Setup offers it, else onto the IDE disk with the controller started after Setup; 64-bit Vista and 7 in test-signing mode loading the test-signed package.

## 9. Order of work

1. The arrival of the two files; the arrival check (done with this record).
2. The packaging and floppy scripts and the build's step; the full build (done).
3. The signing script; a signed package (done).
4. The guide (done).
5. The readings of section 8 (done in part: `testing/phase8-f6-and-test-signing.md`; installing onto a USB disk, XP x64 and Server 2003 x64 not read).

## 10. Questions for the maintainers

Each with its options; the recommendation is this record's, and none is adopted.

- **Q1. The test certificate's subject** (roadmap question 125). (a) `CN=Retro Driver Consortium Test Signing (not trusted)`, the draft first proposed. (b) `CN=Retro Driver Consortium (RDC) Test`. (c) Another wording of the maintainers'. Recommended: (a): it names the provider as Windows shows it and says the signature is not a trusted one, as xHCI98's subject does. First put with the draft and another wording as its options; the maintainers asked "Why need test signing text? Can it be specifically for this usb project only?", and it was put again. Answered: (c) (maintainers: "rdc-usb project name (Recommended)"; `roadmap.md`, question 125), put to them as: "Phase 8 (Q125): the test-signing certificate's name (only a label Windows shows as the 'publisher' when test-signing mode is on). Make it specific to this USB project?" The subject is `CN=rdc-usb drivers - test signing (not trusted)` (section 5).
- **Q2. Whether the 32-bit F6 set carries `rdcuhlpr.sys`** (roadmap question 126). (a) Yes, on its `dll` line, as xHCI98's set does. (b) No, and the 2000 and XP sections of the 32-bit INF installed in graphical Setup without the helper. Recommended: (a): graphical Setup installs the controller from the floppy's files in `OemDir`, and the INF copies the helper. Answered: (a) (maintainers: "Yes, as xHCI98 (Recommended)"; `roadmap.md`, question 126), put to them as: "Phase 8 (Q126): should the 32-bit F6 floppy set carry the helper driver rdcuhlpr.sys too?"
- **Q3. Where the test key is kept** (roadmap question 127). (a) In the signing user's certificate store, not exportable, as first built. (b) A password-protected `.pfx` outside the tree, as xHCI98 keeps its own. Recommended: (a): no file holds the key and no password passes on a command line; another machine or maintainer makes a certificate of its own, and a machine trusts each by its `rdcutest.cer`. Answered: (b) (maintainers: "Password .pfx outside tree"; `roadmap.md`, question 127), put to them as: "Phase 8 (Q127): where is the test-signing key kept?" Section 5 describes it as built.
- **Q4. The default option of the 32-bit `txtsetup.oem`** (roadmap question 128). (a) `RDCUXHCI`, as xHCI98's, which never asks for a second disk. (b) `RDCUXW2K`, which keeps a USB keyboard working into graphical Setup but asks for three files of the CD on the floppy. Recommended: (a), until the readings of section 8 show what each option gives on 2000 and XP. Read once each since (`testing/phase8-f6-and-test-signing.md`): on XP with (a) the USB keyboard did not answer the unsigned-driver questions of Installing Devices, and with (b) it did; 2000 was read with (b) alone. The recommendation is left for the maintainers to weigh against the second disk (b) asks for. First put with (a) recommended; the maintainers asked "Why got XP and 2K difference again?", and it was put again. Answered: (b) (maintainers: "Default to the 2nd choice (Recommended)"; `roadmap.md`, question 128), put to them as: "Phase 8 (Q128): the difference is the F6 choice, not 2000 vs XP. With the default choice, XP's three unsigned-driver prompts appear before the USB keyboard works; the second choice (three Windows CD files copied onto the floppy) lets the USB keyboard answer them. Which should be the floppy's default?" Section 4 describes it as built.
- **Q5. Where the class files sit in a family folder** (roadmap question 176; section 11.3). (a) In the family folder itself, beside `rdcuxhci.inf`. (b) In a subfolder of each family folder, `class\`. (c) In a folder of their own beside the family folders, as xHCI98's `USBDRV\FREE`. Recommended: (a): the decision says "into every package folder", and a Device Manager search of the folder then finds every driver of the package for a device. Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (a), taken, and [an independent review] agreed. The words in brackets stand in for a name in the instruction as given. Added with it: the mapping from source to package is kept apart from the package's layout (section 11.4).

  Replaced for release 1 by the option (c)-style layout in roadmap question 2038 (maintainers: "adopt xHCI98's USBDRV style in the Windows package. The basic drivers (installed by default) stay where they are, flat in each family folder beside rdcuxhci.inf, with cm\ unchanged. The offered drivers - rdc-usb-function-drivers' class drivers and manufacturers' drivers, not installed by default - move out of the family folders into a root `USBDRV\<kind>\<family>\` tree, type first then OS, using the same kind names as the function-drivers release package. Each `USBDRV\<kind>\<family>\` is a complete Have Disk set. EXTDRV\ is unchanged."). Section 11.3 gives the current mapping.

  Ruling under the maintainers' standing instruction (recommended option): Setup treats `rdcuflpn.inf` as Basic (design record 0002, section 9.7). It stays flat in `nt-x86\` and `nt-x64\` with its Basic default and staging. Select all and `/allclass` cover eligible Class and Manufacturer offers only. The 98 SE and ME floppy INFs are Class and stay in `USBDRV\floppy\98-me\`. Both bulk choices start off. Fresh offers start unticked, with the existing UAS default.

- **Q6. The two floppy INFs of 98 SE and ME in `98-me\`** (roadmap question 177; section 11.3). (a) Both there; the installer takes the one for the system, the guide names the file for an install by hand. (b) `rdcuflpm.inf` in `98-me\me\`. (c) `rdcuflp9.inf` left out. Recommended: (a), with a reading on ME of what its hardware wizard does with the two. Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (a), taken, and [an independent review] agreed. The words in brackets stand in for a name in the instruction as given.

  Question 2038 moves both 98-family floppy INFs to `USBDRV\floppy\98-me\`.
- **Q7. A class driver where Windows' own driver for the kind is present** (roadmap question 178; section 11.5). (a) Windows' own kept; this project's copied to the install folder only. (b) Staged, left to Windows' ranking. (c) This project's bound in place of Windows'. Recommended: (a): no binding Windows makes is changed, and the package and the run still always carry the driver. Settled by the maintainers' statements (maintainers: "UAS should be copied by default") and (maintainers: "Class are meant to be copied by default no? Only manufacturer ones not?"): (a); Windows' own counts as serving a device only where an installed INF binds its ids (section 11.5).
- **Q8. Whether the user can leave the class drivers out** (roadmap question 179; section 11.5). (a) No choice of the set; the UAS box and the 98 SE storage box stay. (b) One box for the set that can be unticked. (c) A box for each driver. Recommended: (a), the maintainers' "always brought along". Settled by the maintainers' statements (maintainers: "UAS should be copied by default") and (maintainers: "Class are meant to be copied by default no? Only manufacturer ones not?"): (a), the basic and class sets copied by default, the UAS box ticked by default, `/nouas` unticking it; the manufacturers' drivers not copied by default (Q13).
  The maintainers' confirmation in roadmap question 1862 replaces the UAS default stated here. Section 11.5 gives the current rule.
- **Q9. How the WDM class binaries are built** (roadmap question 180; section 11.4). (a) By rdc-usb-class-drivers' own build at the pinned commit, its import lists read from the checkout by this build's import check. (b) By a script of this repository from the pinned sources, with lists kept here. Recommended: (a): one build description and one import list per binary, kept by the repository that owns it and checked again here. Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (a), taken, and [an independent review] agreed. The words in brackets stand in for a name in the instruction as given.
- **Q10. The class drivers and the F6 floppy** (roadmap question 181; section 11.6). (a) Not carried; installed after Setup. (b) The UAS driver as a text-mode Setup option. Recommended: (a), as roadmap question 172 does for `rdcuehci.sys`. Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (a), taken, and [an independent review] agreed. The words in brackets stand in for a name in the instruction as given.
- **Q11. The INF-only packages in `nt-x64\` and the signature** (roadmap question 182; section 11.7). (a) Carried unsigned, as arrived. (b) A catalog line added to each in rdc-usb-class-drivers, the catalog made and test-signed here. Recommended: (b), if a reading shows 64-bit Vista and later asking before it installs them. Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (b), taken, and [an independent review] agreed. The words in brackets stand in for a name in the instruction as given.

  Question 2038 moves the offered amd64 sets and their catalogs to `USBDRV\<kind>\nt-x64\`. The Basic NT floppy INF stays flat.
- **Q12. The pin for the packages** (roadmap question 183; section 11.2). (a) `src/wdm/class.commit`, its own, beside `src/nt/class.commit`. (b) One pin shared by both builds. Recommended: (a): each pin moves when its own consumer has been read at the new commit. Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (a), taken, and [an independent review] agreed. The words in brackets stand in for a name in the instruction as given.
- **Q13. How the manufacturers' drivers are offered** (roadmap question 184; section 11.5). (a) Per detected device, unticked. (b) One opt-in box, unticked. (c) Both. Recommended: (c): a device present is named and chosen; a device plugged in later has the box; nothing is copied without a tick. Answered: (c) (maintainers: "(c) Both (Recommended)"), put to them as: "Windows installer: manufacturer-specific drivers (bound to vendor/product IDs, e.g. Realtek card readers, Wacom PenPartner, touch-screen ID lists) ship in the package but are not copied by default. How should the installer offer them?" The option chosen reads: "Devices present now are listed by name, unticked; plus one unticked box to copy the rest for devices plugged in later. Unattended mode and the script installer take them by switches." The other options were "(a) Per detected device" and "(b) One opt-in box".

## 11. The class drivers in every package

**Why.** The maintainers decided that the class drivers are always installed with the USB drivers, assembled here (maintainers: "In rdc-usb-windows (Recommended)"; roadmap, "The goal", "The class drivers always installed with the USB drivers"): this repository pins rdc-usb-class-drivers as it pins rdc-usb-core, builds its WDM class binaries into every package folder, and its installer always installs them; the downloads become two (roadmap task 13.5). This section describes that layout; its choices are Q5 to Q12 of section 10 (roadmap questions 176 to 183). Nothing of the build changes with it.

**What it was written from.** rdc-usb-class-drivers at `01f90794703c21f6771cec92ff07c105ec29d05a`: `README.md`; `docs/roadmap.md` ("Decided"; Phases 0, 4, 5 and 11; questions 7, 17, 21, 25 to 27, 75 and 76); `src/inf/README.md` and its six INFs, read for their signatures, model sections, `CatalogFile`, `[SourceDisksFiles]` and `LayoutFile` lines. This repository: `scripts/make-packages.ps1`, `scripts/build-nt.ps1`, `src/wdm/core.commit`, `src/nt/class.commit`, design record 0002, sections 8.2 and 9.1. xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`: `scripts/package/package-common.ps1` (blob `1e70a3c0d6d810b1cecf03dca1eae8db2530905c`), its three downloads and their folders, read for the layout, not copied.

### 11.1 What there is to carry

rdc-usb-class-drivers has, at that commit, two kinds of file for these packages:

- **The INF-only packages** of `src/inf` (its task 11.2): six INFs that carry no binary and bind a driver Windows already has, or that a storage pack has put on Windows 98, to a device kind.
- **The WDM class binaries**, built by its WDM front ends beside the cores (its "Decided"). None is built yet: the UAS driver's front end is its task 4.3, the storage driver's its task 5.1, the later kinds' in its Phases 7 to 11. The arrived installer already expects the UAS driver as `rdcuas.inf` and `rdcuas.sys` (design record 0002, section 9.1); the other binaries are not named yet, and each name is rdc-usb-class-drivers' under the rules both repositories share (`rdcu`, 8.3, the collision check).

Not for these packages: the class framework stand-ins and the upper sides for Windows 95 and NT 3.1 to 4.0, which serve the systems of the roadmap's Phases 15 to 17, not the three families of section 3; and the HID core, which on 98 SE to 10 has no WDM binary of its own, Windows' HID class serving there. They go with the packages of those phases.

### 11.2 The pin (task 8.8)

`src/wdm/class.commit` (Q12) names the commit of rdc-usb-class-drivers whose WDM class binaries and INF-only packages the packages carry, in the form of `src/wdm/core.commit`: comment lines, then one line, the full commit. For now it is a sibling checkout, `..\rdc-usb-class-drivers` beside this repository, else `-ClassDir` or the environment variable `RDCU_CLASS_DIR`, as `scripts/build-nt.ps1` finds it for `src/nt`; a git submodule once rdc-usb-class-drivers is pushed, as decided for rdc-usb-core (roadmap task 0.6; maintainers: "Long term as git submodule, but for now [we] have sibling checkout until it's pushed to the remote."). The build reads `git -C <class> rev-parse HEAD` and stops when it is not that commit, unless the folders it takes (`src/class/inf` and each front end's) are that commit's there; changes in that checkout's working tree under them are warned about and built as they are, and such a build is not one of that commit, as `build-nt.ps1` holds `src/nt/class.commit`.

`src/nt/class.commit` already pins rdc-usb-class-drivers for the NT image, `rdcuusb.sys`, which links its storage and HID cores (design record 0006, section 2). It stays that image's pin. The two pins may name different commits, as `src/wdm/core.commit`, `src/nt/core.commit` and `src/vxd/core.commit` each name rdc-usb-core's for their own folder: a pin moves when its consumer has been read at the new commit, and the NT image and the class binaries are read on different guests. The file is made in the commit that first takes a file of rdc-usb-class-drivers into a package.

#### UAS port driver include at the interim class pin

The UAS build script at class pin 29fca38f omits the class include
directory from the IOS port driver compile. The storage source at that
pin includes rdcutypes.h from that directory. The Windows class wrapper
applies the include flag from rdc-usb-function-drivers e3137752 when the
pinned scripts/build-uasfe.ps1 has Git blob
9300b9aed76ff0bf272967e11df6df0715c31510.

The wrapper verifies the checkout script's Git blob with the normal
line-ending filter before applying the fix. A working-tree edit that
changes this blob stops the build even if the generic pin check warns
that changed files will be built. The wrapper writes the adjusted script
under obj/basic/uas and resolves its script-relative paths against the
class checkout. Other UAS script blobs run directly from the checkout.
The class pin, source checkout and package layout remain as specified
above. The wrapper still forwards -CoreDir for older pins.

The host fixture checks the added flag, the script-relative path, the
checkout bytes, the refusal of a modified script and direct execution for
a different blob. The full build and package reading at the affected pin
is recorded in [the pin reading](../testing/function-driver-pin-29fca38f.md).

The [earlier release 1 pin](../testing/function-driver-pin-770293e6.md) carried this include flag in
the class script itself.

### 11.3 What each family folder gains (task 8.9)

Superseded in part by section 11.14's later answers on the defaults.
Replaced for release 1 by design record 0002, section 9.7 (the maintainers' later answers); the earlier text below is kept as history.

**Release 1 layout (task 8.13, question 2038).** Q5 now uses an option (c)-style `USBDRV\` tree. The earlier mapping below records option (a).

From 0.1.5.0 the three `USBDRV\uas\` rows of the table below no longer describe the download: the UAS driver, its bridge and `rdcuas.cat` are in the family folders beside `rdcuxhci.inf` (maintainers: "I would like the UAS driver, instead of being placed in USBDRV in the release, to be placed together with the HCD folders."; design record 0072, sections 2.2 and 2.4). The rows stay as the layout of 0.1.1.0 to 0.1.4.0 and as the names Setup keeps for the copies under the install folder.

Basic drivers stay flat in `98-me\`, `nt-x86\` or `nt-x64\`, beside `rdcuxhci.inf`. In `98-me\` this includes the Bulk-Only driver and bridge (`rdcumsc.inf`, `rdcumsc.sys`, `rdcumsio.inf`, `rdcumsio.pdr` and `RDCUMSBT.TXT` when carried). The NT Basic set includes `rdcuflpn.inf` in both NT family folders. The `cm\`, `cm\tbnet\` and development `winwdm\` layouts are unchanged.

| Package folder | Offered or test files |
|---|---|
| `USBDRV\uas\98-me\` | `rdcuas.inf`, `rdcuas.sys`, `rdcuasio.inf`, `rdcuasio.pdr` |
| `USBDRV\uas\nt-x86\` | `rdcuas.inf`, `rdcuas.sys` |
| `USBDRV\uas\nt-x64\` | `rdcuas.inf`, amd64 `rdcuas.sys`, `rdcuas.cat` when test-signed |
| `USBDRV\floppy\98-me\` | `rdcuflp9.inf`, `rdcuflpm.inf` |
| `USBDRV\printer\98-me\` | `rdcuprn.inf`, `rdcuprn.sys`, `rdcuprmn.dll` and `rdcuprnm.inf` |
| `USBDRV\gamepad\98-me\` | `rdcupad9.inf`, `rdcupad.sys` |
| `USBDRV\gamepad\nt-x86\` | `rdcupad2.inf`, `rdcupadx.inf`, `rdcupad.sys` |
| `USBDRV\gamepad\nt-x64\` | `rdcupadx.inf`, `rdcupad.sys`, `rdcupad.cat` |
| `USBDRV\midi\98-me\`, `USBDRV\midi\nt-x86\` | `rdcumidi.inf`, `rdcumidi.sys` |
| `USBDRV\midi\nt-x64\` | `rdcumidi.inf`, `rdcumidi.sys`, `rdcumidi.cat` |
| `USBDRV\serial\98-me\` | `rdcuser9.inf`, `rdcuser.sys`, and from 0.2.0.0 `rdcusrpd.vxd` |
| `USBDRV\serial\nt-x86\` | `rdcuser2.inf`, `rdcuser.sys`, and from 0.2.0.0 `rdcuserc.inf` |
| `USBDRV\serial\nt-x64\` | `rdcuser2.inf`, amd64 `rdcuser.sys`, `rdcuserc.inf` and `rdcuser.cat`, all four or none as the pinned function-driver release has them (design record 0280, section "Setup on 64-bit Windows") |
| `USBDRV\ptp\98-me\` | `rdcuptpm.inf` |
| `USBDRV\cdc\nt-x86\` | `rdcucdc.inf`, manufacturer's `rdcucdcm.inf` |
| `USBDRV\cdc\nt-x64\` | `rdcucdc.inf` |
| `USBDRV\network\nt-x86\`, `USBDRV\network\nt-x64\` | `rdcurnds.inf` |
| `USBDRV\storage\98-me\` | Realtek reader INF `rdcurtsm.inf` and its `RdcuMsc.Copy` file `rdcumsc.sys` |
| `USBDRV\video\98-me\`, `USBDRV\video\nt-x86\` | `rdcuvdu.inf`, `rdcuvdu.sys` and the standalone viewer when carried (`rdcucam.exe`) |
| `USBDRV\test\uac1\98-me\` | `rdcuuac1.inf`, `rdcuuac1.sys`, `README.TXT` |

The x64 UAS, gamepad, MIDI, audio and serial Have Disk sets keep the
function-driver release signatures and all their pinned bytes. The shared certificate for the signed
offers is at `USBDRV\rdc-usb-function-drivers.cer`. The package and its base
download carry exactly one copy, byte-identical to the function-driver
release. Package fixtures reject a missing, changed or misplaced copy.

The base download inventory reads the function-driver pin. Each omission
must match a pinned file. If the package carries an omitted file at its
mapped destination, the check requires removal of the omission. The
function-driver release's root documents have no package destinations.
When the installer declaration disables UAS, the pin inventory skips the
UAS payload. When it enables UAS, the inventory checks every pinned UAS
file byte for byte, including the x64 SYS and CAT. Windows signing
verifies the signed x64 set and preserves its files.
Fixtures cover unused omissions, a carried Audio file, disabled UAS and
a pinned file without a destination.

The rulings on the split were made under the maintainers' standing instruction (recommended option): UAS belongs to the class tier and is offered. The Realtek reader folder carries its own copy of `rdcumsc.sys` while the basic `rdcumsc.inf` stays in `98-me\`. The webcam pair and viewer go together under `USBDRV\video\`, and the test set goes under `USBDRV\test\uac1\98-me\` in place of `test\98-me\uac1\`. The test set is selected separately as section 11.10 describes. On 98 SE and ME, Setup gives the install folder priority on `DevicePath`, then adds the selected offer folders that fit. Setup names each omitted folder for manual browsing. The External drivers page projects the current function selections. On a rerun, move or uninstall, the previous flat-copy journal identifies the offer folders to withdraw, including files or folders no longer in the package. Realtek keeps its separate journal.

On 98 SE and ME the webcam's selection governs copying its Have Disk files,
including where an installed INF serves the camera or the service read is
inconclusive. Copying offers the INF through DevicePath. The NT webcam
staging rules in record 0062 still apply on NT. The UAS image placement
takes its source from the selected copy's USBDRV path. A selected offer
that does not fit on DevicePath is reported for manual browsing in the plan
and final steps. The 9x flat journal also supplies the previous selections
for reporting withdrawn copies. Host fixtures check the copy paths,
selection changes and DevicePath limits. Packaging checks its offer paths
against the installer's per-family table.

Each offered folder is a complete Have Disk set. It includes the files its INFs list under `[SourceDisksFiles]` and the applicable decorated sections, and the amd64 catalog where the folder requires one. Apply the 8.3 and duplicate-name checks to each such folder.

Setup reads offered drivers from `USBDRV\` for the running Windows family and acts on the ticked choices. On Windows 98 SE and ME it follows the `DevicePath` handling of xHCI98 3.6.0.0 (`README.md`, "Downloads", and `xhciinst/inst_eng.c`): copy each ticked folder to `USBDRV\<kind>\98-me\` under the install directory and add that path to `DevicePath` at `HKLM\Software\Microsoft\Windows\CurrentVersion` so the hardware wizard can find the driver at first plug. Unticked folders are left in the extracted package. Uninstall uses the journal to remove the entries and copies Setup added. On Windows 2000 and later, Setup stages or pre-installs the ticked drivers from the matching `USBDRV\<kind>\<family>\` folders.

**Checks for this layout.** Verify the base archive against the mapping, check the INF file lists and the amd64 UAS catalog, and check that the 8.3 and duplicate-name rules apply within each folder. On Windows 98 SE and ME, read selection, first plug and uninstall with both ticked and unticked drivers, including the folder copies and `DevicePath` entries. On NT, read staging of a ticked driver and a manual Have Disk install from the extracted package. The new package wording in the README and user guides is draft wording for the maintainers.

The class files sit in the family folder, beside `rdcuxhci.inf` (Q5): the decision says "into every package folder", and a Device Manager search of the folder then finds every driver of the package for a device. xHCI98 carried its free pack in a folder of its own beside the family folders, `USBDRV\FREE` (`$script:WdmFreeFolder`), in its second download alone; that form is Q5's option (c).

**Which drivers.** The packages carry all three sets of rdc-usb-class-drivers, as its record 0011 defines them: the basic set (HID, Bulk-Only storage, UAS, CD/DVD, the HID class stand-in) and the class set (the other class drivers, bound by class ids), which the installer copies by default; and the manufacturer set, drivers bound by vendor and product id (WINUSB 1.4's Realtek card reader path, the PenPartner path of usb-wdm-free's `absptr`, the id lists of touch screens), which it does not copy by default (section 11.5; the maintainers' statements there). Which set each driver belongs to is that repository's split, written in its record 0011; the seven INF-only packages are taken as the class set (`rdcucdc.inf` lists boards by id but binds `usbser.sys` by class ids too).

**Realtek network drivers.** No Realtek network driver is planned in rdc-usb-class-drivers: its network drivers are not carried (maintainers: "network drivers in wdm free are not copied over."; maintainers: "Network drivers are not copied over as there will be a universal network driver pack soon that user will install separately."; its design records 0002 and 0003, where usb-wdm-free's `net/rtl815x` is outside), and its one network file is `rdcurnds.inf`, an INF that binds Windows' own RNDIS driver (its question 77). A Realtek USB network driver can reach a package here only from rdc-usb-external-drivers, as xHCI98's third download carried Realtek's RTL8157 and RTL8159 INFs and its driver for 8 and 8.1. Realtek USB network drivers are carried, as manufacturers' drivers offered as question 184 answers, only until a separate WINLAN package exists (maintainers: "Realtek network drivers should not be copied inside once a separate WINLAN package becomes available."); from then on no package ships or copies them, and the installer may point the user to WINLAN. WINLAN is an external package, not of this project, whose availability is not yet known. (roadmap task 13.5).

The INF-only packages, by the systems `src/inf/README.md` gives for each, read again against each INF's signature and model sections:

| File | `98-me\` | `nt-x86\` | `nt-x64\` | The systems it is taken on |
|---|---|---|---|---|
| `rdcuflp9.inf` | Yes | - | - | 98 SE (and 98 first edition, Phase 20) where a storage pack has put `USBSTOR.SYS`, `USBNTMAP.SYS` and `USBMPHLP.PDR` and the floppy child binding is present (its header; rdc-usb-class-drivers question 76, whose gate is the system, the dependency files and the floppy child binding) |
| `rdcuflpm.inf` | Yes | - | - | ME |
| `rdcuprnm.inf` | Yes | - | - | ME, which ships `usbprint.sys` and `usbmon.dll` with no INF that binds them to a printer (its header) |
| `rdcuptpm.inf` | Yes | - | - | ME, using its own `STI.PTPUSBSection` |
| `rdcuflpn.inf` | - | Yes | Yes | 2000 and later, x86 and x64 |
| `rdcucdc.inf` | - | Yes | Yes | 2000 and later, x86 and x64 |
| `rdcurnds.inf` | - | Yes | Yes | XP to 7, x86 and x64 (its models are decorated `NTx86.5.1` and later and `NTamd64`: 2000 matches none) |
| `rdcucdcm.inf` (manufacturer set, from its `src/manufacturer/inf`) | - | Yes | - | 2000, x86 (its undecorated `[Models]`; its `NTx86.5.1` and `NTamd64` sections are empty): the whole-device ids of `rdcucdc.inf`'s composite boards, split out by that repository's task 0.11; not copied by the installer (roadmap question 1827) |

`rdcuflp9.inf` and `rdcuflpm.inf` match the same two ids (`USB\Class_08&SubClass_04&Prot_00` and `Prot_01`), and on ME both are found in `98-me\` (Q6).

The WDM class binaries, by the systems each serves, filled in as each front end is built and pinned (a proposal; each kind's record in rdc-usb-class-drivers decides its systems):

| Driver | `98-me\` | `nt-x86\` | `nt-x64\` | The systems it is taken on |
|---|---|---|---|---|
| UAS, `rdcuas.sys` and `rdcuas.inf` | Yes (x86) | Yes (x86) | Yes (amd64) | 98 SE, ME, 2000 to 7; never in the run on 8 to 10, as xHCI98 (design record 0002, section 9.1, `uasInclude`) |
| Bulk-Only and CBI storage (rdc-usb-class-drivers task 5.1; its name to come) | Yes | - | - | 98 SE where roadmap task 11.21 finds no storage driver (98 first edition, Phase 20); ME and 2000 and later have Windows' own (rdc-usb-class-drivers question 7, option (a), adopted there for the work) |
| Audio, MIDI, video, serial, printers, game pads (its Phases 7 to 11) | As each kind's record says | | | |

A WDM 1.0 binary built for x86 is one image for 98 SE, ME and 32-bit 2000 to 10, so the same bytes go to `98-me\` and `nt-x86\`, as `rdcuxhci.sys`'s do; whether a kind's INF is one file for both families is that kind's, as `rdcuxhci.inf` is one. `nt-x64\` takes the amd64 build. A kind with no amd64 build (rdc-usb-class-drivers question 17, the width of each core, open) is absent from `nt-x64\`, and the installer says it is not for that system.

### 11.4 The packaging's checks

`make-packages.ps1` takes each class file from the pinned checkout, the binaries and their INFs from that repository's build (Q9) and the INF-only packages from its `src/class/inf`, by a table of family places beside its own, and holds them to the rules it holds its own files to. The table maps each source file, by its path in rdc-usb-class-drivers, to its place in the package (the flat family folder for Basic drivers or `USBDRV\<kind>\<family>\` for offers, along with its set), and is the only place that names a source path: that repository's planned split into folders, or a later rename there, changes the table's sources and not the package's folders (roadmap question 176).

- **8.3 names, and no name twice in a folder.** A class file whose name is that of another file in the same folder fails the packaging, whichever repository each comes from. The shared certificate at `USBDRV\rdc-usb-function-drivers.cer` keeps its release name as the only 8.3 file-name exemption in `USBDRV\`. Each name is held to `names-to-avoid.md` (roadmap task 0.9) by the collision check of the repository that chooses it.
- **Each INF's files.** Every file an INF names under `[SourceDisksFiles]` is in its folder, as now. None of the seven INF-only packages has that section: `rdcuflpm.inf` copies ME's own `USBSTOR.SYS` and `USBNTMAP.SYS` from ME's media by its `LayoutFile`, and `rdcucdc.inf` names Windows' own files through its in-box sections; a file taken from Windows' layout is not looked for in the folder.
- **Each image the build's bytes**, compared after the copy, as now; each class file likewise against its source in the checkout.
- **The notices.** Each class INF keeps the `SPDX-License-Identifier` and `Copyright` lines that rdc-usb-class-drivers' `docs/legal-provenance.md` records as kept; an INF without either fails the packaging. No licence file is added to a family folder; what licence texts a download carries is task 13.5's (roadmap question 196).
- **The import check.** The build's import check reads every binary under `out\`, the packages included. A class image is checked against its import list, rdc-usb-class-drivers' own at the pinned commit (its task 0.4, checked against Windows 98 first edition as well by its task 0.10), read from the checkout (Q9); an image with no list fails the build, as one of this repository's does. The flavour rule of section 3 stands.
- **The installer's package check** (design record 0002, section 9.1) requires each class part the build carries, as it does the UAS driver: the build's statement of what it carries grows by one entry for each class part.

Each flavour's folder is made anew, as now. The qemu flavour takes rdc-usb-class-drivers' qemu build of a binary where that repository makes one, else its release build, and says which.

### 11.5 The installer: copied by default, where each applies (task 11.30)

Superseded in part by section 11.14's later answers on the defaults.
Replaced for release 1 by design record 0002, section 9.7 (the maintainers' later answers); the earlier text below is kept as history.

The maintainers confirmed the UAS box's initial state in roadmap question 1862 (design record 0002, section 9.7, M5). Where UAS is offered, its box starts ticked when the user selected the USB 3.0 (xHCI) option at the start of the installer and unticked otherwise. Under option (a) of that question, UAS stays in rdc-usb-function-drivers' class set, the user can change the selection, and `/nouas` clears it and leaves UAS out of the run. That option retains the exclusion of UAS on Windows 8, 8.1 and 10. This replaces the initial checkbox state in section 10, Q8, and in this section's paragraph that begins "The decisions already made stand".

Two statements of the maintainers, given with the decision: (maintainers: "UAS should be copied by default"); (maintainers: "Class are meant to be copied by default no? Only manufacturer ones not?"). A further statement, on the basic set: (maintainers: "Basic drivers will only be staged by installer if the existing system does not have it.")

The three sets are those of rdc-usb-class-drivers' record 0011: basic (HID, Bulk-Only storage, UAS, CD/DVD, the HID class stand-in), class (the other class drivers) and manufacturer. The basic set is copied by default but staged and bound only where the system has no driver of its own for that device kind: where the system has its own, the second way below (copied to the install folder only); where nothing serves the kind, the third (staged and bound); "has its own" meaning an installed INF whose models bind the device's ids.

Every front end installs the class drivers with the USB drivers, updates them with them and removes them at the uninstall. Every driver of the basic and class sets, the UAS driver included, is copied to the system by default: always in the package and always in the run, with no choice that leaves the set out (Q8, settled by the statements). Each driver then goes one of three ways on the system it meets, decided before any change and said in the log and the summary:

1. **Not for this system.** Its family, version or architecture is not one it serves, or a file or binding it needs is absent: `rdcuflp9.inf` on 98 SE without a storage pack's `USBSTOR.SYS`, `USBNTMAP.SYS` and `USBMPHLP.PDR`, or without the floppy child binding; `rdcurnds.inf` on 2000; the UAS driver on 8 to 10; a kind with no amd64 build on 64-bit Windows. It is left out and nothing of it is copied.
2. **Windows' own driver serves the device**, or the user's NUSB on 98 SE as task 11.21 finds it: an installed package, an INF of Windows' or NUSB's on the system, binds the device's ids by its models. A binary present without such an INF is not evidence: ME ships `usbprint.sys` with no INF that binds a printer, so on ME `rdcuprnm.inf` goes the third way. That driver is kept; this project's is copied to the install folder (design record 0002, section 9.2) and neither staged nor bound, so that the user can choose it by hand in Device Manager (Q7). The installer moves no binding; where an INF of Windows' and this project's match the same id, Windows ranks them by its own rules (rdc-usb-class-drivers question 21). On 98 SE the storage box of task 11.25 stays the way to migrate from NUSB's storage driver.
3. **Nothing serves the kind.** It is staged and bound to the devices present, so that a device plugged in later finds it.

What counts as Windows' own driver for a kind, on each system, is a table of the installer's, read from the media as design record 0002, section 8.2, reads the controllers: for each kind, the INFs that bind its ids and the driver each installs, among them `usbstor.inf` and `usbstor.sys` on ME and 2000 and later, a printer INF naming `usbprint.sys` on 2000 and later (not on ME), an INF of Windows' naming `usbser.sys` that matches CDC ACM's class ids, Windows' UAS driver and its INF on 8 and later, and on 98 SE none of these but the user's NUSB. The evidence is always an INF whose models bind the device's ids, read with the driver file it names, for every kind alike; a file alone never counts. It is detected per device kind and not inferred from the version alone (`architecture.md`, "USB support already on the system"). Which way a driver goes on a system where rdc-usb-class-drivers holds no reading of it is that repository's rule (its question 27, open, and its task 11.3): under its recommended option a driver goes the third way only where its test records hold a passing reading on that system, and the second way otherwise.

The decisions already made stand, with the statements: the UAS box starts ticked where the UAS driver is for the system (98 SE, ME, 2000 to 7) and is not offered where it is not (8 to 10); `/nouas`, as arrived, unticks it, and the UAS driver is then left out of the run and nothing of it copied, the one way to leave a driver of the basic and class sets out; the storage rule of task 11.21 and its box (task 11.25). The class drivers' page of task 11.1 becomes a report of the way each driver goes, with those two boxes and the manufacturers' drivers.

**The manufacturers' drivers** are carried in the packages and not copied by default ((maintainers: "Class are meant to be copied by default no? Only manufacturer ones not?")). They are offered as the maintainers answered Q13 (maintainers: "(c) Both (Recommended)"): each one whose vendor and product ids match a device present, or one Windows has recorded, listed by the device's name, unticked; and one opt-in box, unticked, that copies the rest for the system, for devices plugged in later. A ticked one goes the way of the three above. The unattended mode and the script installer take them by switches, drafted with the installer's design.

A Realtek USB network driver among them is offered so only until a separate WINLAN package exists (maintainers: "Realtek network drivers should not be copied inside once a separate WINLAN package becomes available."); from then on the package neither ships nor copies it, and the installer may point the user to WINLAN, an external package whose availability is not yet known (section 11.3).

### 11.6 The F6 floppy

The class drivers are not put on the floppy (Q10). `make-f6-floppy.ps1` writes the files the folder's `txtsetup.oem` names on its disk `d1` and `txtsetup.oem` itself, no longer every file of the folder, and the installer installs the class drivers after Setup, as roadmap question 172 does for `rdcuehci.sys`. Text-mode Setup loads only the drivers its `[SCSI]` options name; the one class driver Setup could use, the UAS driver for installing onto a UAS disk, would need an option of its own and readings of its own (Q10, option (b)). The 1.44 MB image keeps its room for the `-CdI386` files. The floppy also holds the catalog each of its INFs names by a `CatalogFile` line where the folder holds it, `rdcuxhci.cat` once the 64-bit folder is signed; `rdcutest.cer` is not put on it (roadmap question 197).

### 11.7 Test signing for `nt-x64\`

Test signing covers Windows-owned images and catalogs. The complete x64
UAS, gamepad, MIDI and audio sets retain the signatures from the
function-driver pin, including the catalog beside each INF. Release
packaging and release test signing both require the checked-in release
inventory pin. Development packages and development signing may use a
different pin. When development signing uses the release pin, it
verifies and preserves the carried signed function-driver sets.

`sign-test.ps1` signs every image in `nt-x64\` and makes and signs the catalog each INF there names, with the one test certificate of section 5: for each class INF, the catalog of its `CatalogFile.NTamd64` or `CatalogFile` line, over that INF and the files it copies from the folder (MakeCat, `OSAttr` 5.2 to 10.0, SHA-1, as section 5). The 32-bit folders stay untouched (roadmap question 44).

The seven INF-only packages name no catalog, as arrived. On 64-bit Vista and later Windows is expected to ask before it installs a package it cannot verify, even one whose files are all Windows' own and signed, which would stop the unattended mode and the script installer at a prompt; this is to be read. Q11 proposes, if the reading shows the prompt, a `CatalogFile.NTamd64` line in each INF of `nt-x64\`, added in rdc-usb-class-drivers, and the catalog made and test-signed here, so that a machine that trusts `rdcutest.cer` installs everything in `nt-x64\` without a prompt in test-signing mode.

### 11.8 How it is tested

- The packaging, once the pin and the INF-only packages are in: each INF in the folders of section 11.3 and in no other; each check of section 11.4 failing on a planted fault (a long name, a name twice in a folder, a missing file, an image with no import list); a build with the checkout at another commit stopped.
- The floppy: the images the same, file for file, with the class files in the NT folders.
- The installer, in emulators, named so: 98 SE without and with NUSB 3.3, ME, 2000 SP4, XP SP3, 7 SP1 x64 in test-signing mode and 10: each INF-only package going the way of section 11.5 for that system and the log saying so; the uninstall removing what the install put there and nothing else; the reading of Q11 on 64-bit 7.

### 11.9 Order of work

1. This section and the roadmap's tasks 8.8, 8.9 and 11.30 (done with this section).
2. The pin and the INF-only packages in the folders (tasks 8.8 and 8.9), with the checks of section 11.4 and the floppy's change of section 11.6.
3. The installer's three ways for the INF-only packages (task 11.30).
4. Each WDM class binary, in the commit that pins the front end that makes it.
5. The two downloads (task 13.5).

Step 2 is made for the six INF-only packages: `src/wdm/class.commit` names rdc-usb-class-drivers `74358da0778dcae5aa3ddf4a4a07e0c441f3f0a3`; `scripts/make-packages.ps1` holds the checkout to it and copies the six by its one table into the folders of section 11.3, all of the class set, `rdcucdc.inf` carried as one class INF until that repository splits off its Windows 2000 ids of composite boards (roadmap question 195); the checks of section 11.4 that act on an INF, each failed on a planted fault; and `scripts/make-f6-floppy.ps1` writes the files of section 11.6 alone (`docs/testing/phase8-class-inf-packages.md`). rdc-usb-class-drivers has no manufacturer file yet: one enters the table as a row of the manufacturer set, carried in the folders of its systems and not copied to the system by default, offered as section 11.5 gives (roadmap question 184).

### 11.10 The test set of rdc-usb-class-drivers (amendment)

Question 2038 supersedes the placement and always-copy rule below for release 1. On 98 SE, the UAC1 test set is an individual, initially unticked Test choice with its own per-driver switches. A tick copies the set into `USBDRV\test\uac1\98-me\` under the install folder and makes it available to the hardware wizard through `DevicePath` when it fits. Setup does not itself stage or bind it. The old `TEST\UAC1\` path is retained for cleanup.

Section 11.3 gives the replacement package path for the test set. The earlier path below records the original layout.

**Why.** The maintainers asked rdc-usb-class-drivers for a set of drivers used to test: (maintainers: "Can add usb class drivers repo as some kind of test driver folder or one that is not staged?"). Its record 0015 (proposed; its questions 227 to 236, decided under the maintainers' standing instruction) makes `src/test` a fourth set beside the three of its record 0011, and takes usb-wdm-free's `uac1`, USB Audio Class 1.0 for Windows 98 SE only, as its first member: the driver that plays QEMU's `usb-audio` on Windows 98 SE, where Windows' own `usbaudio.sys` stops the system (issue 0019; question 530 decided that this repository's driver carries no workaround). This section amends sections 11.3 to 11.5 and 11.8 where it says so; the rest of section 11 stands. Its one choice is roadmap question 593.

**What the test set is to this repository.** A set of the pinned checkout like the other three, built by that repository's build (its record 0015, section 5.5) and taken by the same pin (section 11.2). It is copied by default, as the basic and class sets are, so the maintainers' decision that the class drivers are always brought along holds for it; it differs from them in one thing: it never goes the third way of section 11.5.

**The installer (amends section 11.5).** For each driver of the test set:

1. **Not for this system:** its family, version or architecture is not one it serves (for `uac1`, every system but Windows 98 SE): left out, nothing of it copied, the first way, as for every class driver.
2. **On a system it is for:** always the second way, "copied to the install folder only, neither staged nor bound", whether or not Windows' own driver serves the kind. Its INF is not put on the `DevicePath` of 98 SE and ME, not preinstalled into the driver store of 2000 and later, and bound to no device. The user who wants it points Update Driver at its folder.
3. **Never the third way.**

No box: the class drivers' page (task 11.1) shows each driver of the set as copied for testing, not installed, with its folder, in its report of the way each driver goes, and the log and the summary say the same. No switch: the unattended mode and the script installer have none for the set, and a switch that names one of its drivers (a stage switch, as xHCI98's installer refuses `/wdmfree:stage=audio/uac1`) is refused before any change, with the reason. The install replaces an earlier copy of the set; the uninstall removes the set's folder as it removes the other copied class drivers, and a device the user bound to a driver of the set by hand is treated as any device whose driver names an INF the installer copied.

**Where it sits (amends section 11.3; question 593, (a)).** In a folder of its own beside the family folders, never inside one, so that pointing the hardware wizard or Update Driver at a family folder never offers a driver of the set, whether or not a search on a given system takes a folder's subfolders (not read here):

- **In the package:** `test\<family>\<driver>\`, as `test\98-me\uac1\` holding `rdcuuac1.sys`, `rdcuuac1.inf` (names proposed in rdc-usb-class-drivers, its question 233) and the driver's readme; a family with no driver of the set has no folder under `test\`.
- **On the system:** `<the install folder>\TEST\<driver>\`, as `TEST\UAC1\`, every name within 8.3.

The packaging's one table of class files (section 11.4) gains the set `test`; a row of that set is copied to `test\<family>\<driver>\` and to no family folder. The checks of section 11.4 hold its files as they hold the other class files: 8.3 names, no name twice in a folder, each INF's files, each copy compared with its source, the notices, and the import check against rdc-usb-class-drivers' list for the image. The F6 floppy takes nothing of it (section 11.6). Test signing (section 11.7) signs a driver of the set in `test\nt-x64\` if one is ever carried; `uac1` is not.

**How it is tested (amends section 11.8).** The packaging, once the set's first row is in: its files under `test\` and in no family folder, each check failing on a planted fault as section 11.8 has it. The installer, in emulators, named so: on Windows 98 SE without and with NUSB 3.3, the set copied to `TEST\`, not on the `DevicePath`, bound to no device, no box shown and its switch refused; on ME and 2000, nothing of `uac1` copied; the uninstall removing `TEST\`. Then `uac1` installed by hand from `TEST\UAC1\` on Windows 98 SE in QEMU with `usb-audio` under this repository's xHCI driver, playing and recording, as rdc-usb-class-drivers' record 0015, section 6, plans; a reading on an emulator, recorded in `testing/`.

**Order of work (adds to section 11.9).** The set's row and its folder come in the commit that pins the rdc-usb-class-drivers commit where `uac1` has arrived and built; the installer's handling with task 11.30.

### 11.11 The installer's handling of the INF-only packages (amendment; step 3 of section 11.9)

**What it covers.** The seven INF-only packages, as `src/wdm/class.commit` pins them. The UAS driver, the WDM class binaries, the manufacturers' drivers are not in the package yet, and their handling comes with them. The test set's `uac1` is covered below and in section 11.10.

**The way.** Read before any change, for each of the seven: whether it is for the system, by the family and version of section 11.3; for `rdcuflp9.inf` the storage pack's `USBSTOR.SYS` and `USBNTMAP.SYS` in `SYSTEM32\DRIVERS` and `USBMPHLP.PDR` in `SYSTEM\IOSUBSYS`, and the floppy child's binding, an INF whose models name `USBSTOR\GenSfloppy`; and the evidence of section 11.5, an INF of `%windir%\INF` (on 98 SE and ME its `OTHER` folder too) whose models bind one of the kind's class ids, on NT with the service its install adds, read by the INF reading of design record 0015's rule (`inst_stk_inf_ids`). An INF whose text holds neither `SubClass_` nor `GenSfloppy`, in any case, nor a line that does once its tokens are expanded (a line with a `%token%` in a field after its value's first, as a models line whose id is built from `[Strings]` has), is not read further (`inst_cls_may`): reading every INF whole took about three minutes on an XP guest in emulation. An INF whose provider is this project's is no evidence, so a copy Windows made of one of these is not taken for the system's driver. Then:

1. Not for this system, or on 98 SE no storage pack: left out, and a copy an earlier run made goes.
2. Otherwise: copied to the install folder's `CLASS` folder, neither staged nor bound, whether an installed INF binds the kind, the reading could not be made, or nothing binds it.

The third way, staged and bound, is taken by none of the seven, since none has a passing reading of its device on any system (rdc-usb-class-drivers' `docs/testing/inf-packages.md`; question 650). It is not written in the installer: it comes with the first driver that has one, which makes the evidence above decide. Until then the evidence is read and said, not acted on. (Since written, taken by no row yet: section 11.12.)

**Where.** `<the install folder>\CLASS\<INF>` (question 651). On 98 SE and ME the install folder is on `DevicePath` and holds the package's drivers flat, so a file beside them would be offered by the hardware wizard; `CLASS` is not named in `DevicePath`.

**The rest of the run.** The package check requires the INFs of the running family's folder (section 11.4). The install copies them after its own files, in a run with the USB drivers in it (a run of the tools or the connection manager alone changes nothing of them, but for a move of the install folder, which takes the old folder's copies to the new one; where one did not reach its place, the old folder keeps all of them and the next run finishes the move); an update replaces a copy that differs; `/list`, the plan, the log and the window's Summary have a line for each that is for the system. The uninstall, and a move of the install folder, remove the seven by name with the `.PNF` beside each, and the folder where nothing else is in it. A `CLASS` that is a reparse point, or a file, is not the folder Setup made: nothing is copied into it, taken out of it or deleted through it. Its absence is only what Windows answers as not found; any other failure to read it stops the copy, and keeps the old folder and its records for the next run. A device the user bound by hand to one of them keeps its driver, which is Windows' own, and Windows its own copy of the INF (question 652).

**A crash.** The copies and deletions (`own_put`, `own_delete`) have no journal entry: none is of a file that is loaded, staged or bound. A file is written as `<name>.TMP`, compared and renamed, on 98 SE and ME after the one it replaces was renamed `<name>.BAK`. A run cut short can leave some of the seven copied or replaced and the rest as they were, a `.TMP` beside one, and on 98 SE and ME a `.BAK` with nothing under the name itself; an uninstall cut short, some of the seven and the folder. The next install puts every one in its place and writes over the `.TMP`; a `.BAK` goes at the next replacement of its file or at the uninstall, which deletes each one's `.TMP` and `.BAK` too. In a move the old folder's go after the new one's are in place, and the record of the move stays until they have gone.

**The test set (section 11.10).** `uac1` is carried: `scripts/build-class.ps1` builds it by rdc-usb-class-drivers' own `build-test.ps1` from the pinned checkout into `out\class\uac1`, with that repository's import list beside it, which the import check holds every copy to; `scripts/make-packages.ps1` copies its INF, image and readme to `test\98-me\uac1\` by a table of its own, apart from the family folders. The installer handles it as it does the class INFs, in `TEST\UAC1\`: required in the 98 SE and ME package, copied on 98 SE in every run with the USB drivers whatever the system has, left out elsewhere, with its line in the plan, the log and the Summary, replaced by an update, taken along by a move and removed by the uninstall with `TEST`. Each folder of the path is held to the rule for `CLASS` (a reparse point, an unreadable folder). It has no switch; a `/wdmfree:stage=` naming it is refused as any of that set is, which this package does not carry. A file of it that Windows copied when the user installed it by hand is Windows', and is left.

**What is not there yet.** The UAS driver and the storage driver have no WDM front end in rdc-usb-class-drivers (its tasks 4.3 and 5.1), so no class binary is built to carry; the UAS driver's place is kept as arrived (design record 0002, section 9.1). No driver has a passing reading of its device that would send it the third way (question 650), and the test set never goes it.

**Where it is.** `src/installer/rdcu_inst_cls.c` and `.h`, pure C (`tests/host/test_cls.c`); the engine's regions are change set 23.

### 11.12 The pin's first WDM class images, and the third way (amendment; steps 3 and 4 of section 11.9)

**What it covers.** `src/wdm/class.commit` moves to rdc-usb-class-drivers `50ddbfe3ee1e83a1b051bdf91959586a170a523c`, that repository's `dev`. Between the earlier pin, `334f1052b558c3ea802310201378b3e73f8e13ed`, and this one, `src/class/inf`, `src/test/audio` and its `scripts/build-test.ps1` are unchanged (`git diff --stat` between the two over them prints nothing), so the six INF-only packages and the test set's `uac1` are carried as before. The new commit makes two WDM class images that the earlier one did not: the storage front end of that repository's record 0029, `rdcumsc.sys` (a proposed name, its question 633), x86 and amd64, by its `scripts/build-msfe.ps1`; and the HID class stand-in of its record 0023, `HIDCLASS.SYS`, x86, for Windows 95 and NT 3.1 to 4.0, by its `scripts/build-hidclass.ps1`. Its HID minidriver (`scripts/build-hidmini.ps1`, section 10 of design record 0053) is not in this commit and is still not built (question 1207). This section also writes the third way of section 11.5, which section 11.11 left unwritten. Its choices are roadmap questions 1270 to 1275.

**The storage front end (question 1270).** That repository's task 5.1 leaves the front end's upper sides (its tasks 5.2 to 5.4), its installation file and its readings to come; at this commit the image has no INF, and the log side stands in the place of each system's side (its roadmap, task 5.1). An image with no INF can be neither staged, bound nor chosen by hand in Device Manager. So `scripts/build-class.ps1` builds both images, by that repository's own script (the whole build naming it the rdc-usb-core checkout `src/wdm/core.commit` pins, for `rdcutypes.h`), into `obj\class\msc` and copies them to `out\class\msc` (x86) and `out\class\msc\amd64`, each with that repository's import list beside it (`rdcumsc.imports`, `rdcumsc.amd64.imports`); `scripts/check-imports.ps1` holds each to its list, an amd64 image of `out\class` now to its `.amd64.imports` list as an x86 one is to its `.imports` list. No family folder takes it yet: it enters `98-me\` by a row of `scripts/make-packages.ps1`'s table with the INF that repository gives it, as section 11.3's table has the storage driver for 98 SE where task 11.21 finds no storage driver, and goes the ways of section 11.5 from then. The amd64 image is built because that repository's script builds it, for its rule of four toolchains; the same script's head says the front end is installed on 32-bit systems alone (its task 5.1), and `nt-x64\` is to take nothing of it.

**The HID class stand-in (question 1271).** Section 11.1 leaves the class framework stand-ins out of the three families' packages: they serve Windows 95 and NT 3.1 to 4.0. `scripts/build-class.ps1` builds it into `obj\class\hidclass` and copies it to `out\class\hidclass` with `hidclass.imports`, which the import check holds it to; no folder of section 3 takes it. The older systems' folder takes it: `scripts/make-packages.ps1` puts it in `winwdm\` from `out\class\hidclass` when the class build has made it (design record 0053, section 11; roadmap question 1263), and the installer places it, no INF copying it (question 1209).

**The third way (questions 1272 to 1275).** Each row of the installer's table (`rdcu_inst_cls.c`) names the systems on which rdc-usb-class-drivers' test records hold a passing reading of its kind's device with its INF, the rule that repository's question 27 recommends (open there) and section 11.5 takes. A row goes the third way where it is for the system, the evidence of section 11.11 was read whole and nothing binds the kind, the row names a reading on this system (question 1272), and the system is 2000 or later (question 1274). No row names one: that repository's `docs/testing/inf-packages.md` reads `rdcucdc.inf` on 2000 bound to an RNDIS device by its class ids, not to a CDC ACM device, `rdcurnds.inf` on XP left in problem code 10, and the other four only as altered copies (question 650). So no run changes: every row goes the way it went.

- **On 2000 and later (question 1273).** After the copies to `CLASS`, where this run's copy of the row reached its place (a copy an earlier run left is not staged), that copy is staged with `SetupCopyOEMInf` (`SPOST_PATH`), and the name Windows gives the staged copy, an `oemNN.inf`, is recorded as a value of `HKLM\Software\RdcUsb\Class` named by the INF. Then, for each of the row's ids, `UpdateDriverForPlugAndPlayDevices` with the copy in `CLASS` and no `INSTALLFLAG_FORCE`, so a device that a driver already serves better keeps it. The answers that no device matches the id (`ERROR_NO_SUCH_DEVINST`) or that the device's driver matches it better (`ERROR_NO_MORE_ITEMS`), as Microsoft documents the call, are logged only; any other failure leaves a step. Whether the call takes a device present by one of these ids, which are class ids, a device's compatible ids rather than its hardware ids, is not read here: it is a guest reading for the first row that names a reading.
- **On 98 SE and ME (question 1274).** No third way: those systems have no call that installs a driver on a device by its id (the engine's head comment: the device installs there are the 16-bit helper's jobs, design record 0002). A row of the 98 family that names a reading still goes the second way. The helper's install job for a class driver comes with the first such row, by its own record.
- **The update and the uninstall (question 1275).** A copy staged by an earlier run whose row does not go the third way in this run, or that a copy of another name replaces, is uninstalled by `SetupUninstallOEMInf` with no flag, which Windows refuses while a device is installed from it. A refused copy is left with its device and said; an update keeps its record for the next run and leaves a step (where a copy of another name was to replace it, that new copy is uninstalled again and the row is bound to nothing in that run, so no record is lost), and the uninstall forgets it, the device keeping its driver, Windows' own, as a device bound by hand to an INF of `CLASS` does (question 652). Windows 2000 has no `SetupUninstallOEMInf`: the copy is left and said, and its record forgotten. The uninstall does this for every recorded copy before it empties `CLASS`, then deletes the key with its last value.

The strings are recorded in `scripts/arrival-installer/drafts.json`; the engine's code is in change set 23's region of `rdcu_inst_eng.c`.

**How it is tested.** On the build host: `tests/host/test_cls.c` for the decision, the reading, the record's name and the line (each check of the third way failing on the tree before it, which does not build the suite), with altered copies of `rdcu_inst_cls.c`; `tests/test-checks.ps1`'s cases for the import check's amd64 lists; the installer's arrival check and the settings check; `scripts/build-class.ps1` at the new pin, and the import and path checks over its images (`docs/testing/class-binaries-third-way.md`). The whole build is the batch's. The class stand-in had host coverage at this pin. The third way remains unread in a guest because no row takes it.

In the single [`98se-uas-r4` QEMU emulator reading](../testing/installer-function-drivers-emulator.md) on stock Windows 98 SE, the installer found NUSB cleanly absent and staged `rdcumsc.sys`. After restart, the Bulk-Only fixture bound to `rdcumsc.sys` and its IOS disk child bound through `rdcumsio.inf` and `rdcumsio.pdr`, both at problem 0. The separate `98se-uninstall-r6` emulator reading observed removal of both bridges. The bridge install and uninstall on Windows ME, the Windows 98 SE UAS drive letter, the console self-test on the corrected images, and recovery of the bridge transaction after power loss on FAT (including removal of files left by a stopped run) remain unread. Windows 98 first edition is gated out by the installer. Guest readings of the separate `winwdm` storage package install on Windows 95 and NT 3.1 to 4.0 are tracked by tasks 16.3-R and 25.5-R. See [design record 0063](0063-storage-bridge-installer.md) and the [storage bridge test record](../testing/storage-bridge-installer.md#guest-readings).

The installer upgrade rules for these rows are in
[record 0124](0124-installer-upgrade-scope.md).

### 11.13 The two downloads, the external set, and the release candidate's choice (task 13.5; amends section 11.9, step 5)

Superseded for 0.1.2.0 and later (maintainers): the release has one download, rdc-usb-windows-<version>.zip, with the existing base payload and root readme.txt. The release excludes EXTDRV and uses no external driver pin. The two-download layout below records 0.1.1.0. See [design record 0137](0137-single-release-download.md).

**Release 1 layout (question 2038).** The base archive has the basic drivers flat beside `rdcuxhci.inf` in each family folder. The offered drivers and test set are in the root `USBDRV\` tree as listed in section 11.3. This replaces the family-folder layout below and the base placement described in section 11.14. Section 11.14 gives the two-archive split, with `EXTDRV\` in the separate external archive.

**The layout** (roadmap task 13.5; questions 1419 to 1421; `scripts/README.md`, "The download"). A download is a tree under `out\dl\`, made anew by `scripts/make-packages.ps1`:

| Set | Tree | Holds |
|---|---|---|
| base | `out\dl\base\<flavour>\` | `out\pkg\<flavour>\` as it is: the family folders with the class files of task 8.9's table, `winwdm\`, `tools\` and the F6 floppy. |
| external | `out\dl\external\<flavour>\` | the base tree with `EXTDRV\`, the drivers of rdc-usb-external-drivers. |

The maintainers revised xHCI98's three downloads to two (question 1419): the class drivers are always carried with the USB drivers, so the "drivers and tools alone" download is not made, and `-Download` names the two sets (`base` alone by default; `external` the tree that adds `EXTDRV\`). xHCI98's `USBDRV\FREE\` has no counterpart here: its free pack's drivers are rdc-usb-class-drivers', carried in every family folder and on the class drivers' page (design record 0002, section 9.5). xHCI98's `USBDRV\NONFREE\`, its third download's extra set, has the external drivers as its counterpart, at `EXTDRV\` (question 1420). Each tree carries `SHA256.TXT`, one `<sha-256, lower case>  <path>` line per other file, '/'-separated, in ordinal order, CRLF, in xHCI98's form rather than WINUSB 1.4's single `MANIFEST.json` (question 1421); `-CheckDownloads` reads it back and holds the tree to the package.

**The external set.** rdc-usb-external-drivers holds the makers' own drivers by category at its root, `<type>\<driver>\<system>\`, with `SHA256.TXT` over the six category folders (`audio`, `ethernet`, `hid`, `serial`, `smartcard`, `wifi`) and `NOTICE.md` naming who owns each driver. It has no `out\pkg`: it is a source-form collection, not a build, so question 1420's "copied whole from rdc-usb-external-drivers' out\pkg\" is read as "copied whole from the files its `SHA256.TXT` lists" (question 1775). The packaging reads that checkout at the commit `src\wdm\external.commit` names (`-ExternalDir`, else `RDCU_EXTERNAL_DIR`, else `..\rdc-usb-external-drivers`), copies each listed file byte for byte into `EXTDRV\` at its own path, holds each to the hash `SHA256.TXT` gives it, refuses a file in `EXTDRV\` that the list does not name and a listed file that is missing, leaves `EXTDRV\` out of the download's 8.3 name check, which keeps holding every other folder of the download, since its names are the makers' own and cannot be renamed without falsifying the set's own record (question 1779), and carries `NOTICE.md` as `EXTDRV\NOTICE.md` (question 1776). The tree's own `SHA256.TXT` then lists `EXTDRV\NOTICE.md` with the rest, and `-CheckDownloads` holds `EXTDRV\` to the checkout's `SHA256.TXT` again.

**The release candidate's choice.** `scripts/build-rc.ps1 -Download base[,external]` collects the downloads the final round and the release need into `out\rc\dl\<set>\<flavour>\`, the `external` set made first by `scripts/make-packages.ps1 -DownloadsOnly -Download external` when it is asked for (the package is already made). `scripts/build.ps1 -Rc -RcDownload base[,external]` passes the same choice to `build-rc.ps1`. The qemu trees are for the guest readings and are not published.

**How it is tested.** The packaging's own checks (section 11.4 and this section): `-CheckDownloads` holds a made tree to its `SHA256.TXT` and to the package, and holds `EXTDRV\` to the checkout's `SHA256.TXT`, each failing on a planted fault (a missing file, a wrong hash, an extra file); `EXTDRV\` is not held to the 8.3 name check, so a name over 8.3 there is not a fault (question 1779). `tests/test-checks.ps1` gains no case: the download checks are `scripts/make-packages.ps1`'s, run by the build. Not read in a guest: a download is read when a release is cut.

The host fixtures in `tests/test-checks.ps1` check complete Have Disk sets, 8.3 names, duplicate names, absent or misplaced files, and offered catalogs. The installer host suites check selection, journal cleanup and the DevicePath limits. Task 8.13-R covers the guest reading.

### 11.14 Separate external archive (task 13.5; question 2028; replaces the layout in 11.13)

Superseded for 0.1.2.0 and later (maintainers): the release has one download, rdc-usb-windows-<version>.zip, with the existing base payload and root readme.txt. The release excludes EXTDRV and uses no external driver pin. The two-download layout below records 0.1.1.0. See [design record 0137](0137-single-release-download.md).

Question 2038 changes the base archive's driver placement as described in sections 11.3 and 11.13. The two-archive split below describes the build outputs.

**Maintainers' answer:** "TWO zips. Zip 1: the Windows host drivers (rdc-usb-windows), plus function-drivers' basic drivers installed by default, plus the optional manufacturer drivers the user can choose to install. Zip 2: the optional external drivers (rdc-usb-external-drivers). There is no separate drivers-only zip."

The base tree is staged under `out\pkg\<flavour>\` with the family folders and the `USBDRV\` placement of section 11.3. The external tree, `out\dl\external\<flavour>\`, holds only `EXTDRV\` and its own `SHA256.TXT`. `EXTDRV\` keeps the pinned checkout's listed files byte for byte, at their own paths, and `NOTICE.md`. Extract zip 2 into the folder where zip 1 was extracted: `EXTDRV\` then sits at the package root, the folder `inst_eng_ext_carried` reads. The installer derives that root from its program path under `tools\rdcuinst\`.

This replaces 11.13's external table row, its description of external as the base plus `EXTDRV\`, and its package comparison for external. The pin, checkout-list and notice checks remain. Only base is held to the package; external is held to the checkout's list and notice, with no base files allowed.

Each summed tree is archived under `out\dl\`: `rdcu-<flavour>.zip` (zip 1, base) and `rdcu-<flavour>-external.zip` (zip 2, external). Packaging has no release version input for these names. Each archive is written to a temporary file under `out\dl\`, checked against its tree, and only then moved to its final name. A stale final archive is removed before writing; a write exception or failed validation removes the temporary file and leaves no final archive. The archives include `SHA256.TXT`, use forward-slash paths in ordinal order, and are made with .NET `System.IO.Compression.ZipFile`, compatible with PowerShell 5.1. These filenames identify build outputs. QEMU archives are for guests. The release-candidate collector carries each selected tree and its archive into `out\rc\dl\`.

`-CheckDownloads -Download base,external` checks `rdcu-<flavour>.zip` and `rdcu-<flavour>-external.zip` against their respective trees by exact entry names and SHA-256, including the sums file. Host fixtures plant missing, extra, duplicate, renamed and changed entries. A write exception and failed validation must fail the run and leave neither a temporary nor a final archive. External fixtures check that no package is needed, no base file is carried, and a missing, changed or unlisted external file fails. Existing package and class-file checks remain. No guest reading is claimed.

For release 1, `make-packages.ps1` kept these build outputs. The published archives, `rdc-usb-windows-0.1.1.0.zip` and `rdc-usb-windows-0.1.1.0-external.zip`, came from a one-off repack. The second archive includes the base payload plus `EXTDRV\`. Both carry `readme.txt` and a root `SHA256.TXT` covering their payload. Task 13.5-R reads each published archive from its own extracted tree. The file list required by question 642, point 4, is in `releases/README.md`, with the base files in `releases/0.1.1.0/`.

Later answers on what the installer installs by default (they replace section 11.3's and section 11.5's defaults, whose text stands as history): (maintainers: "basic drivers installed by default unless the system already has its own driver for that function (then not copied); class drivers and manufacturer drivers not default, offered; every category and every individual driver customisable in the installer"); (maintainers: "UAS is in the CLASS tier (offered, not default)"); (maintainers: "UAS is pre-ticked in the class group when the USB 3 (xHCI) driver option is chosen on the earlier installer page; otherwise unticked. Other class drivers unticked by default."). The packaging is unchanged by them: the first download carries every set; what is installed is the installer's choice, task 11.30.

The release package and the NT x64 signing pass require the checkout's
function-driver pin to match the release file inventory's commit. The
download check verifies the pinned UAS nt-x64 SYS and catalog byte for
byte. The Windows signing pass preserves the function-driver-signed set
and its shared certificate.

### 11.15 USB audio in Windows 0.1.1.0 (tasks 8.13 and 11.45)

The maintainers chose to include the function drivers' audio driver in
Windows 0.1.1.0. When the function-drivers pin carries a released
`releases/audio/<family>/` directory, copy its complete Have Disk sets to
`USBDRV/audio/<family>/`. The release files at the pin supply the INF and
image for 98-me, nt-x86 and nt-x64, and the function drivers' signed
catalog for nt-x64. Check every file against the pinned release.
Leave those bytes intact, including the function drivers' own DriverVer
and signatures. Packaging the pinned release requires all three Audio sets.

The Class choice follows record 0002, section 9.7. Audio is clear on a
fresh install and eligible for the Class checkbox, Select all and
/allclass when its family set is complete. Keep the UAC1 test choice
separate. On 98 SE and ME, use the existing copy and DevicePath rules.
On NT x86, offer it from 2000 through 10, and on amd64 from XP x64
through 10. Journal the INF and image in CLASS, with the catalog on
amd64, before staging from that folder. Keep the source of an existing
staging through a folder move until Windows uses the new source or the
old OEM copy can be removed. A
download without Audio leaves the installed NT selection in place.
Use the Class-row rules on final uninstall. Windows uses its normal
driver selection.

Package fixtures cover both pins, missing members and byte preservation.
Host tests cover eligibility, choice replay, staging media, recovery
and withdrawal. The function
drivers' task 7.2-R and its X4 capture findings F6 and F9 remain open.

### 11.16 The older systems' package folders (amendment; replaces `winwdm\` of sections 11.3, 11.12 and 11.13)

Decided (maintainers: "95\ and nt3-4\ (Recommended)"): the package folder `winwdm\` is replaced by `95\` and `nt3-4\`, beside `98-me\`, `nt-x86\` and `nt-x64\` (as xHCI98 does, by family). `95\` holds what Windows 95 installs from and `nt3-4\` what NT 3.1 to 4.0 installs from; a file both carry has the same x86 bytes in each. The class files for those systems are carried in `USBDRV\<class>\95\` and `USBDRV\<class>\nt3-4\`, each INF beside the image it names, at the paths the installer's table of package files, `instPkgFiles`, gives (a fourth path for `95\`, a fifth for `nt3-4\`). The full and noboot scopes carry both folders; the 98-up scope carries neither. Nothing else moves.

Where this record names `winwdm\`, it now reads:

- section 11.3, "the `cm\`, `cm\tbnet\` and development `winwdm\` layouts are unchanged": the development layout is `95\` and `nt3-4\`;
- section 11.12, the HID class stand-in that `scripts/make-packages.ps1` puts in `winwdm\`: it is put in `95\` and in `nt3-4\`; and "the separate `winwdm` storage package": the storage files of `USBDRV\storage\95\` (Windows 95) and `USBDRV\storage\nt3-4\` (NT 3.1 to 4.0), the 0.1.5.0 layout; from 0.1.6.0 on, `95\` and `nt3-4\` themselves (design record 0072, section 2.5);
- section 11.13, the base download's contents, "the family folders with the class files of task 8.9's table, `winwdm\`, `tools\` and the F6 floppy": `95\` and `nt3-4\` in place of `winwdm\`.

The older text stays as history.

Decided (maintainers: "Move under USBDRV"): the HID class stand-in (`rdcuhdu.inf`, `rdcuhdu.sys`, `hidclass.sys`) and the USB networking files (`rdcunetw.inf`, `rdcunet.sys`) that section 11.16 puts in `95\` and `nt3-4\` are in `USBDRV\hid\95\`, `USBDRV\hid\nt3-4\`, `USBDRV\network\95\` and `USBDRV\network\nt3-4\`; the controller INFs and images stay in `95\` and `nt3-4\`.

### 11.17 The connection manager and Thunderbolt networking in `95\cm\` and `nt3-4\cm\` (amendment; roadmap task 18.10)

Decided (maintainers: "Align in next release", asked whether `95\cm\`, `95\cm\tbnet\`, `nt3-4\cm\` and `nt3-4\cm\tbnet\` should replace the current places): from the release after 0.1.5.0, the connection manager (`rdcucmw.inf`, `rdcucm.sys`, and `rdcucmf.inx` for NT 3.1 to 4.0 alone) is in `95\cm\` and `nt3-4\cm\`, and Thunderbolt networking (`rdcunetw.inf`, `rdcunet.sys`) in `95\cm\tbnet\` and `nt3-4\cm\tbnet\`, as `98-me\`, `nt-x86\` and `nt-x64\` carry them in `cm\` and `cm\tbnet\`. The networking pair is Thunderbolt networking, not a USB class driver, so the "Move under USBDRV" decision no longer covers it; the HID files stay in `USBDRV\hid\<family>\`. The installer's table, `instPkgFiles`, names the files by these paths (`cm\...` and `cm\tbnet\...` under its fourth path, for Windows 95, and its fifth, for NT 3.1 to 4.0; `rdcucmf.inx` under the fifth alone), and the Windows 95 and NT 3.1 to 4.0 routes read them through it; each INF stays beside the image it names.

Where section 11.16 and its "Move under USBDRV" decision put `rdcunetw.inf` and `rdcunet.sys` in `USBDRV\network\95\` and `USBDRV\network\nt3-4\`, and the connection manager's files in `95\` and `nt3-4\`, they are in the places above.

The older text stays as history.

## Amendment for rdc-winwdm 1.4

The maintainers dropped the Windows 95 and Windows NT 3.1 to 4.0 USB4
networking route before release. rdc-winwdm 1.4 has no NDIS host. The
connection manager remains in the older packages. USB4 networking
requires Windows 98 SE or later.

## Amendment: `txtsetup.oem` in the release download

Decided (maintainers; roadmap question 2259): from 0.1.9.0 the release
download carries `nt-x86\txtsetup.oem` and `nt-x64\txtsetup.oem`, as the
table of section 3 lists them and as xHCI98 does, so text-mode Setup of
Windows 2000, XP and Server 2003 can take the controller driver from a
floppy holding the files of that folder (section 4). Question 2036 and
design record 0110 had moved all Setup driver media to release 2; record
0110's amendment says what returns (these two files alone) and what stays
in release 2 (the `BOOT` tree, the NT 3.1 to 4.0 driver disk, ready
BOOT floppy images, installing onto a USB disk). Each release also has
two ready images of section 4 as separate files beside the zip, not in it:
`rdc-usb-f6-2kxp-x86-<version>.img` (from `nt-x86`, for Windows 2000 and 32-bit XP
and Server 2003) and `rdc-usb-f6-xp-x64-<version>.img` (from `nt-x64`; named
`rdc-usb-f6-2kxp-x64-<version>.img` up to 0.2.0.0, renamed from 0.2.1.0
because Windows 2000 has no 64-bit version), which
replace section 3's `rdcu-f6-x86.img` and `rdcu-f6-x64.img`. They are made
after signing from the signed folder files. The 32-bit image is made with
`make-f6-floppy.ps1 -NoCdFiles`: it leaves out the four files of the
user's CD and leaves room for them, and the user copies them to the
written floppy, so the default option `RDCUXW2K` finds its disk `d2` on
the same floppy (record 0110's amendment says why this way). The work is task 8.14
and its readings task 8.14-R.

Known limit of rehearsals (maintainers' decision): a rehearsal of a cut at
0.2.0.0 or earlier made from a later tree packs that tree's `INTEGRATE.TXT`,
which names `rdc-usb-f6-xp-x64-<version>.img` beside the `2kxp-x64` images
that version carries. A real cut packs the guide of its own tree and is
consistent; nothing ships from a rehearsal.
