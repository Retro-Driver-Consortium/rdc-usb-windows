# 0283. Capture install rig stall evidence

Status: Directed rig work.

The install matrix for [task 13.15](../roadmap.md) and the upgrade
readings for [task 11.34](../roadmap.md) use the same monitor dump in
[stalldump.py](../../tests/guests/rigcore/stalldump.py). Its sources are
the upgrade rig's capture in [run_leg.py](../../tests/guests/upgrade/x98/run_leg.py)
and the install rig's `stall_dump` and leg loop in
[run_e0.py](../../tests/guests/run_e0.py).

Start the install rig's 600 s quiet clock when the guest emits
E0 BOOT. Attempt one capture per quiet stretch and re-arm when
serial output resumes, including a change to the serial file. The
1500 s no-BOOT deadline, the 4 h deadline and the first shutdown
register sample can each request a capture. Allow three attempts
per live boot. Keep the raw registers, code and low memory in
`<tag>-stall-regs-N.txt`, `<tag>-code-N.txt` and `<tag>-lowmem-N.bin`.
Capture errors leave the existing deadlines and verdict rules in place.

Read code at the saved CS base plus EIP and stack at the saved SS
base plus ESP. Use the low 16 bits of ESP when the SS descriptor B
bit is clear or when the guest is in real or virtual-8086 mode.
Search backward by page for an MZ or LE header within 256 KiB.
On a completed miss, record the inclusive address range of the pages
searched. Stop the capture at the first unavailable monitor reply.
Keep the controller registers and ring bases, the DCBAA scratchpad
pointer and slot 1 context, conventional memory, the HMA and page
mappings.

On the upgrade rig's first start after Setup with xHCI attached,
`RDCU_X98_WRITER_TRACE` defaults to 0. Setting it to 1 enables
operational and runtime register writes, reset, run, stop and PCI
configuration writes. Setting it to trb adds fetched TRBs and queued
events. Both enabled modes also sample the first 8 KiB of physical
memory every two seconds on a separate monitor, keeping changed
snapshots up to 400 for up to one hour. Tracing and sampling add
emulation and disk I/O overhead. Per-TRB logging can slow the guest
substantially and the trace file grows without a size limit.

Use stub monitors and processes to check the dump commands, header
scan and its reported range, 16-bit and 32-bit stack addresses, the
memory snapshot limit and upgrade rig wiring. Exercise quiet
stretches, deadlines, the capture cap and monitor errors on the host.
Run the upgrade, matrix and install host suites.

Give each code capture one 30 s monotonic budget, including any
register query it needs. Run quiet-period captures on a worker with a
separate monitor tied to the boot. Stop and join the worker
during boot teardown. Use monotonic boot cutoffs. Limit shutdown
monitor calls to the time left before the power-off cutoff and
advance nominal 60 s and 300 s samples when needed to leave time for
their evidence. Exit evidence can use one capture budget before cleanup.

Reserve time for the upgrade rig's eight register samples and code
queries. Give screenshots and OCR separate limits. Record UNKNOWN
when neither a modal pair nor valid status and register samples are
available for classification.

Start the optional low-memory sampler within boot cleanup. Give it one
monitor connection tied to the live boot process and end sampling if
the connection is lost. Signal it to stop during cleanup and join it
before leaving the boot. For both physical memory sizes, clear the
old output before saving and accept a file only after a successful
structured monitor reply and an exact byte count. Keep pending saves
outside the episode evidence names and remove late saves after the
boot process exits and its capture workers finish.

Host checks exercise a shrinking transaction budget, early capture
exit, sampler startup failure and teardown with a save in flight,
and rejection of failed, missing and short saves.
