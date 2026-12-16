/*
 * cm_log.c - rdcucm.sys's use of the shared log ring (src\xhci_log.c,
 * compiled into this binary by path; record 21 section 8).
 *
 * Recording follows the shared ladder: RdcUsbCmLogVerbosity (cm_reg.c) 2 and
 * up fills the ring (xhci_log.h). Emission is the owner's decision of
 * which reversed decision D12 for the release flavour, for
 * consistency with rdcuxhci.sys: every flavour hands the ring to DbgPrint
 * when RdcUsbCmLogDebugView is 1, and the checked qemu flavour always does
 * (the debug one did too until task 45.45 retired it); from the connection-manager thread after each of
 * its passes that recorded something and from the PnP path at each stop,
 * at PASSIVE_LEVEL only. The qemu flavour also mirrors the same bytes to
 * port 0xE9, the emulator's debug console. This file is the one DbgPrint
 * site and the one port-0xE9 site of the binary (SITES=cm_log.obj in the
 * allowlists).
 *
 * WHAT IS EMITTED. Whole records, one DbgPrint each, from one drain of the
 * whole ring: below level 4 the
 * value of a record whose label names an address (cm_qryb.h,
 * CmQueryLogAddress, the rule the query device's answer follows) is
 * written "--------", so no flavour publishes an address below the level
 * that asks for them, as rdcuxhci.sys's ring holds none below it.
 *
 * IRQL: CmLogInit, CmLogApply and CmLogNote at <= DISPATCH_LEVEL;
 * CmLogEmit at PASSIVE_LEVEL only (the thread, and the PnP path once the
 * thread has ended, so the two never emit at once).
 */

#include "rdcu_cm.h"
#include "../rdculvl.h"

/* One printed line: a record is at most XHCI_LOG_MAX_RECORD + 11 bytes,
 * within CM_QL_EMIT_LINE; a stack buffer below a page (a page or more
 * costs __chkstk, which the Windows 2000 DDK's libraries do not provide). */
#define CM_LOG_LINE CM_QL_EMIT_LINE

#if defined(XHCI_FLAVOUR_QEMU)
/*
 * The qemu flavour's port-0xE9 mirror (record 21 section 8): the
 * emulator's debug console takes the bytes as they are emitted. Its
 * x86 uses OUT directly as in the NDIS 5 miniport (record 0267 section
 * 4.2), including under NTKERN. IRQL: PASSIVE_LEVEL (CmLogEmit's).
 */
/* IRQL: PASSIVE_LEVEL, as its comment says, called by cmLogLine and
 * CmLogImageNote; a port write, so no lock held or taken. */
static VOID cmLogMirrorE9(const UCHAR *bytes, ULONG n)
{
    ULONG i;

    for (i = 0; i < n; i++) {
#if defined(_M_IX86)
        UCHAR outByte = bytes[i];

        __asm {
            mov al, outByte
            out 0E9h, al
        }
#else
        WRITE_PORT_UCHAR((PUCHAR)0xE9, bytes[i]);
#endif
    }
}
#endif

/* IRQL: any in itself (KeInitializeSpinLock only); called at PASSIVE_LEVEL by
 * CmNhiAddDevice (AddDevice). No lock held; it makes LogLock usable. */
VOID CmLogInit(PCM_NHI nhi)
{
    KeInitializeSpinLock(&nhi->LogLock);
}

/*
 * Task 46.13 (record 21 section 8.2): the log's millisecond clock, as the
 * eject machinery's (cm_ejectos.c, cmEjNow): the tick count times the
 * tick's length, accumulated in words, never backwards, one for the
 * image. Its lock is a leaf: nothing is taken under it, and it is taken
 * under LogLock (CmLogRecord) and under no other lock of this driver.
 */
static KSPIN_LOCK cmLogClockLock;
static ULONG cmLogClockNow;
static ULONG cmLogClockLast;
static ULONG cmLogClockRest;
static ULONG cmLogTickUs;

#define CM_LOG_CLOCK_MAX_TICKS  4000000UL

/* IRQL: PASSIVE_LEVEL (DriverEntry). */
/* IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. It makes cmLogClockLock
 * usable. */
VOID CmLogClockInit(VOID)
{
    LARGE_INTEGER ticks;
    ULONG unit;

    KeInitializeSpinLock(&cmLogClockLock);
    unit = KeQueryTimeIncrement();
    if (unit == 0) {
        unit = 10000UL;
    }
    /* 100 ns units to microseconds; 10 to 55 ms ticks. */
    cmLogTickUs = unit / 10UL;
    KeQueryTickCount(&ticks);
    cmLogClockLast = ticks.LowPart;
    cmLogClockNow = 1;
}

/* IRQL: <= DISPATCH_LEVEL. */
/* IRQL: <= DISPATCH_LEVEL. Takes cmLogClockLock, the leaf lock its comment
 * names: CmLogRecord calls it under LogLock; cmEjRunSweep (rdcu_cm_ejectos.c),
 * an executor on a call worker, calls it with no lock held. */
ULONG CmLogClockMs(VOID)
{
    LARGE_INTEGER ticks;
    KIRQL irql;
    ULONG delta;
    ULONG now;

    KeAcquireSpinLock(&cmLogClockLock, &irql);
    KeQueryTickCount(&ticks);
    delta = ticks.LowPart - cmLogClockLast;
    cmLogClockLast = ticks.LowPart;
    if (delta > CM_LOG_CLOCK_MAX_TICKS) {
        delta = CM_LOG_CLOCK_MAX_TICKS;
    }
    /* delta x tick (us) / 1000 in words, as cmEjNow: no product past 32
     * bits. */
    cmLogClockRest += delta * (cmLogTickUs % 1000UL);
    cmLogClockNow += delta * (cmLogTickUs / 1000UL) + cmLogClockRest / 1000UL;
    cmLogClockRest %= 1000UL;
    now = cmLogClockNow;
    KeReleaseSpinLock(&cmLogClockLock, irql);
    return now;
}

/* Whether `label` is "u4.connect", the head's trigger. */
/* IRQL: any; pure, no lock. Called by CmLogRecord with LogLock held. */
static ULONG cmLogIsConnect(const char *label)
{
    static const char connect[] = "u4.connect";
    ULONG k;

    for (k = 0; connect[k] != 0; k++) {
        if (label[k] != connect[k]) {
            return 0;
        }
    }
    return (label[k] == 0) ? 1UL : 0UL;
}

/* A record into the head while armed and not full. LogLock held. */
/* IRQL: <= DISPATCH_LEVEL (the caller's, LogLock held). Takes no lock; every
 * call is from CmLogRecord inside LogLock, as its name says. */
static VOID cmLogHeadLocked(PCM_NHI nhi, const char *label, ULONG value)
{
    ULONG bytes;

    if (nhi->LogHeadArmed && !nhi->LogHeadFull) {
        (VOID)CmLogHeadPut(nhi->Big->LogHead, CM_LOG_HEAD_BYTES,
                           &nhi->LogHeadBytes, &nhi->LogHeadFull, label,
                           value, &bytes);
    }
}

/*
 * Every record of this driver comes here (CmLogNote; CmLogNoteAddress,
 * address 1): a stamp first when CmLogStampDue says so, the record, and
 * their copies in the head. Only what the ring takes is stamped and
 * copied: recording on, and an address record at level 4 alone. IRQL:
 * <= DISPATCH_LEVEL.
 */
/* IRQL: <= DISPATCH_LEVEL. Takes LogLock, and cmLogClockLock inside it
 * (CmLogClockMs); releases both before returning. Its callers may hold other
 * locks of this driver (cmChainRelNote in rdcu_cm_reenum.c calls CmLogNote
 * under cmRegLock, read), so LogLock comes after them; nothing else of this
 * file is taken under LogLock. The callers' own IRQLs were not traced one by
 * one. */
VOID CmLogRecord(PCM_NHI nhi, const char *label, ULONG value, ULONG address)
{
    KIRQL irql;
    ULONG now;
    ULONG bytes;
    ULONG stamped;
    ULONG used0;
    ULONG full0;

    KeAcquireSpinLock(&nhi->LogLock, &irql);
    if (!nhi->Big->Log.Enabled ||
        (address && nhi->Big->Log.Verbosity < XHCI_LOG_VERBOSITY_FULL)) {
        /* What the ring refuses it counts itself. */
        if (address) {
            XhciLogAppendAddress(&nhi->Big->Log, label, value);
        } else {
            XhciLogAppend(&nhi->Big->Log, label, value, 1);
        }
        KeReleaseSpinLock(&nhi->LogLock, irql);
        return;
    }
    now = CmLogClockMs();
    stamped = 0;
    if (!nhi->LogHeadArmed && cmLogIsConnect(label)) {
        nhi->LogHeadArmed = 1;
        /* The head opens with a stamp, whatever the ring's. */
        cmLogHeadLocked(nhi, "cm.ms", now);
        stamped = 1;
    }
    if (CmLogStampDue(nhi->LogStampMs, now, nhi->LogStampBytes)) {
        XhciLogAppend(&nhi->Big->Log, "cm.ms", now, 1);
        if (!stamped) {
            cmLogHeadLocked(nhi, "cm.ms", now);
        }
        nhi->LogStampMs = now;
        nhi->LogStampBytes = CM_LOG_STAMP_BYTES;
    }
    if (address) {
        XhciLogAppendAddress(&nhi->Big->Log, label, value);
    } else {
        XhciLogAppend(&nhi->Big->Log, label, value, 1);
    }
    cmLogHeadLocked(nhi, label, value);
    /* The record's bytes as the ring wrote them (CmLogHeadPut counts the
     * same way, into a head of no room). */
    used0 = 0;
    full0 = 0;
    bytes = 0;
    (VOID)CmLogHeadPut(NULL, 0, &used0, &full0, label, value, &bytes);
    if (nhi->LogStampBytes < CM_LOG_STAMP_FORCE - bytes) {
        nhi->LogStampBytes += bytes;
    }
    KeReleaseSpinLock(&nhi->LogLock, irql);
}

/* IRQL: <= DISPATCH_LEVEL; called by cmNhiStart (rdcu_cm_nhi.c) in the PnP
 * start, PASSIVE_LEVEL, with no lock held at the call. Takes LogLock and
 * releases it before returning. */
VOID CmLogApply(PCM_NHI nhi)
{
    static const ULONG rung[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_XHCI;
    KIRQL irql;
    ULONG sink;
    ULONG level;

#if DBG
    sink = 1;
#else
    sink = nhi->Values.Value[CM_VAL_LOG_DEBUGVIEW];
#endif
    /* RdcUsbCmLogVerbosity is a level of the one scale (rdculvl.h; design
     * record 0064, section 9.3): absent the default, above 2 read as 2;
     * the ring takes the ladder's rung for it. */
    level = (nhi->Values.Found & (1UL << CM_VAL_LOG_VERBOSITY)) != 0
                ? RDCU_LVL_FROM_STORED(nhi->Values.Value[CM_VAL_LOG_VERBOSITY])
                : RDCU_LVL_DEFAULT;
    KeAcquireSpinLock(&nhi->LogLock, &irql);
    nhi->Big->Log.SwitchRead = 1;
    (VOID)XhciLogApplySwitches(&nhi->Big->Log, rung[level], sink);
    KeReleaseSpinLock(&nhi->LogLock, irql);
}

/* IRQL: <= DISPATCH_LEVEL, that of CmLogRecord, which it calls and which takes
 * LogLock; the caller must not hold LogLock. Takes no lock of its own. */
VOID CmLogNote(PCM_NHI nhi, const char *label, ULONG value)
{
    CmLogRecord(nhi, label, value, 0);
}

/*
 * A record of the image's own, with no NHI to hold it (task 50.27, record
 * 21 section 4.5.19: the library's end in cmUnload, also used before a log
 * domain is available): "label 0xVALUE" on
 * the qemu flavour's port-0xE9 mirror alone, never to DbgPrint, whose two
 * call sites stay the thread's and the stop's. Nothing on the release
 * flavour. PASSIVE_LEVEL.
 */
/* IRQL: PASSIVE_LEVEL, as its comment says, called by CmRirqNtEnd
 * (rdcu_cm_rirqnt.c) in cmUnload, and by cmChildCreate (rdcu_cm_reenum.c)
 * before a kept work item when there is no log domain. No lock held or
 * taken: a port write on the qemu flavour, nothing on the release flavour. */
VOID CmLogImageNote(const char *label, ULONG value)
{
#if defined(XHCI_FLAVOUR_QEMU)
    static const char hex[] = "0123456789ABCDEF";
    UCHAR line[64];
    ULONG n;
    ULONG i;

    n = 0;
    for (i = 0; label[i] != 0 && n < 40; i++) {
        line[n++] = (UCHAR)label[i];
    }
    line[n++] = ' ';
    line[n++] = '0';
    line[n++] = 'x';
    for (i = 0; i < 8; i++) {
        line[n++] = (UCHAR)hex[(value >> (28 - i * 4)) & 0xFUL];
    }
    line[n++] = '\n';
    cmLogMirrorE9(line, n);
#else
    UNREFERENCED_PARAMETER(label);
    UNREFERENCED_PARAMETER(value);
#endif
}

/* One line to the sinks (CmQueryLogEmitLines' callback): NUL-terminated
 * on the stack, printed with a literal format. PASSIVE_LEVEL. */
/* IRQL: PASSIVE_LEVEL (DbgPrint of a line), called through CmQueryLogEmitLines
 * by CmLogEmit, which holds no lock at that call. */
static VOID cmLogLine(PVOID context, const UCHAR *bytes, ULONG n)
{
    UCHAR line[CM_LOG_LINE + 1];
    ULONG i;

    UNREFERENCED_PARAMETER(context);
    for (i = 0; i < n && i < CM_LOG_LINE; i++) {
        line[i] = bytes[i];
    }
    line[i] = 0;
    DbgPrint("%s", (char *)line);
#if defined(XHCI_FLAVOUR_QEMU)
    cmLogMirrorE9(line, i);
#endif
}

/*
 * The whole ring is drained in one step under LogLock into the NHI's own
 * buffer, so no producer can wrap it while lines are printed, and the
 * drop count read in the same step says whether the first line can be a
 * record's tail (CmQueryLogEmitLines). The count is taken only by a drain,
 * so a wrap while emission was off is still seen at the next one.
 */
/* IRQL: PASSIVE_LEVEL only, as its header says (the connection-manager thread;
 * the PnP stop path once the thread has ended). Takes LogLock twice, around
 * the drain and around the end of the flush, and holds none while the lines
 * are printed. cmThread, cmNhiStop and CmDmaClose hold no lock at their
 * calls. The last two call on the PnP path after thread rundown. */
VOID CmLogEmit(PCM_NHI nhi, ULONG reason)
{
    KIRQL irql;
    ULONG decision;
    ULONG n;
    ULONG verbosity;
    ULONG partial;

    KeAcquireSpinLock(&nhi->LogLock, &irql);
    decision = XhciLogFlushBegin(&nhi->Big->Log, reason);
    if (decision != XHCI_LOG_FLUSH_GO) {
        KeReleaseSpinLock(&nhi->LogLock, irql);
        return;
    }
    verbosity = nhi->Big->Log.Verbosity;
    partial = (ULONG)(nhi->Big->Log.BytesDropped != nhi->LogDroppedEmitted);
    n = XhciLogDrain(&nhi->Big->Log, nhi->Big->LogEmit, XHCI_LOG_RING_BYTES);
    nhi->LogDroppedEmitted = nhi->Big->Log.BytesDropped;
    /* Task 46.13: the drain may have taken the stamp the next record
     * would be timed by; that record gets its own. */
    if (n != 0) {
        nhi->LogStampBytes = CM_LOG_STAMP_FORCE;
    }
    KeReleaseSpinLock(&nhi->LogLock, irql);
    (VOID)CmQueryLogEmitLines(nhi->Big->LogEmit, n, partial, verbosity, cmLogLine,
                              NULL);
    KeAcquireSpinLock(&nhi->LogLock, &irql);
    if (n != 0) {
        nhi->Big->Log.DebugViewEmits++;
        nhi->Big->Log.DebugViewBytes += n;
    }
    XhciLogFlushEnd(&nhi->Big->Log, n, 1);
    KeReleaseSpinLock(&nhi->LogLock, irql);
}
