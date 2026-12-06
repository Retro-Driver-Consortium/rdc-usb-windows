# 0247 - Controller-side performance counters for the UAS speed kit

**State.** Written for the maintainers' decision "Add now, one kit": the UAS
speed test kit must show what happens inside the xHCI driver, rdcuxhci.sys,
so that one run on the laptop gives the whole picture. Design record 0095 of
rdc-usb-function-drivers counts the class side and prints "hcd-split n/a" for
this part; this record closes it.

## 1. What the driver already measures

Read in source before any code (rdcu_hcd_*.c, the core's src/xhci):

- Transfer-size readings, XHCI_XSTAT (core task 36.21): data URBs by length,
  chunks per URB, the gap from a chunk's retirement to the next publication,
  the interval the ring stood empty, the publication's and the completion
  pass's processor time, the next chunk's mapping time. The USB Tree report
  prints them ("transfer size" section).
- Stage 2 and 3 counters (XHCI_XPIPE_STATS, tasks 36.24 and 36.25): URBs with
  two TDs at once, TDs per URB, TDs of 256/257/512/513 TRBs.
- The interrupt mode (IntrMode, IntrDelivery, IntrReason, the MSI words) and
  the moderation interval (ImodRequested, ImodInterval, ImodReadback), both
  in the Tree report's controller section.

## 2. What is missing

- Bounce pieces. A piece that cannot be mapped goes by a block below 4 GB
  (hcdUxBounceWork in rdcu_hcd_io.c) and its bytes are copied in (OUT) or out
  (IN) in a byte-at-a-time loop. HCD_CONTROLLER.UxBounced counts the pieces
  but nothing reports it, and the bytes are not counted.
- Piece service time from submission to the core to the HCD completion
  callback. XSTAT's retirement-to-publication interval covers a different
  part of the path.
- A form a user can send without the Tree: values in the registry.

## 3. What is added

An HCD-side block, HCD_PERF, in HCD_CONTROLLER, zeroed at the controller's
start, of ULONG counters only. The shipped driver defaults to off. When
off, the HCD instrumentation does no counting, stamping, clock reads,
locking, interlocked updates or registry publication. The transfer record
and its allocation are the same size as without the counters (a measured
bulk transfer gets the room for its one time stamp after its page list,
only when the counters are on), and the isochronous copy-out loop is
unchanged (the bytes are summed by a separate pass, only when on). What the
off path still does is this, all plain reads of the start's switch
(PerfEnabled): two per piece (one at submission, one at completion); one
per transfer at allocation (io.c:848, and the test of whether to measure
at io.c:712); up to two more per bounced piece (io.c:1423 at submission,
io.c:1010 and 999 at the copy-out); one when a bounce is refused
(io.c:1404); and one per worker pass (ctl.c:4843). It also tests the stamp
pointers for NULL, and hcdUxEnd takes one extra argument. Once per
controller start it reads RdcUsbUasPerf (up to two queries) and makes one
registry open and query in hcdPerfClearSeq (the query only if the open
succeeds), which writes HcdPerfSeq 0 only when it found a nonzero one. It
also reads PerfEnabled once at each controller stop (ctl.c:5767) and once
per snapshot request (door.c:2017). It takes no lock, no interlocked operation, no
time stamp and makes no call per piece. That remaining work is accepted.
The controller start resets the counters, including UxBounced. Existing
core instrumentation operates independently. No core change; no new import.

1. Bounce: pieces (the existing UxBounced is kept), bytes copied in, bytes
   copied out, pieces refused for want of a block.
2. Bulk piece service time: for each piece on a bulk pipe, measure from
   submission to the core to the HCD completion callback. Interrupt,
   control and isochronous pieces are not measured: an interrupt IN waits
   for the device (a keyboard, a touchpad, a hub's status) and would swamp
   the figure. The interval includes the device's time to answer (a bulk
   IN that waits for data, such as a network adapter's receive, counts its
   wait), the core's chunks, the doorbell, controller time and
   interrupt/DPC delay. The core hides the doorbell and Transfer Event
   edges from the HCD. The figure is controller-wide: every bulk device on
   the controller is in it. Record count, Lo/Hi sum and maximum, using
   XSTAT's same-processor rule; the count stops at 0xFFFFFFFF and the sum
   and maximum stop with it, so the mean stays true. Count crossed
   processors and discarded intervals separately. A submit refused by the
   core has no completion interval. Each measured piece takes two
   processor time stamps (CPUID before RDTSC); under hardware
   virtualization each CPUID is a VM exit, part of the cost of switching
   the counters on.
3. Bulk URBs by TD count and by size are read from XSTAT and XPIPE at
   publication; nothing is counted twice.
4. The interrupt mode actually in use and the moderation interval requested,
   programmed and read back are copied from the existing fields at
   publication.
5. Staging: the core's staging-copy byte total, read under the staging
   lock. The buffer window service maps addresses for the core, which
   performs the copies; a mapped window does not prove a copy, and direct
   copies use no window. Staging copy-operation counts are unavailable: the
   core performs the copies and exposes only their byte total. The HCD's
   own header copy helper, HcdStageCopyHead, has no caller in this
   revision, so it is not counted and no line or Tree field shows it.

Simple counts on lock-free paths use interlocked increments. Byte sums
use the controller lock. The completion callback records the service
interval under its existing transfer lock, and each edge takes one stamp
with no lock held. A reader takes the controller lock and then the transfer
lock to copy the pairs and the interval group. The controller thread samples
measured bulk activity on its existing 100 ms work pass; it does not count
pieces outstanding. The last write and idle state belong to that thread
until stop joins it. The publisher's report (about 1.1 KB: the report
structure, a 224-byte text line and its 448-byte wide copy) is on that
thread's stack.

## 4. How it is shown

- Registry, for a user without the Tree: ASCII lines Line01 to Line24 and
  Seq, Version, in the controller's driver key (the devnode's driver key
  under Control\Class, found with IoOpenDeviceRegistryKey with
  PLUGPLAY_REGKEY_DRIVER, the call the driver already makes), as
  REG_SZ values named HcdPerfLine01 and so on. A reader accepts the lines
  only when HcdPerfSeq is the same nonzero DWORD before and after the read.
  The writer sets it to zero before changing any lines and commits a new
  nonzero value after all 24 succeed. HcdPerfVersion is a DWORD.
  The class drivers' kit writes
  HKLM\System\CurrentControlSet\Services\RdcUsb\UasPerf\Uas and \Storage;
  the controller driver may not add ZwCreateKey or ZwOpenKey to its x86 import
  list (it loads on Windows 95, 98 and NT 3.1 to 4.0 under rdc-winwdm), so it
  cannot create UasPerf\Hcd; it writes values on a key it can already
  open. Question for the maintainers: add ZwCreateKey to the x86 list (it is
  exported by every system the driver loads on) for the subkey UasPerf\Hcd;
  until answered, the driver key is used.
- Publication is PASSIVE_LEVEL only, from the controller thread's pass, at
  most once in five seconds while bulk pieces are measured, once when two
  seconds have passed with none submitted or completed (whatever is still
  outstanding: a bulk IN may stay pending for a long time), and at stop. A
  publication is spent only when its last write, the new HcdPerfSeq,
  succeeded; a failed open or write leaves it due, and it is tried again
  no sooner than one second later (at stop, once).
- RdcUsbUasPerf is read like the driver's other values: the machine-wide
  RdcUsb Services key first, then the controller's driver key. The INFs
  write 0 in the driver key (AGENTS.md: every value a driver reads is
  written by its installation file); the kit's perf-on.reg sets a nonzero
  DWORD in the RdcUsb Services key, which overrides it. Set it before
  controller start; the driver reads it once at start. The value is a
  REG_DWORD, or a REG_BINARY of four bytes (the Windows 95 INF writes the
  binary form); a nonzero one turns the counters on. Absent, zero or a
  value of any other type, or a REG_BINARY of other than four bytes, leaves
  them off.
- At a start with the counters off, a nonzero HcdPerfSeq left on the
  driver key by an earlier start is set to 0, so a reader no longer takes
  the old lines as a report. The lines themselves stay; nothing else is
  written while off, and nothing at all when HcdPerfSeq is absent or 0.
- The USB Tree report gets the new block in the controller section: the HCD
  region header grows by appended words (the snapshot rule: append, never
  reorder). The Windows door adjusts the port and counter offsets and
  delegates the existing words to the core unchanged. The HCD region
  retains its version and uses its advertised header size to locate the
  appendage; the append's word 7 is a fixed marker (HCD_PERF_SNAP_MAGIC),
  written on and off, and words 8 and 9 are reserved, 0. The Tree takes the
  append only when the header is long enough and the marker matches, so a
  later core header that grows past the append's place is not read as
  counters. The Tree says "not in this driver" otherwise.
  When the enabled word is zero, the Tree prints one off line in place of
  the readings.

## 5. Tests

Host tests that fail on the old code: the pure part (the line formatter, the
bucket mapping, the interval arithmetic, the publication cadence) lives in
rdcu_hcdperf.h and is read by tests/host/test_hcdperf.c, with altered copies;
test_snap checks the Windows append and its offsets around the core's
layout. The Tree's -selftest-hcdperf decodes a canned header. Import check
on every floor, check-text and check-lists.
The emulator readings on Windows 98 SE, Windows ME and Windows XP are in
docs/testing/hcd-performance-counters.md. They ran the x86 driver and Tree
only; the amd64 driver and Tree are built and import-checked, not read in
a guest.

## 6. xHCI98

Read-only: xHCI98's own sources (src/hcd*.c, hcd.h) hold no bounce block (a
search for it finds only port debounce), so a bounce count has no xHCI98
counterpart; it reads and logs a moderation interval (hcd_ctl.c, hcd_door.c,
hcd_log.c), which this driver already reports. Nothing here changes
behaviour. The byte-at-a-time loop in the bounce copy is a candidate cause
of a slow bounce path; it is noted for a separate record, not changed here.
xHCI98's connection manager publishes its status values the same way the
publisher here now does: a value is marked written only after its
ZwSetValueKey succeeded, and a failed write is deferred and retried
(src/cm/cm_statos.c). xHCI98's own XSTAT interval count (XhciXstatAddTime,
src/xhci_xstat.c) still wraps at 2^32 samples; the core's copy is not
changed here.
