/*
 * hcd_log.c - the log ring's one sink under the HCD: the DebugView emit,
 * from the controller thread, continuously (roadmap-hcd.md task 26-A.8;
 * design record 13 sections 5.4 and 5.5; design record 08).
 *
 * The ring, its accounting and the flush decision are the pure core's
 * (src/xhci_log.c). What lives here is the hand-over: measure the IRQL, decide
 * and drain under the controller lock, emit outside it - the order the
 * miniport's xhciLogFlush kept on branch 1.2.0.0, unchanged. What is new is
 * when it runs. The miniport could flush only at StopController, the one
 * PASSIVE_LEVEL callback a Windows 98 machine reached before shutdown; the
 * HCD owns a PASSIVE context, its controller thread, so the ring is emitted
 * every time the thread wakes and holds something, and once more with the
 * counter block at every stop.
 *
 * The device matrix's counters (xhci_counters.h) are published here too:
 * zeroed and identified at every start (HcdCountersStart), and refreshed
 * and traced from the thread's poll (HcdCountersPoll). The matrix reads the
 * block itself through the QEMU monitor; the trace sites are what
 * scripts\vm-matrix\gen-offsets.ps1 derives its table from, so every field
 * has exactly one, its label a single literal.
 *
 * **This file holds the only DbgPrint outside the qemu flavour's live trace**
 * (AGENTS.md, "Coding Style"; the allowlist's DbgPrint row restricts the
 * import to this object and xhci_dbg.obj). Per-line DbgPrint from a DPC or an
 * ISR at real interrupt rates bugchecks Windows 98 on bare metal on three
 * device classes (design record 08); owning the driver object does not change
 * that, so producers record from any IRQL and this file emits from PASSIVE
 * only, and only when XhciLogDebugView asks for it.
 *
 * IRQL: each function carries its own.
 */

#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"
#include "xhci_cntrace.h"
#include "xhci_logx.h"

/* A stack buffer below a page: MSVC emits a __chkstk probe for a page or
 * more, and the Windows 2000 DDK's libraries do not provide one. */
#define HCD_LOG_CHUNK 256

#if defined(XHCI_FLAVOUR_QEMU) && defined(XHCI_DBG_E9)
static VOID xhciDbgPortLine(const char *line, ULONG len);
#endif

/*
 * The DebugView sink. "%s" rather than the bytes as the format, because the
 * ring holds fields a device produced and a stray '%' would read the stack.
 * A chunk boundary may split a record across two calls; the capture
 * concatenates. IRQL: PASSIVE_LEVEL, measured by the caller. Takes no
 * lock; HcdLogFlush calls it with the controller lock let go after each
 * chunk's drain.
 */
RDCU_U32 HcdLogEmit(PHCD_CONTROLLER hc, const RDCU_U8 *bytes, RDCU_U32 count)
{
    UCHAR line[HCD_LOG_CHUNK + 1];
    ULONG i;

    (void)hc;
    if (bytes == NULL && count == 0) return 1;
    if (bytes == NULL || count == 0 || count > HCD_LOG_CHUNK) return 0;
    for (i = 0; i < count; i++) {
        line[i] = bytes[i];
    }
    line[i] = 0;
#if defined(XHCI_FLAVOUR_QEMU) && defined(XHCI_DBG_E9)
    if (hc->QemuBmeTrace && RdcuPlatIsVmm()) {
        xhciDbgPortLine((const char *)line, count);
        return count;
    }
#endif
    DbgPrint("%s", (const char *)line);
    return count;
}

/* Resident host scalars in their original publication positions.
 * IRQL: DISPATCH_LEVEL; controller lock held, timer lock not held.
 * Takes no lock; only the prescribed append calls reenter core. */
void HcdLogHostWordsLocked(PHCD_CONTROLLER hc, struct _XHCI_LOG *log, RDCU_U32 position)
{
    switch (position) {
    case RDCU_XHCI_LOG_URB:
    XhciLogAppend(log, "urb.completed", hc->UrbsCompleted, 1);
    XhciLogAppend(log, "urb.gone", hc->UrbsGone, 1);
    XhciLogAppend(log, "urb.unknown", hc->UrbUnknown, 1);
    XhciLogAppend(log, "ioctl.unknown", hc->IoctlUnknown, 1);
        break;
    case RDCU_XHCI_LOG_STREAMS:
    /* By operation: 1 QUERY, 2 DECLARE, 3 READ (rdcu_streams.h). */
    XhciLogAppend(log, "streams.ext.query",
                  hc->StreamsExtServed[1], 1);
    XhciLogAppend(log, "streams.ext.declare",
                  hc->StreamsExtServed[2], 1);
    XhciLogAppend(log, "streams.ext.read",
                  hc->StreamsExtServed[3], 1);
    XhciLogAppend(log, "streams.ext.refused", hc->StreamsExtRefused, 1);
        break;
    case RDCU_XHCI_LOG_ENUM:
    XhciLogAppend(log, "enum.cmd.busy.drains", hc->EnumCommandBusyDrains, 1);
        break;
    case RDCU_XHCI_LOG_SERIAL:
    XhciLogAppend(log, "serial.duplicate", hc->SerialIdsDuplicate, 1);
        break;
    case RDCU_XHCI_LOG_DOOR:
    XhciLogAppend(log, "door.requests", hc->DoorRequests, 1);
    XhciLogAppend(log, "pool.outstanding", HcdPoolOutstandingCount(), 1);
        break;
    case RDCU_XHCI_LOG_ISOLATION:
    /* Record 17 section 4.13.6: the USB4 tunnel's isolation statement. */
    XhciLogAppend(log, "tol.iso.held",
                  hc->IsoHeldStarts, 1);
    XhciLogAppend(log, "tol.iso.asked", hc->IsoAsks, 1);
    XhciLogAppend(log, "tol.iso.proofs",
                  hc->IsoProofs, 1);
        break;
    default:
        break;
    }
}

/* Host context gate. IRQL: <= DISPATCH_LEVEL; no spin lock on entry.
 * Takes controller only for wrong-context accounting; the run emits unlocked. */
ULONG HcdLogFlush(PHCD_CONTROLLER hc, ULONG reason, ULONG counters)
{
    XHCI_LOG_FLUSH_RESULT result;
    KIRQL word;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL) {
        XhciControllerLockAcquire(&hc->Core->Hc, &word);
        XhciLogFlushRefusedIrql(&hc->Core->Hc.Log);
        XhciControllerLockRelease(&hc->Core->Hc, word);
        return 0;
    }
    result = XhciLogFlushRun(hc->Core, reason, counters);
    return result.AcceptedBytes;
}

/* ----------------------------------------------------------------------- */
/* The device matrix's counters                                             */
/* ----------------------------------------------------------------------- */

/*
 * The trace of the counter block, hcdCountersTrace, one site per field under
 * the label the device matrix names it by, is rdc-usb-core's
 * (xhci_cntrace.c, moved there by roadmap task 2.11); HcdCountersPoll below
 * fills the block and calls it, in the qemu flavour only.
 */

/*
 * The start numbers, drawn for every controller this image serves rather
 * than kept per controller: a controller FDO removed and created again can
 * be given the same allocation, and a per-extension count would then start
 * again at 1 and publish an identity the reader has already seen.
 * Interlocked, because controllers start independently.
 */
static LONG hcdCountersStarts;

/*
 * A controller start: the block zeroed, so a restart inside a matrix window
 * reads as the negative delta the harness voids it on, and the qemu
 * flavour's identity lines, in the order lib\counters.ps1 reads them. The
 * block does not move on a stop and start, so the start number is what
 * tells a restart from the same start. Before anything that counts.
 * IRQL: PASSIVE_LEVEL (the start). Takes no lock and the caller holds no
 * spin lock: it runs in the start, under the door gate, before anything
 * counts.
 */
VOID HcdCountersStart(PHCD_CONTROLLER hc)
{
    HcdCountersStartBegin(hc->Core);
    hc->CountersStart = (ULONG)InterlockedIncrement(&hcdCountersStarts);
    if (hc->CountersStart == 0) {
        hc->CountersStart = (ULONG)InterlockedIncrement(&hcdCountersStarts);
    }
    XHCI_DBG_VALUE("counters start", hc->CountersStart);
    XHCI_DBG_VALUE("counters size", sizeof(XHCIHC_COUNTERS));
#ifdef _WIN64
    XHCI_DBG_VALUE("counters VA high",
                   (ULONG)(((ULONG_PTR)&hc->Core->Counters) >> 32));
#endif
    XHCI_DBG_VALUE("counters VA low",
                   (ULONG)((ULONG_PTR)&hc->Core->Counters & 0xFFFFFFFFUL));
}

/* Host diagnostics after controller work or a final failure/stop poll.
 * IRQL: PASSIVE_LEVEL; no spin lock held or taken. */
VOID HcdCountersHostTrace(PHCD_CONTROLLER hc)
{
#ifdef XHCI_DBG_TRACE
    /* Record 13 section 10.5.2: departed PDOs started on 98 SE and ME. */
    XHCI_DBG_VALUE_CHANGED("pdo ghost starts", hc->PdoGhostStarts);
    XHCI_DBG_VALUE_CHANGED("pdo ghost answers", hc->PdoGhostAnswers);
    XHCI_DBG_VALUE_CHANGED("pdo ghost held", hc->PdoGhostHeld);
    XHCI_DBG_VALUE_CHANGED("URBs served - short header", hc->UrbsHeaderShort);
#else
    (void)hc;
#endif
}

#ifdef XHCI_DBG_TRACE
/*
 * The live trace channel's host side (rdc-usb-core record 0030, section 8;
 * question 58 (a)): the core's xhci_dbg.c builds each line and hands it
 * here, finished, through HcdDbgEmit, and asks HcdDbgContext for the word a
 * line shows as its IRQL. What follows is xhci_dbg.c's emission as it stood
 * (xHCI98's src/xhci_dbg.c): under XHCI_DBG_E9, the line written whole to
 * port 0xE9 under one flag with interrupts held off, then the debugger
 * print (on VMM the port line alone, HcdDbgEmit); the prefix and the digits
 * are the core's, repeated here for the notice of a line written without
 * the flag.
 */
static const char xhciDbgHexDigits[] = "0123456789ABCDEF";
static const char xhciDbgPrefixText[] = "rdcuxhci: ";

#ifdef XHCI_DBG_E9_NOEXEC
/*
 * **No supported build defines XHCI_DBG_E9_NOEXEC.** It was built through
 * `XHCI_EXTRA_DEFINES`, which `src\sources` and `build-driver.cmd` now refuse
 * (the miniport's diagnostic hatch, retired with it), so building this
 * discriminator means adding the define to the qemu flavour's `C_DEFINES`
 * line in `src\sources` by hand, in a tree that is never published. It is
 * kept because the cause of the E460 failure below is still open and this is
 * the binary that answers it.
 *
 * The discriminating test for an early published debug flavour's Code 2 on the
 * E460. That binary does not load there, the sole import delta against the
 * standard flavour is HAL.dll!WRITE_PORT_UCHAR, and a rebuild without the pair
 * loads clean. Two readings survive that and they contradict each other: either
 * the import does not resolve on Win98 metal, or port 0xE9 IS decoded on that
 * chipset and the write faults during init, which would refute the
 * never-measured comment this file used to carry.
 *
 * This define separates them by keeping the import and never executing the
 * write. Loads => the write is the problem. Code 2 => the import is.
 *
 * The gate is file-scope and **volatile** so that MSVC 6 must emit the read,
 * the branch and therefore the call - a plain `static ULONG` initialised to 0
 * would be constant-folded, the call site deleted, and the import dropped,
 * which would silently turn this binary into a no-E9 build wearing a different
 * name and make the test answer a question nobody asked. **Verify the import
 * survives with DUMPBIN before deploying**: an absent WRITE_PORT_UCHAR means
 * the build, not the machine, decided the outcome.
 *
 * Nothing writes this variable. That is the point of it.
 */
static volatile ULONG xhciDbgE9Gate = 0;
#endif

#ifdef XHCI_DBG_E9
/*
 * Whole lines on the debug console. Each physical line goes out under
 * one flag with every interrupt of this processor held off, so a line from
 * another thread, a DPC, the ISR or another processor can only come before
 * or after it, never inside it.
 *
 * Held off how: on x86 the processor's own interrupt flag (pushfd, cli,
 * then popfd, which puts back whatever the caller had), because the one
 * x86 binary also runs on 98 SE and ME, whose emulation of the levels above
 * DISPATCH_LEVEL this project has not read, and IF clear is what holds an
 * interrupt off on every x86 kernel alike; on amd64 KeRaiseIrql to
 * HIGH_LEVEL, an intrinsic there (no import) and the documented level that
 * masks every interrupt on NT. The flag is taken with xchg (on x86 by hand,
 * in inline assembly, so nothing is called while IF is clear; on amd64 the
 * intrinsic). Nothing is called under the flag but the port
 * writes, so while a processor holds the flag an emit can start on it only
 * from an NMI or a fault; an ordinary interrupt can start one while it
 * waits, which is safe, since a waiter holds nothing. Interrupts are held
 * off for one look at the flag at a time and for the writing of the line,
 * not across the wait: between two looks the caller's own state is put
 * back, so a processor waiting for another's line still takes its
 * interrupts if its caller allowed them. The flag is not fair, so under
 * contention one wait can outlast several lines; against that, an NMI path
 * and a holder that never lets go, the wait is bounded: after
 * XHCI_DBG_LOCK_SPINS looks the line is written without the flag and a
 * notice line says so, with the number of such lines since the load,
 * counted by an interlocked increment. No call out, no allocation.
 *
 * DbgPrint stays outside, at the caller's IRQL, as before, where it is
 * made (HcdDbgEmit).
 */
#define XHCI_DBG_LOCK_SPINS 0x04000000UL

static volatile LONG xhciDbgLineFlag;
static volatile LONG xhciDbgLineForced;

#if defined(_M_IX86)
typedef ULONG XHCI_DBG_MASK;

/* IRQL: any (cli works at any level). Takes no lock; the caller holds no
 * lock it needs. Returns the flags to put back. */
static ULONG xhciDbgMaskOn(VOID)
{
    ULONG f;

    __asm {
        pushfd
        pop eax
        mov f, eax
        cli
    }
    return f;
}

/* IRQL: any. Takes no lock; puts back the flags xhciDbgMaskOn returned. */
static VOID xhciDbgMaskOff(ULONG f)
{
    __asm {
        mov eax, f
        push eax
        popfd
    }
}

/* IRQL: any. Takes no lock itself: the exchange is what takes the line
 * flag, a spin flag, with interrupts held off by the caller. */
static LONG xhciDbgXchg(volatile LONG *target, LONG value)
{
    LONG r;

    __asm {
        mov ecx, target
        mov eax, value
        xchg [ecx], eax
        mov r, eax
    }
    return r;
}

/* The new value; lock xadd, by hand like the exchange. IRQL: any. Takes no
 * spin lock; the interlocked add is the only serialisation it needs. */
static LONG xhciDbgIncrement(volatile LONG *target)
{
    LONG r;

    __asm {
        mov ecx, target
        mov eax, 1
        lock xadd [ecx], eax
        inc eax
        mov r, eax
    }
    return r;
}
#elif defined(_M_AMD64)
typedef KIRQL XHCI_DBG_MASK;

/* IRQL: any (raises to HIGH_LEVEL from whatever level it is called at).
 * Takes no lock; the caller holds no lock it needs. Returns the level to
 * lower back to. */
static KIRQL xhciDbgMaskOn(VOID)
{
    KIRQL old;

    KeRaiseIrql(HIGH_LEVEL, &old);
    return old;
}

/* IRQL: HIGH_LEVEL on entry (xhciDbgMaskOn's); lowers to the level it
 * returned. Takes no lock. */
static VOID xhciDbgMaskOff(KIRQL old)
{
    KeLowerIrql(old);
}

#define xhciDbgXchg(t, v) InterlockedExchange((t), (v))
#define xhciDbgIncrement(t) InterlockedIncrement((t))
#else
#error the qemu flavour's line flag knows x86 and amd64 only
#endif

/* One byte to the debug port 0xE9 (the gate, when XHCI_DBG_E9_NOEXEC is
 * defined, decides). IRQL: any; the line's caller has masked interrupts.
 * Takes no lock; the caller holds the line flag (or forced the line). */
static VOID xhciDbgPortByte(UCHAR c)
{
#ifdef XHCI_DBG_E9_NOEXEC
    if (xhciDbgE9Gate != 0)
#endif
    {
        WRITE_PORT_UCHAR((PUCHAR)0xE9, c);
    }
}

/* One line to the debug port, byte by byte, under the line flag so lines do
 * not interleave. IRQL: any (xhciDbgMaskOn masks interrupts for the write).
 * Takes and lets go the line flag (a spin on an interlocked word, not a
 * kernel lock); after XHCI_DBG_LOCK_SPINS tries it writes the line without it
 * and counts the forcing. The caller holds no lock it needs. */
static VOID xhciDbgPortLine(const char *line, ULONG len)
{
    XHCI_DBG_MASK mask;
    ULONG spins;
    ULONG i;
    ULONG forced;
    BOOLEAN held;

    held = FALSE;
    mask = xhciDbgMaskOn();
    for (spins = 0; spins < XHCI_DBG_LOCK_SPINS; spins++) {
        if (xhciDbgLineFlag == 0 && xhciDbgXchg(&xhciDbgLineFlag, 1) == 0) {
            held = TRUE;
            break;
        }
        xhciDbgMaskOff(mask);
        mask = xhciDbgMaskOn();
    }
    for (i = 0; i < len; i++) {
        xhciDbgPortByte((UCHAR)line[i]);
    }
    if (held) {
        (VOID)xhciDbgXchg(&xhciDbgLineFlag, 0);
    } else {
        const char *p;

        forced = (ULONG)xhciDbgIncrement(&xhciDbgLineForced);
        for (p = xhciDbgPrefixText; *p != '\0'; p++) {
            xhciDbgPortByte((UCHAR)*p);
        }
        for (p = "dbg: line written without the line flag, lines="; *p != '\0'; p++) {
            xhciDbgPortByte((UCHAR)*p);
        }
        for (i = 8; i > 0; i--) {
            xhciDbgPortByte((UCHAR)xhciDbgHexDigits[(forced >> ((i - 1) * 4)) & 0xF]);
        }
        xhciDbgPortByte((UCHAR)'\n');
    }
    xhciDbgMaskOff(mask);
}
#endif /* XHCI_DBG_E9 */

/* One finished line, NUL-terminated, len bytes with its newline: the port
 * line first under XHCI_DBG_E9, then the debugger, as the core's channel
 * wrote it; but on VMM with the port written, the port line alone, since
 * rdc-winwdm's WINWDM.386 writes every DbgPrint line to port 0xE9 itself
 * and each line would be there twice (design record 0060, step W6;
 * question 1605; RdcuWsvcDbgSinks); on NT both, WDMHOST.SYS's DbgPrint
 * on NT 3.1 to 4.0 still writing the port a second time. IRQL: any; any
 * lock or none held; the debugger print is made at the caller's IRQL, as
 * before. */
VOID HcdDbgEmit(const char *line, ULONG len)
{
    RDCU_WSVC_U32 sinks;

#ifdef XHCI_DBG_E9
    sinks = RdcuWsvcDbgSinks(1, RdcuPlatIsVmm());
    if ((sinks & RDCU_WSVC_DBG_PORT) != 0) {
        xhciDbgPortLine(line, len);
    }
#else
    sinks = RdcuWsvcDbgSinks(0, RdcuPlatIsVmm());
#endif
    UNREFERENCED_PARAMETER(len);
    if ((sinks & RDCU_WSVC_DBG_DEBUGGER) != 0) {
        DbgPrint("%s", line);
    }
}

/* The word a line shows as its context: the current IRQL. IRQL: any; any
 * lock or none held. */
ULONG HcdDbgContext(VOID)
{
    return (ULONG)KeGetCurrentIrql();
}
#endif /* XHCI_DBG_TRACE */

/* IRQL: any; caller may hold the controller lock. The diagnostic build
 * has a bounded line channel. A release build drops context-free lines. */
RDCU_BOOL RdcuSvcLogLine(const char *text)
{
#ifdef XHCI_DBG_TRACE
    XhciDbgText(text);
    return RDCU_TRUE;
#else
    UNREFERENCED_PARAMETER(text);
    return RDCU_FALSE;
#endif
}
