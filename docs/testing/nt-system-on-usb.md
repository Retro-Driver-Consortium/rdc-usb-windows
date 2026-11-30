# NT 4.0 and NT 3.51 started from a system volume on a USB disk

Design record 0074, section 1.1 (question 1826, option (a)); design record 0068; roadmap tasks 19.5 and 19.5-R. Emulator readings in QEMU. The write-across-restart readings are single, with one start pair each on NT 4.0 and NT 3.51, behind xHCI. Additional controller readings follow. The NT 4.0 hosted USB disk wait readings comprise two sets of five cold starts per controller and separate UHCI and IDE controls. Earlier unsuccessful write-across-restart runs are listed with their causes.

## What ran

- **The disk.** A raw copy of each installed system's disk (QEMU NT bases `nt40` and `nt351`, one FAT16 partition, 500 MB), never the base itself, with the boot case of rdc-usb-function-drivers' class guest rig written into it by its `tests/guests/winwdm/ntboot.py` at `wt/bootdisk-rig` `2cb543ac`: `WDMHOST.SYS` and `RDCUBOOT.SYS` in `System32\drivers`; `Services\rdcuboot` and `Services\WDMHOST` boot start (`Start` 0) in the group "SCSI miniport", `RdcUsbBootKeysPending` 1, the host's `BootQuietMs` 1500 and `BootWaitMs` 10000, `Services\WDMHOST\Drivers\rdcumsc` with `USB\VID_46F4&PID_0001`; `Control\Windows`'s `ErrorMode` 2. `BOOT.INI` as installed: `multi(0)disk(0)rdisk(0)partition(1)\WINNT` (NT 4.0), the same with `\WINNT35` (NT 3.51). On NT 3.51 only, `Services\Atdisk`'s `Start` set to 4 in the copy (below).
- **The images.** `WDMHOST.SYS` of rdc-winwdm's `wt/bootstart` `82f3a17` (237,568 bytes, SHA-256 `e0008b37892dd161346e7091e4513581d42f10ff360a042b94510be26e2d4af6`), merged in its `dev` at `deaebba`. `rdcuboot.sys` of this repository's `wt/bootrsrc` `aa9f0a9a` (1,089,528 bytes, SHA-256 `2d4e968d4592e6157e5a700aa77ccdff97c003ddccbc173bc412cb35888c3072`), built by `scripts/build-ntboot.ps1` from a folder holding `rdcuxhci.sys`, `rdcuxhcw.inf` and rdc-usb-function-drivers' `rdcumsc.sys`, the images it carries.
- **The machine.** QEMU's `pc` machine with SeaBIOS, the system's CPU and memory of `tests/guests/nt/ntvm.py` (`pentium`, 64 MB; NT 3.51 `pentium,-apic` with `-icount shift=auto,sleep=on`), no IDE disk and no CD: the only disk is a `usb-storage` device (`removable=off`, `bootindex=0`) on a `qemu-xhci` controller, over the raw copy. The empty floppy drive is there.
- **The script.** Two starts, the guest driven over QMP: start 1 logs on as Administrator and runs `cmd /c echo usbboot first start > c:\usbw.txt` (NT 4.0: the same line typed into a command window) and shuts down; the host reads `USBW.TXT` from the disk copy; start 2 logs on and runs `copy c:\usbw.txt c:\usbw2.txt` and shuts down; the host reads `USBW2.TXT`. Screens every 20 seconds through the boot, the debug port at 0xE9 (the host's and the drivers' log) and SeaBIOS's log at 0x402 kept. The script is scratch, not tracked; it writes the boot case with `ntboot.prepare` and drives the guest with `tests/guests/nt/ntvm.py`'s QMP class. QEMU 11.1.0, its arguments for each start (the system's CPU and `-icount` options as above):

      -machine pc -cpu pentium -m 64 -display none -vga std -rtc base=localtime
      -action reboot=shutdown -no-shutdown -net none -qmp tcp:127.0.0.1:<port>,server=on,wait=off
      -drive if=floppy,index=0 -device qemu-xhci,id=x1,addr=0x5
      -blockdev driver=raw,node-name=sys,file.driver=file,file.filename=<the disk copy>
      -device usb-storage,id=dev1,bus=x1.0,drive=sys,removable=off,bootindex=0
      -debugcon file:<debug log> -global isa-debugcon.iobase=0xe9
      -chardev file,id=bios,path=<SeaBIOS log> -device isa-debugcon,iobase=0x402,chardev=bios

- **The runs read.** The shared guest queue's jobs `bootstart-usbsys40-r2` (NT 4.0) and `bootstart-usbsys351-r4` (NT 3.51); their screens and logs are kept with the queue's results, not tracked.

## What was read

Each stage, both systems, both starts:

| Stage | NT 4.0 | NT 3.51 |
|---|---|---|
| SeaBIOS | boot order 1: `/pci@i0cf8/usb@5/storage@1/channel@0/disk@0,0`; "XHCI init: ... 8 ports" | the same |
| NTLDR | "OS Loader V4.00", its menu, the boot drivers read through the BIOS | the same, NT 3.51's loader |
| `WDMHOST.SYS` at the boot start | "no loader record of its own (DriverSection 00000000, DriverStart 00000000), the kernel by address scan, the HAL by address scan"; "kernel 4.00" | the same line; "ntoskrnl.exe: a0680 not valid, read in its section .edata"; "kernel 3.51" |
| The hosted drivers | `rdcumsc.sys` (80,032 bytes) and `rdcuxhci.sys` (664,733 bytes) from the boot provider; nodes 0, 1 and 2 started; "rdcumsnp: SCSI port 1 created, 4 slot(s)"; "msc 0 lun 0: slot 0, type 0, 'QEMU     QEMU HARDDISK   '"; "waited 1679 ms for the tree (quiet)" (start 1; start 2 1519 ms) | the same, 1502 ms (start 1) and 1501 ms (start 2) |
| `disk.sys`, the system volume | mounted; no STOP screen; the screen settled at the logon box 140 s after QEMU started | mounted (File Manager, read in an earlier run: "C:\ - FAT", 498 MB total); no STOP screen; settled 271 s after the start |
| Start 1 | logon, the line run, shutdown to "It is now safe to turn off your computer"; `USBW.TXT` read from the copy: `usbboot first start` | the same |
| Start 2 | the same start; "1 file(s) copied"; shutdown; `USBW2.TXT` the same bytes as `USBW.TXT` | the same |

The write of start 1 was on the disk after its shutdown and was read by the system in start 2: a write across a restart, on both systems.

## Runs that did not get as far

- NT 4.0, the first run: the script's status query was wrong and it stopped at the first look; nothing read of the guest.
- NT 3.51, the first two runs: both starts reached the logon and shut down cleanly, and the write never ran. NT 3.51's `Atdisk`, the IDE disk driver, fails at every start where there is no IDE disk; the Service Control Manager's box "At least one service or driver failed during system startup" (its system event log naming `Atdisk`) took the keys typed after the logon. From the third run `Atdisk` is set disabled in the copy, and the box no longer came.
- NT 3.51, the third run: no box; the command window came up behind Program Manager and the line typed went to no window. From the fourth run the line is given to the Run box itself, as `cmd /c ...`.

## Other controllers

Emulator readings, single each, QEMU 11.1.0 with SeaBIOS. The machine is as
above, with the controller per cell: EHCI is ICH9's `ich9-usb-ehci1` with three
`ich9-usb-uhci` companions, UHCI is `piix3-usb-uhci`, and OHCI is `pci-ohci`.
The installed system's 500 MB disk is on root port 1, with no IDE disk.
The class guest rig's `ntsysusb.py` in rdc-usb-function-drivers runs two
starts. A pass requires the write from start 1 to be read by start 2.

The product `rdcuboot.sys` was built from this repository's sources with
record 0068's questions 1930 (`BootQuietMs` 4000) and 1931 (`rdcuboot.sys`
as the last driver line). `WDMHOST.SYS` is the image named above. The OHCI
runs use the test setting `RdcUsbOhciOutPackets` 32 (core record 0009).

| System | EHCI with companions | UHCI | OHCI |
|---|---|---|---|
| NT 3.1 | Passed | Passed | Both starts reached logon. Start 1's file was absent after shutdown. |
| NT 3.5 | Passed | Passed | Passed |
| NT 3.51 | Passed | Start 1 passed. Start 2 restarted during logon attempts. | Start 1 passed. Start 2 restarted during logon attempts. |
| NT 4.0 | Passed | Both starts reached logon. Start 1's file was absent after shutdown. | Passed, also passed in an earlier run |

On NT 3.51 behind UHCI and OHCI, start 1 wrote the file and the rig read it
back. At start 2 the guest restarted during the rig's logon attempts (status
`shutdown`). Both pairs count as not passed. The rig's handling of logon is a
suspected cause.

NT 4.0 behind UHCI and NT 3.1 behind OHCI reached logon on both starts
without a STOP. The 4000 ms wait gave the disk time to appear, but the file
written at start 1 was absent from the disk afterwards. An earlier NT 4.0
run behind plain UHCI logged two failed writes at shutdown after the host
stopped the controller. The log showed "device 0: removed", then
"disk 0: command 2a ... failed". Behind EHCI no writes failed in that earlier reading. The host
stops its controllers at `IRP_MJ_SHUTDOWN`, registered through
`IoRegisterShutdownNotification`. The shutdown-order finding remains open
and is being taken up on the rdc-winwdm branch.

In a separate single EHCI emulator reading with the three-signal
provider, the installed NT 3.51 system booted from the sole USB disk,
reached logon and shut down cleanly. The rig sent the Run keys before
Program Manager was ready. The write command never ran, and the run
ended during the second start. See
[the installed-system reading](ntboot-keyboard-map.md#installed-system-on-usb).

### Earlier readings on these controllers

The earlier `rdcuboot.sys` was built at `e78b76a8`, 1,443,672 bytes, carrying
`rdcuxhci.sys`, `rdcuehci.sys`, `rdcuhdu.sys`, `hidclass.sys`, `rdcumsc.sys`
and `rdcuser.sys`, with the same `WDMHOST.SYS`. NT 3.5 passed on EHCI and
UHCI, and NT 3.51 passed on UHCI. NT 4.0 passed on EHCI on its second run.
Its first run typed the command before the shell came up and is excluded.
NT 3.51 behind EHCI passed start 1, but start 2's command was absent from
the disk. That pair counted as failed. The rig's timing on the slow guest
was suspected.

With `BootQuietMs` 1500, NT 4.0 behind OHCI stopped at start 1 with
STOP 0x0000007B and behind UHCI at start 2 with STOP 0x7B, after start 1
passed. The host logged "waited 1677 ms" / "1921 ms ... (quiet)" before
the root port's first connect had become a device. With 4000 ms the disk
was there before the wait ended on every run (4.6 to 5.1 s, quiet).

OHCI on NT 3.5, 3.51 and 4.0 stopped under writes before the test setting
was applied: "ohci: unrecoverable error; controller failed", then
STOP 0xC000021A or 0x7B. NT 4.0 also hit this with `BootQuietMs` 4000.
The guest-error log read "ohci: Too many endpoint descriptors in loop".
QEMU 11.1's OHCI emulation stops a controller when one bulk OUT transfer
descriptor takes more than 33 packets in one frame. With the test setting
at 32 and the quiet wait at 4000 ms, the earlier NT 4.0 pair passed:
start 1 wrote `USBW.TXT`, start 2 read it into `USBW2.TXT`, and the log
recorded `RESULT PASS`.

The earlier NT 3.1 in-guest install could not read the rig's 2.88 MB floppy.
The class rig fixed that fault before the readings above.

## NT 4.0 text-mode Setup onto USB

In single QEMU and SeaBIOS readings, NT 4.0 SP1 Setup from CD with the
driver disk of questions 1930-1933 listed the prepared FAT16 partition on
"500 MB Disk on Unknown Adapter" and installed onto it. The rig had
written MBR boot code and one active partition at LBA 63 for the BIOS's
16-head, 63-sector translation. Readback confirmed Setup kept the layout
and MBR code. The first USB start passed on EHCI and reached the same
GUI-mode Setup graphical screen on xHCI, holding it for 120 s on each.
The xHCI text-mode restart did not finish within 90 s. The rig quit QEMU
and continued with the USB start. This fits rdc-winwdm's open
shutdown-order fault, whose role in the run remains unconfirmed. See
[the Setup readings](nt-bootroute.md#text-mode-setup-onto-a-usb-disk) for
these runs and the earlier MBR failure on an unpartitioned disk.

## NT 3.5 and 3.51 text-mode Setup onto USB

Single EHCI emulator readings of NT 3.5 (CD path) and NT 3.51 (floppy
control) reached the text-mode restart prompt after formatting and file
copy on the sole USB disk. With i8042 available, the first USB start
after fresh Setup on both systems and NT 3.1 text-mode Setup onto USB
remain owed.
See [the keyboard map readings](ntboot-keyboard-map.md#text-mode-setup-reruns).

## What was not read

A real machine: NOT READ for release 1. No hardware is available and
a real-machine reading is not owed.

## NT 4.0 cold starts with the hosted USB disk wait

Emulator readings in QEMU, two sets of five cold starts per controller,
one set on each of two hosts. Each cold start used a fresh copy of an
installed NT 4.0 FAT16 disk with the original `BOOT.INI`. The system
disk was the only disk and was attached to USB root port 1. The models
were PIIX3 UHCI, ICH9 EHCI with three UHCI companions, and QEMU xHCI.
The guest's pre-logon service reporting `READY 1` over serial counted
as a boot. These starts ended at that marker or a STOP screen. The
earlier write-across-restart readings are recorded above.

`rdcuboot.sys` was the same image in every start (1,444,184 bytes,
SHA-256 `bed31afab103781bc67891e4d277ff8c0f4da9a7d7f440e9f995d6ca1f87a212`).
The revised `WDMHOST.SYS` (rdc-winwdm commit `73e99b3`, 245,760 bytes, SHA-256
`5e76c9ec865ee7009fc1efd7ded85c3929309e23f08750278ef4086ba1895a77`)
was read with `BootDiskWaitMs` written directly into the prepared
SYSTEM hive at 25,000 ms, the value of the NT USB boot conversion's
preset. The conversion program was outside this guest reading.

| Controller | Boots, first set | Boots, second set | Guest storage-start exit, first and second sets (ms) |
|---|---:|---:|---|
| UHCI | 5/5 | 5/5 | 852-11,460 and 1,758-2,299 |
| EHCI | 5/5 | 5/5 | 529-2,039 and 672-895 |
| xHCI | 5/5 | 5/5 | 0 in all ten |

All USB starts booted with the 25,000 ms preset and no timeouts or
bugchecks. UHCI and EHCI exercised delayed arrival and printed the
LUN before the storage-start exit. All ten xHCI starts booted with
storage already started when the wait began, showing that the new
wait still allows xHCI to boot in the no-delay case. The local
debug-port traces show the successful storage start before the wait.
Both sets show the wait exit at 0 ms and the buffered LUN line printed
afterward in the same boot. No separate direct LUN marker timed the
probe on xHCI.

Both xHCI queue jobs reported `pass=False` on all five starts and
exited with status 1 because their check required the LUN line before
the wait exit. The pass flags were re-judged offline for the no-delay
case using the serial `READY 1` marker, the 0 ms wait exit and the
buffered LUN line in the same boot.

With the earlier host and a 4,000 ms quiet period and 10,000 ms cap,
the UHCI control booted once in five starts. The other four reached
STOP 0x7B after the quiet exit with no LUN line. With the revised
host, an IDE system disk and a separate UHCI disk, both control
starts booted with `BootDiskWaitMs` absent. The tree waits were 5,497
and 5,389 ms with zero USB-wait markers. See also rdc-winwdm's
`docs/testing/host-at-system-start.md`.
