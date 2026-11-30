# The boot piece's keyboard-class mapping

Design record 0068, section 4, item 1. Issue
[0052](../issues/0052-nt35-setup-keyboard-stall.md) records the stall
with the former probe.

## Stock media reading

Read the x86 `I386\KBDCLASS.SYS` or expanded `I386\KBDCLASS.SY_`
from each medium. The addresses below are preferred virtual addresses.
At each call the driver passes 4 (`RTL_REGISTRY_DEVICEMAP`), the keyboard
class key name, and the generated class device name. With the stock base
name the first class device and its value are named `\Device\KeyboardClass0`.

| Medium | Expanded KBDCLASS.SYS SHA-256 | RtlWriteRegistryValue call |
|---|---|---|
| NT 3.1 Workstation build 511.1 | `66c1849e54534b94fd5daf8601d93c447f70b82a430d97e7163ddc94a239c49e` | `11ccb` via `10e10` |
| NT 3.5 Workstation build 807 | `6bb383b6f908967c1c0dac98708bff41f03e0bf14e875a7c0b8b6a2fe2e8f555` | `11387` |
| NT 3.51 Workstation build 1057.1 | `5651153668cb24c2f4221ca098bf8d07b1daa5cdfe54c1483baeeff83bcd097e` | `10ec7` |
| NT 4.0 Workstation SP1 build 1381 | `c1bb0aa99f9c7503f576aa59018179eacb65daef32f078c4f0cc15a86bd8705a` | `10ee6` |
| Windows 2000 Professional build 2195 | `08717275e3f9d236f9a66d75fcfad94d2f13d10650a9931728c5af7284037f67` | `12848` |
| Windows XP Professional RTM x86 | `42b803193ea4a0fdc25dac2e054741acbd8ab253feb5ad313a6eea7089155972` | `134d9` |
| Windows Server 2003 Standard RTM x86 | `508eb01a67e149ac22b26ff96cc1273d4e053f436ef49f2c2702c6a3bf238b2e` | `162f6` |

On NT 3.1 through 4.0 the write follows class-device creation and a
successful port connection in the initialization path. The first connected
port is enough in the shared-class case. Setup's media lists kbdclass in
`TXTSETUP.INF` under NT 3.1 and `TXTSETUP.SIF` under later versions.
Setup has initialized its keyboard by the time it accepts the OEM driver
selection. An installed-system demand start after the class driver has
connected its first port is expected to find the same boot's value.
On NT 3.5, the initialization routine at `801bad50` issues the
DEVICEMAP create-or-open at `801bad9b`, using the path initialized at
`801bb324`. To check, extract `I386\NTKRNLMP.EXE` from
`winnt35-wks-3.50.807.iso` and disassemble those preferred addresses.
The extracted MP kernel is 763,840 bytes, SHA-256
`7f14444861ff70d7998b351d3f570889d8b1425997398871a785e2b3a6c7a0be`.
This establishes creation during kernel initialization. The
installed-system reads below show the map lookup at provider entry.

On 2000, XP and Server 2003 the write is in the class setup helper,
with callers in initialization and device attachment paths. Among the
initialization call sites passing the class device name are `13fa6`,
`13e7c` and `1749d`, respectively. The class is a system-start service
in each medium's `HIVESYS.INF`. The media's `SETUPDD.SYS` also names
`\Device\KeyboardClass0`. The write supports the same signal once the
keyboard class is up. Record 0068's provider covers NT 3.1 through 4.0.
The three later binaries were read for comparison.

### No connected keyboard port

Read the initialization control flow in the same seven binaries.
On NT 3.1 through 4.0, zero successfully connected ports takes the
initialization failure or cleanup path. The per-port path can skip
device creation when there are no ports to try. If initialization
created a class device, cleanup deletes it. The following preferred
addresses show the zero-success test and the cleanup call.

| Medium | Zero-success test | IoDeleteDevice call |
|---|---|---|
| NT 3.1 | `11e16` | `11e3e` via `10ca0` |
| NT 3.5 | `114a1` | `114c6` |
| NT 3.51 | `10fe1` | `11006` |
| NT 4.0 SP1 | `10ff7` | `1101e` |

Consequently the former `IoGetDeviceObjectPointer` probe of
`\Device\KeyboardClass0` would return `STATUS_OBJECT_NAME_NOT_FOUND`
after zero successful connections on these releases. The former
classifier would take the boot path, as did classification from an
absent mapping. The missed host load in this case predates the map
lookup. These conclusions are from the binaries.

On 2000, XP and Server 2003, stock `HIVESYS.INF` sets
`ConnectMultiplePorts` to 0. The driver inverts it at `14550`,
`13cdb` and `172e9`, respectively. This selects per-port creation.
With zero legacy ports and before any PnP port attaches,
the legacy count tests at `1408c`, `14001` and `1762b` skip the
calls that would create `KeyboardClass0` at `140b5`, `1402a` and
`17657`. The former probe would also find the name absent in this
case. In shared-class mode those three drivers can create and publish
the global class device first, at the initialization calls listed
above. That path can publish the mapping with no connected port.
These releases are comparison readings outside the provider's targets.

### Setup service registration

Read `I386\SETUPREG.HIV` from the x86 CDs. These hives select
`ControlSet001` and register `Services\Setupdd` with `Start=0`.
Open that key under `CurrentControlSet` to tell Setup's late start
without dependence on the keyboard. NT 3.1's Setup disk 1 instead
carries `SETUPAPP.EXE`, whose imports are from the loader. Its OEM
driver start order remains a guest reading.

| CD file | SETUPREG.HIV SHA-256 |
|---|---|
| `winnt35-wks-3.50.807.iso` | `946c1db6a20bae77e68a429297ff5a17681c75e1c43b584c84253bf76d2f3347` |
| `winnt351-wks-3.51.1057.1-en.iso` | `f2936b1a1c2fa40dc2039ba090e8d52d7c20d4f3d20627c643fb5e46d3aea066` |
| `winnt40-wks-4.00.1381-sp1-en.iso` | `f947690965d168daec876d1267cca52b3b2aae8880e4dab27970e67e13397278` |

## Host readings

`test_ntboot` passed 175 checks with the status-classification fix
in `235aba6f`.
It calls the mapping classifier (then named `KeyboardClassMapStatus`) with a
successful lookup, missing name and path at both the key open and
value query, access denial at both calls, and query buffer overflow.
Removing the missing-path case in an altered copy caused two failures.
Ignoring the key-open result in another altered copy caused three.
The host checks exercise the status decision. The guest readings
exercise the live key and value lookup.

## Emulator readings of the registry lookup

The initial EHCI provider was built from source commit `f96965fe`.
Its `rdcuboot.sys` SHA-256 was
`2d3b6a315f3042f60974dddf3e9b80b4cd2b308e8fcd2a7a15c2f3a64dce8392`.
It recorded a late start on NT 3.5 and 3.51 after Setup selected the
OEM driver.

The EHCI runs used `winnt35-wks-3.50.807.iso` or
`winnt351-wks-3.51.1057.1-en.iso` and the matching three Setup floppy
images. Each guest had one 512 MiB USB hard disk, a USB keyboard and a
PS/2 controller. The EHCI driver disk carried the same hosted resources
and key list as the earlier EHCI disk.

- NT 3.5, one emulator run with the original Setup floppy set. Enter at
  the mass-storage summary advanced to the request for Setup disk 3.
  Setup stopped at the message asking for a partition prepared by the
  DOS portion of Setup. Disk 2's answer file had `MsDosInitiated = 1`.
- NT 3.5, one emulator run with `MsDosInitiated = 0` on a private copy
  of Setup disk 2. Setup accepted Enter at the summary. The USB keyboard
  opened the partition size prompt on the sole USB disk and accepted
  the size. Setup formatted the partition, copied files and reached
  its text-mode completion screen. The provider logged the keyboard
  connection lent and enabled. Its disk rescan was skipped because
  name lookup was unavailable. Setup found the USB disk on this run.
- NT 3.51, one emulator control. After the summary, the USB keyboard
  opened the partition size prompt on the sole USB disk and accepted
  the size. Setup formatted the partition, copied files and reached
  its text-mode completion screen.

### Rerun with the status-classification fix

The EHCI `rdcuboot.sys` was built from the source carried by commit
`235aba6f`. The provider extracted from
each guest's driver floppy had SHA-256
`2db5ee9bb26562f8e2a3dc08171f5e9aea419de23c569539f9874b45a6166f47`.

One emulator run on each system reached the text-mode restart prompt.
NT 3.5 used the CD path with `MsDosInitiated = 0` on its private copy
of Setup disk 2. NT 3.51 used the original Setup floppy set. On both,
Enter advanced past the mass-storage summary after the OEM selection.
USB C opened the partition size prompt on the sole USB disk and USB
Enter accepted the size. Setup formatted the partition and copied
files. Both providers logged a present mapping and a late start,
zero key-list write failures, and a successful host load. Both
enabled the lent keyboard connection. Setup found the USB disk with
the provider's disk rescan skipped.

The runs stopped at the text-mode restart prompt. GUI Setup, first
boot and installed-system demand start remain unread in this series.
The i8042-disabled attempts are recorded below.


### Separate start order and lending

The EHCI provider was built from commit `2f75064f`. Its SHA-256 is
`4a2f36ecca3c63b2beeb4c45d57d7e24a1355cfd92eb79ebd315ec6ae54e331e`.
Its carried images, key list and imports match the earlier EHCI
provider. The host suite passed 177 checks. It covers late Setup with
and without a connected keyboard, installed-system demand start,
boot start, an already present host and registry lookup errors.

One emulator run of the NT 3.5 CD path and one NT 3.51 control
reached the text-mode restart prompt with the rebuilt EHCI provider.
On each, Setupdd registration identified the late start, the keyboard
mapping was present, the hosted key-list write had zero failures,
and WDMHOST.SYS loaded with status 0. The USB keyboard opened and
accepted the partition size on the sole USB disk. Formatting and
file copy finished in both runs.

NT 3.1 Setup with i8042 available, installed-system demand start
and the first boot after Setup still need guest readings.

## Text-mode Setup requires an i8042 interface

NT 3.1 and NT 4.0 SP1 text-mode Setup stopped at hardware inspection
before OEM selection in the emulator with i8042 disabled. The runs
below used `-machine pc,i8042=off` with an EHCI USB keyboard and disk
attached. The emulator device trees confirmed that i8042 was absent.

- NT 3.1, one emulator run, leg
  `final.wininst.wnk8-ntsetup-nt31-ehci-no-ps2`. Screen 001 was the
  only screen and read "Setup is inspecting your computer's hardware
  configuration...". The provider start probe was false. The driver
  disk carried the EHCI build of `RDCUBOOT.SYS` from an uncommitted tree
  based on `c2c48e5b`. The image is identified by SHA-256
  `b3268f4129d7ebefb0dab3358e52fc5fb2815779184cb143198d39dece0142f5`.
- NT 4.0 SP1, two earlier emulator attempts, identified as
  `nt4-usb-only` and `nt4-usb-only-long`. In both attempts screen 001
  showed the SeaBIOS message "Internal Error in empty_8042: 8042 input
  buffer full" above Setup's hardware inspection message. Both driver
  disks carried the EHCI build of `RDCUBOOT.SYS` from the sources at
  commit `2f75064f`. The image is identified by SHA-256
  `4a2f36ecca3c63b2beeb4c45d57d7e24a1355cfd92eb79ebd315ec6ae54e331e`.

The same limit on NT 3.5 and 3.51 text-mode Setup is inferred from
[emulator readings of NTDETECT](usbnt-1.3-baseline.md), which stopped
during hardware inspection on both systems with i8042 disabled. On a
machine without a physical PS/2 connector, firmware that emulates i8042
for a USB keyboard is expected to satisfy this requirement until the
driver takes the controller. This is inferred from design record
[0008](../design/0008-nt-text-setup-keyboard.md), sections 4 and 6.

QEMU 11.1.2 with SeaBIOS 1.17.0 cannot present a USB keyboard
to an OS through legacy i8042 port emulation. The source paths
below describe the two input routes and the controller handoff.

- QEMU 11.1.2, usb4-emu QEMU commit
  `7a1ff11a2c6bdc4f31e148b3c2d464b53c6550c4`. In `hw/i386/pc.c`,
  `pc_superio_init` skips the i8042 with the option off. In
  `hw/input/pckbd.c`, `i8042_initfn` creates the PS/2 keyboard child
  and `i8042_realizefn` maps ports 0x60 and 0x64 and connects the child
  to the keyboard interrupt path. USB keyboard reports are served
  separately by `hw/usb/dev-hid.c` and `hw/input/hid.c`. The opt-in
  EHCI and xHCI `x-legsup` model in `hw/usb/legsup-smm.c` simulates
  ownership changes through register updates and a timer. It has no
  port traps or keyboard data path.
- SeaBIOS 1.17.0, https://gitlab.com/qemu-project/seabios, commit
  `b52ca86e094d19b58e2304417787e96b940e39c6`. `src/clock.c` polls
  USB HID through `usb_check_event` in `src/hw/usb-hid.c`. USB key
  reports become scan codes passed to `process_key` in `src/kbd.c`,
  which queues keystrokes for BIOS INT 16h. `src/hw/ps2port.c`
  accesses the i8042 as a client. `handle_smi` in `src/fw/smm.c`
  handles SMBASE relocation and firmware calls without trapping
  i8042 ports or feeding them USB input.


## Keyboard map as a third start signal

The three-signal EHCI provider was built from the sources at commit
`8206ea370d63251faf5c0a172c25186cd343ffca`. The SHA-256 of the image is
`15a2cb402d5780424b02f1f3a0928dbe122197093b6da390ce8f3e4a7019f09a`.
These are the SHA-256 values of the changed provider sources used
to build that image.

| Source | SHA-256 |
|---|---|
| `rdcuboot.c` | `85470d9681c645606a24ee54602862ed851315b9db4886d75495995702de32f7` |
| `rdcubtp.c` | `899d0ff38128620a50ecf7784efddf46c65158a8c9c59aa977dcf362f4bfb1f9` |
| `rdcubtp.h` | `e9d7d95276272f2afd400d61dcdac6a7fc164a8b9e50429c796185e368a504ed` |

The host suite passed 182 checks. It passes the raw lookup
statuses to `RdcubStartKind`, as the provider does. Distinct cases
cover Setupdd present with and without a keyboard mapping, NT 3.1
Setup with only a mapping, installed demand start with only the
directory, and installed boot with all three signals absent.
An unexpected Setupdd error gives UNKNOWN even with both later
signals present. That case skips the key-list write, loading an
absent host, the late request and lending.

### Installed SYSTEM hives and keyboard startup

In each installed x86 base, `SYSTEM` under `System32\Config`
selects `ControlSet001`. Its `Services` key has no `Setupdd`
subkey. `Services\Kbdclass` has `Start=1`, group `Keyboard Class`.
The hive checks walked the selected control set's subkeys. The hashes
identify the hives before provider installation.

| Installed base | SYSTEM SHA-256 |
|---|---|
| NT 3.1 | `8f707ee16b75b96f1cd838966d6343025b008e60a96450c1461fec49e1e7d6eb` |
| NT 3.5 | `19c029aa256731b2395bb94fb99ce9030687336a2192f7e1884fe17302e03cc5` |
| NT 3.51 | `040e594bd308a63b607e5ed2ea8d767629fff8499534edcfe2a3825ef7b61def` |
| NT 4.0 | `45904e89243bb71535fbc0d1ff6f337f8a74f23c27ff236728bf6e70ce9773fd` |

The NT 3.1 base's installed `KBDCLASS.SYS` has the stock media
hash above. Its initialization writes the volatile map at the
call shown in the binary reading. The provider's service is
`Start=0` in `SCSI miniport`, so it runs before the system-start
keyboard class driver. This establishes why the map is absent
at installed boot-driver entry. The two installed USB guest
readings below confirm the absence at entry on NT 3.51 and 4.0.
NT 3.1's Setup disk 1 carries `SETUPLDR`, `SETUPAPP.EXE` and
`TXTSETUP.INF` and has no `SETUPREG.HIV`. If a keyboard port has
connected by OEM selection and the map is present, that map identifies
a late start even when the driver directory is unavailable. With no
Setupdd key and no map, only a successful directory open identifies
a late start. An absent directory gives BOOT and an unexpected
directory error gives UNKNOWN. Neither result loads an absent host
or lends a connection. The NT 3.1 guest reading of the directory
result and host loading at OEM selection still requires a run with
i8042 available.

### Text-mode Setup reruns

One emulator run each of the NT 3.5 CD path and NT 3.51
floppy control used the EHCI provider from commit
`8206ea370d63251faf5c0a172c25186cd343ffca`, image SHA-256
`15a2cb402d5780424b02f1f3a0928dbe122197093b6da390ce8f3e4a7019f09a`.
In each run the USB keyboard opened the partition size prompt and
accepted the size on the sole USB disk. Formatting and file copy
completed, and text-mode Setup reached its restart prompt. The live
log in each run showed the following lines.

```text
rdcuboot: Setupdd service open status 0x00000000
rdcuboot: system driver directory open status 0xc000003a
rdcuboot: keyboard: KEYBOARDCLASS key open status 0x00000000
rdcuboot: keyboard: KeyboardClass0 value query status 0x00000000
rdcuboot: a late start
rdcuboot: key list: failures 0x00000000
rdcuboot: host: loaded, status 0x00000000
rdcuboot: keyboard: the PS/2 keyboard's class connection lent to the hosted port; enable 0x00000000
```

### Installed system on USB

The installed NT 4.0 and NT 3.51 base disks were copied and prepared
with `WDMHOST.SYS` and the EHCI provider from commit
`8206ea370d63251faf5c0a172c25186cd343ffca` as boot-start services.
The provider image SHA-256 is
`15a2cb402d5780424b02f1f3a0928dbe122197093b6da390ce8f3e4a7019f09a`.
The emulator had ICH9 EHCI with companions and a sole USB hard disk
on root port 1. There was no IDE disk. For NT 3.51 the unused IDE disk
service was disabled in the copy. These were existing installations.
GUI Setup and the first boot of a fresh Setup install remain owed.

The provider's `Log` registry value on both USB disks contained
these lines from its boot-driver entry.

```text
rdcuboot: Setupdd service open status 0xc0000034
rdcuboot: system driver directory open status 0xc000003a
rdcuboot: keyboard: KEYBOARDCLASS key open status 0xc0000034
rdcuboot: a boot start
rdcuboot: ConnectMultiplePorts: set to 1, it was 0x00000000
rdcuboot: key list: failures 0x00000000
rdcuboot: host: not there yet, it starts later
rdcuboot: host: system files available, late request
```

At boot-driver entry the directory open returned
`STATUS_OBJECT_PATH_NOT_FOUND`, and the Setupdd and KEYBOARDCLASS
key opens returned `STATUS_OBJECT_NAME_NOT_FOUND`. The live
log and the installed hive agree on Setupdd absence. The
directory's later availability appears in the same boot log.

In the NT 3.51 emulator run, the first start reached logon and
shut down cleanly. The frame taken after the command was typed
shows Program Manager logged on with Windows NT Setup open.
The shutdown frame shows the safe-to-turn-off message. The rig
sent the Run keys before Program Manager was ready. The command
did not run, so the file-write check was unread. The run ended
during the second start. The NT 4.0 emulator run completed both
starts and verified the file write across the restart.


### Installed-system demand start

An NT 4.0 attempt prepared both services with `Start=3` and
staged both images on the IDE installation. The emulator stopped
before the demand command with STOP `0x00000050` at
`0xfe422000`, address `0x7000` relative to the loaded provider.
The same STOP and address were observed with the dev provider
and with the preceding provider from `2f75064f`. The offset lies
within the provider's resource section in each image. This is a
known fault that predates this branch. The resource-retention fix
is tracked separately on `wt/rsrckeep`.


A separate NT 4.0 emulator run registered the provider as a
demand-start service and omitted the host image. The desktop
command found the service already started.
The memory log showed:

```text
rdcuboot: Setupdd service open status 0xc0000034
rdcuboot: system driver directory open status 0x00000000
rdcuboot: keyboard: KEYBOARDCLASS key open status 0x00000000
rdcuboot: keyboard: KeyboardClass0 value query status 0x00000000
rdcuboot: a late start
rdcuboot: key list: failures 0x00000000
rdcuboot: host: not there, to be loaded
```

The directory and map independently confirmed the late path.
A full demand start with the host image available remains owed.
