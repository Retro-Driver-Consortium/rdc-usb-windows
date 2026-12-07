# x98sim: xHCI98's controller wedge, command and port faults on a fault-switch model

Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

This rig reproduces xHCI98's group G1 faults on QEMU's `qemu-xhci` and
`usb-hub3` with opt-in fault switches. It then judges whether this
project's qemu-flavour `rdcuxhci.sys` handles them. Every result is an
emulator reading. The self-test uses made-up records.

The switches and their counters are described in `docs/qmodels-x98sim.md`
of the QEMU tree that has them (branch x98sim-inject, from commit
3086194). A stock QEMU has none of them. Each leg needs a QEMU built from
that branch.

## How it runs

`run_x98sim.py` imports `tests/guests/x98reg/run_x98reg.py`. That rig in
turn imports `tests/guests/matrix/run_matrix.py` and `legs.py`. Neither is
copied or changed. `X98Sim` subclasses x98reg's `X98Reg`. It registers 32
legs of kind `xsim` in the matrix's leg table and runs them with the
matrix's one-leg-per-start protocol (`--legs-only`). The guest steps are
in `guest/XSIM.CMD`. The rig appends that file to the medium's `E0LEG.CMD`,
which is the matrix's `MLEG.CMD`. So `:lk-xsim` calls `:xs-<leg>`, and the
matrix's own `:stick`, `:kbd`, `:cm`, `:gone`, `:snap` and `:send` helpers
are used as they are.

The host's part of each leg is in `x98sim_legs.py`:

- The machine of the leg's start is the matrix's own with three kinds of
  change. The `qemu-xhci` options (ports and startup switches) are
  changed. Devices may be added: the USB 3 hub pair, `usb-uas`, or the
  stick at power-on. The QEMU trace events of the leg are written to
  `trace-<tag>.log`.
- The guest prints `E0 WANT xsim arm|clear|end <leg>` and then waits.
  The host sets or clears that leg's switches with QMP `qom-set` on
  `/machine/peripheral/xh` or `/machine/peripheral/xhub3`.
- A sampler thread runs while the leg's start runs. Every second it
  reads the leg's model counters with `qom-get`. Every half second it
  reads the sizes of the debugcon, trace and COM1 files; the arrival time
  of each line comes from these. It runs the leg's reactions: a
  debugcon line, a counter or a time bound sets a switch, or the stick is
  moved. After 450 s without COM1 or debugcon output inside a leg, it
  takes up to five register samples of every vCPU. The threshold covers
  scripted waits, including the 300 s drive search. The records are
  saved as `xsim-<tag>.json`.
- One QMP client works at a time: `qemuguest.qmp` is wrapped in a lock
  within this process.

`x98sim_check.py` is the judge, a pure function of those records.
`selftest.py` runs it on made-up records for every leg's PASS, FAIL and
RIG.

## Evidence limits

Core references are relative to rdc-usb-core at the commit in
`src/wdm/core.commit` (a11ef73eff9c5a1d55b1849f645ed8ca3ab8f05d). They were
read at that commit. Windows references are relative to this tree.

- Only `XHCI_DBG_VALUE`, `XHCI_DBG_VALUE_CHANGED` and `XHCI_DBG_TEXT` reach
  port 0xE9 in the qemu flavour (see `tests/guests/x98reg/README.md`,
  "Evidence limits").
  - `XhciLogNote` names such as `cmd.age.abort`, `link.flap`,
    `cfg.stop.giveup` and `qemu.inj.abandon` are ring-only.
  - The guest's bounded Tree report (`:xsrep`, 60 s) sends the matching
    ring lines as `<leg>-ring`. That is extra evidence; no verdict needs
    it.
- `XHCI_DBG_VALUE_CHANGED` prints a value only when it differs from the
  last one that call site printed, and only 32 times per site for the
  image's life (core xhci_dbg.h:100, 168-180).
  - The ordinary watchdog's lines use it (core xhci_cmd.c:1851, 1899,
    1925). So they are witnesses when present.
  - The command-age lines use plain `XHCI_DBG_VALUE` (xhci_cmd.c:882,
    898).
- Neither debugcon nor this QEMU's trace log carries timestamps. Every
  time in a verdict is a host arrival time.
  - Files are sampled every 0.5 s and counters every 1 s. Each time
    bound allows `SLACK` = 1.5 s for this.
  - A bound that is 1.5 s off cannot turn a pass into a fail or the
    reverse for any leg below. Each judged interval is either at least
    5 s or a count, not a time.
- A lying clock speeds every detector measured on `PollClockMs`, not only
  the backstop (xhci_hw.h:1094-1130). Those checked either need no
  command in flight (XHCI_DEV_STALL_MS, xhci_hw.h:1168-1188) or are
  unused, so no verdict changes. The rig sets the clock back to real once
  the leg's last expected line has come.
- Which Stop Endpoint met `x-stop-ep-hold` is not observable. The x2 legs
  have no hub, keyboard or audio device, so nothing else stops an
  endpoint in that window. The judge also notes whether the injection's
  `qemu inject: fired=01150000` line appeared.
- A FREEZE requires at least three samples of every vCPU. Each vCPU
  must show HLT=0 at CPL 0 in protected mode, with its EIP or RIP staying
  in one 64 KiB area. Any later COM1 or debugcon output or the leg's end
  marker rules out FREEZE.

## Verdicts

Each leg reads PASS, FAIL or RIG.

- **RIG** means the rig's own precondition was not met: the switch never
  met the driver, the stick never worked before the fault, or a debugcon
  line was broken by a second writer. RIG says nothing of the driver.
- **NOT RUN** means the leg was not begun.
- **s1stop** can also read **FAIL-BLOCKED**, the symptom of a candidate
  without the S1 fix.
- **Every leg** must reach `E0 LEG <leg> end` and show no FREEZE.
- **Stick checks** are the matrix's `<leg>-<step>-write` and `-read`
  (MLEG.CMD `:stick`), plus the host readback of `L<nn>.BIN` against
  `RAND.BIN`.

`check` exits 0 when every selected leg has its expected verdict. That is
PASS unless the leg declares another expectation or `--expect leg=VERDICT`
overrides it. It exits 2 for an unexpected product verdict and 4 for an
unexpected RIG or NOT RUN.

### Limit: the age rung

The command-age rungs (XhciControllerHealthPoll, core xhci_cmd.c:651, and
its ladder at :840-905) are unreachable for a command its thread waits on.

- The health poll runs only in XhciCtlPrePass (xhci_ctl.c:641-651). That
  pre-pass runs only on the controller thread's work pass
  (xhci_adapt.c:1414).
- Every core command is waited on by the thread that sent it
  (xhci_enumctl.c:235, 761, 842). The injection's Stop is one of them
  (xhci_testctl.c xhciTestSend -> HcdThreadCommandRaw -> the wait at
  xhci_enumctl.c:555-700).
- While that thread waits, no poll runs and the poll clock does not move.
  No MFINDEX scale or step can make the age rung come first. The first
  shakedown saw `mfindex-reads` stand still for the whole hold.
- The waiter's own bound is real time: submit + the age budget
  (xhci_enumctl.c:562), ending in WHY_CMD_NO_VERDICT (:664-668).
- So x2abort and x2reset read the ordinary watchdog ladder, and x2pcstep
  (both age rungs on a stepped clock) is dropped.
- The age ladder's own verdicts are kept as x2ageab and x2agers. They read
  RIG (NOT-REACHED) on this core, and PASS once a core fix lets an abort
  come before the watchdog.
- xHCI98 has the same structure: hcdPoll (src/hcd_ctl.c:4784) calls
  XhciControllerHealthPoll from its own thread. Only its earlier miniport
  form had usbport's separate CheckController timer. rdc inherited the
  shape rather than introduced it.

### x2-cmdage-abort (x2abort, X2.2)

- Trigger:
  - `RdcUsbXhciCommandTimeoutMs` 60000 moves the ordinary watchdog's
    first rung to 60 s (settings.md:82; core xhci_cmd.c:612-626).
  - At `arm`, the host sets `x-stop-ep-hold=1`. MFINDEX stays real.
  - 10 s later the guest writes `RdcUsbQemuInject` 0x01150000
    (`XHCI_INJ_BULK_STOP`, core xhci_inj.h:98). The next bulk IN TD of the
    stick gets a real Stop Endpoint through the production command engine
    (xhci_testctl.c:2524-2558; `HcdThreadCommandRaw`).
  - A copy to the stick runs, so that a TD comes at once.
- Must:
  - Abort at the watchdog's rung 1, at `RdcUsbXhciCommandTimeoutMs`
    (xhci_cmd.c:1813-1870): the line `command: timed out, aborting TRB=`.
  - The model answers CA with Command Aborted (0x19), then Command Ring
    Stopped (0x18), and traces `usb_xhci_stop_ep_released abort 1`.
- Must not:
  - Ask a reset from the command ladder after the answered abort: no
    `abort did not complete` or `ring will not stop` line.
  - Ask any reset before the abort.
- One reset request after the release is the driver's design, not a
  fault:
  - The thread that sent the Stop waits for it (core xhci_testctl.c:1370-1384;
    xhci_enumctl.c:916-933). The aborted completion gives that wait the
    verdict ABORTED.
  - An aborted Stop Endpoint keeps a reset owed (XhciTolAbortKeepsReset,
    xhci_tol.c:1698-1720), so the waiter asks one reset (WHY_CMD_KEPT,
    xhci_enumctl.c:652-658).
  - A production cancel asks the same (xhci_cfgctl.c:3269-3276).
- Evidence:
  - The watchdog's abort line, at least 60 - 1.5 s after the last sample
    without the hold and at most 60 + 10 s after the hold.
  - `stop-ep-held` reads 1 and `abort-ignored` reads 0.
  - The trace has `usb_xhci_stop_ep_released abort 1`.
  - At most one `hcd: controller reset requested` line after the abort.
    It must come after the release, within 10 s of it, and less than
    87 - 1.5 s after the hold.
  - The stick works after.
- Limit: debugcon does not say why that reset was asked. The kept reset
  (WHY_CMD_KEPT) and the waiter's real-time give-up (WHY_CMD_NO_VERDICT,
  xhci_enumctl.c:664-668) print the same line. Only the ring tells them
  apart (`cmd.aborted` against `cmd.givenup`, in the leg's `-ring` log),
  and the judge does not read the ring. The time does tell them apart:
  - the kept reset is asked on the waiter's next pass after the release;
  - the give-up cannot come before submit + 87 s (xhci_enumctl.c:562),
    and the abort comes about 60 s after the hold.
  - So 10 s after the release admits the first and shuts out the second.
  - The second bound, under 87 - 1.5 s after the hold, keeps the give-up
    from ever reading as the kept reset.
- An age-rung line is not expected (see "Limit: the age rung"). If one
  appears, the judge says so in the record.
- 98 SE: possible with matrix9x's machinery. It needs an x2 helper in an
  E0LEG.BAT, `RdcUsbQemuInject` written to the 9x key, and the qemu
  flavour put in by WININIT, as split211 does. Not built now.
- xHCI98: the same ladder from the same thread shape (see the limit). Its
  watchdog abort was read on the E460 only (run-13e.md:1839); there was no
  QEMU test.

### x2-cmdage-reset (x2reset, X2.2)

- Trigger: as x2abort, plus `x-abort-hold=on`. The model ignores CA and
  CS while it holds the Stop, and keeps CRR set; only HCRST ends it.
- What the core does (xhci_cmd.c:1813-1930; xhci_hw.h:1076-1087):
  - At `RdcUsbXhciCommandTimeoutMs`: the abort written, the state
    ABORTING, the next rung armed `XHCI_COMMAND_ABORT_MS` (5,000 ms) on.
  - At that rung, CRCR read: CRR still set asks the reset at once
    (`command: abort did not complete, CRCR=`, then `command: ring will
    not stop - requesting controller reset, CRCR=`, then
    XhciRequestControllerResetWhy with XHCI_WHY_ENGINE_ABORT_STUCK). A
    stopped ring with no event waits at most `XHCI_COMMAND_ABORT_WAITS`
    (2) more intervals.
  - Under the HCD the rung is armed at once (xhci_cmd.c:309-345,
    XhciAsyncTimerArm), so the reset comes 5 s after the abort.
- Must:
  - Abort at the watchdog's rung 1, as x2abort. `abort-ignored` reaching 1
    is that CRCR write.
  - Call the abort stuck 5 to 15 s after it (1.5 s slack each way), with
    no reset between.
  - The watchdog's reset line, then `hcd: controller reset requested`.
  - The stick works after. Whether the slots were invalidated is noted.
- Must not: reset before the abort, or before the abort is called stuck.
- RIG: the model released the Stop with the abort hold armed.
- 98 SE: as x2abort.
- xHCI98: the E460 ignored CA 4 of 4 times, each followed by reset and
  recovery (run-13e.md:1855-1891).

### x2-age-abort and x2-age-reset, the age ladder (x2ageab and x2agers, X2.2)

These are the age-ladder verdicts x2abort and x2reset had before the
limit above was found. They wait for a core fix, and are not submitted
with a package that lacks one.

- Trigger: as x2abort and x2reset, plus `x-mfindex=scale:8` at `arm`. At
  8x the 87 s budget takes about 10.9 s of real time on the poll clock.
- Expected on this core: RIG (NOT-REACHED), the legs' `expected`. A run
  with a fixed package passes `--expect x2ageab=PASS,x2agers=PASS`.
- The abort is told by what the model saw, not by the age line, since a
  fix may run the rung on real time or print another line:
  - x2ageab: the trace's `usb_xhci_stop_ep_released abort 1`;
  - x2agers: `abort-ignored` reaching 1.
- NOT-REACHED: no abort, or the watchdog's abort line within 1.5 s of
  the model's abort (the watchdog wrote it).
- FAIL:
  - a controller reset with no abort first, or before the abort;
  - an abort earlier than the budget allows: under 87/8 - 1.5 s after
    the last sample without the hold (87 - 1.5 s when MFINDEX is real);
  - x2ageab: any ladder reset after the answered abort (`age_reset`, the
    watchdog's stuck or reset line), more than one reset, or a reset more
    than 10 s after the release or 85.5 s or more after the hold;
  - x2agers: no reset, a reset less than the budget after the abort, or
    a reset that the watchdog's stuck abort asked;
  - the stick not working after.
- RIG: x2ageab with `abort-ignored` moving; x2agers with the Stop
  released while the abort hold is armed.
- Limit for the fix: a rung on real time at the full 87 s budget cannot
  come before a 60 s watchdog, and 60,000 ms is the setting's maximum
  (xhci_hw.h:1147-1148). Such a fix reads NOT-REACHED here unless its
  real-time budget is under the watchdog's.
- 98 SE and xHCI98: as x2abort and x2reset.

### x2-pollclock (x2pcfrz, X2.3)

How the clock is fed:

- `XhciControllerHealthPoll` calls `XhciPollClockAdvance`
  (xhci_cmd.c:697). That function reads MFINDEX (xhci_init.c:3287). It
  adds the 11-bit frame difference, modulo 2,048, to `PollClockMs`
  (:3297).
- MFINDEX is also read at xhci_init.c:2982, 3119 and 3219.

What is NOT REACHABLE:

- The X2.3 defect was fast polls under an honest clock. The poll period is
  the driver's own 100 ms timer (rdcu_hcd_ctl.c:262), and no model can
  set it.
- The model can only make the clock lie. Fast polls under an honest clock
  are not reproduced by any leg here.
- x2pcstep (both age rungs at the clock budget on a stepped clock) is
  dropped: the age rung cannot come for the held Stop (see "Limit: the
  age rung").

**x2pcfrz** (`x-mfindex=frozen`, hold, abort hold, the default 5 s
timeout):

- Must not: the backstop never acts.
- Must: the ordinary watchdog aborts at its 5 s (bound: at least 3.5 s
  after the hold). It sees its ignored abort and asks the reset
  (xhci_cmd.c:1872-1930). The stick works after.
- Limit: with the thread waiting on the held Stop no health poll runs, so
  the backstop's silence here holds by the limit above as well as by the
  clock. The leg still shows the watchdog's recovery.

Shared:

- 98 SE: as x2abort.
- xHCI98: XhciPollClockAdvance (src/xhci_init.c:2998) summed frame
  differences and dropped the sync when halted (issue 02:210-225). Host
  test test/test_port.c:865; the E460 polled at 36-80 ms (run-13e.md:116).


### x2-ppcsc (x2ppcsc, X2.4)

- What can trigger it:
  - Every PORTSC helper keeps PP as read (core xhci_port.c:33-46). An
    assertion keeps PP out of the unsafe mask (xhci.h:784-797).
  - The controller's stop writes PP 0 on ports with devices
    (`xhciUnpowerPorts`, xhci_init.c:2451-2533, with HCH 0 and Run/Stop
    owned).
  - The tolerance's over-current hold also writes PP 0 on a running
    controller (hcdTolUnpower, xhci_enumctl.c:4808-4813, called at
    7460-7461; the repower at 4851-4859), with `RdcUsbTolerance` on.
    On QEMU that write never happens: there is no over-current model, and
    the injection `XHCI_INJ_OC` hides PP on reads, so hcdTolUnpower's PP
    test fails (xhci_inj.c:134-135). It also forces PP 1 on every write
    (:176-179).
  - A PP change on a running controller is therefore NOT REACHABLE on
    QEMU. That was X2.4's overlap.
- Trigger:
  - The guest checks the storage fixture on root port 1, then disables
    its USB devnode and checks for problem 22 (disabled). RDCUDEV
    prints this as `problem = 22 (not started)`. On x86 without RDCUDEV
    the guest uses E0CM, whose tree prints `problem=22`. The fixture
    stays physically attached.
  - The host arms `x-pp-csc=0xF`. The guest disables and enables the
    controller, re-enables the storage devnode and checks the same stick
    again. The trace must show a controller stop after arming and PP
    going off with CCS still set on port 1.
- Must:
  - Every latch is acknowledged (`csc-acked`), or ended by the next
    start's controller reset (trace `usb_xhci_reset` after
    `usb_xhci_pp_csc`). HCRST clears the port's change bits; at the
    restart xhciPowerPorts writes PP only where it reads 0
    (xhci_init.c:2205-2214).
  - The stick works after the enable.
- RIG: the storage devnode cannot be quiesced, the controller cannot be
  stopped live, or the trace and counters do not establish the PP change
  and CSC state. Device-manager errors are recorded with their codes.
- This leg cannot FAIL on the CSC rule: every following start's HCRST
  clears the latch. Only the stick's I/O after the enable can fail it.
- 98 SE: same route through ConfigMgr disable. Needs a 9x helper. Not
  built now.
- xHCI98: Finding O's W13ACK repair was dropped. hcdPortChanged acked
  exactly the bits it read (src/hcd_enum.c:4976, 5026-5029). Host test
  test/test_port.c:174-190.

### x2-noprc (x2noprc hot-plug, x2noprb boot-attached, X2.6)

- Trigger:
  - x2noprc: `x-no-prc=0x4` (root port 3, which has `p3=0`), then the
    stick is plugged there. The keyboard is typed on.
  - x2noprb: the stick is on the command line, and the switch is set 10 s
    after QEMU starts, before Windows loads the driver.
  - Then the switch is cleared and the stick is replugged.
- Must:
  - hcdResetPort polls PORTSC for PRC every 10 ms, for at most 500 ms
    (1000 ms warm). It then clears PRC and fails the reset without it
    (core xhci_enumctl.c:2533-2617, 52, 58, 92).
  - That outcome is reported as `hcd: port reset, location/ok/speed=000300xx`
    (:3849). Nothing waits for a PRC notification.
  - The keyboard is served meanwhile, and the stick works after the clear.
- Per source the stick does NOT enumerate while PRC is suppressed. A
  bounded failure is the expected outcome, not enumeration. The model's
  brief text expected enumeration, but the source requires PRC
  (xhci_enumctl.c:2600-2603).
- Bounds:
  - The first port-3 outcome must arrive within 5 s of the first
    suppressed reset (500 ms bound plus sampling).
  - An outcome by enumeration is allowed and noted.
- FAIL: no port-3 outcome at all while suppressed (a wait for PRC).
- RIG: `prc-suppressed` 0.
- 98 SE: possible. A boot-attached variant needs the 9x cold-plug at 10 s
  that the matrix already uses for its hub start.
- xHCI98: hcdResetPort (src/hcd_enum.c:2429) polled 500 ms for PRC. On USB
  2.0 a missing PRC or PED failed the reset (:2499); the retired xhci_rh.c
  watchdog had reported C_PORT_RESET anyway (issue 02:235-239). No test.

### xl7-strict (xl7keep, XL.7)

The leg runs with `x-slot-strict=on` from power-on.

- Must:
  - No Address Device with BSR=1 is ever built (both calls pass 0, core
    xhci_enumctl.c:1855-1857, 2796-2799).
  - The retained-slot readdress sends Reset Device first, then Address
    Device with BSR=0 (HcdThreadReaddress, :2710-2808; Reset Device at
    :2773).
  - `slot-strict-refused` stays 0.
- The retained-slot readdress runs from two routes:
  - IOCTL_INTERNAL_USB_RESET_PORT (src/wdm/rdcu_hcd_urb.c:3691 -> core
    xhci_cfgctl.c:5571 -> hcdCfgRestore :5438 -> :5483). Nothing in the
    guest sends it deterministically. On XP, usbstor sends it only from its
    own error recovery. The UAS driver sends it only for
    SRB_FUNCTION_RESET_BUS, and no guest tool here asks for that.
  - The link keep, which is deterministic. A link that falls to SS.Inactive
    or Compliance under a device asks hcdLinkKeep (xhci_enumctl.c:5205-5216;
    hub port 7340-7344). That prints `hcd: link keep, location/why=`
    (:6656) and, when kept, goes HcdCfgLinkKeep (xhci_cfgctl.c:5595-5601)
    -> hcdCfgRestore -> HcdThreadReaddress (:5483).
  - The keep needs a started one-interface UAS storage device with a serial
    (xhci_enum.c:717-751). `RdcUsbLinkKeep` is on unless it reads 0
    (src/wdm/rdcu_hcd_ctl.c:891).

- Machine: the USB 3 hub pair of the x29 hub legs, and `usb-uas` behind
  the SuperSpeed half at 4.1. Its `scsi-hd` is a FAT image of the matrix
  stick's files, so the guest can read and write it. The image has a disk
  signature of its own (0x314C4B58): the IDE medium and the stick carry
  vvfat's default one, and Windows can take a fixed disk whose signature
  collides offline (tests/guests/power/run_power.py notes the same). QEMU's usb-uas
  carries a serial, built from 27842 and the device path
  (usb_desc_create_serial).
- Trigger:
  - The guest copies `<arch>\rdcuas.inf` (`USBDRV\uas\<arch>\` before
    0.1.5.0) and its companion
    files to a local directory and adds it to Windows DevicePath before
    the host attaches the UAS device. It waits for the present USB
    devnode at 4.1 and records the instance, hardware and compatible
    IDs, service and problem status. If PnP has not started rdcuas from
    the staged INF, RDCUDEV update uses that devnode's hardware ID.
  - The guest verifies that the 4.1 devnode reports started with rdcuas
    and problem 0, then runs the matrix's write and read checks
    (`<leg>-before`). The host requires that evidence before injecting
    the fault.
  - At `arm` the host sets the hub's `x-link-fault=1` once (SS.Inactive;
    only a warm reset brings it back). `x-link-fail` on a root port cannot
    be set at run time.
- PASS:
  - `hcd: link keep, location/why=LLLL0000` (kept).
  - The trace has `usb_xhci_slot_reset` and then `usb_xhci_slot_address`.
  - `hcd: reset port done, endpoint mask=` (xhci_cfgctl.c:5567).
  - No `Reset Device code` or `reset port failed` line.
  - `slot-strict-refused` 0.
  - The drive is written and read again (`<leg>-after`), checked guest side
    by `fc`. The host reads back only the matrix stick, not this drive.
- FAIL: anything refused, the restore not finishing, or no drive I/O
  after it.
- RIG (NOT-REACHED): no link fault came, no link keep line, or the keep
  refused the drive. The why code is in the record (xhci_enum.h:471-482).
- RIG: INF staging, UAS attachment, devnode discovery, driver update,
  or driver start failed, or the drive did not work before the link drop.
- Every restore failure is FAIL; none can be the model's doing:
  - `hcd: reset port, hub port changed meanwhile` (xhci_cfgctl.c:5536-5543)
    prints when the driver's hub GET_STATUS fails, or when the port lacks
    CONNECTION or ENABLE, or shows C_PORT_CONNECTION or C_PORT_ENABLE,
    after the warm reset. The model's link fault sets only C_PORT_LINK_STATE
    (dev-hub3.c:626-638), and its warm reset leaves the port connected and
    enabled, so none of those is the model's.
  - `hcd: reset port, SS link rank changed` (xhci_enumctl.c:2741-2748)
    returns before Reset Device. QEMU's hub port retrains at the same
    SuperSpeed rank, so a changed rank is the driver's reading.
  - The root-port form, `port changed meanwhile` (:5528-5533), does not
    apply: the drive is behind the hub.
- A kept device always reaches the restore. Hub ports share the port
  table (xhci_hubctl.h:21-23), and dev->Location is the hub port's PortId
  (xhci_enumctl.c:962, 9029-9030), so HcdCfgLinkKeep's test
  (xhci_cfgctl.c:5597-5599) holds. hcdCfgRestore prints its readdress
  line first (:5453), so there is no separate verdict for a keep that
  begins no restore.

Shared:

- 98 SE: the same routes. Needs a 9x helper; the UAS driver binds there too.
- xHCI98: found by a static audit, not a VM (docs/issues/README.md:162-167).
  HcdThreadReaddress (src/hcd_enum.c:2610) does Reset Device then BSR=0
  (:2671-2700). Host test test/test_strict.c:130-133.

### x29-rootflap (x29r1i, x29r0i, X29.1)

- Trigger:
  - `p2=4,p3=4` and the SuperSpeed stick on connector 3. This is the
    matrix's stick port; the brief named port 4, and the pairing is the
    same.
  - `x-link-fail=3:0:<mode>`: n 0 never moves the device by itself.
  - `RdcUsbSsFlapFallback` 1 or 0.
  - The `i` legs use `inactive` mode, which sets PLC when the link
    enters SS.Inactive.
- Must:
  - The core counts a failure only when its inspection chose a warm reset
    for a link in SS.Inactive or Compliance (core
    xhci_enumctl.c:5231-5235).
  - Three warm resets within the 60 s window (xhci_link.h:181-182;
    xhci_link.c:347-364). Each is PORTSC WPR with
    `hcd: SuperSpeed link recovery, port/PLS=` (:5269-5273).
  - At the fourth failure, with fallback 1: one PED write,
    `hcd: failing link sent to USB 2.0, port/PLS=0000030x` (:5280-5285).
    The model then moves the device to port 7, the device enumerates
    there, and USB 2.0 I/O works.
  - With fallback 0: `hcd: SuperSpeed link given up, port=00000003`
    (:5275-5277), and no further warm reset for the rest of the leg.
- Evidence (trace):
  - `usb_xhci_port_reset port 3, warm 1` counted before the first
    `usb_xhci_link_disable port 3`.
  - The `usb_xhci_link_fallback` port.
  - `x-link-fails`, `x-link-disables` and `x-link-fallbacks` from the
    xHCI core QOM object or its PCI alias corroborate the trace.
- FAIL: a fourth warm reset, a fallback with no driver disable
  (model-only migration), or no USB 2.0 I/O.
- x29r0f and x29r1f need a model that injects SS.Inactive with PLC
  after U0. The frozen model's `flap` mode drops to RxDetect 30 ms after
  training. Its existing readings are RIG and these legs await the model
  switch before rerun.
- 98 SE: S98 runs x29r1i and x29r0i.
- xHCI98: hcdLinkFlap (src/hcd_enum.c:4892) and XhciLinkFlapFailure
  (src/xhci_link.c:347) allowed 3 warm resets a 60 s window. The fourth
  failure was held and sent to USB 2.0 by PED, or given up. Host test
  test/test_link.c:941; read on a real 8470p XP x64 (issue 29:147-163).

### x29-hubflap and x29-hubdisable (x29hub, x29hd1, x29hd3, X29.2 and X29.3)

- Machine:
  - `x-split-ports=on,x-route-check=on`.
  - `usb-hub3` on SuperSpeed port 4 and `usb-hub` (tt=single) on its USB
    2.0 half, port 8, with one container ID.
  - The stick is at 4.1.
- Trigger, at `arm`:
  - `x-ss-flap=1:8`, so every warm reset of downstream port 1 fails.
  - `x-ss-disable-reject` 0, 1 or 3.
  - Then `x-link-fault=1`.
- Must:
  - Count failures on the same 3-in-60 s record (core
    xhci_sshubctl.c:616-690), warm-resetting with BH_PORT_RESET.
  - Then send SetPortFeature(PORT_LINK_STATE, SS.Disabled) once a USB 2.0
    partner hub is paired (`hcd: hub halves look paired`, :798;
    hcdSsHubPartner :747).
  - A failed send stays owed for the next re-arm tick, every 1,000 ms
    (xhci_hubctl.c:93, 1117-1124, 1296-1337). After the third failure the
    port is given up (xhci_link.h:232; xhci_link.c:390-411).
- The model has no USB 2.0 fallback. Once `ss-disable-accepted` reaches 1,
  the host moves the stick to 8.1, as a device leaving SuperSpeed would.
  That move is a rig action, never counted as the driver's.
- PASS:
  - x29hub: three warm resets, one SS.Disabled carried out,
    `hcd: hub port given up, disabled`, and USB 2.0 I/O.
  - x29hd1: one refusal, then acceptance at a later tick, then USB 2.0 I/O.
  - x29hd3: three refusals at separate ticks, no fourth send, and three
    `hcd: hub port not disabled` lines. The stick is expected not to come
    back.
- The judge counts explicit BH requests in trace order after the injected
  SS.Inactive for that hub and port. Each must have a matching warm-reset
  record. Requests and resets in the same size sample as the first
  SS.Disabled still count when their lines precede it.
- The fixed core expects PASS for all three legs. On old core ed16e65f,
  each leg expects FAIL. For an old package run, pass
  `-Expect x29hub=FAIL,x29hd1=FAIL,x29hd3=FAIL` to the wrapper, or
  `--expect x29hub=FAIL,x29hd1=FAIL,x29hd3=FAIL` to the offline checker.
- Ticks: two requests in one 0.5 s sample (gap under 0.4 s) are a tight
  retry and FAIL.
- RIG: the halves are not paired. By design the driver then gives up
  without a send (xhci_sshubctl.c:671-678).
- 98 SE: S98 runs all three hub legs under TCG.
- xHCI98:
  - HcdSsHubPortRecover (src/hcd_sshub.c:612) used the same count. Past
    the limit it called HcdHubFlapSend.
  - A refused SS.Disabled stayed in DisablePorts and was retried on the
    hub's re-arm tick, 3 tries (src/hcd_hub.c:1312, 1367).
  - Host tests test/test_link.c:941, 1076; never read on hardware
    (issue 29:128-135).

### x29-ones (x29ones, X29.4)

- Trigger:
  - The x29r1i root fallback first. The host must see a host disable,
    the USB 2.0 move to port 7, and passing guest I/O before it arms the
    all-ones phase. With a corroborated root fault but no fallback
    proof, the verdict is FAIL: root never entered fallback.
  - At `arm`: `x-portsc-ones-reads=0` and `x-portsc-ones=0x4`, so port 3
    reads all ones until cleared.
  - The stick is unplugged. The companion's departure asks for the hold's
    release (core xhci_link.c:576-614).
- Must:
  - hcdHoldRelease keeps the entry, writes nothing, and re-owes the
    inspection (xhci_enumctl.c:4562-4573).
  - After 50 unreadable passes (:50), print
    `hcd: PORTSC unreadable, recovery, port=00000003` once and ask a
    controller reset (:4539-4546).
- The host clears the switch 2 s after that line, or at 150 s, so the
  recovery meets a readable port. Then the stick is plugged again.
- Evidence:
  - `portsc-ones-writes` 0 (no port write while all ones).
  - The recovery line within 60 s of the first all-ones read.
  - The device comes back.
- 98 SE: S98 runs this leg after proving root fallback and I/O.
- xHCI98: hcdHoldRelease (src/hcd_enum.c:4457) re-armed nothing on all
  ones. hcdPortUnreadable (:4433) counted to a controller reset. Host test
  test/test_link.c:577.

### s1-stopfail (s1stop, audit S1; XP x86 only)

- Machine and trigger:
  - `p3=4`, with `usb-uas` and a 64 MiB `scsi-hd` on port 4.
  - The guest puts the S1 fix's test driver `s1uas.sys` on it with
    RDCUDEV update (`--s1uas`; built outside this tree).
  - The driver parks a 64-byte IN on stream 1 of the status pipe
    (`SU PENDING`). QEMU's usb-uas keeps it outstanding.
  - The driver then waits for fault 1A in `RdcUsbQemuInject`, waits 15 s,
    and sends ABORT_PIPE on the stream handle.
- The fault is the model's, not the driver's injection:
  - The value 0x011A0000 is set before the start. The core takes a
    start's value as already seen and never fires it (core
    xhci_testctl.c:98; xhci_inj.c:13-29). Only s1uas.sys reads it.
  - The host sets `x-stop-ep-fail=4:streams` as soon as `SU PENDING`
    appears.
  - hcdCfgStopBounded sends one Stop and three re-stops (xhci_tol.c:266-298;
    XHCI_TOL_STOP_RESTOPS, xhci_tol.h:266). Each is answered Context State
    Error with the endpoint left Running, then given up
    (xhci_cfgctl.c:3237-3283).
- Must, with the S1 fix:
  - ABORT_PIPE completes within 10 s with USBD_STATUS_INTERNAL_HC_ERROR
    (`abort-usbd=80000800`; 0x80000900 is a short transfer).
  - The device cycle or recovery runs (`hcd: device cycled` or `SU AGAIN`).
  - A stick plugged afterwards works.
- FAIL-BLOCKED: `SU ABORT STUCK`. The abort did not end in 20 s plus 20 s
  after IoCancelIrp, because the work sequence waits. A package built
  against the core pinned here has no fix, so FAIL-BLOCKED is its
  expected verdict (`--expect s1stop=FAIL-BLOCKED`).
- RIG:
  - No parked IN.
  - The switch set after the abort.
  - `stop-ep-failed` 0.
  - No whole `SU ABORT result` line, but a fragment of it or a later
    `SU` line (`SU IN ended`, `SU END`, `SU SURPRISE`, `SU AGAIN`): a
    line broken by the other writer of port 0xE9.
- One processor (`-smp 1`, the leg's `smp`), as the S1 rig had
  (s1fix run_s1.py:404-412). s1uas.sys masks interrupts on its own
  processor only (s1uas.c:119-134, suOut) and rdcuxhci.sys locks its own
  line flag (src/wdm/rdcu_hcd_log.c, xhciDbgPortLine). On two processors
  their bytes interleave inside a line.
- 98 SE: the S1 fix's own 9x route (WININIT install, s1uas from INF\OTHER).
  The stall120 helper rounds are on hold, so not planned here.
- xHCI98:
  - hcdCfgStopBounded (src/hcd_cfg.c:3923) re-stopped 3 times, then gave
    up and cycled the device.
  - An abort still Running returned HCD_USBD_INTERNAL_HC_ERROR at once
    (:5181-5191, URB at :7736-7738).
  - QEMU fault 1A, one race and four, in run-47.md:5132-5133.

## G2: UAS streams and IUs

The G2 legs read the UAS rows of the x98regress matrix: X22.1, X22.2,
X24.1, X24.3, X26.6, X26.8, X26.9, X26.10 and X26.12. They need the
x98sim QEMU with the G2 switches (`docs/qmodels-x98sim.md` of the QEMU
tree at dbb936b, "G2").

References in this section are to the sources the package was built from:
rdc-usb-core ed16e65f ("core") and rdc-usb-function-drivers ed39bc44, where
the UAS class driver is `src/class/uas` ("uas/"). They are not the commit in
`src/wdm/core.commit` that the G1 sections cite.

### The machine and the drive

- `qemu-xhci` has `p2=4,p3=4`. QEMU's `usb-uas-storejet` (174C:5106,
  Bulk-Only at alternate 0 and UAS at alternate 1) is at SuperSpeed on
  root port 4, with id `xsj` and `commandlog=on`.
- Its drive is a FAT image of its own with disk signature 0x324A5358. It
  holds TESTDATA.BIN, so the matrix's `:stick` finds and checks it, and six
  files XREAD1..6.BIN (256 KiB each) that the guest copies off it. Each
  copy is a read that no cache has seen. No matrix stick is plugged.
  The host log records the initial image's SHA-256 before guest I/O.
- The guest puts the package's `rdcuas.sys` on the drive with RDCUDEV
  update of `<arch>\rdcuas.inf` (`USBDRV\uas\<arch>\` before 0.1.5.0) on
  `USB\Class_08&SubClass_06&Prot_62`, then reads and writes the drive
  (`<leg>-before`).
- The host arms the leg's switches at `arm`. For the data hold it sets
  `inject-datahold-at` to the drive's `data-commands` + 1, so the next
  READ or WRITE is the one held. The counters below are sampled every
  second.
- For FastReset the host waits for `DEVICE_DELETED` and the guest waits
  for the old drive to disappear. The host then adds the StoreJet on the
  same port with the same image and serial. It checks
  `attached` and sets it if needed. The guest must find the drive and pass
  its mid write and read checks before the host arms either fast-reset leg.
- At the end the guest sends the USB Tree's whole report (`RDCUTR32` or
  `RDCUTR64 /report`, at most 90 s) as `<leg>-report`.

### Evidence limits

These legs read evidence that does not reach debugcon. The PASS rules
were checked against the driver source with file:line.

- **The core's endpoint drain.** hcdStreamHaltDrain (core
  xhci_devev.c:549-559) records only the ring note
  `tol.stream.halt=(slot<<16)|(dci<<8)|code`. The drain itself (Reset
  Endpoint, every stream's Set TR Dequeue, re-ring; xhci_cfgctl.c:4219,
  4512, 4541) writes no debugcon line.
- **The dequeue verdicts.** `cfg.deq.refused`, `cfg.deq.giveup` and
  `cfg.deq.verify` are ring notes too.
- **The ring needs `RdcUsbLogVerbosity` 2** (core xhci_log.c:395,
  xhci_log.h:280). Every G2 leg sets it before its start. The ring holds
  16 KiB and the Tree says when newer lines overwrote older ones.
- **Debugcon still shows the two outcomes that fail a leg:** a device
  cycle (`hcd: device cycled, location/reason=`, `hcd: cycling port,
  location=`, `hcd: stream dequeue refused, cycling location=`,
  xhci_cfgctl.c:292-293) and a controller reset (`hcd: controller reset
  requested, calls=`).
- **The UAS class driver writes nothing to port 0xE9 in the package.** Its
  0xE9 writer is a test-only, x86-only build switch
  (adapt/rdcuclwh.c:385-438). Its counters and its last eight failure
  records reach the bus once a second as telemetry, and the Tree's report
  prints them (src/tree/rdcu_tr_snap.c:5940-5950, 6201-6255):
  - the counter line `sense, protocol, timeouts, aborts, LUN resets, port
    resets, busy`;
  - the recorded and retained failure counts, with a heading that can wrap;
  - one entry per failure record, for example `device reset at once
    (RdcUsbUasFastReset)` or `answered here: the drive refused it before`;
  - the per-LUN ATA latch.
- **Missing evidence never passes.** A leg whose PASS rests on the ring or
  the UAS records reads RIG when the report was not read, the ring was
  off, or the ring overwrote the note. It never reads PASS from the
  absence of a note.

### Legs

| Leg | Row | Switches (host, at `arm` unless said) | PASS | FAIL | RIG |
|---|---|---|---|---|---|
| g221ring | X22.1 | `x-stream-orphan-event=3:data-in:1:ring` | ring `tol.stream.halt=......03`; no cycle line; no controller reset; I/O after | a cycle or reset line; report read and no drain note; no I/O after | not fired; report not read, ring off or overwritten; drive dead before |
| g222hi | X22.2 | `3:data-in:1:hi` | as g221ring (refused as foreign, then drained, xhci_devev.c:679-693) | as g221ring | as g221ring |
| g241s34 | X24.1 | `34:status:1` (zero pointer) | as g221ring with code 22h (drained at xhci_devev.c:715-729) | as g221ring | as g221ring |
| g241s10 | X24.1 | `10:status:1:zero` | as g221ring with code 0Ah | as g221ring | as g221ring |
| g241r10 | X24.1 | `10:status:1:ring` | KNOWN-DIVERGENCE (expected): a refused-code device cycle, no drain. FIXED: the drain, no cycle | both, neither with the ring read, a controller reset, no I/O after | not fired; the drain record could not be read |
| g243deq | X24.3 | `x-set-deq-fail-restart=on`, `x-set-deq-fail=3`, then `6:data-in:1:ring` so the drain sends a stream Set TR Dequeue | trace and `set-deq-failed` show three restarted refusals of the same slot/DCI/stream; one dequeue cycle; no controller reset; I/O after | retries did not exhaust; wrong cycle count; a reset; no I/O after | missing or inconsistent injection evidence, including a budget spent on different streams |
| g2612rp | X26.12 | `x-stream-sibling-bad=1`, then the next data command held with sense 0B/00/00 (a CHECK CONDITION final IU: the class driver cancels its data, uas/rdcuasxp.c:1326-1330) | matching sibling move and `cfg.deq.verify` code 5; `cfg.deq.giveup` code 5 on that endpoint; one cycle; no controller reset; I/O after | otherwise | missing injection or report evidence; another command overwrote the sibling before verification |
| g2612r0 | X26.12 | the same, `RdcUsbXhciStreamDequeueRepair` 0 | no cycle, no give-up; ring `cfg.deq.verify` with code 5 (unplaced sibling); I/O after not required | a cycle, a give-up, a reset or no sibling note in a complete ring | as g2612rp; the ring overwrote its oldest notes |
| g266abt | X26.6 | per drive `RdcUsbUasFastReset` 1 set by `RDCUTR32 /set` (a drive setting, read at its start: uas/rdcuasfd.c:559-583), replug with `inject-delay-count=2,inject-delay-ms=70000`; at `arm`, set `inject-delay-at` to `data-commands` + 1 | two timeout records and a successful ABORT TASK response; FastReset record; a port reset; I/O after | both delayed timeouts with no successful ABORT TASK; no FastReset record, port reset or later I/O | setup, rebind, arm, or both delayed timeouts missing |
| g266can | X26.6 | FastReset as g266abt (replug with no delay); `RdcUsbXhciCommandTimeoutMs` 60000; at `arm` `x-stop-ep-hold=1` and the next data command held with sense 0B/00/00 | CHECK CONDITION final IU and a held Stop on its data pipe; FastReset record; a port reset; I/O after | no FastReset record, port reset or later I/O | setup, rebind, arm, or trigger evidence missing; the controller recovered before FastReset |
| g268gd | X26.8 | the next data command held, final IU GOOD | record `device reset: the drive answered but its data never arrived`; a port reset; not given up; no controller reset; I/O after | otherwise | nothing held; report not read |
| g269st | X26.9 | the next READ held, `-dir=in`, `-sticky=on` (held again after each reset) | record `given up: ...after 3 resets`; port resets 3; `datahold-held` at least 4; a read after the give-up fails | otherwise | nothing held; report not read |
| g269wr | X26.9 | as g269st, with a writer writing every 5 s (XSWR.CMD) | as g269st, and a successful write between the first and the fourth held read: write data does not clear the read streak (uas/rdcuasxp.c:1418-1422) | as g269st | as g269st; no StoreJet data-out completion in that span |
| g2610at | X26.10 | `inject-ata-refuse=on`; the guest queries Windows' failure prediction twice through WMI (XATA.VBS) | `ata-refused` 1 or more after the first query and unchanged after the second (no repeat on the wire); record `answered here: the drive refused it before`, CDB 85h or A1h, sense 5/20/00; I/O after | the repeat reached the drive; a replay record of another CDB; no I/O after | Windows sent none; no repeat reached the class driver; report not read |

### Per-leg source and what is not claimed

- **X22.1, X22.2 and X24.1 with a zero pointer.** A ring pointer
  resolves to the stream and no TD owns it (core xhci_xfer.c:2105-2116,
  Unattributed). A drain code then drains the endpoint
  (xhci_devev.c:797-801, XhciTolStreamHaltDrain xhci_tol.c:172-192). A
  pointer above 4 GB is refused as foreign and drained (:679-693). A zero
  pointer resolves to no stream and is drained (:715-729). None of these
  reaches hcdTolCycleEvent or a controller reset.
- **X24.1, code 10 with a ring pointer.** XhciXferCodeInfo maps 34 but
  not 10 (xhci_xfer.c:174-176). So the event is refused
  (xhci_xfer.c:2052-2063), the drain is skipped, and :803 marks the device
  for a cycle with reason 1, a refused code (xhci_tol.c:301-306). The cycle
  needs `RdcUsbTolerance` on, which is the default. This leg reads
  KNOWN-DIVERGENCE until the core drains it; `check` expects that by
  default.
- **X24.3.** hcdCfgSetDequeueOne sends once and resends twice, each time
  after a re-stop of the restarted endpoint (core xhci_cfgctl.c:3562, 3168,
  3595-3611). The third refusal marks the device (:3615-3620). hcdCfgFault
  cycles it alone, once (:276-300), and never reaches the controller reset
  (:301). The model needs a Set TR Dequeue the core sends, so the leg also
  fires a Stall on data-in, whose drain sends one per stream (:4512).
- **X26.12.** After the cancel's own Set TR Dequeue, hcdCfgStreamsPlaced
  (core xhci_cfgctl.c:4948) reads every other stream (hcdCfgStreamPlace
  :3337). An unplaced one, with repair on and the endpoint Stopped, gives
  the device up (:4993-5000) and cycles it alone (:292-293). With repair
  off it is only noted.
  - Dequeue avoidance (`RdcUsbXhciStreamDequeueAvoid`) lists only 8086:1E31
    at its default 1, so it is off on QEMU's controller and the path is
    reached (core xhci_quirk.c:120-122; settings.md).
  - No debugcon line names the sibling. "No sibling rewind" therefore
    rests on the ring notes and on exactly one cycle (repair on) or none
    (repair off). It is not otherwise shown.
- **X26.6.** An answered ABORT TASK arms FastReset (uas/rdcuasxp.c:2073-2077).
  A second timeout within 120 s with no progress resets the device at once
  (uasFastDue :2096-2112). So does a final IU's data cancel still pending
  after 5 s (:1522-1537; UAS_FAST_CANCEL_WAIT, uas/rdcuasdc.h:150). Both
  write the same record and the same port reset (:1884-1951). The report
  does not tell the two triggers apart; each leg drives only one of them.
  - The timeout is the SRB's TimeOutValue, 30 s when 0
    (uas/rdcuaspd.c:378, rdcuasxp.c:123, 1143-1148). The delay of 70 s is
    meant to exceed it; if Windows gives a longer one, the leg reads RIG
    (fewer than two timeouts).
  - g266can's held Stop also meets the core's command watchdog. At 60 s
    (`RdcUsbXhciCommandTimeoutMs`) the class driver's 5 s decision comes
    first; a controller reset seen without the record reads RIG.
- **X26.8.** A final IU in with data outstanding is not aborted. After the
  timeout and 2 s of grace (UasFinalTimeoutDue, uas/rdcuasdc.c:331-339;
  rdcuasxp.c:1540-1557) the device is reset.
- **X26.9.** At the third ineffective reset in one direction
  (UasFinalGiveUpDue, uas/rdcuasdc.c:341-344) uasGiveUp (rdcuasxp.c:1966-2018)
  marks the drive dead. Its commands then end NO_DEVICE (:1198-1207). Only
  data delivered in the timed-out direction clears that direction's count
  (:1418-1422). The judge requires a successful StoreJet UAS data-out transfer with
  positive byte count in the model's trace between held reads.
- **X26.10.**
  - uasStatusIu records a 05/20/00 refusal of ATA PASS-THROUGH (12) or
    (16) per LUN (uas/rdcuasxp.c:1305-1314). The repeat is answered here
    (uasAtaReplay :3768-3774, uasSrbNoAta :2582-2600) and counted on no
    wire counter (:1246).
  - The class driver sends no ATA PASS-THROUGH itself. Windows' failure
    prediction query (disk.sys SMART through the port driver, planned into
    85h, uas/rdcuaspd.c:830-905) is the trigger. Whether Windows sends it
    is read, not assumed: none is RIG.
  - The judge does not claim the switch caused the refusal: stock
    `scsi-hd` answers ATA PASS-THROUGH the same way. It reads only the
    drive's count of refusals on the wire, which must not grow for the
    repeat, and the class driver's replay record.

### xHCI98 (044021d01)

- X22.1: src/hcd_dev.c:855-858 drained an unattributed stream halt
  (hcdStreamHaltDrain :540, issue 22:74-86); host test test_tol.c:316-326,
  no QEMU fault.
- X22.2: src/hcd_dev.c:731-746 refused a nonzero high dword as foreign and
  drained (fc5eef40, issue 22:85-86); host test only.
- X24.1: src/xhci_tol.c:173-193 put 34 and 10 on the drain list
  (hcd_dev.c:770-781, :855; issue 24:63-66); code 10 with a ring pointer
  was refused (xhci_xfer.c:2070-2081) and cycled (hcd_dev.c:859-861), the
  same divergence; host test test_tol.c:328-333.
- X24.3: src/hcd_cfg.c:4284-4310 retried twice, then cfg.deq.refused and one
  device cycle (hcdCfgFault :838-860), no controller reset (issue 24:67-76);
  host test test_tol.c:3324-3375.
- X26.6: src/uas/uas_xport.c:1969-2005 armed FastReset on an answered ABORT
  TASK; uasFastDue :2010 and UasFinalCancelDue (uas_iu.c:1834) reset at
  once (issue 26:141-145); host test test_uas.c:1931-1958.
- X26.8: uas_xport.c:1488-1516 (UasFinalTimeoutDue, uas_iu.c:1782) reset
  the device after 2 s of grace (issue 26:246-249); host test
  test_uas.c:1970-1984.
- X26.9: uasGiveUp (uas_xport.c:1894-1950) gave up after 3 resets per
  direction (uas_iu.c:1792); data cleared only its own direction
  (uas_xport.c:1216-1218; issue 26:250-256); host test test_uas.c:1996-1999.
- X26.10: uasStatusIu (uas_xport.c:1105-1116) recorded the refusal;
  uasAtaReplay (uas_pdo.c:485) answered locally (issue 26:264-268); read on
  QEMU `usb-uas x-ata-passthrough-refuse` (run-49 H1, QC4, QC7).
- X26.12: hcdCfgStreamsPlaced (src/hcd_cfg.c:5662-5714) gave up with one
  device cycle; repair off only noted (:5684, :5707; issue 26:269-279); seen
  in run-50.md:1524-1536.

### Systems

- XP SP3 and 7 x64 run every G2 leg. On 7 x64 the guest uses
  `nt-x64\rdcuas.inf` and `RDCUTR64.EXE`. The host log records the
  Tree executable's SHA-256.
- S98 runs the code-10 ring-pointer leg g241r10 through the UAS parent and IOS child. See "S98 on Windows 98 SE".

## Pattern sources

All are core files at the pinned commit. The label is followed by `=` and
eight uppercase hex digits (xhci_dbg.c:182-190).

| Label | Source |
|---|---|
| check: command outstanding past every watchdog interval - aborting, TRB | xhci_cmd.c:882 |
| check: aborted command outstanding past every watchdog interval - requesting controller reset, TRB | xhci_cmd.c:898 |
| command: timed out, aborting TRB | xhci_cmd.c:1851 |
| command: abort did not complete, CRCR | xhci_cmd.c:1899 |
| command: ring will not stop - requesting controller reset, CRCR | xhci_cmd.c:1925 |
| hcd: controller reset requested, calls | xhci_reset.c:145 |
| hcd: slots invalidated, dropping every device (text) | xhci_enumctl.c:7212 |
| teardown: ports unpowered | xhci_init.c:2532 |
| hcd: port reset, location/ok/speed | xhci_enumctl.c:3849 |
| hcd: device enumerated at location | xhci_enumctl.c:4120 |
| hcd: failing link sent to USB 2.0, port/PLS | xhci_enumctl.c:5283 |
| hcd: SuperSpeed link given up, port | xhci_enumctl.c:5277 |
| hcd: PORTSC unreadable, recovery, port | xhci_enumctl.c:4542 |
| hcd: hub halves look paired, SS slot/HS slot | xhci_sshubctl.c:798 |
| hcd: hub port not disabled, hub/port | xhci_hubctl.c:1262 |
| hcd: hub port given up, disabled, hub/port | xhci_hubctl.c:1266 |
| hcd: device cycled, location/reason | xhci_enumctl.c:7730 |
| hcd: link keep, location/why | xhci_enumctl.c:6656 |
| hcd: reset port, port/slot/link | xhci_cfgctl.c:5453 |
| hcd: reset port, Reset Device code | xhci_enumctl.c:2777 |
| hcd: reset port failed, cycling port | xhci_cfgctl.c:5554 |
| hcd: reset port done, endpoint mask | xhci_cfgctl.c:5567 |
| qemu inject: fired | xhci_testctl.c:3435 |

The `SU` lines are s1uas.sys's own, written to 0xE9.

## Running

This needs Python 3 and the x98sim QEMU build. It also needs the bases,
`E0CM.EXE` and `--rdcudev` folder the matrix documents, and this project's
qemu-flavour package in the make_pkg.py layout. x64 needs the signed
package. All paths below are placeholders.

```
python tests/guests/x98sim/run_x98sim.py one --guest xp --base <image> --package <qemu-package> --e0cm <exe> --rdcudev <bin> --work <work> --port <N> --qemu <x98sim qemu> --flavour qemu --legs x2abort,x29-rootflap
python tests/guests/x98sim/run_x98sim.py one --guest xp ... --legs s1stop --s1uas <folder> --expect s1stop=FAIL-BLOCKED
python tests/guests/x98sim/run_x98sim.py check --dir <work>/<profile> [--expect leg=VERDICT,...]
python tests/guests/x98sim/run_x98sim.py print --leg <leg|brief name|all> --guest xp --qemu <exe>
python tests/guests/x98sim/selftest.py
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check-text.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check-lists.ps1
```

`--legs` takes short names, the brief's names (one name may stand for
several legs) or `all`. `print` writes nothing and starts nothing. It
shows the leg start's QEMU command line before `qemuguest.accel_args`
adds the accelerator, followed by the host's script. The self-test also
runs x98reg's self-test, which runs the matrix's installation and 9x
set-up checks and x98os's.

## G3 XL.12 on XP x86

Select xl12 (alias xsim-xl12) with the XP SP3 profile, qemu-flavour
package and G3 QEMU. The rig uses the matrix usb-audio device, WAV
capture and tone analysis, as x98reg x30aud does. The guest saves a
Tree report, starts 440 Hz playback and asks the host over COM1 to
set x-iso-stop-at to the string "2" on /machine/peripheral/xh. With
playback still active it stops and closes the player, so the audio
driver can abort its pipe, then plays 880 Hz and saves another report.

The host records the WAV byte positions before arming and after the
first player closes. PASS requires 440 Hz before the first position
and 880 Hz after the second, one iso-stop-interior count after arming
and its trace identifying the slot and TRB 2, a zero malformed-URB
sample, and no added xfer.unmatched entry on that slot between the
two complete controller reports. The audio must recover within 60 s of
arming. If the second play has not returned by then, the rig captures
the screen and ends that start. STOP, malformed URBs or missing
second tone after a counted Stop fail the leg. A zero count means the
model did not fire and yields RIG when the guest completed. Missing
capture or an unreadable or overwritten ring also yields RIG. The
queue budget is 12 min.

## S98 on Windows 98 SE

Use the stock `w98se-nonusb.qcow2` and its Windows 98 SE CD, the frozen
G1 model and the B3 package containing rdc-usb-core d7880a3b (core
design record 0100). The i440FX machine runs under TCG. Pass a pinned
release installer package whose 98-me xHCI INF is byte-for-byte identical
to B3's. The matrix places the release package under PKG and stages the
four published Bulk-Only and IOS files in its 98-me directory. B3's
unchanged xHCI SYS is staged separately as XHQ.SYS. The driver offer and
CAB prompts use the matrix watcher and the attached Windows CD.

After the install cold-start, XSIM9.BAT lets pending Setup renames drain
and checks the installed release image and the live RDC xHCI binding.
It queues XHQ.SYS through WININIT and powers off. Before arming and on
each leg boot, it checks the installed image against XHQ.SYS byte for
byte and verifies the started QEMU PCI controller, its NTMPDriver and
its started RDC root hub child. The judge requires the earlier swap
handoff and the leg boot's image and binding checks. See design record
0159.

XSIM9.BAT follows matrix9x's numbered batches and LA/LD markers. An
arming start imports an 8.3-named REG file and shuts down. On the next
start the COM1 begin marker identifies the leg, and its setup and I/O
use the same matrix helpers as the interrupt-mode legs. The hub pairs
are hotplugged after the begin marker to keep them out of the firmware
boot. E0STICK.BAT finds TESTDATA.BIN on the removable disk, creates a
fresh write marker on it and compares both files.

| Leg | Required evidence |
|---|---|
| x29hub | The stick reads and writes at 4.1 before arm. The E9 hub-pair record, fault trace and counters show three confirmed BH warm resets followed by one accepted SS.Disabled. After QMP moves the stick to 8.1, the USB 2.0 I/O checks must follow the move. |
| x29hd1 | The same, with one refusal before the accepted request and a separate retry tick. |
| x29hd3 | Working SS I/O and three confirmed BH warm resets, then three refused SS.Disabled requests on separate ticks, with three driver refusal records, zero acceptances and no host migration. The host reads back the original SS write marker. |
| x29r1i | Three warm resets on root port 3, one host disable and the traced move to port 7, corroborated by the model counters and E9 fallback and enumeration records. I/O must follow the move. |
| x29r0i | The same persistent inactive fault and three warms with fallback disabled. Read the E9 give-up record and sample zero disables and moves. The batch keeps observing for 120 s. |
| x29ones | Prove root fallback and pre-fault I/O, then read positive all-ones PORTSC reads, zero writes and the timed E9 unreadable-port recovery. Require QMP confirmation of the removal and successful replug before the final I/O checks. |

For X29 the model trace and QMP counters serve the same role as on NT.
The 0xE9 core messages supply the driver pairing, refusal, fallback,
enumeration and recovery records in place of Tree output. COM1
reports the 9x FC checks and the drive letter in place of the NT
guest script's I/O checks. Pre-fault comparisons must precede the
switch. The final Bulk-Only marker is Lnn.BIN and the host compares
its SHA-256 against RAND.BIN after shutdown. Missing driver records,
missing readback after successful guest comparisons, unprovable I/O
ordering and SS.Disabled retries coalesced in a file sample yield RIG.
Save the CMD line, PCI, serial and debugcon files from every boot,
the leg traces and samples, result.json, check reports and wizard
screens. Raw serial includes installer, binding and WININIT evidence.

g241r10 on 98 SE. The model has no StoreJet on the command line (xHCI98
found that a USB device on the command line hangs SeaBIOS in SMM; a
hot-added UAS device also needs `attached` set). XG2D9.BAT places the test
package's `98-me` (before 0.1.5.0 `USBDRV\uas\98-me`) parent and IOS child files as 0.1.2.0 Setup
does (INF in the Windows INF folder, `rdcuas.sys` in `SYSTEM32\DRIVERS`,
`RDCUASIO.PDR` in `SYSTEM\IOSUBSYS`), asks the host to attach the StoreJet,
and E0STICK.BAT finds the drive by TESTDATA.BIN, writes and compares. The
host arms `x-stream-orphan-event=10:status:1:ring`; the guest then copies
XREAD1.BIN and XREAD2.BIN from the drive and compares each with the
medium's copy (FC), writes again, and runs the package's `RDCUTR32.EXE
/report` so the driver log ring (`tol.stream.halt`) comes back on COM1 as
`g241r10-report`. The judge is the same `judge_divergence` as on XP and
7; with the core of pkg3 the expected verdict is FIXED (`--expect
g241r10=FIXED`).

```
python tests/guests/x98sim/run_x98sim.py print --guest 98se --leg all
python tests/guests/x98sim/run_x98sim.py one --guest 98se --base <image> --cdrom <iso> --package <B3> --release-package <matching-release> --storage-9x <published-storage-files> --e0cm <exe> --work <work> --port <N> --qemu <G1-qemu> --flavour qemu --legs x29hub
```

The lane's s98-leg wrapper verifies the archive, both packages, model, media
and storage inputs before each queued leg. Its VerifyOnly mode checks
those inputs without creating a run directory or starting QEMU.
