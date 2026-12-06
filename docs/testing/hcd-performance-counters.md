# Record 0247 readings: HCD performance counters in the UAS speed kit

Design record 0247 adds off-by-default counters to `rdcuxhci.sys`. This
record holds the readings. Each reading is an emulator reading and was taken
once. The emulator is QEMU's `qemu-xhci` controller, which reports Intel
`8086:02ED`, with an emulated StoreJet UAS drive on root port 2. QEMU ran with
software emulation (TCG). There was 1 vCPU and 256 MB of RAM (512 MB on XP).
Every 98 SE and ME reading ran on the same emulator host as the readings it
is compared with. An emulator ratio is not a hardware speed.

The sections up to "XP" hold the readings of the first revision. The
second revision is read in "Second revision": the counters off add
only the plain reads and tests listed below, only bulk pieces are timed, a failed publication is
retried, and the snapshot append carries a marker word.

## What was read

- The package was the 0.1.3.0 download with the kit's files swapped in: the
  x86 `rdcuxhci.sys` with the counters, the USB Tree, and the
  function-driver UAS and storage images. Its SHA-256 is `0e379171`; the
  controller driver is `0553099e`. The kit's controller driver and Tree are
  built with the version resource 0.1.3.0. The installer refuses a driver
  whose file version is not the package's ("A driver is from another
  release"). Built at the branch's 0.1.4.0, the driver installed nothing on
  98 SE or ME. The source is the same; the two builds differ in the version
  fields and the build time stamps only. These readings ran the
  0.1.3.0-stamped drivers: an installation of the 0.1.4.0 package with
  these drivers was not read.
- Only the x86 controller driver and `RDCUTR32.EXE` were read. The amd64
  `rdcuxhci.sys` and `RDCUTR64.EXE` were built and their imports checked;
  no guest has read them.
- The guest test program runs the load, then prints the counters the drivers
  publish. It prints the values of `Services\RdcUsb\UasPerf\Uas`, of
  `\Storage`, and of each controller driver key that holds `HcdPerfSeq`. On
  98 SE and ME it searches `Services\Class\USB\000n`; on NT it searches
  `Control\Class\{36FC9E60-...}\000n`. After that it runs the package's
  `RDCUTR32.EXE /report` and prints the report line by line.
- The counters were switched on with `RdcUsbUasPerf=1` in `Services\RdcUsb`,
  written before the controller's first start. The off readings leave the
  value absent.
- Each run writes, reads back and compares a file twice: once through the
  file cache ("buf") and once with the cache bypassed ("nb"). The nb figures
  below are the drive's.

## Readings

| System | Counters | Load | Runs passed | Errors / compare differences | nb MB/s write / read |
|---|---|---|---|---|---|
| 98 SE | on | 400 MB x 3 | 6 of 6 | 0 / 0 | 8.97/10.46, 9.75/10.87, 9.79/11.21 |
| 98 SE | off | 400 MB x 3 | 6 of 6 | 0 / 0 | 10.93/12.37, 12.32/13.85, 10.77/12.57 |
| 98 SE | on | 200 MB x 2 | 4 of 4 | 0 / 0 | 7.11/8.54, 6.78/8.71 |
| ME | on | 400 MB x 3 | 6 of 6 | 0 / 0 | 9.15/13.30, 13.06/14.30, 11.77/12.61 |
| ME | off | 200 MB x 2 | 4 of 4 | 0 / 0 | 11.30/12.48, 11.15/12.44 |

These are compared with the function-driver UAS readings (record 0095 in
rdc-usb-function-drivers), which used the same rig, emulator host and load
of 400 MB x 3 with the 0.1.3.0 controller driver:

| System | Package | nb MB/s write / read |
|---|---|---|
| 98 SE | 0.1.3.0 drivers | 8.12/10.54, 8.35/9.10, 7.33/9.37 |
| 98 SE | UAS counters off | 9.76/11.17, 9.80/10.91, 8.45/10.06 |
| 98 SE | UAS counters on | 8.45/10.30, 7.82/8.51, 8.29/9.81 |
| ME | 0.1.3.0 drivers | 13.45/14.05, 11.92/12.72, 11.69/12.87 |
| ME | UAS counters off | 11.28/13.79, 8.49/11.49, 10.80/12.34 |
| ME | UAS counters on | 11.16/11.97, 9.54/9.29, 10.32/11.74 |

What the readings show, and what they do not:

- On 98 SE, the observed throughput with the counters on was about one
  sixth lower. The 400 MB means are 9.50 MB/s write and 10.85 MB/s read with the
  counters on, against 11.34 and 12.93 with them off, and the ranges do not
  overlap. The UAS driver's counters were switched on and off by the same
  value, so this is the difference of both together, not of the controller's
  counters alone. Each measured piece also takes two processor time stamps.
- On ME the spread between runs is wider than any difference: one write
  with the counters on (9.15 MB/s) is below all three 0.1.3.0 writes (11.69
  to 13.45 MB/s), and the other two are within them. These readings show
  neither a difference from the counters on ME nor its absence; ME is
  inconclusive.
- With the counters off, 98 SE was the fastest of all its readings. Three
  runs each do not show how much the off path costs; what it does rests on
  the source (design record 0247, section 3). With the counters off it
  makes only plain reads of the start's switch (PerfEnabled): two per piece
  (submit, completion); one per transfer at allocation (io.c:848, and the
  test of whether to measure at io.c:712); up to two more per bounced piece
  (io.c:1423 at submission, io.c:1010 and 999 at the copy-out); one when a
  bounce is refused (io.c:1404); and one per worker pass (ctl.c:4843). It
  also tests the stamp pointers for NULL, and hcdUxEnd takes one extra
  argument. Per controller start it reads RdcUsbUasPerf (up to two
  queries) and makes one registry open and query in hcdPerfClearSeq, which
  writes only to clear a nonzero HcdPerfSeq (the query runs only if the
  open succeeds). It also reads PerfEnabled once at each controller stop
  and once per snapshot request. Per piece it takes no lock, interlocked
  operation, time stamp or call.
- In the second revision's 98 SE jobs the comparison steps after the
  load (the last markers, compare-back r15 and compare-to r16) are
  unverified. The six load results and the Tree output stand.
- The kit's load helper (the kit's copy of uasload.c, not the repo's
  tests/guests/stress copy): the r15 and r16 runs used the old
  UASLOAD.EXE (fa988661), which dumps a controller key's counter lines on
  the version value alone. The edited source in the kit's scratch folder,
  which prints them only when `HcdPerfSeq` is nonzero, is for the next
  kit and was not used in these runs. An on-to-off restart is unread:
  after such a restart the old lines stay in the key with `HcdPerfSeq` set
  to 0, and no run read that case.
- Each job reported a failure, but no run failed: every load program exited
  0, with no error and no compare difference. The failures came from the
  steps around the load. On 98 SE the step after the load (the rig's copy
  back and compare) outlived the host's time limit while the guest was
  still active. On ME there was an error box outside every run, before the
  first run, and on one 98 SE off reading too. Both patterns are in the
  comparison readings as well.
- One ME attempt stopped before the package was installed, at the base
  set-up boot, which did not switch off. It was repeated (the ME 400 MB
  reading).

## Counters

- 98 SE, counters on: the value `HcdPerfVersion=1` was present, with
  `HcdPerfSeq` and `HcdPerfLine01` to `HcdPerfLine24`, all in
  `Services\Class\USB\0000`. That is the controller's driver key on 98 SE
  and ME.
  - The interrupt was the line interrupt.
  - The moderation interval was 160 x 250 ns, the same when requested,
    programmed and read back.
  - Every bulk URB took one chunk.
  - There were no bounce pieces, no bytes copied either way and no refusals.
    Staging bytes were 0.
  - The piece service time was 435035 pieces with a mean of 1470.6 us.
  - Nothing was discarded and no interval crossed processors.
- ME, counters on: the same values were present. The piece service time
  reads "TSC counts" in `HcdPerfLine20`, and the Tree reads "the clock's rate
  unknown". The cause is older than this change: on ME the Tree's transfer
  size section says "under 1 s or no clock, so times are not converted" for
  the core's own intervals too. The driver gets no clock rate from the ME
  system time. The counts are still recorded. The kit's text says so.
- Counters off: on 98 SE `UasPerf\Uas` was absent, no controller key held
  any `HcdPerf` value, and the Tree printed "HCD performance counters are
  off (RdcUsbUasPerf absent or 0)." The ME off reading ran with the test
  program from before the Tree report was added to it, so it shows the
  registry only: no `HcdPerf` value and no `UasPerf\Uas`.
- The values of `UasPerf\Uas` (Line01 to Line36) were present with the
  counters on. `UasPerf\Storage` was absent in every reading. The storage
  driver is not on the path of a drive the UAS driver serves.
- The Tree report (exit 0 each time) still decodes the HCD region after the
  appended words:
  - the PORTSC table of eight ports, with port 2 connected at speed 4;
  - the slot table (slot 1, port 2, SuperSpeed);
  - the root-port records (port 2 Bound, slot 1, speed ID 4, SuperSpeed);
  - the controller counters (435057 transfers submitted and completed);
  - the new "HCD performance counters (since controller start)" section.
- The test program reads `HcdPerfSeq` once, before it lists the lines, and
  not again after them. The dumps show that the driver published; they do
  not prove that every line of a dump came from one publication.
- The test program cuts each printed value at 150 characters. That cut
  shortens `HcdPerfLine20` in the readings, but the registry value is whole.

## XP

The NT leg is Windows XP SP3 under the same software emulation. The first
attempts stopped in the rig, before the package ran:

- the accelerator check expected a hardware accelerator at the set-up boot;
- a Found New Hardware balloon stayed up past the desktop check;
- the Found New Hardware wizard for the UAS drive went unanswered, because
  a desktop icon's label shared the caption's text row;
- a clipped clock was not taken as part of the desktop.

The rig was fixed for each. The rig also wrote its registry values only
after an installer exit of 0. The XP installer exits with 3 (installed,
restart wanted), so the first XP reading that passed ran with the counters
off. That reading serves as the off reading. The values are now written after
exit 3 too.

| Counters | Load | Runs passed | Errors / compare differences | nb MB/s write / read |
|---|---|---|---|---|
| off | 100 MB x 1 | 2 of 2 | 0 / 0 | 19.17/29.25 |
| on | 100 MB x 1 | 2 of 2 | 0 / 0 | 20.36/33.27 |

Both jobs passed, and the guest switched off after each.

- With the counters on, the controller's driver key under
  `Control\Class\{36FC9E60-...}\0000` held `HcdPerfVersion=1`,
  `HcdPerfSeq` and `HcdPerfLine01` to `HcdPerfLine24`.
  - The interrupt was the line interrupt.
  - The moderation interval was 160 x 250 ns, the same when requested,
    programmed and read back.
  - 328 bulk URBs took 3 to 8 chunks each, and 328 URBs were over 256 KiB.
  - There were no bounce pieces.
  - The piece service time was 15281 pieces with a mean of 2622.3 us.
  - The chunk gap and ring-empty intervals were 1784, each with a mean of
    203 us.
- With the counters off, there was no `HcdPerf` value, and the Tree printed
  the off line.
- In both XP readings the Tree printed the port table, the slot and the
  bound root port 2 at SuperSpeed.
- `UasPerf\Uas` was absent on XP: the UAS driver's counters in this kit are
  not published there.

## Second revision

The package was built as before, from the first revision's package with
the controller driver and the Tree replaced, again stamped 0.1.3.0: package
`cfacd41d`, `rdcuxhci.sys` `7acbb8da`, `RDCUTR32.EXE` `aa97efdd`,
`RDCUTR64.EXE` `ed34849b` (not read). The function-driver files are the
first revision's. The package's INFs are the 0.1.3.0 ones, so they do not
write `RdcUsbUasPerf`; the counters were switched on in `Services\RdcUsb`
as before, and the INF value is checked on the host only. The drivers were
built before the branch took the later 0.1.4.0 changes, whose driver part
(a mode 4 start note in the controller, `rdcu_hcd_msg4.c`) does not touch
the counters' code.

| System | Counters | Load | Runs passed | Errors / compare differences | nb MB/s write / read |
|---|---|---|---|---|---|
| 98 SE | on | 400 MB x 3 | 6 of 6 | 0 / 0 | 9.51/10.89, 6.60/7.35, 8.77/9.48 |
| 98 SE | off | 400 MB x 3 | 6 of 6 | 0 / 0 | 12.07/13.82, 7.89/9.82, 11.42/13.93 |
| XP | on | 100 MB x 1 | 2 of 2 | 0 / 0 | 19.36/27.84 |

- The two 98 SE readings ran at the same time on the same emulator host,
  so they shared its processors; both are slower and more spread than the
  first revision's. The on reading is again the slower: by about a fifth
  (write) and a quarter (read) on average; the second run of each is the
  slowest, and the ranges overlap.
  As before, the UAS driver's counters were on in the on reading too.
- Every load program exited 0. Both 98 SE jobs failed only because the
  step after the load outlived the host's time limit, the pattern above.
  The XP job passed and the guest switched off.
- 98 SE, counters on: `HcdPerfSeq`, `HcdPerfVersion=1` and the 24 lines
  were present after each run. `HcdPerfLine19` reads "Core staging
  bytes=0" with no header-copy fields. `HcdPerfLine20` reads "Bulk piece
  service (submission to completion callback)" and says the interval
  includes the device's time to answer: 449497 pieces after the third run,
  mean 1617 us, longest 112106 us. No bounce pieces, no refusals, nothing
  discarded or crossed. The Tree decoded the append (its marker word
  matched) and printed the same figures as "Bulk piece service" and "Core
  staging bytes 0".
- 98 SE, counters off: no `HcdPerf` value in any controller key, and the
  Tree printed the off line after each run.
- XP, counters on: the same lines in `Control\Class\{36FC9E60-...}\0000`;
  15281 bulk pieces, mean 2828 us, as many pieces as in the first
  revision's XP reading, which measured interrupt pieces too: no interrupt
  pipe carried traffic on that path. The Tree printed the same section.

## Host checks

- Second revision: `test_hcdperf` passed 153 checks, `test_snap` 41
  and `test_xhci_work` 69 (x86) and 157 (amd64), all with 0 failures. Each
  new check fails on an altered copy of the code it guards: the stamp back
  in the transfer record, a per-packet test back in the isochronous copy,
  the stamp room for every transfer or for interrupt ones, the publication
  spent before it is written, no retry spacing, an outstanding piece
  holding the idle publication back, a failed sequence write taken as
  written, a stale sequence not cleared at an off start, interrupt pieces
  timed, the longest line cut, the service count wrapping, the header-copy
  label back, the marker word missing, and the stop's publication not
  gated. The Tree's selftests passed and fail with the old formatter or
  without the marker check. The x86 and amd64 drivers build, their imports
  are those of the first revision (76 and 68), and the settings check
  finds `RdcUsbUasPerf` written by all three INFs.
- First revision: `test_hcdperf` passed 131 checks and `test_snap` 37, both with 0 failures.
- The whole host runner found that `test_xhci_work` no longer built,
  because `hcdUxEnd` had gained the stamp parameter. The test's stand-ins
  were updated: a stamped end is accounted once under the transfer lock,
  and an end without a stamp is not accounted. `test_xhci_work` then passed
  69 checks (x86), 157 (amd64) and 153 (amd64, free work items), all with 0
  failures.
