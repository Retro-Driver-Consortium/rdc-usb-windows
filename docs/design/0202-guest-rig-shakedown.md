# 0202. Shakedown legs for the shared guest rig

Status: requested implementation. Independent verification pending.

Run one xHCI controller on a Windows 98 SE base under TCG and on an
x86 Windows XP base under WHPX. The cold leg installs from a pinned
98-up package, completes first boot, measures E0HELP liveness, and
publishes the stopped install through the snapshot cache. The snapshot
leg requires a verified cache hit and boots a disposable overlay of
that install. Both legs check the live controller binding and the
bytes of its installed driver and probe only present, eligible volumes.

Keep the raw package installer receipt. An installer that reports a
required restart has an unfinished transaction. Admit that transaction
to the install gate only after a separate clean power cycle and a
verified change to the running controller binding. Keep all other
nonzero installer exits as rig failures. The snapshot leg uses the
cold receipt and requires its own live binding and liveness reading.

Existing rigs keep their entry points. Host fixtures exercise pins,
gate receipts, cache miss policy, and the measurement contract. The
two guest pairs exercise the real transports, first-boot UI, and cache
publication. See the [shakedown readings](../testing/rigcore-shakedown.md).
