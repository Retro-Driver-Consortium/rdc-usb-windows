# The NT boot route after system files open

Design record 0068, section 3.5; design record 0074, section 1.1.
The build-host checks come first; the guest readings (emulator, single each) follow them.

`tests/run-host-tests.ps1` completed 113 test legs with 171643 checks and no
failures, including test_ntboot (98 checks) and test_ntkeys (37 checks).
The boot suite covers the late request's boot, late and unknown starts,
disabled work, files and host in either order, the last poll and the deadline,
one-second and oversized budgets. The key suite covers UHCI and OHCI kinds,
class-code classification and non-class PCI IDs under both kinds.

Five altered copies of RdcubLateAsk were compiled and run with test_ntboot:
the start gate inverted, deadline changed from >= to >, either readiness
accepted, oversized values capped to one second, and zero allowed to poll.
The unchanged copy passed 98 checks; each altered copy failed (9, 6, 2, 1 and
1 checks respectively). The copies and output were kept under out/.

The supplied package folder lacked rdcuxhcw.inf, so the build correctly
refused it. A local input folder under out/ntboot/input used its six hosted
images and this tree's rdcuxhcw.inf, rdcuehcw.inf, rdcuhdu.inf, rdcumscw.inf and
rdcuserw.inf. This is an assembled build input, not a published package.
The requested DDK folder did not have the required NT 4.0 layout; an available
NT 4.0 DDK was selected explicitly for the successful build.

`scripts/build-ntboot.ps1` compiled three units and built one image,
1443672 bytes, with zero compiler or linker warnings. Its resources carry
rdcuxhci.sys, rdcuehci.sys, rdcuhdu.sys, hidclass.sys, rdcumsc.sys and rdcuser.sys,
and its key list has all five eligible driver keys. The built-image check
compared every resource byte with its input and passed; the 32-name import
allow list is unchanged and held to NT 3.1, 3.5, 3.51 and 4.0's exports.
`scripts/check-ntboot.py --self-test` caught all 14 altered inputs and passed
the tree's own inputs. The text and list checks passed, with 207 task numbers
and 148 ticked tasks; fragments gathered without changing the shared lists.
The settings check passed for 194 settings, each written and documented.

Read below: the additional host request in a guest with file-backed keyboard
and FTDI drivers, and the extended B+ boot-from-stick readings (as stick-boot controller readings): NT 3.1, NT 3.5,
NT 3.51 and NT 4.0, each on xHCI, EHCI with its companions, plain UHCI and plain OHCI, sixteen cells, read below.
No rig change is part of this work. These checks do not establish a wall-clock timeout for
synchronous system calls or W2, or make hot-plugged disks visible to disk.sys.

## Guest readings

Stick-boot case (the system on IDE, the stick behind the controller, `rdcuboot.sys` with `WDMHOST.SYS`
started at boot; 13 checks on NT 3.1, 12 on the others; no install step except on NT 3.1):

| System | xHCI | EHCI with companions | UHCI | OHCI |
| --- | --- | --- | --- | --- |
| NT 3.1 | 13 of 13 | 13 of 13 | 13 of 13 | 13 of 13 |
| NT 3.5 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 |
| NT 3.51 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 |
| NT 4.0 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 |

EHCI, UHCI and OHCI are served by `rdcuehci.sys` from the boot provider. NT 3.1 installs the case in a first
guest start (the installer from a FAT16 disk) and ignores `ErrorMode` 2, so the rig runs the case through a
launcher that sets the critical-error mode; without it the case stopped at a No Disk box on an empty slot's
letter. On NT 3.5 the base's failing `ncrc810` service is disabled in the boot copy.

Combined case (stick, keyboard and FTDI adapter hosted at a boot start): NT 4.0 on xHCI, 40 of 40.
A system on the USB disk itself behind xHCI: NT 3.1, 3.5, 3.51 and 4.0 passed (see `nt-system-on-usb.md` for
NT 3.51 and 4.0).

Additional system-on-USB readings (emulator, single each, QEMU 11.1.0 with
SeaBIOS) used the class guest rig's `ntsysusb.py` from
rdc-usb-function-drivers and this repository's product `rdcuboot.sys` with
questions 1930 and 1931 and the same `WDMHOST.SYS` as before. With
`BootQuietMs` 4000 and `RdcUsbOhciOutPackets` 32 on OHCI, two starts with
a write across the restart passed on NT 3.1 behind EHCI and UHCI, NT 3.5
behind EHCI, UHCI and OHCI, NT 3.51 behind EHCI, and NT 4.0 behind EHCI
and OHCI. NT 4.0 behind OHCI also passed an earlier run.

NT 3.51 behind UHCI and OHCI passed start 1, including reading back the
file. Both pairs count as not passed because the guest restarted
during the rig's logon attempts at start 2 (status `shutdown`). The rig's logon
handling is suspected. NT 4.0 behind UHCI and NT 3.1 behind OHCI reached
logon on both starts without a STOP, but start 1's file was absent after
shutdown. Earlier NT 4.0 UHCI shutdown logs show writes failing after the
host stopped the controller. rdc-winwdm is taking up the open shutdown-order
finding on its branch. See [Other controllers](nt-system-on-usb.md#other-controllers)
for the earlier passes and failures, the images, and the controller settings.

A separate single EHCI emulator reading with the three-signal provider
took an existing NT 3.51 installation on the sole USB disk through logon
and clean shutdown. The rig sent the Run keys before Program Manager
was ready, leaving the file-write check unread. See
[the installed-system reading](ntboot-keyboard-map.md#installed-system-on-usb).

## Text-mode Setup onto a USB disk

Emulator readings, single each, QEMU 11.1.0 with SeaBIOS. NT 4.0 Setup from
its CD (SP1), a 500 MB USB disk on root port 1 and no IDE disk, on xHCI
and on EHCI with its three UHCI companions. The class guest rig's
`ntsetusb.py` in rdc-usb-function-drivers runs Setup. The product images
are those of the additional controller readings in `nt-system-on-usb.md`,
with the driver disk of questions 1930-1933 of record 0068.
`scripts/make-nt-setup-disk.ps1` made the driver disk as a 2.88 MB floppy image.

### Earlier runs

With `rdcuboot.sys` first in the option's driver lines, Setup loaded only
`wdmhost.sys`. The host started with nothing hosted; the piece never started.
This was read with a build of the piece that copied its log to the debug port.
Setup said it found no hard disk, on xHCI and on EHCI.

With `rdcuboot.sys` last, Setup loaded the piece at a late start. It wrote
575 keys and 10,685 values with 0 failures, and loaded the host from
`\Device\Floppy0\WDMHOST.SYS`. `rdcuxhci.sys` and `rdcumsc.sys` were hosted;
"SCSI port 1 created, 4 slot(s)" and "msc 0 lun 0: slot 0" were logged, and the
keyboard was lent. Setup still said it found no hard disk. The disk class
driver starting before the piece was suspected. Question 1931 of record 0068
changes the driver-line order. The later attempt to reload `Services\Disk`
returned `0xC000010E`. The loader's `disk.sys` had found no disk and its
image remained resident.

### Setup on an unpartitioned disk with the renamed disk class image

With questions 1932 and 1933, `rdcuboot.sys` loaded the user's `DISK.SYS`
from the driver disk as `RDCUDISK.SYS` after the host. On xHCI, Setup listed
"500 MB Disk on Unknown Adapter", created a partition, formatted it FAT,
copied its files and said "This portion of Setup has completed successfully".
EHCI showed the same behavior up to the point reached in that run.

The installed SYSTEM hive read offline from the xHCI disk held the following:

| Service | Start | Group | ImagePath |
|---|---|---|---|
| `Services\rdcuboot` | 0 | SCSI miniport | `system32\drivers\rdcuboot.sys` |
| `Services\WDMHOST` | 0 | SCSI miniport | `system32\drivers\wdmhost.sys` |

Setup made the first driver line a service too, though it loaded only the
last line. The host's `BootQuietMs` was 4000 and `BootWaitMs` was 10000.
`Services\WDMHOST\Drivers` was absent. The boot piece is designed to write
it at the first boot start. `BOOT.INI` used
`multi(0)disk(0)rdisk(0)partition(1)\WINNT`. There was no `NTBOOTDD.SYS`.

After ENTER the guest stayed at "Restarting computer..." and the rig quit it
after 90 s. The hang fits the open rdc-winwdm shutdown-order finding. Its
cause remains unconfirmed.

On the first start from the USB disk, SeaBIOS booted the disk and the MBR
said "Missing operating system". Setup placed the partition at LBA 32
using `disk.sys`'s default 64-head, 32-sector geometry. SeaBIOS translated
the disk as 1015 cylinders, 16 heads and 63 sectors per track, so the NT 4.0
MBR's CHS read missed the partition start.

### Setup on a disk partitioned for the BIOS

The rig prepared the disk with one active FAT16 partition at LBA 63 for
SeaBIOS's 16-head, 63-sector translation and wrote its own MBR boot code.
On both controllers, Setup listed the existing partition on
"500 MB Disk on Unknown Adapter" and installed onto it. Readback after
Setup confirmed that it kept the partition layout and MBR code.

| Controller | Text-mode restart | First start from the USB disk |
|---|---|---|
| EHCI | Completed | Passed. Reached GUI-mode Setup's graphical screen and held it for 120 s. |
| xHCI | Not finished. After 90 s with no restart, the rig quit QEMU and continued with the USB start. | Reached the same GUI-mode Setup screen and held it for 120 s. |

The xHCI restart fits rdc-winwdm's open shutdown-order fault. The run
did not establish its cause.

Single EHCI emulator readings of NT 3.5 (CD path) and NT 3.51 (floppy
control) reached the text-mode restart prompt after formatting and file
copy on the sole USB disk. With i8042 available, the first USB start
after fresh Setup on both systems and NT 3.1 text-mode Setup onto USB
remain owed.
See [the keyboard map readings](ntboot-keyboard-map.md#text-mode-setup-reruns).

A real machine: NOT READ for release 1. No hardware is available and
a real-machine reading is not owed.
