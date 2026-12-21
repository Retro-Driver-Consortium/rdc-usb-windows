# 0277 - Windows hosts on core contract 0.43

**State.** Agreed.

This record serves [roadmap task 13.20](../roadmap-release-2.md).
Both WDM pins name rdc-usb-core 0.2.0.0, commit
`0b0a0fefec868ff55628358713537f5be487e31e`. The Own storage VxD
uses the xHCI WDM pin with the off provider. The contract inputs are
`src/include/rdcuhost.h`, `src/include/usbhsvc.h` and core records
0114, 0116 and 0117 at that pin.

## Start capabilities

- Own grants `RDCU_CAP_DMA_ZEROED` from contract 0.43.
  `RdcuSvcDmaAlloc` uses `_PageAllocate` with zero initialization for
  each fresh run (`src/vxd/msbv/rdcumsbh.c`). The xHCI core uses the grant
  for the fresh common buffer. Its recovery reuse still needs zeroing.
- xHCI WDM leaves `RDCU_CAP_DMA_ZEROED` clear. Its allocator in
  `src/wdm/rdcu_hcd_csvc.c` gives no zeroing guarantee.
- EHCI WDM leaves `RDCU_CAP_DMA_ZEROED` clear. Its allocator explicitly
  zeroes each whole block in `src/wdm/ehci/rdcu_ehci_os.c`. Only xHCI
  reads the grant and this image starts UHCI, OHCI and EHCI.

xHCI WDM keeps `RDCU_CAP_WORK_THREAD`, `RDCU_CAP_PASS_AT_ONCE` and
`RDCU_CAP_SELECTS_CONFIG`. It adds `RDCU_CAP_XHCI_RESTORE_BME` when the
host grants BME restoration and delivery is other than message mode
([record 0271](0271-host-controller-start-refusals.md)). EHCI WDM keeps
`RDCU_CAP_WORK_THREAD` and `RDCU_CAP_INTX_OWNED`.

All three leave `RDCU_CAP_SEGMENT_BOUNDED` clear because none bounds
start work between parks using qualified segments. Contract start polls
can stall up to 1 ms in 20 us steps before sleeping. Both WDM contract
starts run at PASSIVE_LEVEL without a contract spin lock. Own starts
inline in Device_Init with PIT-backed waits. On the first xHCI WDM
start, the mode 4 quiet handoff precedes `RdcuCtlStart` and has no stall
budget. The xHCI adapter sets the budget during contract start.

## Extended isochronous encoding on the Own storage VxD

The Own storage VxD is exempt from the named setting read in core
record 0063, section 14.6. Its shared start table uses compiled defaults
and has no registry source for controller settings. The registry reads
in the Own enumerator establish PCI ownership. Own can start an owned
xHCI controller, and its storage class uses control and bulk transfers.
The indexed Extended TBC row stays ABSENT with value 0.

## Isochronous queue setting on Windows

At the contract 0.45 pin, xHCI WDM, EHCI WDM and the Own storage VxD
all supply entry 9 as ABSENT with value 0. Windows keeps
`RdcUsbIsoQueueMs` at 0 and does not read it from the registry.
Core record 0063, section 15, defines the default queue behaviour.
See the [0.45 pin record](../testing/core-pins-ebe727a9.md).

## Bulk and interrupt requests

The UHCI, OHCI and EHCI cores advertise `QueueOk`. The EHCI WDM
request layer keeps one core transfer per bulk or interrupt pipe
through `Active` under `UdLock` (`src/wdm/ehci/usbdi.c`). The Own
class adapter keeps one through `Owner`
(`src/vxd/msbv/adapt/rdcuclad.c`). These owners serialize the host's
completion, cancellation and pipe teardown. A caller can retire an
immediate refusal on return because it owes no callback. An accepted
request held by the core can later complete with BUSY through its
callback. Both hosts account for the callback's `Actual` before
retiring an errored transfer. EHCI WDM treats either BUSY as a transfer
error and Own returns the mapped class status.

A later depth greater than one needs ordered per-request ownership,
accounting and completion, cancellation of individual held and given
requests, and a drain that covers every accepted transfer and its DMA
lifetime. It also needs tests for immediate BUSY, deferred BUSY,
partial completion, cancellation and teardown at that depth. Control
and isochronous requests keep their own rules. xHCI WDM keeps its
existing adapter and `RDCU_CAP_PASS_AT_ONCE` behavior.

## Abandoned starts and removal

EHCI WDM uses the same `HcStart` for initial start and power restart.
If a line start returns `RDCU_E_GONE` or `RDCU_E_CANCELLED`, disconnect,
close, drain and release, and preserve the result through the status
seam. A polled retry would clear the cancellation.

On initial start, CoreAdd passes GONE to firmware hand-back and removal
cleanup. A UHCI, OHCI or EHCI core can still owe firmware return after
abandoning start. Release clears the cancel word, so firmware return
could reset a controller being removed if its registers still answer.
The gone flag suppresses hand-back and keeps cleanup on the gone path.
CANCELLED and other failures retain the existing hand-back policy for a
present controller. Power restart has no failed-start firmware hand-back.

xHCI WDM owes firmware hand-back after a failed contract start except
when it returns `RDCU_E_GONE`. The adapter can return GONE after taking
the firmware semaphore without latching its own Gone state. Host
release clears the cancel word, and firmware return can then reset a
still-responsive controller during removal. Skip hand-back on GONE
and still release the host resources. A start that returns
`RDCU_E_CANCELLED` still owes hand-back.

Own releases, unbinds and destroys the abandoned controller and skips
it. The xHCI WDM host still signals `PortPdoRemoved`. The Own off provider
asks the core's running enumeration sweep to revisit Gone root and
hub ports with withdrawal tickets.

## Core change this host needs

Design record [0235](0235-bounded-waits-frozen-clock.md) lets xHCI WDM's
`RdcuSvcSleep` return `RDCU_WAIT_ELAPSED` after bounded stalls on a
verified stopped clock. At the 0.2.0.0 pin, `HsPollRegOn` in
`src/include/usbhsvc.h` and the firmware-settle (`xhciFirmwareWait`)
and port-power waits in `src/xhci/xhci_init.c` use the sampled clock
as their only time bound. A loop whose condition remains unsettled
can continue indefinitely despite each sleep returning elapsed. The
firmware-settle delay has no register exit until after its loop.
Restore an independent finite count bound, as in core record 0103,
while preserving cancellation and wrap-safe elapsed accounting.

The pin at 0.2.1.0 takes the core's record 0103 start-wait amendment.
The xHCI WDM sleep already supplies the remaining minimum delay in stalls
before returning elapsed on a verified stopped clock. EHCI WDM's passive
sleep still waits for its kernel tick clock, and the Own VxD pumps its
advancing VTD or system-time clock. The core's independent count addresses
the case where the supplied sleep returns while the sample is fixed.
See the [first 0.2.1.0 pin record](../testing/core-pins-49396dba.md).

## Order and verification

1. Move both pins and verify the start grants, request ownership and
   failed-start paths with the host suites and source checks. Inject
   GONE and CANCELLED in the xHCI WDM start path and check the owed
   flag at release. Inject CANCELLED in EHCI WDM and check that the
   status and cleanup survive without a polled retry. At the EHCI WDM
   initial-start caller, inject GONE, CANCELLED and an ordinary failure.
   Check firmware return and the gone flag in removal cleanup. These are host
   readings. Task 4.14 leaves WDM removal signalling as it was.
2. Build all images on the pinned headers. The core needs its own
   stopped-clock tests for register poll, firmware settle and port
   power, with advancing, wrapping and cancelled waits also covered.
3. Record guest readings for xHCI WDM start (including mode 4), stop
   and removal. Read UHCI, OHCI and EHCI WDM start, bulk and interrupt
   I/O, cancellation and restart. Read Own start and storage I/O, and
   xHCI root and hub replug after deferred withdrawal. See the
   [pin test record](../testing/core-pins-0b0a0fef.md) for the readings.
