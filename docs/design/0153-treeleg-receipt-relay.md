# 0153. Stream TREELEG receipts during the child wait

Status: proposed for roadmap task 13.17.

The Quick Save judge uses the TREELEG hotkey action receipt and the host
timeout screenshot to attribute an unfinished action. The relay supplies
the complete lines in TL.OUT while TREELEG is running, including when
the child stays alive through the host deadline.

The worker checks the child every 100 ms and drains available output on
timeouts. An active read failure leaves the offset and partial line for
the next pass. On exit the worker drains the final output. It queues
E0 SD HELPER TREELEG with the mode, exit or failure status, and Win32
code before removing the request and creating the done receipt. The
stress judge treats exit receipts as diagnostic and launch or status
failures as rig errors. It also accepts the earlier helper receipts. A
launch failure preserves the Win32 error across handle cleanup.
The stress and E0 rigs now build the same helper and run the same
pump tests. The relay delta comes from the historical stress rig's
tests/guests/stress/guest/w32hb.c, Git blob
5a437bb39ad7d80b130e3f76b0ee06b49f42de1b.

The heartbeat sender remains independent of the worker. Boot transport
selection, the finite leg handoff, existing marker order, and the host
liveness clocks, deadlines and stall verdicts retain their rules.

The host pump fixture checks ordered boot and workload records, and
requires both the action receipt and a subsequent heartbeat while the
child is still waiting. Rebuild with MSVC 6.0 and compare the PE bytes
with the link timestamp and checksum masked, as in record 0127. Pin
one exact output. XP and 98 SE shakedowns read actual COM1 and E9
traffic and guest shutdown.
