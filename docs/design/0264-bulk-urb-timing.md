# 0264 - Bulk URB timing in the Windows xHCI host

**State.** Agreed for the HCD boundaries below.

This extends design record 0247 for the Windows 98 SE UAS measurement.
The existing RdcUsbUasPerf setting gates the measurements. The existing
piece service, bounce bytes, and XSTAT intervals retain their meanings.

Record dispatch at hcdSubmitUrb for the shared bulk/interrupt URB function.
The resolved pipe admits only bulk URBs. Keep the timing state after the
page list in the measured transfer allocation. Classify the resolved pipe
under its lock. A streamless OUT of at most 64 bytes is a command candidate,
and an IN of at most 288 bytes (the UAS status buffer size) is a status
candidate. Other requests are data IN or OUT. The pipe record carries no
UAS pipe-usage role, so these are direction, stream, and length heuristics.

A data IN of 288 bytes or less (INQUIRY, READ CAPACITY, MODE SENSE,
REPORT LUNS) counts as a status candidate. On USB 2 UAS, a short
streamless data OUT counts as a command candidate. The buckets are per
controller, so a Bulk-Only stick on the same controller also contributes.
Take readings with one UAS device alone on its controller and read the
maxima with caution.

For each bulk URB completed directly by hcdUxEnd, measure dispatch to the
first piece's map execution, that execution to the first core submit,
first core submit to the last HCD completion callback, callback to
IoCompleteRequest, and dispatch to IoCompleteRequest. The core owns
doorbell writes and TD retirement, and the pinned interface has no
per-transfer notification at those edges. The middle interval therefore
includes publication, device and interrupt time, and completion delivery.
Split URBs also include later pieces in it. A missing map leaves the two
intervals that require it unsampled. Refused and parked URBs do not enter
the directly completed population.

Report inline and deferred bulk DMA grants per piece and request-to-execute
time for deferred grants. Use the existing MapInCall observation, which
is exact on the single-CPU Windows 98 SE target. A callback on a different
processor can run after the HAL returns and before MapInCall is cleared.
Sample transfer events only for DPC runs carrying an ISR tag. Count the
events drained while that DPC owns the deferred gate, using zero where
it does no drain. Match an ISR stamp to its own successful DPC insertion
through the DPC arguments. Coalesced insertions do not overwrite a sample.
Count MapDoneDpc invocations. Measure 64 intervals between back-to-back
stamps at start with measurement enabled. The cost estimate includes the
loop and any time spent interrupted during calibration. CPUID serializes before
RDTSC and can cause a VM exit. Treat readings across processors and invalid
intervals as in the existing timing report.

The registry report extends the existing sequence-protected lines as
version 2. One family presents the bulk timing and DPC measurements.
The raw HCD.REG export carries those values as registry strings. Preserve
the existing binary HCD performance prefix for older USB Tree readers.
Append versioned timing words that newer USB Tree readers can decode.
The report uses the existing clock calibration and falls back to TSC counts.
The registry stamp estimate uses tenths of a microsecond when calibrated
and includes the raw TSC count.

Host tests cover the interval arithmetic, missing edges, classification
boundaries, DPC timestamp transport and formatting, with altered copies.
A real Windows 98 SE reading is needed to quantify the overhead and
determine where the UAS workload spends its time.
