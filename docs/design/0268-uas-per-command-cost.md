# 0268 - UAS per-command cost: the profile, the idle timer and the own-client map pump

**State.** Proposed. Issue 0079 (UAS throughput on Windows 98 SE and ME).
Companion record in rdc-usb-function-drivers: its record 0104 (the idle
watchdog timer). Builds on record 0263 (section 2, the map pump, withdrawn
before release) and record 0264 (the bulk URB timing). The pump of section
3 is off by default and is built for a real-machine reading only; whether
it ships is the maintainers' decision (section 8), so record 0263 section
2's withdrawal stands until they decide.

## 1. Why

On one real laptop (Windows 98 SE, Intel 400 Series LP xHCI on a shared
line interrupt, one SuperSpeed UAS drive, CrystalDiskMark sequential, a
single reading per build) release 0.1.8.0 gives about 147 MB/s and
xHCI98 3.6.0.0 about 207 MB/s on the same port and drive. Both run one
command in flight at 64,512 bytes, so the difference is per-command host
work: about 442 us per command for this stack against about 310 us.

### 1.1 Per-command profile

The profile is taken from readings already on record, not from an
emulator: an emulator under TCG cannot show the cost of the 8254, the
interrupt path or the DMA grant on real hardware. Sources: the 0.1.7.0
instrumented UAS snapshot (record 0095 phases of the function drivers,
with the turn preamble split; TSC 2,302,710,436 Hz) and the bulk URB
timing reading of record 0264 (record 0263 section 9). Microseconds per
command, mean, counters on, all sizes (about 92 percent of the pieces were
63 KiB).

| Step | us | Owner |
|---|---|---|
| Status, data and command URB sends (submit-send) | 2.5 | function driver |
| Command IU send to status IRP: device, interrupt, event, bus driver DPC; it includes the command IU's map wait behind the data URB's map-done DPC, estimated at 31 | about 245 | device, controller, bus driver |
| Status IRP to the adapter's retire and the engine (irp-dpc share, dpc-engine, h) | about 6 | function driver |
| Turn preamble of the inline turn (d), of which the watchdog timer set | 51.5, of which 50.4 | function driver (KeSetTimer) |
| Read copy into the IOS buffer (s; 8.1 per read piece) | 3.7 | function driver |
| IOS turn: our callback to the next IOP's acceptance (ios-turn); the end of our inline turn, with its timer cancel, runs inside it | 75.5 | IOS, VFAT, the benchmark; partly ours |
| Request to the first take (in), of which the DPC turn's timer set | 28.2, of which 26.3 | function driver (KeSetTimer) |
| IOP to submit (p) | 6.1 | function driver |

x (submit to engine completion) is 265 us and completion-to-next-submit
177 us, together 442 us, which is 147 MB/s at 64,512 bytes. The timer set
was taken on every one of the 110,739 inline and 110,656 DPC turns: 116,169
and 60,621 TSC ticks on average, 50.4 and 26.3 us. The cancel was not
timed. Record 0089 section 18.6 of the function drivers, shipped in
0.1.8.0 after this reading, stopped re-arming a timer that is already
early enough; the code still sets the timer twice and cancels it once per
command with one command in flight (record 0104 section 2). xHCI98's UAS
driver arms no timer per command or per turn (a 1 s tick per function).

### 1.2 Ranking

| Rank | Item | Estimated gain per command | Where |
|---|---|---|---|
| 1 | Watchdog timer programming on the per-command path (two sets, one cancel) | 60 to 100 us, extrapolated from the 0.1.7.0 reading | function drivers, record 0104 section 2 |
| 2 | Command IU map wait behind the data URB's map-done DPC | estimated 31 us; the pump that removed it measured about 5 percent (146 against 140 MB/s) | this record, section 3 |
| 3 | Read copy, adapter hop, IOP-to-submit | under 20 us together | not changed (record 0089 sections 13, 15 and 18.5) |
| 4 | IOS turn outside our code | not ours | not changed |

Rank 2 is a cost xHCI98 pays too: it maps one transfer at a time and posts
status, data and command IU in the same order. It is therefore not part of
the 147 against 207 MB/s difference; removing it could take this stack
past xHCI98's figure, not towards it. Rank 1 alone is expected to bring
the command from about 442 us towards 340 to 380 us (170 to 190 MB/s). The
real-machine reading of section 6 confirms or refutes each.

## 2. What changes and what stays

1. The function drivers' idle watchdog timer (their record 0104 section
   2): the default of every UAS and storage image, on every stack.
2. In the xHCI bus driver, the DMA map pump of record 0263 section 2
   (choice 1), only for bulk transfers of a device PDO whose client is
   this project's own UAS driver, and only when the setting
   `RdcUsbXhciUasMapPump` is nonzero (default 0, section 4). This is the
   "private path" for this project's own bus driver: it needs no new
   interface, because the bus driver already knows its own UAS client
   (`OwnClient`, set by the client's streams and transfer policy requests,
   `IOCTL_RDCU_STREAMS_EXT` and `IOCTL_RDCU_TRANSFER_POLICY`).
3. The normal path is the default and the fallback: with the setting 0
   (the default), on any other stack (Microsoft's, xHCI98's, other
   vendors', this project's EHCI driver, this xHCI driver of 0.1.8.0 or
   earlier), for any other client or class and for every non-bulk
   transfer, every URB is mapped one grant at a time with the released
   map-done DPC, exactly as released. The UAS driver sends every URB by
   `IoCallDriver` on every stack; nothing is bypassed.

A new private interface (a GUID with a submit routine) was considered and
not taken: its only effect would be the same per-transfer choice, at the
cost of a second send path in the client, a routine pointer's lifetime
across removal and an overloaded stack location field.

## 3. The own-client pump

### 3.1 Which transfers

A transfer is pump-eligible when, at the internal IOCTL dispatch, the
setting is on for the controller, the PDO's `OwnClient` is set, its
transport is UAS (`Xport.Transport == XHCI_XPORT_UAS`), and the URB is a
bulk transfer on a bulk pipe. The dispatch records it in the transfer
(`HCD_URB_XFER.PumpOk`), never changed afterwards. `OwnClient` is cleared
with the PDO's other client state when the device is removed (rdcu_hcd_pdo.c),
so a later client of the same PDO starts on the normal path.

### 3.2 The released path is kept for everything else

`hcdMapStart`, `hcdMapDoneDpc`, `hcdMapDpc`, `hcdMapExecute` and the drain
keep their released code for a queue head that is not pump-eligible. The
pump is a separate branch taken only when the entry removed from the
queue is pump-eligible:

- The pump-eligibility of the entry is copied into controller state
  (`MapGrantPump`) under `MapLock` when the entry is removed, before
  `AllocateAdapterChannel` is called. Neither the allocator nor the
  execution routine reads the transfer for it afterwards (the execution
  routine's handoff may complete and free it).
- `hcdMapExecute` treats a grant as inline (retired by the allocator) only
  when `MapGrantPump` is set and the grant is proven inline (on the
  allocating processor, inside the call, record 0263 section 2). In every
  other case it queues `MapDoneDpc` as released.
- After an inline retirement, the allocator takes the next entry in the
  same context only if it is pump-eligible, up to eight in one turn.
  Otherwise it clears `MapBusy` and returns, as the released
  `hcdMapDoneDpc` does before starting the next map, and starts the next
  entry, if any, through the released `MapDpc` continuation, so an
  ordinary transfer is never mapped inside a pump turn.
- Processor identity: on Windows 98 and ME a constant (one processor); on
  x86 NT 4.0 and later `KeGetCurrentProcessorNumber`; an unread version
  (a boot start) counts as NT 4.0 or later unless the host's registry path
  says NT 3.1 to 4.0; NT 3.x has no proof and takes the DPC path; on amd64
  the PCR. As in merge 2fa3e1167.
- Quarantine, drain, the stop's wait for `MapDpcsInFlight`, allocation
  failure and bounce keep their released rules; the pump branch counts a
  continuation before exposing any idle state to the drain.

With the setting 0 no transfer is pump-eligible, `MapGrantPump` is never
set and the code paths taken are the released ones. The released counters
keep their meanings (`MapsSynchronous`, `MapsDeferred`,
`PerfStages.MapsInline` counted as released); new counters
`PerfStages.PumpRetiredInline`, `PumpLoopStarts` and `PumpHandOffs` say
whether the pump acted.

### 3.3 IRQL and locks

As record 0263 section 2: `hcdMapStart` and `HcdDmaUxQueue` enter at
<= DISPATCH_LEVEL with no lock held, take `MapLock` for queue and grant
state, and call the allocator at DISPATCH_LEVEL with no spin lock held;
`hcdMapExecute` enters at DISPATCH_LEVEL with no caller lock; the DPCs
enter at DISPATCH_LEVEL with no lock. The dispatch reads `OwnClient` and
the setting without a lock (both are set before the client's first bulk
transfer; a stale read only chooses the released path).

## 4. The setting

`RdcUsbXhciUasMapPump`, a DWORD read once at controller start like
`RdcUsbUasPerf`: the machine-wide `Services\RdcUsb` value overrides the
driver key's. Absent or 0: off (the default); 1: the own-client pump on.
The xHCI INFs write 0 in the driver key; Setup's uninstall removes it with
the other machine-wide values; `docs/using/settings.md` documents it; the
registry settings audit lists it as registry-only (a test setting, not in
RDC USB Settings). Its wording is a draft for the maintainers.

## 5. Systems and version skew

The pump branch exists in the common xHCI image on every system (98 SE and
ME, 2000, XP, Server 2003, Vista and later; 95 and NT 3.x/4.0 under
rdc-winwdm), off by default. A UAS driver of 0.1.8.0 or earlier also sets
`OwnClient` (its streams requests), so with the setting on it is pumped
too; with the setting off nothing changes for any client. The function
drivers' change (record 0104) is independent of this bus driver's version.

## 6. How it is tested

Host tests (`tests/run-host-tests.ps1`): `test_hcdmap.c` restored from
merge 2fa3e1167 and extended so that, with the setting off or for an
ordinary head, every case keeps the released sequence (one grant, one
`MapDoneDpc`, the next map from that DPC); pump-after-pump continues
inline; pump-then-ordinary and ordinary-then-pump hand over by DPC; plus
the inline, deferred, early-DPC, budget, quarantine, allocation-failure
and drain permutations. A dispatch test checks the four eligibility
conditions. Mutants: pump with the setting off, pump a non-UAS or
non-own-client PDO, read the transfer after the allocator, continue into
an ordinary entry, count `MapsInline` from the pump.

Guest readings (emulator; integrity is a byte compare of a written file
read back; surprise removal is a QEMU device unplug during a copy; sleep
is standby and resume with the disk mounted), each on both paths (setting
off: normal path; setting on: own-client pump):

- Windows 98 SE and ME with the record 0104 UAS driver.
- Windows 2000 and XP with two processors, and XP x64.
- A foreign stack, normal path: Windows 98 SE with this project's EHCI
  driver and a high-speed UAS device (the pump does not exist there; the
  record 0104 timer is read).
- BOT storage and HID on the same controller during a UAS copy on 98 SE
  with the setting on: their released map counters unchanged.

Real machine (the P14s, single readings): the user test pack of issue
0079 with builds named in plain words: as released (0.1.8.0); idle timer;
idle timer with counters; idle timer with the pump on; idle timer with the
pump on and counters. CrystalDiskMark sequential read and write for each,
and Safely Remove after a long copy.

## 7. What is not proposed

Larger IOPs or more than one command in flight; copying into the caller's
buffer without the read copy; a completion callback in place of
`IoCompleteRequest`; transfer record and node caches (record 0263 sections
3 and 5, refuted as a cost by record 0264's reading); a new private
submission interface (section 2).

## 8. For the maintainers

Record 0263 section 2's pump was withdrawn for every transfer. This record
builds it again for this project's own UAS client only, off by default, for
a reading. Options after the P14s reading: (a) keep it off by default and
as a test setting (recommended unless the reading shows the pump takes the
rate past about 200 MB/s with no fault); (b) turn it on by default for the
own UAS client; (c) remove it again.
