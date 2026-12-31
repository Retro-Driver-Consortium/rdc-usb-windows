# 0074 - Windows ME power-off after a Setup run can stall in the system's own code (also seen on Windows 98 SE)

**State:** Open. The cause is not established. The reading below shows the stall
happens with the RDC USB 3 (xHCI) driver not bound.

Agreed by the maintainers as an open issue, with no release-notes line.

## What was seen

Emulator readings on Windows ME: Setup (RDCUINST) runs with the package's
installer, ends with exit code 3 ("restart Windows"), and the rig then asks
Windows to power off. In some runs the guest does not switch off. It was seen once on this plain
leg (1 of 8 runs of a traced RC4 overlay) and earlier, more often, in the
map-suspend BOT setup path, where a Bulk-Only (BOT) USB disk or hub is attached during the
install. When it fails, the guest
was still running in ring 0 (processor not halted) at each
sample, shows a Windows error
screen, and stays there at 60 and 300 seconds. The same leg powers off in most
runs. The rig issues the power-off as a forced shutdown request.

Counts from the lane's rounds (emulator): on the plain install and power-off
leg, published 0.1.1.0, RC2, RC4 and the fix1 candidate were each 8 of 8 clean
(32 of 32),
and the traced RC4 overlay was 7 of 8 (one hang). The earlier failures of the fix1
and diagnostic packages (3 of 8, 2 of 14) were seen only in the map-suspend BOT
setup path, where a BOT disk or hub, or the wake instrumentation, is attached
during the install. Those sets quoted a failure rate between 0 and 38 percent.
The samples are small, so the counts do not separate the packages.

## What the traced run shows

A traced RC4 overlay (the RDC xHCI driver with debug-port markers on every
shutdown step) was run 8 times. In all 8 runs, including the one that hung, the
debug port received only the seven relay lines of the rig. The traced driver
wrote nothing. The installer's last message in that boot says Windows lists no
USB 3 controller and the New Hardware wizard was escaped, so the RDC xHCI driver
is not bound in the install boot. The hang therefore happens with the RDC USB 3
driver not bound and not writing any trace. No RDC USB device, CM (Thunderbolt/USB4 connection manager) or UAS binding is
observed either (the
Thunderbolt and USB4 parts and the firmware VxD were left out by Setup).

The failing run and a passing run are identical except for timing: the failing
run's Setup took 91 s against 17 s (the device index job ran 39 s against 5 s).
All inputs, hashes, devices and installer messages and results match;
only the shutdown differs.

Ring-0 samples at 60 s, 300 s and at the timeout show the processor in low
system code (addresses C0009C99, C0009C9D, C00511E1, C000B644, C003324D,
C0009329, C000BA15 and neighbours), one stack page, interrupt state changing
between samples. The same addresses appear in earlier Windows ME standby and
uninstall freezes, including a native UHCI standby freeze with no RDC driver
involved. They fit the system's own wait or dispatch code. No module or service
can be named from the raw addresses alone (the saved pages below name more).

## What it is not

- Not shown to be the xHCI shutdown or standby code: the traced driver was
  not bound and wrote nothing in the hung boot. (Its source also did not change
  between RC2 and the 0.1.2.0 head, and the fixun package's xHCI image is
  identical to RC2's apart from timestamps, but unchanged code is not proof.)
- Not shown to be tied to any one package, since the controls and the later
  packages fail at rates the samples cannot tell apart.

## Windows 98 SE, and what xHCI98 did

The same stall is seen on Windows 98 SE in the upgrade gate (emulator, TCG). The
screen is Windows' "Windows is shutting down." logo, the processor is in ring 0
with a flat 32-bit code segment (CS 0028), and the instruction pointer sits in
the low system code (C000xxxx) at 60 s and at 300 s. Two readings, RC4: boot
`late-pnp` of the late leg, which has RDC installed (EIP C000A700 at 60 s,
C000A881 at 300 s), and boot `source` of the same leg, which is stock Windows
with the xHCI98 3.6.0.0 install and no RDC file (EIP C0003686 at 60 s, C00036FF
at 300 s). The two are in the same region, and the stall also happens with no RDC
file installed, so it is not shown to come from this package. The ME addresses
above are in the same low range.

xHCI98's own records show that some Windows 9x shutdown hangs were driver defects
and not rig events: its 98 SE hang from a thread created at S5 and its first ME
shutdown after the connection-manager driver started (run 43.65: steady EIP
C005255A in VMM, interrupts off, no HLT) were each traced to the driver and fixed
there. Other cases it accepted as Windows or emulator conditions with no driver
change. xHCI98's rig ends a guest by a host quit only for a guest marked
HostPowerOff (its sample is Windows 2000, which stops at "It is now safe to turn
off your computer"): quit once the disk takes no write for 30 s, the screen is
still and the processors are halted. A running ring-0 spin does not meet that
test, and it has no cold stop for Windows 98 SE or ME.

The upgrade gate of this repository therefore cold-stops a stalled power-off only in
the boots that run before RDC's Setup (`source`, `prime` and, on ME, `me-bot`), where
no RDC file is installed, records the screen and the register dumps, and fails the
leg for a stall in any later boot. A stall with RDC installed stays a failure until
it is explained.

## What the saved pages show

Two rounds of a paused capture (stack, code, descriptor tables and chased list
pages of the stuck processor, saved at the 60 s timeout, and once also at 8 s as
a reference) were read: 14 captures (6 in the first round, 8 in the second) from Windows ME
boots of the install, keep-setting and standby legs of the map-suspend rig
(emulator). Most hung at the shutdown; the two captures after a standby wake
show a post-wake disk prompt instead. The points below are mostly from the second
round. The decode is
a read of the saved bytes with the Windows ME DDK headers; what is proven and
what is guessed is kept apart below.

- Proven: in the keep-setting boot capture that also has a reference at 8 s
  (keep0 run r5), the guest is blocked in Windows' own VMM `_BlockOnID` on the system VM
  key, reached from the VWIN32 protected-mode API through VMM's idle and
  time-slice services. The wait record byte is FF (not signalled) at 8 s and at
  60 s, while timer and list state change. Windows has known wake paths for this
  key (the time-slice timeout callback calls `Wake_Up_VM`, which signals the
  key); which event was expected and why it did not run is not known.
- The three install-boot captures sit in a VWIN32 semaphore wait with a separate
  unsignalled keyed waiter on another thread. The two captures taken after a
  standby wake are the "NO NAME in F:" insert-disk prompt: input handling
  consistent with SHELL and VKD modal code, over an outer keyed wait. One capture is a timer read (VTD) over a
  deeper VWIN32 wait. So there is no single universal spin site.
- No resolved return address in any capture points into an RDC driver; a few
  outer frames were in pages that were not saved. The resolved stack chains are
  Windows VMM, VWIN32, VKD, SHELL and VTD code (the VxD descriptor blocks were
  found in the dumps and matched against the DDK headers).
- xHCI98 comparison: the execution signature matches xHCI98's run 36 (ME): the
  same site and neighbouring addresses (xHCI98 recorded no key or producer),
  seen there with a mounted
  Bulk-Only disk left unopened since boot, also on ME with the stock UHCI and
  USBSTOR stack and no xHCI98 controller. xHCI98 recorded it as a Windows ME
  guest condition and advised opening the disk once or removing it before the
  power-off (run-36.md). It partly matches the Windows 98 SE shutdown spin
  (same busy scheduler and timer symptom, different addresses) and differs from
  the cases where xHCI98 traced a driver cause. A source read found the equivalents
  of xHCI98's two driver fixes (the parked completion pool and the
  connection-manager power route) in this package.
- What is not shown: any RDC part as the cause. The diskless install hangs and
  the wake-prompt captures wait on different things, so one shared upstream
  cause is not established either.

### Counts on Windows 98 SE (RC4, emulator)

Eleven runs of the Windows 98 SE legs (98se-present, 98se-late, 98se-x98gone-late)
ran every boot of the leg to the end of the leg or to a stall: four of them stalled at
the power-off, each in a different boot.

- With RDC installed (the Setup boot and later): three stalls, boot `late-pnp` (local),
  boot `setup` (local) and boot `setup` (box 2, the first proof run of the tree-reading
  fix).
- Without any RDC file (stock Windows, or stock plus the xHCI98 3.6.0.0 install): one
  stall, boot `source` (local).
- By machine: local 3 of 6 runs stalled, box 2 1 of 4, box 3 0 of 1; the runs that
  passed on the same legs include the same boots.

The samples are small and the machines differ (QEMU TCG on a loaded host), so the
counts do not tell the package from the system. The maintainers' decision for 0.1.2.0
treats the stalls with RDC installed as the same Windows-side family as the one with
no RDC file: the same low system-code region, the occurrence without RDC, xHCI98's own
record of Windows 9x shutdown hangs, and, as the maintainers state, both xHCI98 fixes for such hangs (the
completion pool and the direct shutdown route) being in this driver. The rig keeps
every boot from Setup on strict, so such a stall still fails the leg and is rerun.

## Readings of the UAS stress lane on Windows ME (emulator)

The lane that stresses the UAS own-IOS path on Windows ME (rdc-usb-function-drivers
0.1.3.0, issues 0001 and 0002 there; QEMU TCG, `qemu-xhci`, an emulated StoreJet)
hit the same power-off stall in several runs, and adds the points below. The raw
captures are kept with that lane (see the evidence list).

- Counts (from the lane's raw logs): eight runs ended in a power-off stall with
  the batch's `E0 POWEROFF` line printed, the host-captured registers showing
  ring 0 running, and the guest never switching off: six in the install boot
  (mdb1, ctp3, ctq1, nqm3, s3me1, mdd2) and two in the later stress ("hubs")
  boot (ctp2, frz80). Three other install boots (mda1, mda2, mdb2) ended with
  the serial log stopping at `E0 BOOT 9x`, no power-off line and no register
  capture; they are unclassified, and so are tpn2r and tpn3 (the same early
  stop, with the LogE9 trap images). They are not counted as power-off stalls.
- Rates quoted by the maintainers, not recomputed from the lane's files: about
  6 stalls in 50 Windows ME install boots, none in about 50 first boots (Windows
  Setup itself, before any file of this project is installed), and 4 stalls in
  107 Windows 98 SE runs. No raw count behind these numbers is kept with the
  lane, and they have not been reconciled with the eight above.
  The stall is not tied to the 16 KiB piece size, to Bulk-Only or to UAS.
- Where: ring 0 (CPL 0, IF 1, not halted) at VMM addresses, never in an address
  range of this project's drivers: EIP C0013973 (ESP C2DC1E04, CS 0028) in
  mdb1, and C00138C1, C000B61F and C000B595 in other stalls. The same low
  system range is seen in the lane's silence samples (C000BA9C in ctq4, ctr1
  and fxp1, which are stress-run silences and not power-off stalls). These are
  in the same low system range as the addresses above.
- The two stress-boot stalls (ctp2, frz80) differ from the finding above that
  the RDC xHCI driver is not bound: in those boots the xHCI driver and the
  storage or UAS drivers are bound. So the stall is not limited to boots without
  the xHCI driver bound, and it is still not shown to come from this package.
- A source read of the storage and UAS drivers (read-only, no runtime evidence)
  ranks the suspects below. Each needs a timestamped trace before it counts.
  1. A VMM or NTKERN power transition, or the lower bus, below the class
     driver (best match to the sampled addresses, no controller named).
  2. An outstanding USB or IOS completion, or DPC churn, at the shutdown.
  3. The UAS S5 worker or the executor stalled in Suspend or recovery.
  4. An IOS pending-unconfigure wait stuck on a volume.
  5. The synchronous Bulk-Only or CBI transfer cancel tail (a busy loop in
     `rdcuclsx.c` if a completion is lost).
- A consequence for any rig that accepts such a stall: an install boot that
  printed `E0 USBREAD END` and `E0 POWEROFF` and was then stopped by the host
  is not a clean shutdown for the registry. In the lane's run mdd2 the install
  batch printed `E0 UASREG DONE` after writing `RdcUsbForceBulkOnly` with
  `regedit /s`, yet the leg ran with 236990 UAS commands and 0 Bulk-Only
  commands, against 111702 Bulk-Only and 0 UAS in mdd1 (same package and
  setting; mdb3 is the same), where the install boot powered off by itself.
  The most likely reading is that the registry hive was not written to disk
  before the stop. That is not proven. The rig now counts such an arm as an
  infrastructure result, not a pass.

### Evidence kept

In `E:/rdc-usb-scratch/uasme/` (`shutdown-REPORT.md`, `runs-detail.txt`,
`judge-all.txt`) and `E:/rdc-usb-scratch/uasbsod/D/box3/uasbsod-<id>.uasbsod.sj-load-me`:
`serial-install.log`, `poweroff-regs-install-60.txt` and `-300.txt`, the screens
and `result.json` of the stalled runs named above (mdb1, mdd2 and the others).
mdd1 and mdb3 have no `poweroff-regs` files, because their install boots
powered off; they are the comparison for mdd2.

### Cheap discriminator

On Windows ME, repeat the install boot and power-off 20 times for each of three
packages, on the same host and with the same rig: (1) the xHCI driver only; (2)
the xHCI driver plus the storage driver; (3) those plus the UAS driver. The
first boot of each run, with none of the files, is the control (the maintainers
report about 50 clean runs of it, not recomputed here). If (1) stalls at about
the same rate, the stall belongs to the xHCI driver or to Windows ME with a new
USB controller driver installed; if only (2) or (3) stall, the class drivers
are involved and the ranking above applies. In every boot, read the registry
values the batch wrote after the boot and record when they are missing.

## Starts that stood still

Windows ME can also stand still at a start, just after the desktop came up: the serial log stops at `E0 BOOT 9x`, the hourglass and the taskbar clock stand. Read in the install row `me` (all in QEMU, on a PC with many other guests):

| Start | Starts | Stood still |
|---|---:|---:|
| the first, before Setup ran, none of this project's files installed | 16 | 2 |
| later, 0.2.2.0 installed | 11 | 0 |
| later, 0.2.3.0 installed | 22 | 3 |

- **The processor.** Read in the live guests, one before Setup and three with 0.2.3.0: ring 0, not halted, interrupts now on and now off, at the same VMM addresses, among them C00138C1, C000B644 and C0013518. The other start before Setup went round at other low system addresses (C000B94A, C000BDE4, C000BA9C). No address of this project's drivers was among the samples.
- **Not tied to the drivers being there.** A memory image of one start before Setup has no version text of this project's drivers in it.
- **Not new.** The logs kept from earlier work, before the signed 0.2.3.0 download, have 28 starts of Windows ME guests that stopped at the same line, in about 3900: 16 of about 1260 first starts and 12 of about 2610 later ones. They were found by a search for that line with no further line for four minutes or more; the screens were not looked at one by one.
- **More often in these runs.** Both kinds of start stood still more often here than in the earlier logs. That fits a cause outside the drivers, the load of the PC for one, and does not prove it. The numbers are too small to tell whether 0.2.3.0 makes it more frequent than 0.2.2.0. The cause is not established.

- **With 0.2.4.0.** Counted on its own: Setup once, then the first start after it again and again, each on a copy of the same disk, on a PC with up to 40 guests. The first package of 0.2.4.0, not released; its drivers for Windows ME differ from the released ones only in the function of issue [0140](0140-xhci-descriptor-read-blue-screen-d1.md).

| | Starts | Good | Blue screen | Stood still |
|---|---:|---:|---:|---:|
| 0.2.4.0 | 116 | 98 | 11 | 7 |
| 0.2.3.0 | 109 | 92 | 12 | 5 |

  No clear difference. Every blue screen was exception 0E in Windows' own range (BFF62170, BFF66CFF, BFF77328, BFF775B4, BFF775DD, BFF7B018). In the install row `me` it stood twice before Setup ran, with none of this project's files installed (C0013518, C003076B), once at the first start after Setup (C005255A) and once at a later start (C00138C2).

## Power-offs right after Setup

The row `x98-me-present` (Setup over xHCI98), power-offs that did not end:

| | Before Setup, xHCI98 alone | Right after Setup |
|---|---:|---:|
| earlier runs, several versions | 8 of 122 | 3 of 37 |
| with 0.2.4.0 and 0.2.3.0, a PC with up to 40 guests | 2 of 18 | 4 of 5 |
| the same, a PC with six guests | 1 of 18 | 2 of 6 |

The first column leaves out the start `prime` of the row `x98-me-late`, where it stood in 17 of 17. So Setup's work in that start seems to have a part in it.

Then the power-off right after Setup was counted on its own, each on a copy of the same disk, both versions side by side. "Old shutdown" is 0.2.4.0 with its drivers altered to ask for the device D3 again, as 0.2.3.0 does (issue [0129](0129-98se-ms-dos-mode-and-win-code-29.md)).

| Power-offs right after Setup that stood | 0.2.4.0 | 0.2.3.0 | 0.2.4.0, old shutdown |
|---|---:|---:|---:|
| ME, Setup over xHCI98 | 11 of 16 | 1 of 26 | 0 of 17 |
| ME, a new install without xHCI98 | 2 of 18 | 4 of 12 | 2 of 17 |
| ME, an update from 0.2.3.0 | 0 of 6 | - | - |
| 98 SE, Setup over xHCI98 | 0 of 12 | 0 of 12 | - |

**Over xHCI98 it is more frequent with 0.2.4.0 than with 0.2.3.0**, and the new shutdown on ME is the likely reason: it is the one difference to the third column. Without xHCI98 no difference is seen. In the two such runs that went on, Windows was switched off and on and the update then finished with every check good. In the memory of six guests that stood, `rdcuxhci.sys` had finished its shutdown in five; in one the shutdown had not reached it. In the six updates the power-off one start earlier, still with 0.2.3.0, stood each time. The processor was in Windows' own code (C0009408 to C000BA15, C00137D7 to C0013973, C00511E1 to C005255A). How the missing D3 leads to it is not known. ME is to ask for the D3 again in a later release.

## Not yet known

The system component that is waiting, and why a forced power-off sometimes
meets it. The strongest guesses are Windows' own shutdown or error handling
after the aborted New Hardware wizard, or unfinished plug and play work after
the long index job.

## Next experiment

The stack and page capture is done (above). If the stall still matters, read
the producer side: the pages of the caller chain outside the Windows wait
(the VWIN32 and SHELL callers) and a matched passing power-off, and drain
and remove the disk before the power-off in the legs that allow it. For the rig in 0.1.3.0, as in xHCI98: keep a post-wake disk prompt and a lost shutdown request distinct from a real S5 stall, and capture the running guest before any host stop.

## Workaround

None known. The stall was seen after Setup asks Windows to power off in an
emulator with the wizard escaped, and no matching user report has been seen. Restart Windows after Setup as the installer says.
