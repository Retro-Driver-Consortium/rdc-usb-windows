# 0218 - The UAS stream code-10 recovery leg on Windows 98 SE

Status: Directed rig work. The reading is in
[x98sim-g98](../testing/x98sim-g98.md#uas-stream-code-10-recovery-g241r10).

The G98 round skipped the code-10 leg g241r10 because the Windows 98 SE rig
had never driven the StoreJet through the UAS parent and its I/O Supervisor
child. The gap was in the rig, not in the product: the release installer
places the 98 SE UAS files, and the drive binds to `rdcuas.sys` with the
`RDCUASIO.PDR` child once the xHCI driver is bound.

The leg keeps the G98 route (the pinned release installer binds the QEMU xHCI
controller, a WININIT rename swaps in the test package's `rdcuxhci.sys`, and
the judge needs the release binding, the swapped image and the live binding).
It adds:

- The StoreJet is not on the QEMU command line. The guest asks for it on COM1
  (`E0 WANT xsim attach`) and the host adds it with the same device and
  `attached` handling the XP and 7 legs use for a replug. xHCI98 found the
  same two facts for its own 98 SE and ME UAS legs: a USB device on the
  command line hangs SeaBIOS in SMM, and a hot-added `usb-uas` needs
  `attached` set.
- `XG2D9.BAT` places the test package's `USBDRV\uas\98-me` files (INF folder,
  `SYSTEM32\DRIVERS`, `SYSTEM\IOSUBSYS`) and compares all four copies. The
  `RDCUASIO.PDR` bytes are the same in the release and test packages; the
  `rdcuas.sys` and INF bytes are the test package's, so the leg runs the class
  driver that the XP and 7 readings ran.
- The drive is found by `TESTDATA.BIN`, written and compared before the arm;
  after the arm the guest copies two fresh files from the drive and compares
  each with the medium's copy, writes and compares again, and brings back the
  test package's `RDCUTR32.EXE /report` on COM1.
- The judge is the existing `judge_divergence`. For 98 SE it also requires a
  successful host attach, both fresh reads and StoreJet data commands after
  the arm, so a verdict rests on data the drive served after the fault was set.

The model set is the rdc-models QEMU (x98sim M1 to M5 merged; the frozen
`bin-g*` folders were removed). The leg proves streams are in use from the
report (transport UAS, MaxStreams 5, stream opens) and the model counters
(`stream-orphan-events`, `data-commands`), not from the drive working alone.

Recovery after the drain is the class driver's: the Tree report records one
port reset and the stream read in flight ended by recovery. The verdict states
what the judge reads (the core drained Invalid Stream Type with a ring pointer,
no device cycle by the core, no controller reset, I/O afterwards), not that
the drain alone restored I/O.

xHCI98: handled the same gap for stray stream halts in issues 22 and 24
(`XhciTolStreamHaltDrain`, drain the endpoint rather than cycle the device;
`xhciuas.sys` then runs its own recovery); its Windows ME UAS reading uses a
hot-added `usb-uas` with `attached` set. Same approach here.
