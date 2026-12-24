# Windows core pins at 949435b3

Both Windows core pins select rdc-usb-core commit
`949435b329e279a9f34297e9834f2c30a1549b9e` (rdc-usb-core 0.2.3.0), host
contract 0.47. The Own storage VxD uses the xHCI WDM pin. The preceding
pin was [`384fe298`](core-pins-384fe298.md) (rdc-usb-core
0.2.2.0), which this package's release 0.2.1.0 carries.
`src/include/rdcuhost.h`, the settings table (12 rows at version 6) and
the function drivers' pin do not change.

## What changes for Windows

- xHCI, isochronous pipes of 1,024 packets (core record 0063, section
  15.7). A pipe served every 125 us can be granted 1,024 packets, any
  other pipe 512 as before. It applies only where the isochronous queue
  setting is not 0. Windows keeps it at 0, so no Windows controller builds
  such a pipe, and no transfer ring, event ring or DMA block of a Windows
  start grows. The core record gives the memory of a 1,024-packet pipe
  (111,776 bytes on x86 against 105,376 for the 510-packet pipe before,
  five more DMA pages); Windows pays none of it.
- xHCI code that does run at setting 0 was rewritten with it: the ring's
  enqueue is now a begin, put and end writer, and the fill and completion
  of an isochronous request's packets changed shape. The cancel of a pipe
  holds 32 pointers on the stack where it held 24.
- The shared layer lost seven functions of the old interim seam that no
  host calls, and the list of spare DMA pools they fed. No Windows source
  names one of them.
- The correction for a cancelled transfer whose callback nothing asked for
  is not part of this move: it was already in the core at `384fe298`, and
  so in this package's release 0.2.1.0. Between the two pins `src/ehci/hcehci.c` differs
  in one comment.

## Sound keeps its queue sizes

- The Windows hosts supply the queue setting (row 9,
  `RdcUsbIsoQueueMs`) as absent with value 0 and read nothing from the
  registry for it. `test_hcddrain` (xHCI WDM), `test_ehci` (EHCI WDM) and
  `test_msbv_abort` (Own storage VxD) check the row; all ran at this pin.
- At setting 0 the core's target for a private ring is 0, so a pipe opens
  on the same pool or page ring as before.
- The core's own suites, run as a step of the build at this pin with MSVC
  6.0 and Open Watcom 2, hold the setting-zero trace of the tree before
  the change: `test_xhci_isobudget` (every allocation, grant, ring, record
  and charge of pipe opens, and the sizes of `XHCI_CORE`, `HCD_PIPE` and
  `HCD_XFER`) and `test_xhci_fencestop` (the ring's bytes, the request
  blocks and the client's results over 384 requests).

## Build and host checks

On a second machine, at `1b0145cd3`, which is `e528a3c66` and the two pin
files:

- the full build with its self-tests and the core's host tests at this pin:
  exit 0;
- the import report of every image: identical to that of release 0.2.1.0's
  gate;
- 201 host suites, exit 0, with `tests\guests\upgrade\x98\test_rig.py`
  left out by name (it cannot run there);
- `test-cut-run.py` and `test-checks.ps1 -DownloadsOnly`, exit 0;
- `test-release-cut.py`, one failure: a temporary folder's name held `wd6`,
  which the case read as a compiler switch. Run again on the building
  machine: 126 tests, all passed.

The release cut's dry run at `f7b847c44`, a later tree with both pin files,
passed its source checks and its arrival evidence check.

At `6ae629d83`, which is `2379441bf` and the two pin files (`2379441bf` adds
installer rig files and the Windows 95 HID class placement to `e528a3c66`): the installer build, the import report and the host
tests, exit 0.

## Guest readings

Emulator only (QEMU with the project's device models), one run each unless a
count is given. "Released" is the signed 0.2.1.0 download, core `384fe298`;
"new" is a build of the two pin files on `f78472e2d`. Each run installs the
package, then on the xHCI controller and, except on XP x64, on the EHCI
controller: copies to a USB stick, pulls it during a second large copy, plugs
it in again, restarts and copies once more; and plays a 1 kHz tone and records
from a USB audio device.

In the table "same" means that released and new gave the same result.

| System | Sound, xHCI | Storage, xHCI | Storage, EHCI |
| --- | --- | --- | --- |
| XP x64 | played and recorded, same | passed, same | not run |
| XP | played and recorded, same | passed, same | passed, same |
| 2000 | playback calls returned; recorded silence and no tone captured, same (the test device's mute, by analogy with 98 SE; see below) | passed, same | passed but the copy after the plug-back: no drive, same (cause open) |
| 98 SE | calls returned; recorded silence and no tone captured, same (the test device's mute; see below) | blue screen 0E at `0028:C003C316` after an unplug during a copy, seen on both | two runs each: released passed once and gave the same blue screen once; new: the same blue screen |
| Me | calls returned; recorded silence and no tone captured, same (the test device's mute, by analogy with 98 SE; see below) | released: blue screen 0E at `0028:C00479E8` after the unplug during a copy; new: passed, the copy after the restart included | passed, same (one earlier run of new stopped after the unplug) |

The blue screens and the stops on Me follow an unplug during a write, a known
limit of the 98 SE and Me storage drivers (release notes, "Known limits";
[issue 0076](../issues/0076-me-unsafe-removal-hang-pull-during-copy.md)). Where an unplug
ends a run, later checks of that run were not read.

QEMU's `usb-uac` model starts with its master mute on and its volume at
-30 dB, for playback and capture. That this is the cause of the silence was read
on 98 SE with the released download, and is taken to hold on 2000 and Me by
analogy. One run each:

- the model unmuted (`startmute=off`, a newer build of the models) on the
  xHCI controller, with `rdcuaud.sys`: the tone was captured and both test
  tones were recorded;
- QEMU's `usb-audio`, which does not start muted and has no capture, on the
  xHCI controller: the tone was captured (2000 too);
- the model as it starts on QEMU's UHCI controller, with Windows' own drivers
  and nothing of this package: playback calls returned, no tone and silence
  recorded.

`rdcuaud.sys` keeps a device's own mute state (rdc-usb-function-drivers, its
audio driver guide: a device starts at its own volume). Clearing it from
Windows was not tried. Me was not run for this, and on 2000 the unmuted model was not
read. XP played and recorded with the model as it starts, under Windows' own
`usbaudio.sys`.

Sound on the EHCI controller could not be read. The audio model runs at full
speed only, so it was attached behind a high speed hub, with split transfers:
on XP the device did not open for playback, on released and new alike
([issue 0117](../issues/0117-xp-ehci-audio-behind-hs-hub-open-fails.md)); on
98 SE the first playback buffer had not completed after 30 seconds, on released
and new alike (Me was not read this way)
([issue 0118](../issues/0118-98se-ehci-audio-behind-hs-hub-no-playback.md)).

The isochronous ring sizes were not compared: the runs record no ring trace.
That Windows keeps its queue sizes rests on the host checks above.

Not read: Windows 98 first edition, Windows 95, Windows NT 3.1 to 4.0, Vista
and later, the Own storage VxD, 32-bit and 64-bit systems beyond those named,
and any real machine.
