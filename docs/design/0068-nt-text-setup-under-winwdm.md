# 0068 - Text-mode Setup of NT 3.1 to 4.0 from a driver disk, under rdc-winwdm

**Status: Agreed.** Its questions (section 10) are roadmap questions 1689 to 1698 and 1761: 1689 to 1696, 1698 and 1761 each decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice, an independent review agreeing with each; 1697 lists the names. Agreed under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing with it. The maintainers approved the inventoried names and wording in roadmap question 30.

Record 0002, section 9.8, question 2026 supersedes this record's release Setup payload and floppy size rules. Release Setup providers carry one controller, storage and keyboard/mouse support, with keys for that set. EHCI ready media are mandatory and xHCI ready media ship where they fit. The full provider described here serves installed-system conversion and post-Setup replacement; question 2026 gives its new package path.

[Design record 0101](0101-ntboot-resource-lifetime.md) corrects the image-lifetime premise in section 3.1, item 3.

**Roadmap:** task 19.5 (text-mode Setup of NT 3.1 to 4.0 from a driver disk of this project, in release 1), with task 25.1 (what rdc-winwdm gives) and question 497 (maintainers: "Detect, don't bundle (Recommended)"). It replaces, for these systems, what design record 0008 did with `rdcuusb.sys`, which question 493 retires (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") and task 25.9 takes out of the tree. What rdc-winwdm has to add is its own record's, on its own branch (question 493's later answer, maintainers: "Yes, on branches in rdc-winwdm (Recommended)"); section 5 says what this record needs of it.

## What it was written from

- This repository at `e683401a` (`dev`): design record 0008 (sections 1 to 7) and `docs/testing/rdcu-nt-text-setup-keyboard.md`, read as facts only, the code they describe being taken out by task 25.9; `src/nt/TXTSETUP.OEM`'s head comment (Setup "loads rdcuusb.sys from the disk at once, copies it, and makes the service rdcuusb (boot start, load order group "SCSI miniport")"); design records 0053, 0054 and 0057 (the `winwdm\` folder, the installer's check and its NT route, the keys it writes); `src/installer/rdcu_inst_nt.c` (its INF reader, `inst_nt_drv_read`); `scripts/make-packages.ps1` (what `winwdm\` holds); `src/wdm/txtsetup.oem`'s head comment and `docs/testing/phase8-f6-install-usb-disk.md` (Windows 2000 and XP's text mode: the first `driver` line alone loaded, a service made for each); `docs/using/settings-nt.md` (`ConnectMultiplePorts`); design record 0006, section 4; roadmap tasks 19.5, 25.1, 25.7 and 25.9 and questions 493 and 497.
- rdc-winwdm at `78bc6dba` (`dev`): `src/host/hmain.c` (`DriverEntry`, `hostDriver`: every hosted driver is read from the file its `Drivers\<NAME>` key's `ImagePath` names, loaded and started inside the host's own `DriverEntry`), `src/host/hload.c` (`WhReadFile`, the one place an image's bytes are read: `ZwCreateFile` and `ZwReadFile`; `WhFindSystemModules`), `docs/using/wdmhost-keys.md` (the keys; the host's `Start` is 3, 1 or 2, never 0), design record 0027.
- rdc-usb-class-drivers at `ad24448e` (`dev`): design record 0032 (the keyboard and pointer port devices inside `HIDCLASS.SYS` on NT; its question 610, option (a): the lent keys of text-mode Setup not carried, "whether text-mode Setup can load the host is not known"), `src/basic/standin/hidclass/rdcuhcnp.c` (`Connect`: a second connect is refused with a sharing violation; `Enable`; a record is delivered only while connected and enabled), `src/basic/storage/rdcumsnp.c` (the virtual `\Device\ScsiPortN`, the first number no device has, no count raised: its question 657; made in `NtBegin`, inside the driver's start, its slots empty until devices attach).
- WINUSB 1.4 (its NT line, as it stood at 1.3), https://github.com/ages2001/USBNT, commit `bf571d257a2d3527edfa154f171f9290072ec799`, in rdc-usb-core's mirror `external/USBNT`: `src/ntinput.c` (SHA-256 `70085044cc93ccb5ac41ec5dfe8b4f9bf110eadaea8465123d59447342ce744f`) 343-499, `KernelPtr`, `ImageOf`, `ClassConnect`, `ScanPort`, `FindLent`, `NtInputService`.
- The Windows NT 4.0 DDK (4.00.1381), read in its install image: `ddk\src\setup\TXTSETUP.OEM` (the format: the file types `driver`, `port`, `class`, `dll`, `hal`, `inf`, `detect`; `dll` "copied to <winnt>\system32"; `[Config.<configname>]` values "relative to the services node for this device", a sub key path allowed); `ddk\src\storage\class\class\CLASS.C` 200-246 (`ScsiClassInitialize`: `\Device\ScsiPort0`, 1, 2 and on are opened by name at the class driver's start until the first that does not open); `ddk\src\input\kbdclass\KBDCLASS.C` (the internal connect it sends a port; `ConnectMultiplePorts`, one class device or one per port). The Windows 2000 DDK's `src\setup\inf\scsi\txtsetup.oem` (a `[Config]` value under `Parameters\PnpInterface`).
- The install images of NT 3.5 (3.50.807), 3.51 (3.51.1057.1) and 4.0 (4.00.1381 SP1): `I386\TXTSETUP.SIF`'s `[SCSI.Load]` and `[ScsiClass.Load]` (`cdrom.sys`, `disk.sys`, `sfloppy.sys`: Setup's SCSI class drivers, loaded by its own list). `NTOSKRNL.EXE` and `HAL.DLL` of NT 3.1, 3.5, 3.51 and 4.0, expanded from their install images, their exports read with `scripts/gap/pe.py`.
- Images read for their imports, by `scripts/gap/pe.py` against those kernels: `rdcuxhci.sys` (release, x86, SHA-256 `5e83c1f045ae80ca85b3c76a28904b002dd85abd852aba17be380c6689bb8e85`, built at this repository's `48455bb5`), `rdcuehci.sys` (`5e6c0298fbe2935fa3c2a869ea8fcc1c170be2ecf9aad04a357d718c7e1be194`, the same), rdc-usb-class-drivers' `rdcumsc.sys` (x86, `6f77a49d1a548888d5fea9dd343638cc8ffac4cd6e15fbf3270715a45dde2a9c`, built at its `11002c59`) and rdc-winwdm's `WDMHOST.SYS` (`113ad940a8dd449cd910162687d0946608840ae0d54156765b759b764e56f25e`, built at its `715a67c`).

When this record was first written nothing was run in a guest for it (the readings added later are named in sections 7 and 9 and in record 0074, section 1.1); what it says of Setup's behaviour beyond the files above is either read in record 0008's readings or marked inferred.

## 1. What text-mode Setup takes, and when

- **A driver disk** is a floppy with `TXTSETUP.OEM` at its root. For the `scsi` component its option names files by type: `driver` files become services and are copied to `System32\drivers`; `dll` and `inf` files are copied to `System32` and become no service (the DDK's format). `[Config.<configname>]` writes values under `Services\<configname>`, sub keys included.
- **When it is loaded.** At the mass storage list ("S", "Other"; NT 3.x Custom Setup, NT 4.0 after its detection) Setup loads the option's driver from the disk at once (record 0008, its reading 4, NT 3.51 and 4.0) and makes its service boot start in the group "SCSI miniport" (the same, from `TXTSETUP.OEM`'s comment). **The `[Config]` values are not yet in the registry when it loads**: `rdcuusb.sys` read none of them during Setup (`docs/testing/rdcu-nt-text-setup-keyboard.md`). On Windows 2000 and XP, read in this repository's F6 readings (`src/wdm/txtsetup.oem`'s head comment, `docs/testing/phase8-f6-install-usb-disk.md`), Setup loads only an option's first `driver` line in text mode and makes a service for each `driver` line, boot start in "SCSI miniport". NT 4.0's reading shows that only the option's last `driver` line is loaded (question 1931); NT 3.1 to 3.51 are not yet read for this order. Whether the other `driver` line is copied, becomes a service, stays boot start in the installed system, and the `ImagePath` Setup gives the service it loads remain to be read. Each is a requirement of section 3 that a reading has to show (section 7).
- **The disks.** Setup's SCSI class drivers come from its own list (`[ScsiClass.Load]`), loaded after the miniports chosen (inferred from that list and from record 0008's reading, in which the disk's entry appeared beside the IDE controller before Setup went on). A class driver of NT 4.0's DDK finds its ports once, at its start, by name, from `ScsiPort0` up to the first name that does not open (`CLASS.C`). A port made later is not found; a port whose number leaves a gap is not found either.
- **The keyboard.** Setup reads `KeyboardClass0`, which `kbdclass.sys` connected to `i8042prt.sys`'s port before any driver disk was read; a keyboard port made later is never connected (record 0008, sections 1 and 4). Taking the USB controllers from the firmware ends its PS/2 emulation of a USB keyboard.
  In the emulator, NT 3.1 and NT 4.0 SP1 text-mode Setup stopped at
  hardware inspection before OEM selection with i8042 disabled.
  The same Setup limit on NT 3.5 and 3.51 is inferred from their
  [NTDETECT readings](../testing/usbnt-1.3-baseline.md) with i8042 disabled.
  On a machine without a physical PS/2 connector, firmware that emulates
  i8042 for a USB keyboard is expected to satisfy this requirement until
  the driver takes the controller. This is inferred from record 0008's
  firmware handoff and keyboard-port requirement (sections 4 and 6). See
  [the emulator readings and source references](../testing/ntboot-keyboard-map.md#text-mode-setup-requires-an-i8042-interface).
- **The first start.** The installed system starts with its boot start drivers, loaded by the system's loader through the firmware before the kernel runs. The boot volume is still unavailable while the provider starts. The driver directory under `\SystemRoot` returned a missing path at that point in the installed USB boot readings on NT 3.51 and 4.0 (`docs/testing/ntboot-keyboard-map.md`). A system put on a USB disk starts only if every driver between the controller and that disk is in memory and has made the disk by the time the class driver `disk.sys`, itself a boot start driver of a later group, starts.

## 2. Can rdc-winwdm and the hosted drivers be given to Setup as they are?

| Piece | As a boot start driver | In text-mode Setup, loaded from the disk |
|---|---|---|
| `WDMHOST.SYS` | Its own image is import-compatible: its 98 imports are all exported by NT 3.1, 3.5, 3.51 and 4.0 (read with `pe.py`). Its work, no: it reads every hosted image from a file inside its `DriverEntry`, and at that point no file opens (section 1, inferred). Its own documents give it `Start` 3, 1 or 2, never 0 | Import-compatible as above, but it finds no `Drivers\<NAME>` key: the `[Config]` values that would make them are written after the load (section 1), so it would host nothing |
| `rdcuxhci.sys`, `rdcuehci.sys`, `rdcumsc.sys`, `rdcuhdu.sys`, `HIDCLASS.SYS` | No. NT's loader links a boot driver's imports against the kernel and refuses what it lacks; `rdcuxhci.sys` imports 76 names, of which NT 3.1 lacks 27, NT 3.5 18, NT 3.51 15 and NT 4.0 13 (`IoGetDmaAdapter`, `IoInvalidateDeviceRelations`, `IoOpenDeviceRegistryKey` among them); `rdcuehci.sys` 68, lacking 27, 16, 13 and 10; `rdcumsc.sys` 49, lacking 21, 11, 9 and 6. They are WDM drivers that only `WDMHOST.SYS` loads | The same: Setup would load them as NT drivers |
| The USB disk | The port itself, `ScsiPortN`, is made inside `rdcumsc.sys`'s `DriverEntry`, with its slots empty (`rdcumsnp.c`, `NtBegin`), so it exists once the host has started; but a disk is behind it only once the controller has enumerated the device and the storage driver has attached to it, some time after the host's start returns, and `disk.sys` asks for the port's units once, at its start | The same, against Setup's class drivers |
| The USB keyboard | The hosted ports are made when the HID minidriver registers, inside the host's start (class record 0032, section 3): kbdclass, a system start service, finds them, but connects them to a class device of their own unless its `ConnectMultiplePorts` is 1, and the window system reads `KeyboardClass0` alone (record 0032, its section 1; record 0006, section 4, which set the value) | kbdclass is already connected to i8042prt; the hosted port is never connected |

And question 497 has it that nothing of rdc-winwdm is bundled, copied in or tracked: a disk image of this project's downloads cannot carry `WDMHOST.SYS`.

So the answer to task 19.5's open point is: **not as they are.** Five things are missing: the hosted images in memory before any file can be read; their keys during Setup; a wait until the USB devices present have been enumerated and attached, before the class drivers start; a keyboard connection for a port made late; and the keyboard and pointer class drivers' `ConnectMultiplePorts` in the installed system.

## 3. The design: one small boot start piece of this project's, and four additions in rdc-winwdm

### 3.1 `rdcuboot.sys`, the boot piece

A plain NT driver of this project (x86, imports only names NT 3.1 to 4.0 all export, held by its import list), with no controller logic and no class logic. It is the option's last `driver` line (question 1931), so NT 4.0 Setup loads it and makes it boot start in "SCSI miniport" (section 1). It does six things.

1. **It carries the hosted images** as resources of its own image (`RCDATA`, one per file, built from the package's `winwdm\` files by the build): `rdcuxhci.sys`, `rdcuehci.sys`, `rdcuhdu.sys` and `HIDCLASS.SYS`, and `rdcumsc.sys` once the class pin carries it into `winwdm\`. Its image is loaded by the system's loader with the other boot drivers, so the bytes are in memory before any file can be read (inferred from how a boot driver is loaded; to be read, section 7). It finds them through its own image's resource directory (the PE format; its base is its driver object's `DriverStart`, a documented field, where that is the start of an image; at a boot start NT 3.51 and 4.0 leave a boot driver's `DriverStart` 0 until its `DriverEntry` has returned (read as 0 in rdc-winwdm's host's first log line at the class drivers' boot case on both; for the piece, inferred), and the piece then takes the first page below its own code that starts an image whose `SizeOfImage` reaches that code, walking down at most 1024 pages and stopping at a page that is not resident; `src/ntboot/rdcubtp.c`, `RdcubOwnBase`, tested by `tests/host/test_ntboot.c` with seven altered copies each failing; the piece's log says which way it took).
2. **It carries the keys.** A second resource is the whole set of registry writes the installer's NT route makes for those drivers with every controller type ticked (design record 0057, step 4; `docs/using/wdmhost-keys.md`): under `Services\WDMHOST\Drivers\<NAME>` the `ImagePath` (the file under `\SystemRoot\System32\drivers`), `HardwareIds` and `AddReg\<ID>` with its `Function`, `Class`, `ClassGuid`, `Driver`, `Hardware` and `Interfaces\<reference>` values from the INFs; under `Services\<NAME>` the settings each driver reads from there itself, with no `ImagePath`, `Type` or `Start`. It is made at build time by the installer's own INF reader (`src/installer/rdcu_inst_nt.c`, `inst_nt_drv_read` and the functions it calls, built for the build host), run on the package's `winwdm\` INFs, so it is the installer's set by construction; the same generator writes the disk's `[Config.wdmhost]` wait values alone (section 3.2; question 1761).
3. **It offers the images to `WDMHOST.SYS`** through a device of its own, whose name and request rdc-winwdm defines (section 5, W1): given a file's base name, it answers the address and size of that file's bytes in its image, which stay mapped while the system runs (the piece has no unload).
4. **It writes the keys of item 2 where missing** (question 1761): in a late start always (section 4.1: text-mode Setup, or a demand start); at a boot start where `Services\WDMHOST\Drivers` is absent, or where `RdcUsbBootKeysPending` is 1 under the piece's `Parameters` key. An existing key or value is left as it is. At a boot start the piece sets that mark to 1 before writing anything of the list, and clears it only once every line is written; where the mark cannot be set, nothing of the list is written. A start that stops part way, or a failed write, leaves the next boot start to try again. It also writes the host's two wait values where missing (section 3.4), before it lets the host load anything (section 3.3). Once the Drivers key is there and nothing is pending, a boot start writes none of the list, so the installer's choices stand; the installer clears the pending mark after writing its keys.
5. **It sees that `WDMHOST.SYS` hosts them,** in either order of the two starts (section 3.3).
6. **The class drivers' setting** (question 1698): at a boot start, before kbdclass and mouclass start (system start services), it sets `ConnectMultiplePorts` to 1 under `Services\Kbdclass\Parameters` and `Services\Mouclass\Parameters` where it is not 1, and logs the value it found, so that the hosted ports are served by `KeyboardClass0` and `PointerClass0` with the PS/2 ones, as record 0006, section 4 had the installation of `rdcuusb.sys` do (`docs/using/settings-nt.md`). `[Config]` cannot write it (it writes under the option's own services alone), so the piece writes it in the installed system's own start. In a late start it changes nothing there, as kbdclass has already read it. After a late start the keyboard is lent (section 4).

### 3.2 The disk

`TXTSETUP.OEM` (beside the 2000 and XP one, `src/wdm/txtsetup.oem`) with one `scsi` option whose files are `driver = d1, wdmhost.sys, wdmhost` first and `driver = d1, rdcuboot.sys, rdcuboot` last (question 1931). NT 4.0's reading shows that Setup loads only the last driver line; NT 3.1 to 3.51 are not yet read for this order. `[Config.wdmhost]` writes the host's two wait values alone (section 3.4; question 1761); `[Config.rdcuboot]` writes the piece's setting. The piece writes the hosted drivers' keys from its carried list in Setup and at the installed system's first boot start, where `Services\WDMHOST\Drivers` is absent, with the pending mark of section 3.1, item 4. Whether Setup makes the host line a boot start service in the installed system on NT 3.1 to 4.0 is a requirement to be read (section 1); where it does not, the installed system has no host at its first start, and section 7's reading 2 shows it. The disk carries no hosted image as a separate file: the piece carries them.

The full list as `[Config.wdmhost]` lines is about 10,500 lines and 1.04 MB; whether text-mode Setup of NT 3.1 to 4.0 takes a section that size is not read. The NT 4.0 DDK's `ddk\src\setup\TXTSETUP.OEM` and the Windows 2000 DDK's `src\setup\inf\scsi\txtsetup.oem` state no limit. The installed system has one copy of the list, the one the piece carries; `[Config]` cannot make a key with no value nor carry a deletion. These are the reasons for question 1761's boot-start write, not the floppy's size: the media need not fit a 1.44 MB floppy (the maintainers' decision, relayed). Record 0002, question 2026 defines the later release floppy inventory.

A Setup that stops before the system's first start leaves no Drivers key: the first start that does happen writes the list. A user who deletes the Drivers key gets the whole carried list written again at the next boot start. The full provider carries every controller type. A release Setup provider carries the keys for its own controller (record 0002, question 2026). This is intended as the repair of a system whose keys are gone. To remove the hosted drivers for good, set `Services\rdcuboot`'s `Start` to 4 (or remove that service) first.

**Where `WDMHOST.SYS` comes from** (question 1689): the user's own copy of rdc-winwdm's release. A script of this project, `scripts/make-nt-setup-disk.ps1`, makes the disk image or folder from this project's package and from an rdc-winwdm release folder the user names, takes `WDMHOST.SYS` from there, refuses one that does not carry rdc-winwdm's provider device name (section 5, W1: a `WDMHOST.SYS` built before those additions would host nothing at a first start), and fails naming what is missing. The downloads and the tree carry nothing of rdc-winwdm, as question 497 has it; the disk is made on the user's machine from the user's files, as `make-f6-floppy.ps1` takes `USBSTOR.SY_` from the user's CD (question 1196).

### 3.3 The order of the two starts (question 1691)

The service group order and the tags of these systems were not read, nor whether Setup loads the second `driver` line (section 1). The two pieces are designed to meet in whichever order they start; each path is a requirement to be read (section 7):

- **The piece starts first** (its device and, in a late start, the keys made): when `WDMHOST.SYS` starts, each image it cannot open as a file it takes from the piece (W1), and it waits (W3).
- **`WDMHOST.SYS` started first**: the hosted drivers' files did not open (at a boot start) or their keys were not there (in Setup); they are left unloaded. The piece, once its device and the keys are made, sends the host the request to load every hosted driver it has not loaded and start their devices (W2), which ends with the host's wait.
- **`WDMHOST.SYS` not loaded at all** (in Setup, where only the first line is loaded, as on 2000 and XP): the piece makes `Services\WDMHOST` where it is missing (`Type` 1, `Start` 0, `ErrorControl` 1, group "SCSI miniport") in Setup's own registry, with an `ImagePath` it has checked: `WDMHOST.SYS` in the folder of its own service key's `ImagePath` where Setup wrote one, else in the folders of `\Device\Floppy0` and `\Device\Floppy1`'s root; the first candidate that opens and holds a PE image with rdc-winwdm's provider device name in it is taken, and where none does, the piece logs it and hosts nothing. It then loads the host with `ZwLoadDriver` (exported by NT 3.1 to 4.0; that it works from a driver loaded by Setup is inferred, not read), and goes on as in the first case. At a boot-driver start of the installed system the piece leaves the host to start through its own service: a boot driver cannot be loaded from a file then, and the host is Setup's second service.
- **A host without rdc-winwdm's additions** (its answer to W2 is `STATUS_INVALID_DEVICE_REQUEST`): the piece logs it; nothing is hosted. The disk script refuses such a host (section 3.2).

After a late start only, once the host request or load and its wait have
returned, the piece references `\Driver\Disk` with the resolved name-lookup
exports. If present, its image-bounded `DriverInit` is called once with the
Disk service path, as the stock disk class does for
`IOCTL_DISK_FIND_NEW_DEVICES` (NT 4.0 DDK
`src/storage/class/scsidisk/DISK.C`, lines 2569 to 2582). The reference is
released. Missing exports and invalid entry addresses are logged and skipped.

If the object is absent, question 1933 replaces the original-image load of
1932. After the late host completes, the first of
`\Device\Floppy0\RDCUDISK.SYS` and `\Device\Floppy1\RDCUDISK.SYS`
that opens and passes `RdcubDriverImage` supplies a separate service,
`Services\RdcuDisk`: Type 1, Start 4, ErrorControl 0, Group "SCSI Class",
ImagePath the selected floppy path. Each value is written and checked before
one `ZwLoadDriver` of that service. The existing Disk service is read with
room for ImagePath and its path logged, but never loaded again. Every file
open, image check, service open, value write and load status is logged, with
DiskCount and ScsiPortCount before and after. Neither count is written here.
The second disk class instance serves Setup only. Start 4 prevents an
installed-system start; the installed system's own disk.sys is Setup's normal
copy. A present `\Driver\Disk` keeps the bounded resident rescan above.
Boot and unknown starts do neither.

`make-nt-setup-disk.ps1 -CdI386 <folder>` copies the user's own CD's
DISK.SYS, after checking it as an x86 native PE driver image, to RDCUDISK.SYS
at the disk root. Without that optional parameter the disk is made as before;
text-mode Setup onto a USB disk then needs the CD copy added. No Microsoft
file is tracked or included in downloads. Setup accepts unknown floppy files:
RDCUDISK.SYS is not listed in txtsetup.oem or copied into the installed system.
The optional floppy image must include it too.

The NT 4.0 SP1 CD's `I386/TXTSETUP.SIF`, lines 3236 to 3239, lists disk.sys
under ScsiClass.Load. Its SETUPDD.SYS at preferred VA 0x20a4d returns when
loader flag bit 2 at 0x39e44 is set, before the class-load loop. A single
emulator reading supplied by the maintainers of 99a33c40 found no Disk
object after the host completed, DiskCount 0, and ScsiPortCount 1. The early
disk class can fail with no disks and be unloaded; the loader flag prevents
Setup starting it again. Question 1932 first tried the original image;
question 1933 replaces that load after the reported resident-image failure.
The source CD holds an uncompressed `I386/DISK.SYS`; its loader uses the
I386 boot directory, so SystemRoot in this CD text-mode boot names that
source directory, not an installed Windows directory. The original-image
paths checked by 1932 are superseded by the floppy paths above. The CD
inputs can be read
with `7z e -so <NT-4.0-SP1-CD.iso> I386/TXTSETUP.SIF` and the same command
for `I386/SETUPDD.SYS` and `I386/SETUPLDR.BIN`; the latter carries `i386\`
and `ScsiClass`. No binary or listing is tracked.

The pure decisions cover start kinds, host completion, missing exports,
resident versus absent class, image boundaries and address wrap, candidate
order and floppy-path bounds. Host tests and altered copies must pass
and fail respectively. The added imports are held to all four kernel export
columns. A subsequent guest reading must establish the load/rescan status
and Setup's disk census; no successful reading of this change is claimed.

### 3.4 The wait (question 1692)

The class drivers ask a port for its units once, at their start
(section 1). Before the host's start or its answer to W2 returns, the
ordinary W3 wait gives the host's PnP tree time to settle. Question 1930
sets its quiet period to 4,000 ms and its cap to 10,000 ms. The carried
key list and [Config.wdmhost] supply these two ordinary presets.
Question 1930's continuation describes the separate BootDiskWaitMs
preset for a system starting from a hosted USB disk. A device that
attaches after the wait may be unavailable to the class drivers at
that start.

### 3.5 Files available after a boot start

At a boot start only, the piece's thread signals HostDone after the initial
host step, before waiting for files. DriverEntry's own host wait is unchanged.
Even where the host starts later, the thread is made and signals HostDone
without loading the host. It polls the directory
`\SystemRoot\System32\drivers` with ZwCreateFile (FILE_DIRECTORY_FILE),
closing every successful open, and checks for the host's device. Once both
open it sends W2 once more, in the same PASSIVE_LEVEL thread with no lock held.
The host retries unpublished Drivers keys, including images not carried by the
piece, and the piece logs the load count it answered.
Neither a late nor an unknown start makes this additional request.

Setting: `RdcUsbBootLateWaitS`, REG_DWORD in the piece's Parameters key,
default 300 seconds, 0 disables this work, values above 3600 use 3600. Missing,
wrong-type and wrong-size values use the default. Polls are separated by 500 ms
and stop at the budget, even if the host or directory never appears. The bound
is on requested delays; synchronous opens and the host's existing W2 can take
longer. No new import or unload path is needed. A directory open establishes
file-system availability, not the presence of every configured driver file;
a failed W2 is logged and is not retried again by this piece.

The build also carries `rdcuser.sys` where present and every image of a listed
driver. It lists `rdcumsc` from `rdcumscw.inf` and `rdcuser` from `rdcuserw.inf`
(kind child) where each image and INF are present, as for the optional HID
minidriver. The generator accepts uhci and ohci as well as xhci, ehci, host and
child; every class-code ID is kept, with non-class IDs using the selected kind.
The EHCI image serves EHCI with its UHCI/OHCI companions and plain UHCI/OHCI
(record 0052); it does not require separate images for those cores.

Validation: host cases cover start kinds, disabled work, either readiness
missing, readiness together, the last allowed poll, timeout and oversized
settings; altered copies must fail. The built-image check compares carried
bytes and requires each eligible driver's key. Kind cases cover UHCI and OHCI
class codes and non-class IDs. Guest evidence for the late request and for the
additional controller routes remains separate from these host checks.

## 4. The keyboard in text-mode Setup (question 1693)

The hosted keyboard port of `HIDCLASS.SYS` (class record 0032) is made after kbdclass connected, so in Setup nobody connects it. The piece connects it, with the connection kbdclass made with i8042prt's port, through the port's own documented requests:

1. **Start order and keyboard lending** (question 1694). To choose the host
   order, the piece first opens the Windows-owned
   `\Registry\Machine\System\CurrentControlSet\Services\Setupdd` key.
   The NT 3.5, 3.51 and 4.0 text-mode Setup hives register Setup's boot
   driver there. A successful open identifies a late Setup start.
   If the key or its path is absent, an open system driver directory
   (`\SystemRoot\System32\drivers`, section 3.5) or a present keyboard
   mapping also identifies a late start. The mapping covers NT 3.1
   text-mode Setup when a keyboard port has connected by OEM driver
   selection. NT 3.1 Setup has no Setupdd marker. If the map is
   absent, only a successful driver directory open identifies a late
   start. With the directory absent the result is boot, and with an
   unexpected directory error it is unknown. In either case the
   piece does not load an absent host or lend a connection. The
   NT 3.1 Setup directory result at provider entry still needs a
   reading with i8042 available (section 1). A late start writes the
   hosted keys and asks the host if present or loads it if absent,
   including when another signal identifies a late start without
   a keyboard mapping.

   At an installed boot-driver start, the installed SYSTEM hive
   omits Setupdd, the boot volume is still being found (section 1),
   and kbdclass has yet to publish the volatile mapping. With all
   three absent the piece sets the class ports and uses the boot
   host order. A missing name or path denotes absence. A directory
   open reporting no such file or device also denotes absence. An
   unexpected Setupdd lookup error makes the start unknown. With Setupdd absent,
   a directory or map error leaves the start unknown if neither probe
   establishes a late start. The piece logs the probe statuses. At an
   unknown start it skips the key-list write and lending, and lets
   an absent host start independently. See the installed boot and
   Setup readings in `docs/testing/ntboot-keyboard-map.md`.

   For the mapping signal and for lending, the piece opens the volatile
   `\Registry\Machine\HARDWARE\DEVICEMAP\KEYBOARDCLASS` key with
   `ZwOpenKey` and queries the value named `\Device\KeyboardClass0`
   with `ZwQueryValueKey` (`KeyValueBasicInformation`). On NT 3.1
   through 4.0 kbdclass publishes the name after creating the class
   device and connecting a port. The first connection suffices in
   shared-class mode. Either `STATUS_OBJECT_NAME_NOT_FOUND` or
   `STATUS_OBJECT_PATH_NOT_FOUND` from the key open or value query
   means there is no mapping. Another failure is logged. Both cases
   skip lending while the late-start host and key-list work proceeds.
   A present mapping qualifies lending, subject to the setting and
   guarded port walk below.

   The earlier probe opened and closed the live class device, which
   NT 3.1 through 4.0 do not retain after initialization with zero
   successful port connections. NT 3.5 gave that open a trusted file
   context whose cleanup flagged the live device. Setup's keyboard
   reads stopped receiving keys at the mass-storage summary (issue
   [0052](../issues/0052-nt35-setup-keyboard-stall.md)). NT 3.51 guards
   against a second trusted open. The registry query leaves Setup's
   file object alone. Looking for Setup's service key is distinct from
   reference to the Setup driver object in record 0008, for which the
   name-lookup exports are unavailable on NT 3.x.

   Host checks cover Setup and installed-system late starts, boot
   starts, and lookup failures. They check the host order both with
   and without a keyboard mapping and the lending decision for both.
   The NT 3.5 EHCI Setup leg and NT 3.51 control exercise the live
   classification, host load and handling of keyboard input on the
   same USB-only disk topology. See
   `docs/testing/ntboot-keyboard-map.md`.

2. **The connection found as record 0008 found it:** WINUSB 1.4's `ScanPort`, `ClassConnect`, `ImageOf` and `KernelPtr`, and `FindLent`'s walk (the driver object by name, `\Driver\i8042prt`, on NT 4.0, whose kernel exports `ObReferenceObjectByName` and `IoDriverObjectType`; `\Device\KeyboardPort0` to `7` by name elsewhere), the pair accepted only by every test of record 0008, section 3. The undocumented reads are that record's items 1 and 3 to 5, with its guards (its section 5) and its readings, which found the pair at offset 24 of i8042prt's extension on every build read (its section 7). Ports of the hosted minidriver's driver object are not scanned.
3. **The hosted port identified positively:** a `\Device\KeyboardPortN` (N from 0 to 7) whose device type is `FILE_DEVICE_8042_PORT` (the type the stand-in gives both its ports, `rdcuhcwd.c`) and whose driver object's `DriverName` (a documented field) is `\Driver\` and the HID minidriver's service name from the piece's table (`\Driver\RDCUHDU`; the host names each hosted driver object so, `hmain.c`, `hostDriver`). The piece keeps the file object `IoGetDeviceObjectPointer` gave it, and with it a reference on the port, for as long as the system runs.
4. **Handed to the hosted port, not called by the piece:** the piece sends `IOCTL_INTERNAL_KEYBOARD_CONNECT` with that `CONNECT_DATA` to the hosted port (`IoBuildDeviceIoControlRequest`, internal, waited for where pending, its `IoStatus` read), the request kbdclass itself sends a port (`kbdmou.h`; the DDK's `KBDCLASS.C`), which the stand-in takes (`Connect`). Only where that connect succeeded does it send `IOCTL_INTERNAL_KEYBOARD_ENABLE`, once. A connect refused with a sharing violation means the port already has a connection, of an unknown owner and state: the piece sends nothing more and logs it. The callback invocation moves to the hosted port; reuse of a connection borrowed from another port remains inferred and requires readings (section 7).
5. **Retries, the switch, the log.** The hosted port appears when the HID minidriver registers, inside the host's start or its answer to W2; the piece's thread tries once a second, at most 40 times (record 0008's `LENT_TRIES`), and logs the outcome. `RdcUsbLendKeyboard` (record 0008's name, question 84's default 1: "On by default (Recommended)") turns it off at 0; the piece reads it from its own key, which `[Config.rdcuboot]` writes.

The limits of record 0008, sections 5 and 6, stand: a machine with no PS/2 keyboard controller has no connection to find; the keys carry unit 0; the lights go to the PS/2 keyboard; two ports' keys reach the class driver unsynchronised on a multiprocessor kernel. The pointer is not lent (record 0008, section 9, question 5).

## 5. What rdc-winwdm adds (its own record, on its branch)

Generic, naming nothing of this project:

- **W1. An image provider.** `WhReadFile`, where a file does not open, asks a provider device of a name rdc-winwdm defines for that file's base name, and takes the bytes it answers (copied, as a file's are). Nothing changes where the file opens or no provider is there. This covers each hosted driver and each module one of them imports (`HIDCLASS.SYS` for `rdcuhdu.sys`), since all are read there.
- **W2. A request to host what is not hosted yet,** sent by a kernel driver to `\Device\WdmHost`: every `Drivers\<NAME>` key whose driver is not loaded (never tried, or its image not found), loaded and started as at the host's start, its wait values read again, then the wait of W3, then the answer.
- **W3. The wait.** At the end of the host's start, where it loaded a driver,
  and of W2, the host uses its configured quiet period and total cap for
  the ordinary tree wait (section 3.4). The tree is quiet while no hosted
  device is added and no enumeration is pending. A nonzero
  `BootDiskWaitMs` selects a bounded wait for successful start of a hosted
  USB storage function with a SCSI port (rdc-winwdm record 0035, section 4.1).
- **W4. A boot start.** The host started with `Start` 0: nothing it does at its start may depend on a file but the hosted images (W1); its log and its other files tolerate their absence. Its documents gain `Start` 0 for this case.

The protocol (device name, request codes, structures) is in a header of rdc-winwdm's SDK, `src/include`, which the piece is built against as an interface (its declarations restated here as the other RDC repositories restate a system's), not copied.

## 6. What changes here, what stays

**Changes.** New: `src/ntboot/` (a folder of its own, built by its own script with MSVC 6.0 and the NT 4.0 DDK, as the retiring `src/nt` was): the piece's entry, resources, provider, keys and order; the keyboard (section 4), WINUSB 1.4's functions arriving with their provenance recorded; a pure part with no system header for what the build host can test (the resource directory walk, the key list's parse, the decisions of sections 3.3 and 4.1, the hosted port's identification); the resource script, generated by the build from `winwdm\`; the key list's generator, built for the build host from the installer's INF reader; `txtsetup.oem` for the disk, its `[Config.wdmhost]` held to the generator's two wait values alone (question 1761); `scripts/make-nt-setup-disk.ps1`; the import list `scripts/imports/rdcuboot.sys-x86.allow`, held to the four kernels; the setting `RdcUsbLendKeyboard` documented in `docs/using/` and read by the settings check; `docs/using/install-winwdm.md` gains the driver disk wording. The package's `winwdm\` gains `rdcuboot.sys`, `txtsetup.oem` and the tag file.

**Stays.** `WDMHOST.SYS` and the hosted drivers unchanged in what they do once hosted; the installer's NT route (record 0057, step 4), whose file-based keys keep working at a system start (W1 is a fall back only); 2000 and XP's F6 floppy (record 0012). Nothing of rdc-winwdm is bundled, copied in or tracked (question 497).

**The installer afterwards** (question 1696): on a system installed from the disk, the piece and the host's boot start belong to Setup's install, the hosted drivers' keys to whichever wrote them last. The installer's NT route, finding `Services\rdcuboot`, puts the package's `rdcuboot.sys` in place of the installed one (so that the images in memory at a boot start match the files it copies), keeps `Services\rdcuboot` and `Services\WDMHOST` boot start, and writes the hosted drivers' keys by its own choices as on any system; the installer clears `RdcUsbBootKeysPending` after writing its keys, and the piece leaves those choices where the Drivers key is there and nothing is pending (section 3.1, item 4; question 1761). Its uninstall, on such a system, leaves in place the piece, its service, the host's boot start and the whole configuration the boot stack needs: the hosted drivers' `Drivers\<NAME>` keys with their `ImagePath`, `HardwareIds` and `AddReg` trees, the host's wait values and the drivers' settings; it removes only what lies outside that set, and says so, since the system may start from a USB disk through them; the user page says how to remove the rest by hand on a system that does not. Host tests of the installer's engine cover the upgrade and the uninstall on such a system, the retained keys checked one by one; a guest reading starts the system from its USB disk after that uninstall (section 7).

## 7. How it is tested

**Host:** a suite for the pure part: the resource directory walk on built and planted images (a name missing, a size past the image, a directory that loops); the key list's parse; the decisions of sections 3.3 and 4.1 for each of their cases; the hosted port's identification, with the stand-in's own port (its name, `FILE_DEVICE_8042_PORT`, `\Driver\RDCUHDU`) accepted and each one differing refused; altered copies, each failing. The key list's generator run on the package's INFs and its output compared with the installer engine's writes on the same INFs, value by value; `txtsetup.oem`'s `[Config.wdmhost]` held to the generator's two wait values alone; the disk script's output holding what it should and fitting; the import list held to the four kernels with `scripts/gap/pe.py`.

**Guests.** The stick-boot cells of record 0074 were read once each in an
emulator with the late request and the carried images of section 3.5.
NT 3.1, 3.5, 3.51 and 4.0 ran on xHCI, EHCI with companions, UHCI and OHCI.
NT 3.1 passed 13 of 13 checks and the other systems passed 12 of 12 each.
The combined case on NT 4.0 with xHCI passed 40 of 40.

Record 0074 section 1.1 gives the extended scope for starting an installed
system from a USB disk on those four systems and four controller routes.
The xHCI starts passed on all four systems. The additional single emulator
readings (QEMU 11.1.0 with SeaBIOS) used `BootQuietMs` 4000 (question 1930)
and `RdcUsbOhciOutPackets` 32 on OHCI. Two starts with a write across the
restart passed on NT 3.1 behind EHCI and UHCI, NT 3.5 behind EHCI, UHCI and
OHCI, NT 3.51 behind EHCI, and NT 4.0 behind EHCI and OHCI. NT 4.0 behind
OHCI also passed an earlier run. NT 3.51 behind UHCI and OHCI passed start 1
with the file read back. The guest restarted during the rig's logon
attempts at start 2 (status `shutdown`), so both pairs count as not passed.
The rig's logon handling is suspected. NT 4.0 behind UHCI and NT 3.1
behind OHCI reached logon twice without a STOP, but the file written at
start 1 was absent after shutdown. Earlier NT 4.0 UHCI logs show writes
failing after the host stopped the controller at `IRP_MJ_SHUTDOWN`.
rdc-winwdm is taking up that open shutdown-order finding. Earlier runs
with the 1,500 ms quiet wait reached STOP 0x7B on NT 4.0 at UHCI start 2
and OHCI start 1. With the 4,000 ms quiet wait the disk arrived in the
question 1930 runs. Later NT 4.0 UHCI cold starts exposed a quiet exit
before the disk arrived (question 1930's continuation). Earlier OHCI
writes on NT 3.5, 3.51 and 4.0 hit the emulator's packet limit before
the test setting was applied. See
[the system-on-USB record](../testing/nt-system-on-usb.md#other-controllers)
for the rig, images and earlier readings.

Earlier NT 4.0 text-mode Setup on xHCI and EHCI loaded only the last driver
line with either ordering (question 1931). With the piece last, its late start wrote the keys,
loaded the host from the floppy, made the storage port with the disk in
slot 0 and lent the keyboard. Setup found no hard disk. The loader's
`disk.sys` found no disk and remained resident. Reloading `Services\Disk`
returned `0xC000010E`.

The NT 4.0 SP1 Setup readings with the driver disk of questions 1930-1933
were single emulator readings on QEMU with SeaBIOS. With the renamed
`RDCUDISK.SYS`, Setup on an unpartitioned disk found the disk and reached
text-mode completion on xHCI. Its first USB start stopped at the MBR
because Setup used 64 heads and 32 sectors per track while SeaBIOS used
16 heads and 63 sectors per track (section 8).

The offline xHCI SYSTEM hive from that earlier run showed both driver
lines made into "SCSI miniport" boot services with their installed
`ImagePath` values, `BootQuietMs` 4000 and `BootWaitMs` 10000. The host's
`Drivers` key was absent, to be written by the piece at the first boot
start. Setup wrote `multi(0)disk(0)rdisk(0)partition(1)\WINNT` and
left no `NTBOOTDD.SYS`.

For the first start from USB, the rig prepared one active FAT16 partition
at LBA 63 for SeaBIOS's 16-head, 63-sector translation and wrote its own
MBR code. Setup from the CD listed the existing partition on
"500 MB Disk on Unknown Adapter" and installed onto it. Readback after
Setup confirmed that it kept the layout and MBR code. EHCI passed the
first start, reaching GUI-mode Setup's graphical screen and holding it
for 120 s. xHCI reached the same screen and held it for 120 s. The xHCI
text-mode restart did not finish within 90 s, so the rig quit QEMU and
continued with the USB start. That restart step counts as not finished.
It fits rdc-winwdm's open shutdown-order fault, whose role in this run
remains unconfirmed. See [the Setup readings](../testing/nt-bootroute.md#text-mode-setup-onto-a-usb-disk).

Single emulator readings on NT 3.5 (CD path) and NT 3.51 (floppy
control) show the driver disk loading and USB keyboard input after
the piece loads. Setup listed the sole USB disk, accepted the partition
size from the USB keyboard, formatted the partition, copied the files
and reached the text-mode restart prompt. See
[the keyboard map readings](../testing/ntboot-keyboard-map.md#text-mode-setup-reruns).

Task 19.5-R remains open. With i8042 available, NT 3.1 still owes OEM
driver loading, USB keyboard input after the piece loads, and text-mode
installation onto USB. NT 3.1, 3.5 and 3.51 still owe the first USB
start after fresh Setup and the installed service, start, `ImagePath`
and ARC details.
NT 4.0 xHCI has the disk listing, text-mode completion and installed
service and ARC details, and the prepared NT 4.0 EHCI and xHCI disks
reached GUI-mode Setup on their first USB starts as described above.
Also owed are the IDE install with a USB keyboard alone, its first
start and keyboard after logon, and the upgrade and uninstall on a
system installed from the driver disk onto USB, each followed by a
USB start. QEMU 11.1.2 with SeaBIOS 1.17.0 cannot present a USB
keyboard to the OS through legacy i8042 ports 0x60 and 0x64. SeaBIOS's
USB keyboard support feeds BIOS keyboard services. The emulated i8042
has its own PS/2 keyboard. See
[the source references](../testing/ntboot-keyboard-map.md#text-mode-setup-requires-an-i8042-interface).
A real machine: NOT READ
for release 1. No hardware is available and a real-machine reading is not owed.
The native boot driver stays deferred.

## 8. What it does not do, and the risks named

- A system on a USB disk is started through the firmware's view of that disk (the system's loader reads it by the BIOS). Where Setup takes the disk for one the BIOS does not see, it is expected (inferred, not read) to write a `scsi()` path and copy the option's driver as `NTBOOTDD.SYS`, which the loader would run as a SCSI miniport: the piece is none, and that start would fail. The NT 4.0 xHCI reading used a `multi()` path and left no `NTBOOTDD.SYS` (section 7). On an unpartitioned disk, Setup used `disk.sys`'s default geometry (64 heads, 32 sectors per track), and the MBR could not find the partition under SeaBIOS's 16-head, 63-sector translation ("Missing operating system"). With an active FAT16 partition prepared for that BIOS translation and with MBR boot code already written, Setup kept the layout and boot code and the first USB start reached GUI-mode Setup on EHCI and xHCI. The user page directs the user to partition the USB disk for the BIOS translation before Setup and to select that partition in Setup.
- A removable medium (a stick reporting itself removable) may not be offered as a target by Setup (not read); a USB hard disk is the case expected to work.
- The size: the Setup media need not fit a 1.44 MB floppy (question 1761; the maintainers' decision, relayed). `scripts/make-nt-setup-disk.ps1` makes a folder whatever its size; `-Image` also makes a 1.44 MB image where the files fit, and otherwise fails naming the total. The folder still needs a medium Setup can read as its driver disk.
- Not carried: the pointer in Setup; a machine with no keyboard controller (record 0008, section 9, 3 and 4).

## 9. The order of work

1. This record, agreed.
2. Done on its branch: rdc-winwdm's record and W1 to W4, code built and host-tested (its `make check`).
3. Done on this branch, code built and host-tested (`docs/testing/nt-setup-disk.md`): the pure part and its suite; the piece; its build and import list; the key list's generator, compared on a fixture INF with the installer's writes as restated in its suite (the package INFs' comparison with the engine's writes is not made); `txtsetup.oem` and its check; the disk script; the package's entries; the user page and the setting.
4. Done on this branch, code built (`docs/testing/nt-setup-disk.md`): the installer's part of question 1696; its pure helpers host-tested (the installed piece's path, the entries the uninstall keeps); the upgrade and the uninstall on such a system, with the retained keys checked one by one, not host-tested, the installer's Windows half having no host suite: owed with the readings.
5. Owed: the remaining readings of section 7 (task 19.5-R). The stick-boot
   cells and the additional system-on-USB pairs are recorded in section 7.
   NT 4.0 SP1 Setup kept the layout and MBR code of the disk prepared
   for the BIOS translation. In single QEMU and SeaBIOS readings, the
   first USB start passed on EHCI and reached the same GUI-mode Setup
   screen on xHCI. Both held the screen for 120 s. The xHCI text-mode
   restart counts as not finished after 90 s. The rig quit QEMU and
   started the USB disk to read the next step.
   Single EHCI emulator readings reached the text-mode restart prompt
   on NT 3.5 (CD path) and NT 3.51 (floppy control) after formatting and
   copying files to the sole USB disk (section 7). With i8042 available,
   the first USB start after fresh Setup on both systems and NT 3.1
   text-mode Setup onto USB remain owed.
   A real machine: NOT READ for release 1. No hardware is available and
   a real-machine reading is not owed.

## 10. Questions

1689 to 1696 and 1698 are each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option taken, not a pick of the maintainers, an independent review agreeing. 1697 lists the boot-piece and driver-disk names and wording.

The maintainers later approved the inventoried names and wording of question 1697 in roadmap question 30.

- **1689. Where the disk's `WDMHOST.SYS` comes from.** (a) A script of this project makes the disk from its package and the user's own rdc-winwdm release, refusing a host without rdc-winwdm's additions, nothing of rdc-winwdm in the downloads or the tree; (b) two disks, rdc-winwdm's own Setup disk first, then this project's (an rdc-winwdm deliverable that does not exist); (c) `WDMHOST.SYS` on a disk image in this project's downloads (against question 497's answer: the maintainers'). Recommended: (a).
- **1690. How the hosted images are there before any file opens.** (a) Carried as resources of a boot piece of this project and taken by `WDMHOST.SYS` through a provider it falls back to (W1); (b) `WDMHOST.SYS` reading boot-loaded containers through the kernel's module list (the undocumented records NT 3.1 keeps differently); (c) no first start from a USB disk: Setup and the keyboard only. Recommended: (a).
- **1691. The order of the piece's and the host's starts.** (a) Either order, each path of section 3.3 a requirement to be read; the host loaded by the piece in Setup only, from a checked path; (b) a fixed order by load order groups and tags, which are not read on these systems. Recommended: (a).
- **1692. Who waits for the USB devices.** (a) The host, a bounded heuristic of its own (no device added and no enumeration pending for a quiet time, at most a total), its values written by `[Config.wdmhost]` in the installed system and by the piece in Setup before the host loads anything, read again at each request; (b) the piece, for a fixed time after the host's answer. Recommended: (a): only the host sees its tree change.
- **1693. The keyboard in Setup.** (a) The piece finds i8042prt's class connection as record 0008 did and hands it to the hosted port, identified by its driver object's name, with the port's own connect and, where the connect succeeded, one enable, only after a late start; (b) the lending added to rdc-usb-class-drivers' `HIDCLASS.SYS` (its question 610, option (b)); (c) no USB keyboard in text-mode Setup. Recommended: (a): the undocumented reads stay in one small piece of this repository, used only after a late start, and the stand-in is untouched.
- **1694. Telling a late start.** (a) `\Device\KeyboardClass0` there at the piece's start, its absence only by `STATUS_OBJECT_NAME_NOT_FOUND`, any other failure logged and no lending; (b) `\Driver\setupdd` as record 0008 (NT 4.0 alone). Recommended: (a).
- **1695. What the piece carries.** (a) Every USB image of `winwdm\` (xHCI, EHCI, the HID minidriver and stand-in, storage once carried), the script failing where the disk would not fit; (b) one disk per controller type. Recommended: (a) while it fits.
- **1696. The installer on a system installed from the disk.** (a) It replaces `rdcuboot.sys` with the package's, keeps the piece's and the host's boot start, writes the hosted drivers' keys by its own choices (the piece writing none at a boot start), and its uninstall leaves the piece, the host's boot start and the whole configuration they need (the hosted drivers' keys, the wait values, the settings) in place, saying so; (b) it leaves the piece alone (the images in memory at a boot start then older than the files); (c) it refuses. Recommended: (a).
- **1697. The names** (roadmap question 30): `rdcuboot.sys` and its service `rdcuboot`, the disk's tag file `rdcuboot.tag`, its option `rdcuwdm` and its two descriptions ("RDC USB driver disk - Windows NT 3.1 to 4.0", "RDC USB drivers under WINWDM - Windows NT 3.1 to 4.0"), the script `make-nt-setup-disk.ps1`; the setting `RdcUsbLendKeyboard` kept from record 0008.
- **1698. The class drivers' `ConnectMultiplePorts` in a system installed from the disk.** (a) The piece, at each boot start, sets it to 1 under `Kbdclass\Parameters` and `Mouclass\Parameters` where it is not 1, logging the value found, as the installation of `rdcuusb.sys` did (record 0006, section 4); (b) left to the installer, so a USB keyboard gets a class device the window system does not read until the installer runs. Recommended: (a): `[Config]` cannot write it, and without it the USB keyboard of a system installed from the disk does not type after Setup.

- **1761. Who writes the hosted drivers' keys in the installed system.** (a) `[Config.wdmhost]` carries the two wait values alone; the piece writes its list at a boot start where `Services\WDMHOST\Drivers` is absent or `RdcUsbBootKeysPending` is 1, setting the mark before writing and clearing it once every line is written, with no list written where the mark cannot be set; (b) the full list in `[Config.wdmhost]`. Recommended: (a), for the reasons and the two cases of section 3.2. Decided under the maintainers' standing instruction: the recommended option, (a), taken, not the maintainers' own choice; an independent review agreeing. The Setup media need not fit a 1.44 MB floppy: the maintainers' decision, relayed. This replaces the full `[Config]` list of sections 3.1 and 3.2 and question 1695's condition that the disk fit; the recorded decisions stand as history.

- **1930. The quiet time of the host's wait.** (a) 4,000 ms; (b) 1,500 ms as drafted; (c) a value per controller type. Recommended: (a): read with a system on a USB disk behind UHCI and OHCI, the first connect came after 1.5 s; the boot is 2.5 s longer. Decided under the maintainers' standing instruction: the recommended option, (a), taken, not the maintainers' own choice; an independent review agreeing.

  The 4,000 ms quiet period and 10,000 ms cap remain the presets for the
  ordinary tree wait, including text-mode Setup and an NT system on IDE with
  USB devices. Later NT 4.0 UHCI cold starts still stopped with STOP 0x7B
  after a quiet exit while the controller was enumerating the boot disk.
  For an installed NT system starting from a disk behind hosted USB storage,
  the boot installer or provider presets WDMHOST's BootDiskWaitMs (REG_DWORD)
  to 25,000. WDMHOST then waits up to 25,000 ms for successful start of a
  hosted USB storage function with a SCSI port, under rdc-winwdm record
  0035, section 4.1. The storage function's start runs the initial LUN
  probe. Use one hosted USB storage device on this route and supply the
  storage driver and keys before the first wait. With BootDiskWaitMs absent
  or zero, the quiet and total presets apply as before. The native boot
  provider's own 30 s bound still applies to its start.

  With the preset directly in the prepared hive, NT 4.0 emulator cold
  starts exercised delayed arrival on UHCI and EHCI, each booting ten
  times. All ten xHCI starts booted with storage already started when
  the wait began, covering the no-delay case.
  The old UHCI quiet-wait control stopped with STOP 0x7B in four of five
  starts. The IDE control booted twice with no USB-wait markers.
  See `docs/testing/nt-system-on-usb.md` for the reading and its scope.

- **1931. Which driver line Setup loads.** (a) rdcuboot.sys as the option's last driver line, the host first; (b) rdcuboot.sys alone, the host found on the disk by the piece. Recommended: (a): NT 4.0 Setup loaded only the last line; the host stays a line so that Setup copies it. Decided under the maintainers' standing instruction: the recommended option, (a), taken, not the maintainers' own choice; an independent review agreeing.

- **1932. The disk class after the late host start.** (a) After the host step and wait, in a late start only, load the system disk class once where `\Driver\Disk` is absent (keep an existing ImagePath, otherwise use a checked Setup path and missing service values); where present, call its image-bounded `DriverInit` once; (b) leave the early class scan unchanged. Recommended: (a): the late USB port needs a class scan before Setup counts disks. The absent-object path is superseded by question 1933; see section 3.3. Decided under the maintainers' standing instruction: the recommended option, (a), taken.

- **1933. A separate disk class image for Setup.** The maintainers direct that
  the driver disk optionally takes the user's CD DISK.SYS as RDCUDISK.SYS;
  a late start with no Disk object loads it once through Services\RdcuDisk
  from the first checked floppy path, with Start 4. The resident rescan stays.
  This replaces 1932's absent-object load: the supplied 48566815 E9 reading
  returned STATUS_BUFFER_OVERFLOW reading ImagePath and
  STATUS_IMAGE_ALREADY_LOADED loading Disk. Its failed initial DriverEntry
  leaves the loader's image resident without a driver object. Section 3.3
  specifies the service, logs and checks. Validate pure decisions with host
  tests and altered copies, both normal and diagnostic builds, script inputs
  and disk contents; a new guest reading is still owed.
