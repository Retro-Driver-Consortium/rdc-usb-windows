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
