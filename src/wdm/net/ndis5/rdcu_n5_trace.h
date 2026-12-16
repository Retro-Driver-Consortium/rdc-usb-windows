/* The NDIS 5 data-path recorder is only in the x86 QEMU image. */
#ifndef RDCU_N5_TRACE_H
#define RDCU_N5_TRACE_H

#if defined(_M_IX86) && defined(XHCI_FLAVOUR_QEMU) && defined(NDIS50_MINIPORT)
#define NET_DP_TRACE 1

/* IRQL: <= DISPATCH_LEVEL; takes the live table's leaf lock. */
ULONG NetTraceIncrement(ULONG *count);
VOID netEarlyTrace(const char *label, ULONG value);

/* One counter per event site across adapters. Emit related fields together
 * on the sampled iteration. Arguments must have no driver side effects. */
#define NET_TRACE_SAMPLE(event) do { \
    static ULONG netTraceCount; \
    ULONG netTraceNumber = NetTraceIncrement(&netTraceCount); \
    if (netTraceNumber <= 16UL || (netTraceNumber & 63UL) == 0) { \
        event; \
    } \
} while (0)
#define NET_TRACE_EVENT(label, value) \
    NET_TRACE_SAMPLE(netEarlyTrace((label), (ULONG)(value)))
#define NET_TRACE_COUNT(count) ((VOID)NetTraceIncrement(&(count)))
#else
#define NET_DP_TRACE 0
#define NET_TRACE_SAMPLE(event) ((VOID)0)
#define NET_TRACE_EVENT(label, value) ((VOID)0)
#define NET_TRACE_COUNT(count) ((VOID)0)
#endif

#endif
