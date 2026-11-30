# rdcuehci.sys and rdcuehci.inf in the 98-me and nt-x86 packages

What `scripts/make-packages.ps1` does with the EHCI driver (roadmap task 24.8, the packaging part; design record 0015, sections 7.1, 7.2 and 7.4; design record 0012, sections 3 and 11.4; roadmap question 172 (a)), read on the build host, and then in guests (the last two sections). The readings up to "Not read" are runs of the build and packaging scripts; the guest readings after them are emulator readings, each single.

## Answer

`out\pkg\<flavour>\98-me\` and `out\pkg\<flavour>\nt-x86\` each hold `rdcuehci.inf` and `rdcuehci.sys` beside `rdcuxhci.inf` and `rdcuxhci.sys`, in both flavours; `nt-x64\` holds neither, as the record says. The script's folder checks applied to the new files and passed: 8.3 names, no name twice in a folder, every file the folder's INFs name under `[SourceDisksFiles]` present (so `rdcuehci.inf`'s `rdcuehci.sys` is looked for in each folder), each copy compared with its source by SHA-256. Neither the F6 floppy image nor `txtsetup.oem` names `rdcuehci.sys`; `rdcu-f6-x64.img` was made as before and `rdcu-f6-x86.img` was not made (no `-CdI386`, as the build gives none).

## What was read

| | |
|---|---|
| This repository | `wt/ehcipkg` from `dev` at `040cb78`, with the change to `scripts/make-packages.ps1` that this record is of |
| rdc-usb-core | for `src/wdm`: a detached worktree at `c79c482b7e62ec09f6f0bb772b1e138068ddba9d`, its `candidate/xhci98` given to `scripts/build-wdm.ps1` as `-CoreDir`; for `src/wdm/ehci`: a detached worktree at `ff006f817e1d980ae860318822c56687e2487492`, given to `scripts/build-ehci.ps1` as `-CoreDir`; the commits the two `core.commit` files name |
| rdc-usb-class-drivers | the sibling checkout, `-ClassDir`; its head is later than `74358da0778dcae5aa3ddf4a4a07e0c441f3f0a3`, the commit `src/wdm/class.commit` names, and the files the packages take are that commit's (the script said so) |
| The build | `scripts/build-wdm.ps1` (both architectures, both flavours) and `scripts/build-ehci.ps1` (x86, both flavours), with the Windows 2000 DDK and WDK 7.1 (`docs/build-and-test.md`); `RDCU_W2KDDK` and `RDCU_WDK71` named the kits. `src/installer` was not built, so the packages hold no `tools\rdcuinst`, and the script said so |
| The packaging | `make-packages.ps1 -ClassDir <checkout>`, both flavours, exit 0 |

## The new files, as the script listed them

Release flavour; the same two files are in `98-me\` and `nt-x86\`, and the qemu flavour's `rdcuehci.sys` is the build's other image:

| File | Bytes | SHA-256 |
|---|---|---|
| `rdcuehci.sys` (release) | 76,430 | `45db17fc31c1f0b01e7e44cd6c925b1c9d2765ee206b323aa3737602fb9487e4` |
| `rdcuehci.sys` (qemu) | 76,752 | `324cba31fc9142b5bb424c56ca287cb4829e333898e04b92efd01ea17177ba77` |
| `rdcuehci.inf` | 4,393 | `c070b20742bef4d4a618610a34e34b4d9185e49d4e1b4198574087057dfefdcf` (the `DriverVer` the build stamped is part of it, so another build's differs) |

The files the folders held before are unchanged by this: each other file's size and SHA-256 in the script's listing is the one `phase8-class-inf-packages.md` records, but for the two images that are rebuilt (`rdcuxhci.sys` x86 and amd64, `rdcuhlpr.sys`), which differ by the build.

## The checks, each with a planted fault

Each fault was made in the build's output or in a copy of the script outside the tracked files, run with `-Flavour release -NoFloppy`, and put back afterwards.

| Planted | What the script said | Exit |
|---|---|---|
| `out\ehci\x86\release\rdcuehci.sys` moved away | for each of `98-me\` and `nt-x86\`: the source is not there (build `src\wdm` and `src\wdm\ehci` first), and that the folder's INF names `rdcuehci.sys`, which is not in the folder; "4 package fault(s)" | 1 |
| The package name of `rdcuehci.sys` made `rdcuehcix.sys` in `98-me\` | `98-me\rdcuehcix.sys: not an 8.3 name`, and that the folder's INF names `rdcuehci.sys`, which is not in the folder | 1 |
| The same package name twice in one family's table | PowerShell refused the script (a duplicate key in the table), so a name cannot be in one folder twice from this repository's own files; a class file with an existing name is caught by the check that was already there (`phase8-class-inf-packages.md`) | not run |

## The other checks

Over this tree and its `out\`, with this change's documents in place: `scripts/check-text.ps1`: 681 files, ASCII with CRLF endings. `scripts/check-settings.ps1` (with the core worktree's `candidate/xhci98` as `-CoreDir`): 129 settings, each written by its driver's installation file or listed as written by the driver itself, and documented. `scripts/check-imports.ps1`: 9 binaries within their lists (it was not changed and reads the same lists).

## Not read

- The ME reading from the package folder (ME's base is not one of the two base images; the first-image record read ME with the same INF).
- The release flavour of `rdcuehci.sys` in a guest (the readings below used the qemu flavour, which logs).
- The F6 floppy by design (question 172 (a)); the installer's offer of the driver (task 24.3).

## Guest readings: installing from the package's folders

The qemu flavour of the packages (`out\pkg\qemu`), built from this repository at the commit `wt/ehcipkgread` branched from (`dev`, the merge of `wt/smbusrev`), with `scripts/build-wdm.ps1` (core `candidate/xhci98` at `c79c482b7e62ec09f6f0bb772b1e138068ddba9d`), `scripts/build-ehci.ps1` (core at `9d85f66bcd8b1d2895d5fe334d352e86b67dc5b1`, the commit `src/wdm/ehci/core.commit` names) and `scripts/make-packages.ps1 -ClassDir <checkout> -NoFloppy`, each core a detached worktree removed afterwards. `rdcuehci.sys` (qemu flavour) is 77,284 bytes, SHA-256 `f561dc5de9e3684090cb81b548124d6531e7faf1af7a6fa80b65b2774603ed76`; `rdcuehci.inf` 4,393 bytes, as in the table above (the release flavour's image is 76,994 bytes, `637092935aed9d2d7802de42aa364595489e56a7914a64085702b7fd518a0b95`, not read in a guest). The two family folders were put whole on a FAT16 medium (QEMU's `vvfat`, writes discarded), so each folder held its other INFs and images beside the EHCI pair.

The guests: QEMU on `ich9-usb-ehci1` at 00:1d.7 with its three `ich9-usb-uhci` companions, as `tests/guests/bases/README.md` gives for the smoke start, and a high-speed `usb-storage` stick (a FAT folder, writes discarded) on EHCI root port 3, present at the cold start; `isa-debugcon` on port E9h for the qemu flavour's log. Each run was a qcow2 overlay of the read-only base, deleted afterwards; the base images were not written.

| System | Folder | Reading | Result |
|---|---|---|---|
| Windows 98 SE, no NUSB (`w98se-nonusb`) | `98-me\` | Three wizards for "Standard Universal PCI to USB Host Controller" (the companions, installed from `USB.INF` with no location), then "PCI Universal Serial Bus" (the EHCI): Specify a location `D:\98-me`, "Windows driver file search for the device: USB 2.0 Enhanced Host Controller (RDC)", location `D:\98-me\RDCUEHCI.INF`; it installed and asked for a restart | Installed from the folder by the wizard |
| Windows 98 SE | | Restart answered No, shut down, cold start (a restart made by the guest is the warm reset the base README warns of). The driver's log at that start: loaded, "found EHCI at 00:1d.7 (8086:293a) irq 11", 6 ports, 3 companion controllers, "started, 6 ports" | Driver started |
| Windows 98 SE | | Configuration manager (`RDSNAP.BAT`): the EHCI node 8086:293A problem 0, `USB\RDCUEHCI_ROOT_HUB` problem 0, the three companions' `USB\ROOT_HUB` problem 0; the class key holds `NTMPDriver` `rdcuehci.sys` and the four settings at their defaults. Device Manager: "USB 2.0 Enhanced Host Controller (RDC)" and "USB 2.0 Root Hub (RDC)" beside three "Standard Universal PCI to USB Host Controller" and three "USB Root Hub", no mark; Properties: manufacturer Retro Driver Consortium, "This device is working properly" | Problem 0, names as the INF gives them |
| Windows 98 SE | | The stick: the log shows "device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1", "QEMU QEMU USB HARDDRIVE", "no driver for this device (no class driver in this build)". Windows shows nothing for it: no `USB\VID_46F4` or `USBSTOR` key, no wizard, no drive | As the first image is meant to (the build read, from `dev` at 018736e, did not have the device layer) |
| Windows 2000 SP3 (`w2k-sp3`) | `nt-x86\` | Found New Hardware wizard "Universal Serial Bus (USB) Controller" (the EHCI): Search, floppy and CD boxes cleared, "Specify a location" `E:\nt-x86` (on this guest the CD is `D:` and the medium `E:`). The first try with `D:\nt-x86` said "The specified location does not contain information about your hardware", the wrong drive and not the INF; with `E:\nt-x86` the wizard found `rdcuehci.inf` and finished with "USB 2.0 Enhanced Host Controller (RDC)", with no unsigned-driver prompt and no restart question | Installed from the folder by the wizard |
| Windows 2000 SP3 | | The driver's log began at the end of the wizard, before any restart: loaded, found EHCI at 00:1d.7, 6 ports, 3 companions, "started, 6 ports", the stick at high speed on port 3 and "no driver for this device". `RINFO.VBS pnp`: `PCI\VEN_8086&DEV_293A...` service `rdcuehci` "USB 2.0 Enhanced Host Controller (RDC)" code 0; `USB\RDCUEHCI_ROOT_HUB` service `rdcuehci` "USB 2.0 Root Hub (RDC)" code 0; the three companions `uhcd` and `usbhub` code 0; no device node for the stick | Problem 0, names as the INF gives them |
| Windows 2000 SP3 | | Restart from Start, Shut Down: the driver loaded and started the controller at each of the starts the restarts made (seven starts in the log, the one at the install among them), and `RINFO.VBS pnp` after the last gave the same two rows with code 0 | Survives a restart |

What a maintainer may want to see:

1. **Windows 2000's msgina message came back at every start with the EHCI and stick present, and needed several Restarts to clear.** The base's record (question 235) has one Restart clearing it. Here a start of an overlay showed "The Logon User Interface DLL msgina.dll failed to load" and Restart brought it back, up to six Restarts in a row, on fresh overlays with and without the stick, the log port and this package's medium; one fresh overlay with the smoke start's own arguments cleared on the first Restart, others on the second and the fourth, and some did not clear in four to six. It was no setting of this package: it appeared with no driver installed, before the wizard. Each Restart is a start of the installed driver, so the log above holds one start per try. The cause is not looked into (emulator, single); a harness that clicks Restart until the logon box shows works (the screen compared with the message's screen).
2. **The wizard was pointed at the folder with every other INF in it** (the xHCI driver's, the class drivers' on 2000): it chose `rdcuehci.inf` on both systems. On 98 SE the first matching INF it offered was the right one.
3. **Windows 2000 took the driver with no restart question**, and the driver started at once; 98 SE asked for a restart, and Windows asked for restarts for its own companions' root hubs.
4. **No device layer in the build read**: the build was `dev` at 018736e, which did not have the device layer (task 24.5, merged since); the stick is enumerated by the core and logged but Windows has no device for it on either system.

Kept, with the run disks deleted: each system's driver log, serial capture, QEMU command line and the wizard and Device Manager screens that show the names, in the guest work folder.
