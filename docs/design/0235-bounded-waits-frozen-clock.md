# 0235. Bounded Windows waits when the host clock stops

Windows 98 Second Edition guest diagnostics recorded a millisecond
sample that stopped advancing during a hang. A wait held by this
mechanism has yet to be observed in a guest. This record pairs with
rdc-usb-core record 0103.
[Host test record](../testing/0235-bounded-waits-frozen-clock.md).

## Scope and behavior

Keep existing elapsed deadlines and their wrap handling. Four times
the rounded-up nominal poll count plus 64, saturated to 32 bits,
triggers a stopped-clock check. Verify that the sample stays fixed
across 16 ms of guaranteed stalls, one 50 us stall per look. A changed
sample restarts both counts. Check completion and cancellation as
before and trace exhaustion once at the call site.

- Root-hub and hub FDO first BusRelations use the core's bounded
  settle arm and step, including the configured cap and settle step.
  Exhaustion retires the generation and increments the timeout count.
  The answer carries the PDOs already present. Late PDOs are reported
  through the usual invalidation. The settle step is 20 ms.
- Contract event waits keep the elapsed deadline and use 16 ms
  nominal slices. A verified stopped clock returns RDCU_WAIT_TIMED_OUT.
- Contract sleep checks each separately timed piece. The whole piece
  is the nominal count. At exhaustion trace once and cover the
  remaining minimum with a fixed number of 50 us stalls, checking
  cancellation throughout the fallback. The minimum is independent
  of further clock samples.
- The controller worker, including the diagnostic build, waits for
  the power gate in 100 ms slices with a 5,000 ms nominal poll budget.
  A verified stopped clock skips the pass without acquiring the gate.
  A stop observed after acquisition releases the gate and skips the pass.
- Pending forwarded START at the controller, root-hub and hub FDOs
  uses a 60,000 ms nominal poll budget and 100 ms slices. Both START
  and the worker gate keep waiting on an advancing clock. A verified
  stopped clock latches STATUS_IO_TIMEOUT and skips host start.
  The lower stack owns the original PnP IRP until its completion
  routine runs. After timeout, wait for that ownership to return
  before completing the failed IRP.
  This also keeps the completion event alive. A lower driver that
  never completes START can still hold PnP. Windows reserves
  cancellation by an intermediate driver for IRPs it allocated.
- Root-hub FDO REMOVE uses HcdEnumDetachBounded with 5,000 ms. On
  timeout it leaves the child PDOs with the controller and completes
  the removal through the lower stack. Controller removal reclaims
  them after the core's teardown acknowledgement. Worker exit and
  join only end thread ownership. The stop path calls RdcuCtlStop
  after the join, and its HcdEnumDrop publishes the acknowledgement
  after dropping the devices. A later root-hub START retries the fence
  and releases the old PDOs before attaching. A failed retry fails
  START.

## Ownership waits

Controller and auxiliary thread joins, idle worker waits, dispatch and
PDO rundown, and lower completions using caller-owned stack storage
retain their ownership fences. These include RemoveEvent on the
controller and hub FDOs, ThreadExited on 9x, RootHubUsers and PDO
busy counts, HcdForwardAndWait for other PnP operations, and the
isolation-interface query. Teardown cannot free the extension, the
stack event or a request while the owner can still use it. Other
power and door gate callers retain their current admission rules.
Timing within the elapsed deadlines and the existing event and
cancellation results are preserved on NT and on an advancing 9x
clock. The contract's context-free log channel records cap traces in
the diagnostic build. Service waits additionally use the controller
ring, and settle and detach keep their controller diagnostics.

## Verification

Run the Windows host suites with MSVC 6.0 and WDK 7.1 against the
paired core. Exercise frozen and coarse advancing samples with early
kernel returns. Measure sleep against independent elapsed time and
check cancellation during the fallback. Exercise late successful START and gate waits and
the worker wrapper's stop after acquisition. Pause teardown between the
worker join and the core drop and check that the root hub keeps its PDOs
until acknowledgement. Require altered copies of the wait call sites to
fail within a guarded test run. Core 0103 covers settle retirement and
the teardown acknowledgement.
Read Windows guest behavior separately from these host results.
