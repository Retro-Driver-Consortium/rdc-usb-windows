# x98sim rig gaps closed: StoreJet replug, XL.12 interior Stop, X28.4 cold control

Testing record 0219. Three x98sim legs read "not read" because of the rig,
not the product. This record says what each gap was, what was changed, and
what each leg reads now. Every result is a single emulator reading.

## Inputs

| Input | Value |
|---|---|
| Rig tree | branch wt/x98gaps, heads named per leg below |
| Package (XP and 7 x64 legs) | the x98sim pkg3 package, PACKAGE.TXT `ecf0da936fa523cc480c11a37d32ef9175e9d2638f84b092a85d314871d8e312` |
| QEMU (StoreJet and XL.12 legs) | rdc-models `0bfe619`, qemu-system-x86_64.exe `a7350efd4503df9e678a560e55448913dac3839126767470a84c8ecb1e78efde` |
| QEMU (XL.12 refusal trace) | branch wt/x98gaps-xl12 `9a6e988`, qemu-system-x86_64.exe `d2544d4c82ff08a468ca500761ad7b643bf4daacc20e108bc1f22672da182367` |
| QEMU (X28.4) | usb4-emu-patch `6535690`, qemu-system-x86_64.exe `9463e28f32ff198abc7a9dc27a87d697303784795e46439a03a86e13f18633f1` |
| X28 near package | built from the 0.1.2.0 tree with core `b67d9ff9910302b4e921f590fb46cbee66e1b5b2`, x86 QEMU flavour, 0 warnings; rdcucm.sys `9253445bbbde7438f6319f0338badd7562fabe2998f8b2fbf49af097d90c70ad`, rdcunet.sys `a712b29878e1d5b6945dd0f1bf438fa828fa0eeb3c46e1d0bfbf35c244239533` |
| Alpine far end | alpine-standard-3.24.2-x86_64.iso `20c026e3a788bfb75fc8b50a54bcc12aee85e3c75909740bba6a6f4563d63296`, the official checksum |

## Windows guests under the guarded Run box

The guarded Run shortcut (record 0166) withholds keys on a screen it has no
template for. The x98sim guests need three changes before any leg starts:

- The XP base shows a Found New Hardware balloon whose text changes, and the
  7 x64 base shows Action Center or driver balloons. Their desktops now match
  on the wallpaper and taskbar only, the balloon area left out (screens.py
  templates `desktop-xp-x98a`, `desktop-xp-x98b`, `desktop-7-x98`; the two XP
  ones are the same regions seen with and without the balloon's frames). The
  masked templates count only while the X98Sim runner has set
  `screens.X98SIM_DESKTOPS`, so other rigs keep their exact templates. A small
  foreground window wholly inside a masked region would not be seen; the
  x98sim legs start from an idle desktop.
- Drive D: on these guests is an empty CD drive. The old rig only got past its
  error dialog by closing it blind. The X98Sim runner now tries the stick
  letter E: first (run_e0.py `letters`, run_x98sim.py).
- The 7 x64 flow then stops at the Start-search window, which has no template
  for this base. The 7 x64 rows are not read; see below.

## StoreJet replug (X26.6 g266abt, g266can)

Gap. The r7 readings reported "xsj DEVICE_DELETED was not received". The model
did raise the event: the unplug action finished in 13 ms with its event seen.
The rig recorded a bare `replug` request marker, with no `ok` field, before it
acted, and `storejet_last_action()` took that marker as the latest action, so
the replug was refused before QEMU was asked. The old selftest called the
action directly and never produced the marker. It is a rig bug.

Change. `storejet_last_action()` ignores events with no `ok` field. Three
selftest cases cover the marker, a failed unplug and a completed replug.
Head `6d9cad274`.

Reading. XP, box 2, g266abt: unplug ok, replug ok, the drive back with
working write and read before the arm, the fault armed at data command 104
and delivered to commands 104 and 105 ("inject delay" lines in the QEMU
log), the leg ran to its end. XP g266can on this machine: replug ok,
arm ok, CHECK CONDITION with the data Stop Endpoint held. The leg verdicts:

- g266abt XP: RIG, "no isolated second timeout after delivery of the first
  ABORT TASK response". Two timeouts (61 s and 71 s) and two answered aborts
  are recorded, and the FastReset did not run. In the trace the first abort
  response reaches the guest, then a different command (tag 0x1c) completes
  normally on stream 28, and only then does the delayed command 105 (tag 0x1d)
  start and later time out. The judge's isolation predicate rejects that
  intervening progress (x98sim_check_g2.py fast_abort_window), and with
  progress between the timeouts the product not running FastReset may be
  correct. The reading cannot tell. Not read: it needs a workload with nothing
  else completing between the two delayed commands. Delaying the second command
  by a timed re-arm was tried and removed; it did not change the trace.
- g266can XP: the guest stopped making progress after the held Stop Endpoint,
  the controller reset (trace line `usb_xhci_reset`) and the re-enumeration
  that followed. Five register samples show vCPU 0 at CPL 0 with HLT=0 and the
  same EIP `F78D92AA`, vCPU 1 halted. That is not the rig's FREEZE rule (every
  vCPU running), so the rig kept waiting and the job had to be cancelled after
  more than 90 minutes. Not read. It looks like a product hang and needs a
  driver-side diagnosis; the evidence is kept (serial, debug console, trace,
  register samples).
- g266abt and g266can on 7 x64: not read (Start-search gate above).

xHCI98: not applicable. xHCI98 has no x98sim rig and no counterpart to the
replug state machine.

## XL.12 interior Stop

Gap. "No interior Stop was counted after arm": the switch armed, the counter
stayed at 0, and the trace was empty. A model trace
(`usb_xhci_iso_stop_skip`, branch wt/x98gaps-xl12) now names why the model
falls back to the stock Stop Endpoint. With the leg also tracing Stop
Endpoint and endpoint state, two XP readings (box 2) show the guest does
issue Stop Endpoint on the audio endpoint (slot 1, endpoint 2, running to
stopped, then disabled) and the model refuses every one with "fewer than k
TRBs queued, TRB count 0": the ring holds no valid TRB at the moment of the
Stop. That held with a graceful player stop (12 refusals) and with the first
player process ended mid-play (8 refusals). The process end is a WMI
terminate of the player's own cscript; the reading does not prove it took
effect, and the script now exits with a fixture error if it did not.

Result. Not read. The interior Stop needs at least two live Isoch TDs queued
at the Stop Endpoint. The driver's cancel and abort path (core
xhci_xferio.c HcdIoPipeCancelAll, xhci_cfgctl.c hcdCfgQuiesce and
hcdCfgAbortPaused) marks and retires the TDs before the Stop, so a stream
stop does not provide them. Which guest action does is a driver question that
was not answered. xHCI98: its counterpart is XhciXferQueueStopped
(xhci_xfer.c:1624); the earlier G3 plan records its isochronous groups as
excluded, and no xHCI98 reading of an interior isochronous Stop exists.

## X28.4 cold control

Gap. "No decoded UUID Request reached the client without a peer". The XP
base, Alpine ISO, package and QEMU of the earlier rig were gone and were
rebuilt (inputs above). The cached case passes on them (three driver starts,
generations increasing).

Cause. In the cold run the far Alpine Linux runtime-suspends its idle host
about 24 s after boot (dmesg "suspending switch", "control channel stopped").
The emulated host raises no wake signal for a later cable plug, so the far
hot plug event is resent 1186 times and never acknowledged, and the far end
never sends its UUID Request. It is a model gap, not a product bug.

Change. The rig writes `on` to the far host's power control, reads it back and
stops the case if it is not `on`, before loading the module (far_linux.py
`KEEP_AWAKE`, far-keepawake.log). The model still raises no wake signal; that
is recorded for 0.1.3.0.

Reading. XP SP3 x86 with the far Alpine, X28.4 cold, after the change: the near
client decodes the far UUID Requests (`cm.icm.xd.nopeer.type` 0x020C for
sequence numbers 0 to 3, repeated, and `cm.icm.xd.nopeer.ask`), no
`cm.icm.xd.nopeer.uuid` record, no remote UUID in the Linux log. The judge
needed `cm.icm.xd.nopeer.uuids`, but the core dumps the ICM counters only beside
a record's end (tbt_icm.c tbtIcmXdLogCounters) and a cold peer has no record.
The first guest reply logs `cm.icm.xd.nopeer.uuid` (tbt_icm.c NoPeerUuid), so
with a complete debug console its absence is zero replies. The judge now needs,
without the counter, a complete observation window, no console loss and no
`cm.icm.xd.nopeer.uuid` in either capture (a reply during cleanup is a FAIL).
The saved evidence rejudges PASS.
xHCI98 has the same counter dump and first-reply log (tbt_icm.c:3024, 3977).

## Not read

- X26.6 g266abt and g266can on 7 x64 (Start-search and consent templates).
- X26.6 g266abt on XP (one command in flight needed); g266can on XP (guest
  stall after the held Stop and controller reset, a candidate product hang).
- XL.12 (the Stop arrives with an empty ring).
