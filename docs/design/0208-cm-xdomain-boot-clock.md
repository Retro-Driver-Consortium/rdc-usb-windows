# 0208. Supply the XDomain boot clock from Windows

rdc-usb-core design record 0101 provides an optional boot-relative
millisecond clock for the XDomain local-property generation seed.
The CM already reads kernel ticks for deadlines, but the NHI clock
starts over when an NHI is recreated.

xHCI98 has the same seed gap. Core record 0101 identifies the
per-peer seed in xHCI98's src/cm/tbt_xdp.c:1190.

Bind BootMs in CmThrAccessors. The callback in rdcu_cm_thr.c
reads the kernel tick count's low 32 bits and the nonzero kernel
tick period from KeQueryTimeIncrement in 100 ns units. The pure
conversion helper lives in rdcu_cm_query.c. Split the tick
period into whole milliseconds and a remainder below 10000.
Split the tick count at 10000 for the fractional contribution,
as CmQueryAgeMs does. CmQueryAgeMs itself rejects deltas at or
above 2^31 ticks and saturates the millisecond result.

Return the floor in milliseconds modulo 2^32. Only the whole
millisecond product and the final sum can wrap. The fractional
products fit in ULONG because each multiplies a tick quotient
or remainder by at most 9999. The millisecond value wraps at
2^32 ms (about 49.7 days) and the tick source starts over at its
own low-word wrap (about 2.1 years at 15.625 ms per tick). Each
sample depends only on kernel time, including on 98 SE and ME
where the WDM layer supplies the tick source.
The NHI clocks still serve deadlines, and the CM keeps its
existing kernel imports and the core host contract.

Extend test_cm_query with common tick periods, fractional
rounding, both wrap boundaries and successive boot samples for
two NHIs whose elapsed clocks restart. Build both WDM targets
and check their clock imports. Record the host and build results
with the pin move. The X28.3v2 guest repeat belongs to the
follow-up in core record 0101.
