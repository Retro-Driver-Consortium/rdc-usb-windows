/*
 * rdcumsbh.c - RDCUMSBV.VXD's polled build: the VMM host of rdc-usb-core's
 * host contract (design record 0049, section 13.4), the services of
 * src/include/rdcuhost.h (RdcuSvc*) over VMM, for the controller cores and
 * their enumeration linked into the -Own build. Written new for VMM; not
 * from rdc-usb-dos. rdc-usb-dos's src/dos/rdcusvc.c was read for the order
 * of answers and what each service does, and rdc-usb-windows's hostlib's
 * rdcvsvc.asm for the service numbers and register use of the VMM page and
 * registry services (facts); nothing of their code is taken.
 *
 * Every service runs inside a call into the VxD: ring 0, flat, one
 * processor, the polled path alone, delivery RDCU_IRQ_NONE from the start
 * (no interrupt handler is hooked). A wait parks the work entry on its own
 * stack: the work loop below calls RdcuCtlDeferred while it waits, never
 * the work entry itself, and the cancel word ends a wait.
 *
 * Memory: the heap is VMM's (_HeapAllocate, _HeapFree); a controller's
 * memory is _PageAllocate (aligned, contiguous, fixed, below 4 GB; PageUseAlign
 * so that VMM honours the alignment, the contiguity and the physical address)
 * with its physical address, its handle kept beside its linear address until
 * RdcuSvcDmaFree. PCI configuration through
 * mechanism #1's ports CF8h/CFCh by the compiler's _outpd/_inpd; the stall
 * and clock by the PIT (port 40h/43h). Locks are
 * interrupt-masking sections: a count for each, one owner, polled, no
 * thread, and no wait parks with a lock held. The log goes to the debug
 * port 0E9h as the probe writes its lines.
 *
 * The service numbers are VMM.H's, by value (the Windows 98 DDK), nothing
 * of the kit included: _HeapAllocate 0001004Fh,
 * _HeapFree 00010051h, _PageAllocate 00010053h, _PageFree 00010055h,
 * _MapPhysToLinear 0001006Ch. The ports by the compiler's intrinsics _inp,
 * _outp, _inpd and _outpd, not by assembly.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcumsbh.h"
#include "rdcumsbq.h"
#include "rdcumsbp.h"

#if !defined(_M_IX86)
#error rdcumsbh.c is built for x86 alone
#endif

/* the compiler's port intrinsics (no C library is linked; no header is
   included) */
void __cdecl _disable(void);
void __cdecl _enable(void);
#pragma intrinsic(_disable, _enable)

int __cdecl _inp(unsigned short Port);
int __cdecl _outp(unsigned short Port, int Value);
unsigned short __cdecl _inpw(unsigned short Port);
unsigned short __cdecl _outpw(unsigned short Port, unsigned short Value);
unsigned long __cdecl _inpd(unsigned short Port);
unsigned long __cdecl _outpd(unsigned short Port, unsigned long Value);
#pragma intrinsic(_inp, _outp, _inpw, _outpw, _inpd, _outpd)

#define BH_CF8          0x0CF8UL
#define BH_CFC          0x0CFCUL
#define BH_PIT_CH0      0x40
#define BH_PIT_CMD      0x43
#define BH_PIT_LATCH0   0x00
#define BH_DEBUG_PORT   0xE9
#define BH_PIT_HZ       1193182UL

#define BH_PAGE_FLAGS   (0x00000001UL | 0x00000002UL | 0x00000004UL | 0x00000008UL)  /* zero, use-align, contig, fixed */

/* ------------------------------------------------------------------ */
/* VMM services, by value                                             */
/* ------------------------------------------------------------------ */

static void *BhHeapAlloc(RDCU_U32 Bytes)
{
    RDCU_U32 p;

    _asm {
        push 1                 /* HEAPZEROINIT */
        push Bytes
        int 20h
        _emit 0x4F
        _emit 0x00
        _emit 0x01
        _emit 0x00
        add esp, 8
        mov p, eax
    }
    return (void *)p;
}

static void BhHeapFree(void *P)
{
    _asm {
        push 0
        push P
        int 20h
        _emit 0x51
        _emit 0x00
        _emit 0x01
        _emit 0x00
        add esp, 8
    }
}

/* _PageAllocate, its full form: nPages, pType (1, PG_SYS), VM (0),
   AlignMask, minPhys (0), maxPhys, *PhysAddr, flags; EAX the memory
   handle (0 on failure), EDX the ring-0 linear address, the physical
   address written to *Phys. */
static RDCU_U32 BhLastHnd, BhLastLin, BhLastPhys;  /* the last _PageAllocate's answer, for its failure line */

static void *BhPageAlloc(RDCU_U32 Pages, RDCU_U32 AlignMask, RDCU_U32 MaxPhys,
                         RDCU_U32 Flags, RDCU_U32 *Phys, RDCU_U32 *Handle)
{
    RDCU_U32 hnd, lin, phys = 0;

    _asm {
        push ebx
        push esi
        push edi
        push Flags
        lea eax, phys
        push eax
        push MaxPhys
        push 0
        push AlignMask
        push 0
        push 1
        push Pages
        int 20h
        _emit 0x53
        _emit 0x00
        _emit 0x01
        _emit 0x00
        add esp, 32
        mov hnd, eax
        mov lin, edx
        pop edi
        pop esi
        pop ebx
    }
    BhLastHnd = hnd;
    BhLastLin = lin;
    BhLastPhys = phys;
    if (hnd == 0 || lin == 0) {
        return 0;
    }
    *Phys = phys;
    *Handle = hnd;
    return (void *)lin;
}

static void BhPageFree(RDCU_U32 Handle, RDCU_U32 Flags)
{
    _asm {
        push esi
        push edi
        push Flags
        push Handle
        int 20h
        _emit 0x55
        _emit 0x00
        _emit 0x01
        _emit 0x00
        add esp, 8
        pop edi
        pop esi
    }
}

/* _MapPhysToLinear: phys, length, flags (0, uncached); EAX the linear
   address, FFFFFFFFh or 0 refused. */
static volatile void *BhMapPhys(RDCU_U32 Phys, RDCU_U32 Len)
{
    RDCU_U32 lin = 0;

    _asm {
        push ebx
        push esi
        push edi
        push 0
        push Len
        push Phys
        int 20h
        _emit 0x6C
        _emit 0x00
        _emit 0x01
        _emit 0x00
        add esp, 12
        mov lin, eax
        pop edi
        pop esi
        pop ebx
    }
    if (lin == 0 || lin == 0xFFFFFFFFUL) {
        return 0;
    }
    return (volatile void *)lin;
}

/* ------------------------------------------------------------------ */
/* PCI configuration: mechanism #1                                    */
/* ------------------------------------------------------------------ */

static RDCU_U32 BhPciRead(struct RdcuHost *H, RDCU_U32 Offset, RDCU_U32 Length)
{
    RDCU_U32 v, b, d, f;

    RdcuMsBhEnter();
    b = (H->bdf >> 8) & 0xFFUL;
    d = (H->bdf >> 3) & 0x1FUL;
    f = H->bdf & 0x7UL;
    (void)_outpd((unsigned short)BH_CF8, RdcuMsBqPciAddr(b, d, f, Offset & ~3UL));
    v = _inpd((unsigned short)BH_CFC);
    RdcuMsBhLeave();
    v >>= (Offset & 3UL) * 8UL;
    if (Length == 1) {
        return v & 0xFFUL;
    }
    if (Length == 2) {
        return v & 0xFFFFUL;
    }
    return v;
}

static void BhPciWrite(struct RdcuHost *H, RDCU_U32 Offset, RDCU_U32 Value, RDCU_U32 Length)
{
    RDCU_U32 b, d, f;

    RdcuMsBhEnter();
    b = (H->bdf >> 8) & 0xFFUL;
    d = (H->bdf >> 3) & 0x1FUL;
    f = H->bdf & 0x7UL;
    (void)_outpd((unsigned short)BH_CF8, RdcuMsBqPciAddr(b, d, f, Offset & ~3UL));
    if (Length == 1) (void)_outp((unsigned short)(BH_CFC + (Offset & 3)), (int)Value);
    else if (Length == 2) (void)_outpw((unsigned short)(BH_CFC + (Offset & 2)), (unsigned short)Value);
    else (void)_outpd((unsigned short)BH_CFC, Value);
    RdcuMsBhLeave();
}

/* ------------------------------------------------------------------ */
/* The log, the clock, the stall                                      */
/* ------------------------------------------------------------------ */

void RdcuMsBhLog(const char *Text)
{
    while (*Text != '\0') {
        (void)_outp(BH_DEBUG_PORT, (int)(unsigned char)*Text);
        Text++;
    }
    (void)_outp(BH_DEBUG_PORT, '\n');
}

RDCU_U32 RdcuMsBhDeadline;
int RdcuMsBhExpired(void)
{
    return !RdcuMsBqAdmit(RdcuSvcClockMs(), RdcuMsBhDeadline);
}

/* VMM's system time (Get_System_Time 0001003Fh, EAX: milliseconds since
   Windows started); an asynchronous service, callable with interrupts
   masked. */
static RDCU_U32 BhSysTime(void)
{
    RDCU_U32 t;

    _asm {
        int 20h
        _emit 0x3F
        _emit 0x00
        _emit 0x01
        _emit 0x00
        mov t, eax
    }
    return t;
}

/* The clock (record 0049, question 1146): the PIT sampled inside a polled
   span, VMM's system time across the gaps between spans (rdcumsbq.c). */
static RDCUMS_BQ_CLOCK BhClk;
static RDCU_U32 BhResMs = 1;        /* the declared resolution (RdcuMsBhClockStep) */
static int BhClkOn;
static RDCU_U32 BhMs;
static RDCUMS_BP_PIT BhPit;
static RDCU_U32 BhPitLast;

void RdcuMsBhClock(void)
{
    unsigned int count;
    RDCU_U32 ticks, delta, sys;
    /* the PIT and the system time read together, interrupts masked, so that
       no time passes between them to be counted by both */
    RdcuMsBhEnter();
    (void)_outp(BH_PIT_CMD, BH_PIT_LATCH0);
    count = (unsigned int)(_inp(BH_PIT_CH0) & 255);
    count |= (unsigned int)(_inp(BH_PIT_CH0) & 255) << 8;
    sys = BhSysTime();
    ticks = RdcuMsBpPitAdvance(&BhPit, count);
    delta = ticks - BhPitLast;
    BhPitLast = ticks;
    if (!BhClkOn) {
        RdcuMsBqClockInit(&BhClk, sys);
        BhClkOn = 1;
    }
    BhMs = RdcuMsBqClockTick(&BhClk, delta, sys);
    RdcuMsBhLeave();
}

RDCU_U32 RdcuMsBhClockMs(void)
{
    return BhMs;
}

/* The system time's step over Ms milliseconds of polling (by the PIT),
   the resolution to declare, 0 when the clock is refused. */
RDCU_U32 RdcuMsBhClockStep(RDCU_U32 Ms)
{
    RDCUMS_BQ_STEP s;
    RDCU_U32 i;

    RdcuMsBqStepInit(&s);
    for (i = 0; i < Ms * 10UL; i++) {
        RdcuMsBqStepNote(&s, BhSysTime());
        RdcuMsBhStallUs(100);
    }
    BhResMs = RdcuMsBqStepResolution(&s);
    if (BhResMs == 0) {
        i = 0;
        BhResMs = 1;
    } else {
        i = BhResMs;
    }
    return i;
}

void RdcuMsBhStallUs(RDCU_U32 Us)
{
    /* Sample continuously; no VMM event or interrupt must run to end a wait.
       Short slices keep both arithmetic and the PIT's wrap observable. */
    while (Us != 0) {
        RDCU_U32 slice = Us > 1000 ? 1000 : Us;
        RDCU_U32 begin, want = (slice * BH_PIT_HZ + 999999UL) / 1000000UL;
        RdcuMsBhClock();
        begin = BhPitLast;
        do { RdcuMsBhClock(); } while ((RDCU_U32)(BhPitLast - begin) < want);
        Us -= slice;
    }
}

/* ------------------------------------------------------------------ */
/* The state                                                          */
/* ------------------------------------------------------------------ */

struct RdcuHost RdcuMsBhHcs[RDCUMS_BH_HCS];
RDCU_U32 RdcuMsBhN;
struct RdcuMsBhDev RdcuMsBhDevs[RDCUMS_BH_DEVS];
struct RdcuMsBhBind RdcuMsBhBind;

static RDCUMS_BQ_LOCK BhLock;       /* the sections' depth and the outermost entry's IF */
#define BhLockHeld (BhLock.Depth)    /* the sum of the lock depths */

/* Interrupt-masking sections with saved flags (rdcumsbq.c): the hook may be
   entered with interrupts masked, Device_Init with them enabled; the
   outermost leave gives back what the outermost enter found. The state is
   changed only with interrupts masked. */
void RdcuMsBhEnter(void)
{
    RDCU_U32 fl;

    _asm {
        pushfd
        pop eax
        mov fl, eax
    }
    _disable();
    RdcuMsBqLockEnter(&BhLock, fl);
}
void RdcuMsBhLeave(void)
{
    if (RdcuMsBqLockLeave(&BhLock)) {
        _enable();
    }
}

const RDCU_CORE *const RdcuCoreList[] = {
    &RdcuCoreUhci, &RdcuCoreOhci, &RdcuCoreEhci, &RdcuCoreXhci, RDCU_NULL
};

/* ------------------------------------------------------------------ */
/* Memory                                                             */
/* ------------------------------------------------------------------ */

static void BhLogKv(const char *What, const char *const *Keys, const RDCU_U32 *Values, RDCU_U32 Count);
static RDCU_U32 BhAllocFails;       /* failure lines written, at most 16 */

void *RdcuSvcMemAlloc(RDCU_SIZE size)
{
    void *p = BhHeapAlloc((RDCU_U32)size);

    if (p == RDCU_NULL && BhAllocFails < 16) {
        static const char *const keys[1] = { "size" };
        RDCU_U32 v = (RDCU_U32)size;
        BhAllocFails++;
        BhLogKv("rdcumsbv: heap allocation refused", keys, &v, 1);
    }
    return p;
}

void RdcuSvcMemFree(void *p)
{
    if (p != RDCU_NULL) {
        BhHeapFree(p);
    }
}

/* Each controller block's handle beside its linear address: _PageFree takes
   the handle, the core gives back the linear address. */
struct BhPage {
    struct BhPage *next;
    void *lin;
    RDCU_U32 handle;
};
static struct BhPage *BhPages;

/* "<what> k=v k=v ..." with each value in hex, at most 8 pairs */
static void BhLogKv(const char *What, const char *const *Keys, const RDCU_U32 *Values, RDCU_U32 Count)
{
    char line[200];
    RDCU_U32 n = 0, i, d;
    const char *s;

    for (s = What; *s != '\0' && n < sizeof(line) - 1; s++) {
        line[n++] = *s;
    }
    for (i = 0; i < Count && n < sizeof(line) - 20; i++) {
        line[n++] = ' ';
        for (s = Keys[i]; *s != '\0' && n < sizeof(line) - 12; s++) {
            line[n++] = *s;
        }
        line[n++] = '=';
        for (d = 0; d < 8; d++) {
            RDCU_U32 nib = (Values[i] >> (28 - 4 * d)) & 15UL;
            line[n++] = (char)(nib < 10 ? '0' + nib : 'a' + nib - 10);
        }
    }
    line[n] = '\0';
    RdcuMsBhLog(line);
}

static void BhDmaFail(const char *Why, RDCU_SIZE Size, RDCU_SIZE Align, RDCU_SIZE Boundary,
                      RDCU_U32 Pages, RDCU_U32 Mask)
{
    static const char *const keys[8] = { "size", "align", "boundary", "pages", "mask", "hnd", "lin", "phys" };
    RDCU_U32 v[8];

    if (BhAllocFails >= 16) {
        return;
    }
    BhAllocFails++;
    v[0] = (RDCU_U32)Size; v[1] = (RDCU_U32)Align; v[2] = (RDCU_U32)Boundary;
    v[3] = Pages; v[4] = Mask; v[5] = BhLastHnd; v[6] = BhLastLin; v[7] = BhLastPhys;
    BhLogKv(Why, keys, v, 8);
}

void *RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE size, RDCU_SIZE align,
                      RDCU_SIZE boundary, RDCU_DEVADDR *devaddr)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    RDCU_U32 phys = 0, hnd = 0, pages, mask, maxpg;
    struct BhPage *rec;
    void *p;

    *devaddr = 0;
    BhLastHnd = 0;              /* this call's answer only, 0 until it asks */
    BhLastLin = 0;
    BhLastPhys = 0;
    if (!RdcuMsBqDmaPlan(size, align, boundary, &pages, &mask, &maxpg)) {
        BhDmaFail("rdcumsbv: dma refused: arguments", size, align, boundary, 0, 0);
        return RDCU_NULL;
    }
    rec = (struct BhPage *)BhHeapAlloc(sizeof(*rec));
    if (rec == RDCU_NULL) {
        BhDmaFail("rdcumsbv: dma refused: no heap for its record", size, align, boundary, pages, mask);
        return RDCU_NULL;
    }
    p = BhPageAlloc(pages, mask, maxpg, BH_PAGE_FLAGS, &phys, &hnd);
    if (p == RDCU_NULL) {
        BhDmaFail("rdcumsbv: dma refused: _PageAllocate", size, align, boundary, pages, mask);
    }
    if (p != RDCU_NULL && !RdcuMsBqDmaOk(phys, size, align, boundary)) {
        BhDmaFail("rdcumsbv: dma refused: physical address", size, align, boundary, pages, mask);
        BhPageFree(hnd, 0);
        p = RDCU_NULL;
    }
    if (p == RDCU_NULL) {
        BhHeapFree(rec);
        return RDCU_NULL;
    }
    rec->lin = p;
    rec->handle = hnd;
    RdcuMsBhEnter();
    rec->next = BhPages;
    BhPages = rec;
    RdcuMsBhLeave();
    *devaddr = (RDCU_DEVADDR)phys;
    (void)h;
    return p;
}

void RdcuSvcDmaFree(RDCU_HOST *host, void *p, RDCU_SIZE size)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    struct BhPage **at, *rec = RDCU_NULL;

    (void)size;
    if (h->dma_kept || p == RDCU_NULL) {
        return;
    }
    RdcuMsBhEnter();
    for (at = &BhPages; *at != RDCU_NULL; at = &(*at)->next) {
        if ((*at)->lin == p) {
            rec = *at;
            *at = rec->next;
            break;
        }
    }
    RdcuMsBhLeave();
    if (rec == RDCU_NULL) {
        RdcuMsBhLog("rdcumsbv: a controller block given back that was never given: kept");
        return;
    }
    BhPageFree(rec->handle, 0);
    BhHeapFree(rec);
}

void RdcuSvcDmaKeep(RDCU_HOST *host)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    if (!h->dma_kept) {
        RdcuMsBhLog("rdcumsbv: a controller's memory kept for the run: its halt was not proven");
    }
    h->dma_kept = 1;
}

RDCU_STATUS RdcuSvcBusMasterOff(RDCU_HOST *host)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    RDCU_U32 cmd = BhPciRead(h, 4, 2);

    if (cmd == 0xFFFFUL) {
        return RDCU_OK;
    }
    BhPciWrite(h, 4, cmd & ~4UL, 2);
    cmd = BhPciRead(h, 4, 2);
    return (cmd == 0xFFFFUL || (cmd & 4UL) == 0) ? RDCU_OK : RDCU_E_FAILED;
}

/* ------------------------------------------------------------------ */
/* Locks, atomics                                                     */
/* ------------------------------------------------------------------ */

static RDCU_TOKEN BhTake(RDCU_U32 *depth)
{
    RdcuMsBhEnter();
    (*depth)++;
    return 0;
}

static void BhGive(RDCU_U32 *depth)
{
    if (*depth != 0) {
        (*depth)--;
        RdcuMsBhLeave();
    }
}

RDCU_TOKEN RdcuSvcCtlLock(RDCU_HOST *host) { return BhTake(&((struct RdcuHost *)host)->lock_depth); }
void RdcuSvcCtlUnlock(RDCU_HOST *host, RDCU_TOKEN token) { (void)token; BhGive(&((struct RdcuHost *)host)->lock_depth); }
RDCU_TOKEN RdcuSvcPollLock(RDCU_HOST *host) { return BhTake(&((struct RdcuHost *)host)->poll_depth); }
void RdcuSvcPollUnlock(RDCU_HOST *host, RDCU_TOKEN token) { (void)token; BhGive(&((struct RdcuHost *)host)->poll_depth); }
RDCU_TOKEN RdcuSvcStageLock(RDCU_HOST *host) { return BhTake(&((struct RdcuHost *)host)->stage_depth); }
void RdcuSvcStageUnlock(RDCU_HOST *host, RDCU_TOKEN token) { (void)token; BhGive(&((struct RdcuHost *)host)->stage_depth); }
RDCU_TOKEN RdcuSvcTimerLock(RDCU_HOST *host) { return BhTake(&((struct RdcuHost *)host)->timer_depth); }
void RdcuSvcTimerUnlock(RDCU_HOST *host, RDCU_TOKEN token) { (void)token; BhGive(&((struct RdcuHost *)host)->timer_depth); }

RDCU_BOOL RdcuSvcSerialHold(RDCU_HOST *host, RDCU_DEV *dev)
{
    (void)host;
    (void)dev;
    return RDCU_TRUE;
}

void RdcuSvcSerialUnhold(RDCU_HOST *host)
{
    (void)host;
}

RDCU_U32 RdcuSvcAtomicAdd(volatile RDCU_U32 *p, RDCU_I32 delta)
{
    RDCU_U32 value;
    RdcuMsBhEnter();
    value = *p += (RDCU_U32)delta;
    RdcuMsBhLeave();
    return value;
}

RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    RDCU_U32 old;

    RdcuMsBhEnter();
    old = *p;
    *p = value;
    RdcuMsBhLeave();
    return old;
}

RDCU_U32 RdcuSvcIrqSync(RDCU_HOST *host, RDCU_IRQ_FN fn, void *context)
{
    RDCU_U32 value;
    (void)host;
    RdcuMsBhEnter();
    value = fn(context);
    RdcuMsBhLeave();
    return value;
}

void RdcuSvcDeliveryPolled(RDCU_HOST *host)
{
    ((struct RdcuHost *)host)->polled_told++;
}

/* ------------------------------------------------------------------ */
/* Time                                                               */
/* ------------------------------------------------------------------ */

void RdcuSvcStall(RDCU_U32 us)
{
    RdcuMsBhStallUs(us);
}

/* ---- The work entry's own stack (record 0007; the contract's "wait
   degrades"). RdcuCtlWork runs on a stack of its own controller's, never
   on the VxD's entry stack. A wait inside it with no lock held polls
   within the call's budget and then parks: it switches back to the stack
   of the pass that called the work entry, which reports RDCU_WORK_PARKED
   with the wait's end and goes on to the other controllers; a later call
   switches back and the wait goes on. A wait anywhere else (a start, a
   create, the class binding's service) cannot park and is served inline.
   Every controller started has its stack: the body refuses to start one
   whose stack it could not allocate. One presentation to the class runs
   at a time (rdcumsbo.c, BhPresent).
   The switch keeps EBX, ESI, EDI and EBP on the stack it leaves and carries
   EFLAGS through unchanged (a switch is made only with no section held, so
   IF is the resumer's own);
   the segment registers are the flat ring-0 ones on both sides. ---- */

#define RDCUMS_BH_W_NONE    0u      /* not on its stack: the next call starts afresh */
#define RDCUMS_BH_W_RUNNING 1u
#define RDCUMS_BH_W_PARKED  2u
#define RDCUMS_BH_W_DONE    3u
#define BH_WORK_BUDGET_MS   2u      /* a call's inline polling before it parks */

static struct RdcuHost *BhWorkCur;  /* the controller whose work stack runs */
RDCU_HOST *RdcuMsBhPresenter;       /* set and cleared by the body's presentation (rdcumsbo.c) */

static __declspec(naked) void __cdecl BhSwitch(RDCU_U32 *Save, RDCU_U32 To)
{
    (void)Save;   /* read from the stack below: a naked function has no frame */
    (void)To;
    _asm {
        mov eax, [esp+4]
        mov edx, [esp+8]
        push ebp
        push ebx
        push esi
        push edi
        mov [eax], esp
        mov esp, edx
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}

/* A fresh stack's first frame returns here. It is never returned from:
   once RdcuCtlWork has answered it switches back for good, and the next
   call builds a fresh frame. */
static void __cdecl BhWorkBody(void)
{
    struct RdcuHost *h = BhWorkCur;
    RDCU_U32 nb = 0;

    h->work_ret = RdcuCtlWork(h->ctl, &nb);
    h->work_nb = nb;
    h->work_state = RDCUMS_BH_W_DONE;
    BhSwitch(&h->work_sp, h->core_sp);
    for (;;) {
    }
}

static int BhParkable(struct RdcuHost *h)
{
    RDCU_U32 here = (RDCU_U32)&here;
    RDCU_U32 lo = (RDCU_U32)h->work_stack;

    return BhWorkCur == h && h->work_state == RDCUMS_BH_W_RUNNING && h->work_stack != RDCU_NULL &&
           here >= lo && here < lo + RDCUMS_BH_WORK_STACK && BhLockHeld == 0;
}

static int BhBudgetSpent(struct RdcuHost *h)
{
    return (RDCU_I32)(RdcuSvcClockMs() - h->call_t0) >= (RDCU_I32)BH_WORK_BUDGET_MS;
}

/* back to the pass's stack; returns when a later call resumes the entry */
static void BhPark(struct RdcuHost *h, RDCU_U32 End, void *Ev)
{
    h->park_nb = End;
    h->park_ev = Ev;
    h->work_state = RDCUMS_BH_W_PARKED;
    h->parks++;
    BhSwitch(&h->work_sp, h->core_sp);
}

/* RdcuCtlWork on its own stack: its answer, or RDCU_WORK_PARKED with the
   parked wait's end in *Nb. */
static RDCU_U32 BhWorkCall(struct RdcuHost *h, RDCU_U32 *Nb)
{
    RDCU_U32 *p;

    if (h->work_stack == RDCU_NULL) {
        *Nb = RdcuSvcClockMs() + 1000UL;    /* never started so (rdcumsbo.c) */
        return RDCU_WORK_IDLE;
    }
    if (h->work_state != RDCUMS_BH_W_PARKED) {
        p = h->work_stack + RDCUMS_BH_WORK_STACK / 4;
        *--p = 0;                       /* BhWorkBody's return address: none */
        *--p = (RDCU_U32)BhWorkBody;    /* the switch's return */
        *--p = 0;                       /* ebp */
        *--p = 0;                       /* ebx */
        *--p = 0;                       /* esi */
        *--p = 0;                       /* edi */
        h->work_sp = (RDCU_U32)p;
    }
    h->work_state = RDCUMS_BH_W_RUNNING;
    h->call_t0 = RdcuSvcClockMs();
    BhWorkCur = h;
    BhSwitch(&h->core_sp, h->work_sp);
    BhWorkCur = RDCU_NULL;
    if (h->work_state == RDCUMS_BH_W_PARKED) {
        *Nb = h->park_nb;
        return RDCU_WORK_PARKED;
    }
    h->work_state = RDCUMS_BH_W_NONE;
    *Nb = h->work_nb;
    return h->work_ret;
}

RDCU_U32 RdcuMsBhParked(void)
{
    RDCU_U32 i, n = 0;

    for (i = 0; i < RdcuMsBhN; i++) {
        if (RdcuMsBhHcs[i].work_state == RDCUMS_BH_W_PARKED) {
            n++;
        }
    }
    return n;
}

/* The cancel word for the waits here and for every reader of
   RdcuSvcWaitCancelled. */
static RDCU_U32 BhCancel(struct RdcuHost *h)
{
    /* the word as the contract's own paths set it (a stop, a removal),
       never by the enumeration window, which only closes admission
       (plan step C: the controllers go on serving after it) */
    return h->cancel;
}

RDCU_U32 RdcuSvcSleep(RDCU_HOST *host, RDCU_U32 ms)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    /* a wait never ends early: a nonzero wait is lengthened by one step of
       the declared resolution (the count may step by that much at once) */
    RDCU_U32 due = RdcuSvcClockMs() + ms + (ms != 0 ? BhResMs : 0UL);

    for (;;) {
        RDCU_U32 cur = RdcuSvcClockMs();
        if ((RDCU_I32)(cur - due) >= 0) {
            return RDCU_WAIT_ELAPSED;
        }
        if (BhCancel(h) != RDCU_CANCEL_NONE) {
            return RDCU_WAIT_CANCELLED;
        }
        if (BhParkable(h) && BhBudgetSpent(h)) {
            BhPark(h, due, RDCU_NULL);
            continue;
        }
        (void)RdcuCtlInterrupt(h->ctl);
        RdcuCtlDeferred(h->ctl);
        if (RdcuMsBhBind.tick != 0) RdcuMsBhBind.tick();
    }
}

RDCU_U32 RdcuSvcClockMs(void)
{
    RdcuMsBhClock();
    return RdcuMsBhClockMs();
}

/* Polled host, any context; controller lock may be held. Mask interrupts
   across sampling and reading both clock words. No contract lock or wait. */
RDCU_U32 RdcuSvcClockUnits(void)
{
    RDCU_U32 units;

    RdcuMsBhEnter();
    RdcuMsBhClock();
    units = RdcuMsBqClockUnits(&BhClk);
    RdcuMsBhLeave();
    return units;
}

void RdcuSvcClockFine(RDCU_U32 *lo, RDCU_U32 *hi, RDCU_U32 *cpu)
{
    if (lo != RDCU_NULL) {
        *lo = RdcuSvcClockMs();
    }
    if (hi != RDCU_NULL) {
        *hi = 0;
    }
    if (cpu != RDCU_NULL) {
        *cpu = 0;
    }
}

void RdcuSvcKick(RDCU_HOST *host)
{
    ((struct RdcuHost *)host)->kick = 1;
}

void RdcuSvcWakeWork(RDCU_HOST *host)
{
    ((struct RdcuHost *)host)->wake = 1;
}

void RdcuSvcDeferAt(RDCU_HOST *host, RDCU_U32 ms)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    RDCU_U32 due = RdcuSvcClockMs() + ms + (ms != 0 ? BhResMs : 0UL);   /* never before the deadline */

    if (!h->defer_set || (RDCU_I32)(due - h->defer_due) < 0) {
        h->defer_due = due;
    }
    h->defer_set = 1;
}

void RdcuSvcTickWant(RDCU_HOST *host, RDCU_U32 us)
{
    (void)host;
    (void)us;
}

/* ------------------------------------------------------------------ */
/* Events                                                             */
/* ------------------------------------------------------------------ */

typedef struct {
    volatile RDCU_U32 signaled;
    RDCU_U32 kind;
} BH_EV;

#define BH_EV(e) ((BH_EV *)(void *)(e))

void RdcuSvcEventInit(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 kind)
{
    (void)host;
    BH_EV(ev)->signaled = 0;
    BH_EV(ev)->kind = kind;
}

void RdcuSvcEventSet(RDCU_HOST *host, RDCU_EVENT *ev)
{
    (void)host;
    BH_EV(ev)->signaled = 1;
}

void RdcuSvcEventReset(RDCU_HOST *host, RDCU_EVENT *ev)
{
    (void)host;
    BH_EV(ev)->signaled = 0;
}

RDCU_U32 RdcuSvcEventWait(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 ms)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    RDCU_U32 due = RdcuSvcClockMs() + ms + (ms != 0 ? BhResMs : 0UL);
    RDCU_U32 r = RDCU_WAIT_TIMED_OUT;

    for (;;) {
        if (BhCancel(h) != RDCU_CANCEL_NONE) {
            r = RDCU_WAIT_CANCELLED;
            break;
        }
        if (BH_EV(ev)->signaled != 0) {
            r = RDCU_WAIT_SIGNALLED;
            break;
        }
        if ((RDCU_I32)(RdcuSvcClockMs() - due) >= 0) {
            break;
        }
        if (BhParkable(h) && BhBudgetSpent(h)) {
            BhPark(h, due, ev);
            continue;
        }
        (void)RdcuCtlInterrupt(h->ctl);
        RdcuCtlDeferred(h->ctl);
        if (RdcuMsBhBind.tick != 0) RdcuMsBhBind.tick();
    }
    if (r == RDCU_WAIT_SIGNALLED && BH_EV(ev)->kind == RDCU_EVENT_SYNCHRONIZATION) {
        BH_EV(ev)->signaled = 0;
    }
    return r;
}

void RdcuSvcWaitCancel(RDCU_HOST *host, RDCU_U32 reason)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    if (reason != RDCU_CANCEL_STOPPING && reason != RDCU_CANCEL_GONE) {
        return;
    }
    if (h->cancel != RDCU_CANCEL_GONE) {
        h->cancel = reason;
    }
}

RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *host)
{
    return BhCancel((struct RdcuHost *)host);
}

/* ------------------------------------------------------------------ */
/* PCI configuration and mappings                                     */
/* ------------------------------------------------------------------ */

RDCU_STATUS RdcuSvcPciRead(RDCU_HOST *host, RDCU_U32 offset, void *buffer, RDCU_U32 length, RDCU_U32 *moved)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    unsigned char *b = (unsigned char *)buffer;
    RDCU_U32 i;

    *moved = 0;
    if (offset >= 256 || length > 256 - offset) {
        /* a read past the space's end: nothing moved, the buffer zeroed */
        for (i = 0; i < length; i++) {
            b[i] = 0;
        }
        return RDCU_E_SHORT;
    }
    for (i = 0; i < length; i++) {
        b[i] = (unsigned char)BhPciRead(h, offset + i, 1);
    }
    *moved = length;
    return RDCU_OK;
}

RDCU_STATUS RdcuSvcPciWrite(RDCU_HOST *host, RDCU_U32 offset, const void *buffer, RDCU_U32 length,
                            RDCU_U32 *moved)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    const unsigned char *b = (const unsigned char *)buffer;
    RDCU_U32 i;

    *moved = 0;
    if (offset >= 256 || length > 256 - offset) {
        return RDCU_E_PARAM;
    }
    for (i = 0; i < length; i++) {
        BhPciWrite(h, offset + i, b[i], 1);
    }
    *moved = length;
    return RDCU_OK;
}

RDCU_STATUS RdcuSvcPciReadAt(RDCU_HOST *host, RDCU_U32 bus, RDCU_U32 device, RDCU_U32 function, RDCU_U32 offset,
                             void *buffer, RDCU_U32 length, RDCU_U32 *moved)
{
    struct RdcuHost *h = (struct RdcuHost *)host;
    unsigned char *b = (unsigned char *)buffer;
    RDCU_U32 i, save;

    (void)h;
    if (bus > 255 || device > 31 || function > 7 || offset >= 256 || length > 256 - offset) {
        for (i = 0; i < length; i++) {
            b[i] = 0;
        }
        *moved = 0;
        return RDCU_E_PARAM;
    }
    save = h->bdf;
    h->bdf = (bus << 8) | (device << 3) | function;
    for (i = 0; i < length; i++) {
        b[i] = (unsigned char)BhPciRead(h, offset + i, 1);
    }
    h->bdf = save;
    *moved = length;
    return RDCU_OK;
}

RDCU_STATUS RdcuSvcPciWriteAt(RDCU_HOST *host, RDCU_U32 bus, RDCU_U32 device, RDCU_U32 function, RDCU_U32 offset,
                              const void *buffer, RDCU_U32 length, RDCU_U32 *moved)
{
    (void)host;
    (void)bus;
    (void)device;
    (void)function;
    (void)offset;
    (void)buffer;
    (void)length;
    *moved = 0;
    return RDCU_E_NOT_SUPPLIED;
}

RDCU_STATUS RdcuSvcPhysMap(RDCU_HOST *host, RDCU_U32 address, RDCU_SIZE length, volatile void **va)
{
    (void)host;
    *va = BhMapPhys(address, (RDCU_U32)length);
    return *va != 0 ? RDCU_OK : RDCU_E_FAILED;
}

void RdcuSvcPhysUnmap(RDCU_HOST *host, volatile void *va, RDCU_SIZE length)
{
    (void)host;
    (void)va;
    (void)length;
}

RDCU_STATUS RdcuSvcXbufMap(RDCU_HOST *host, RDCU_XFER *xfer, RDCU_SIZE offset, RDCU_SIZE length, void **va)
{
    (void)host;
    (void)xfer;
    (void)offset;
    (void)length;
    *va = RDCU_NULL;
    return RDCU_E_NOT_SUPPLIED;
}

void RdcuSvcXbufUnmap(RDCU_HOST *host, RDCU_XFER *xfer, void *va)
{
    (void)host;
    (void)xfer;
    (void)va;
}

/* ------------------------------------------------------------------ */
/* The store and the settings                                         */
/* ------------------------------------------------------------------ */

RDCU_U32 RdcuSvcConfigPut(RDCU_HOST *host, RDCU_U32 setting, RDCU_U32 value, RDCU_U32 keep)
{
    (void)host;
    (void)setting;
    (void)value;
    return keep == RDCU_KEEP_PERSISTENT ? RDCU_STORE_NOT_KEPT : RDCU_STORE_FAILED;
}

RDCU_U32 RdcuSvcConfigGet(RDCU_HOST *host, RDCU_U32 setting, RDCU_U32 keep, RDCU_U32 *value)
{
    (void)host;
    (void)setting;
    (void)keep;
    *value = 0;
    return RDCU_STORE_ABSENT;
}

void RdcuMsBhSettings(RDCU_SETTING *t)
{
    static const RDCU_U32 def[RDCU_SET_COUNT] = {
        RDCU_SET_XHCI_COMMAND_TIMEOUT_DEFAULT, RDCU_SET_OHCI_OUT_PACKETS_DEFAULT,
        RDCU_SET_DEBUG_LEVEL_DEFAULT, RDCU_SET_HUB_MULTI_TT_DEFAULT,
        RDCU_SET_USB3_HUBS_DEFAULT, RDCU_SET_VENDOR_CONFIG_DEFAULT,
        RDCU_SET_AMD_SMBUS_REV_DEFAULT, RDCU_SET_MAX_PCI_BUS_DEFAULT,
        RDCU_SET_XHCI_EXTENDED_TBC_DEFAULT, RDCU_SET_ISO_QUEUE_MS_DEFAULT,
        RDCU_SET_XHCI_PACKET_ALIGN_DEFAULT, RDCU_SET_XHCI_DOORBELL_READBACK_DEFAULT,
        RDCU_SET_ISO_BEFORE_INTERRUPT_DEFAULT
    };
    RDCU_U32 i;

    for (i = 0; i < RDCU_SET_COUNT; i++) {
        t[i].Id = i;
        t[i].Value = def[i];
        t[i].State = RDCU_SET_ABSENT;
    }
    t[RDCU_SET_MAX_PCI_BUS].State = RDCU_SET_FOUND;
}

/* ------------------------------------------------------------------ */
/* Notices                                                            */
/* ------------------------------------------------------------------ */

void RdcuSvcReportFailed(RDCU_HOST *host, RDCU_U32 reason, const RDCU_FAIL_PLACE *place)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    (void)place;
    if (!h->failed) {
        RdcuMsBhLog("rdcumsbv: a controller declared failed by its core");
    }
    h->failed = 1;
    h->fail_reason = reason;
    RdcuSvcWakeWork(host);
}

void RdcuSvcXferKept(RDCU_HOST *host, RDCU_XFER *xfer)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    if (RdcuMsBhBind.xfer_kept != 0) {
        RdcuMsBhBind.xfer_kept(xfer);
    }
    h->kept_xfers++;
}

void RdcuSvcKeptDone(RDCU_HOST *host)
{
    ((struct RdcuHost *)host)->kept_done++;
}

RDCU_STATUS RdcuSvcCtlStep(RDCU_HOST *host, RDCU_U32 step)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    if (step < 4) {
        h->steps[step]++;
    }
    return RDCU_OK;
}

/* ------------------------------------------------------------------ */
/* The devices                                                        */
/* ------------------------------------------------------------------ */

RDCU_BOOL RdcuMsBhAddDev(struct RdcuHost *H, RDCU_DEV *Dev)
{
    RDCU_U32 i;

    for (i = 0; i < RDCUMS_BH_DEVS; i++) {
        if (RdcuMsBhDevs[i].dev == RDCU_NULL) {
            RdcuMsBhDevs[i].dev = Dev;
            RdcuMsBhDevs[i].host = H;
            return RDCU_TRUE;
        }
    }
    return RDCU_FALSE;
}

void RdcuMsBhDropDev(struct RdcuHost *H, RDCU_DEV *Dev)
{
    RDCU_U32 i;

    for (i = 0; i < RDCUMS_BH_DEVS; i++) {
        if (RdcuMsBhDevs[i].dev == Dev && RdcuMsBhDevs[i].host == H) {
            RdcuMsBhDevs[i].dev = RDCU_NULL;
            return;
        }
    }
}

RDCU_STATUS RdcuSvcDevPresent(RDCU_HOST *host, RDCU_DEV *dev)
{
    if (!RdcuMsBhAddDev((struct RdcuHost *)host, dev)) {
        /* past the device table no slot can name it: not given to the class */
        RdcuMsBhLog("rdcumsbv: a device presented past the host's table: not bound");
        return RDCU_OK;
    }
    if (RdcuMsBhBind.present != 0) {
        return RdcuMsBhBind.present(host, dev);
    }
    return RDCU_OK;
}

RDCU_U32 RdcuSvcDevAbsent(RDCU_HOST *host, RDCU_DEV *dev)
{
    RDCU_U32 t = 0;

    if (RdcuMsBhBind.absent != 0) {
        t = RdcuMsBhBind.absent(host, dev);
    }
    RdcuMsBhDropDev((struct RdcuHost *)host, dev);
    return t;
}

RDCU_BOOL RdcuSvcDevAbsentDone(RDCU_HOST *host, RDCU_U32 ticket)
{
    if (RdcuMsBhBind.absent_done != 0) {
        return RdcuMsBhBind.absent_done(host, ticket);
    }
    return RDCU_TRUE;
}

/* Polled work, no contract lock, no wait. This host has no keep clients. */
RDCU_U32 RdcuSvcDevClientState(RDCU_HOST *host, RDCU_DEV *dev)
{
    (void)host;
    (void)dev;
    return 0;
}

/* Polled work or deferred, controller lock held; no wait or lock taken.
   The binding submits transfers directly to the core. */
RDCU_BOOL RdcuSvcDevRequestsIdle(RDCU_HOST *host, RDCU_DEV *dev)
{
    (void)host;
    (void)dev;
    return RDCU_TRUE;
}

/* The Own builder also accepts contracts before RetryFacts was declared. */
#if RDCU_CONTRACT_MAJOR != 0 || RDCU_CONTRACT_MINOR >= 27
/* Polled work or deferred, controller lock held. No wait or lock taken.
   The host runs powered and has no message delivery or suspend path. */
void RdcuSvcRetryFacts(RDCU_HOST *host, RDCU_RETRY_FACTS *out)
{
    struct RdcuHost *h = (struct RdcuHost *)host;

    out->MessageLost = 0;
    out->MessageBarred = 0;
    out->MessageQueryReleased = 0;
    out->MessageRemoval = 0;
    out->Powered = 1;
    out->SuspendedWhilePowered = 0;
    out->Started = (h->state == RDCUMS_BH_STARTED);
    out->WindowLive = (h->regs != RDCU_NULL);
    out->LifetimeAdmitted = out->Started && h->cancel == RDCU_CANCEL_NONE;
}
#endif

RDCU_STATUS RdcuSvcDevRefunction(RDCU_HOST *host, RDCU_DEV *dev)
{
    (void)host;
    (void)dev;
    return RDCU_OK;
}

void RdcuSvcDevDormantAll(RDCU_HOST *host)
{
    (void)host;
}

void RdcuSvcDevResetBegin(RDCU_HOST *host, RDCU_DEV *dev)
{
    (void)host;
    if (RdcuMsBhBind.reset_begin != 0) {
        RdcuMsBhBind.reset_begin(dev);
    }
}

RDCU_STATUS RdcuSvcDevResetRestore(RDCU_HOST *host, RDCU_DEV *dev)
{
    (void)host;
    if (RdcuMsBhBind.reset_restore != 0) {
        return RdcuMsBhBind.reset_restore(dev);
    }
    return RDCU_OK;
}

void RdcuSvcDevResetEnd(RDCU_HOST *host, RDCU_DEV *dev, RDCU_STATUS status)
{
    (void)host;
    if (RdcuMsBhBind.reset_end != 0) {
        RdcuMsBhBind.reset_end(dev, status);
    }
}

/* ------------------------------------------------------------------ */
/* The log                                                            */
/* ------------------------------------------------------------------ */

RDCU_BOOL RdcuSvcLogLine(const char *text)
{
    RdcuMsBhLog(text);
    return RDCU_TRUE;
}

/* ------------------------------------------------------------------ */
/* Registers and I/O                                                  */
/* ------------------------------------------------------------------ */

RDCU_U8 RdcuSvcRegRead8(volatile void *base, RDCU_U32 offset) { return *((volatile RDCU_U8 *)base + offset); }
RDCU_U16 RdcuSvcRegRead16(volatile void *base, RDCU_U32 offset) { return *(volatile RDCU_U16 *)((volatile RDCU_U8 *)base + offset); }
RDCU_U32 RdcuSvcRegRead32(volatile void *base, RDCU_U32 offset) { return *(volatile RDCU_U32 *)((volatile RDCU_U8 *)base + offset); }
void RdcuSvcRegWrite8(volatile void *base, RDCU_U32 offset, RDCU_U8 value) { *((volatile RDCU_U8 *)base + offset) = value; }
void RdcuSvcRegWrite16(volatile void *base, RDCU_U32 offset, RDCU_U16 value) { *(volatile RDCU_U16 *)((volatile RDCU_U8 *)base + offset) = value; }
void RdcuSvcRegWrite32(volatile void *base, RDCU_U32 offset, RDCU_U32 value) { *(volatile RDCU_U32 *)((volatile RDCU_U8 *)base + offset) = value; }

RDCU_U8 RdcuSvcIoIn8(RDCU_U32 port) { return (RDCU_U8)(_inp((unsigned short)port) & 0xFF); }
RDCU_U16 RdcuSvcIoIn16(RDCU_U32 port) { return _inpw((unsigned short)port); }
RDCU_U32 RdcuSvcIoIn32(RDCU_U32 port) { return _inpd((unsigned short)port); }
void RdcuSvcIoOut8(RDCU_U32 port, RDCU_U8 value) { (void)_outp((unsigned short)port, (int)value); }
void RdcuSvcIoOut16(RDCU_U32 port, RDCU_U16 value) { (void)_outpw((unsigned short)port, value); }
void RdcuSvcIoOut32(RDCU_U32 port, RDCU_U32 value) { (void)_outpd((unsigned short)port, value); }

/* ------------------------------------------------------------------ */
/* The work loop                                                      */
/* ------------------------------------------------------------------ */

RDCU_U32 RdcuMsBhPass(void)
{
    RDCU_U32 i, owed = 0;

    for (i = 0; i < RdcuMsBhN; i++) {
        struct RdcuHost *h = &RdcuMsBhHcs[i];

        if (h->state != RDCUMS_BH_STARTED || h->ctl == RDCU_NULL) {
            continue;
        }
        (void)RdcuCtlInterrupt(h->ctl);
        RdcuCtlDeferred(h->ctl);
        if (h->kick != 0) {
            h->kick = 0;
            RdcuCtlDeferred(h->ctl);
        }
        if (h->defer_set != 0 && (RDCU_I32)(RdcuSvcClockMs() - h->defer_due) >= 0) {
            h->defer_set = 0;
            RdcuCtlDeferred(h->ctl);
        }
        /* PASS_DONE and IDLE: at not_before or sooner on a wake; PARKED:
           also when the cancel word is set or the parked wait's event is */
        if (h->wake != 0 || (RDCU_I32)(RdcuSvcClockMs() - h->not_before) >= 0 ||
            (h->work_last == RDCU_WORK_PARKED &&
             (BhCancel(h) != RDCU_CANCEL_NONE ||
              (h->park_ev != RDCU_NULL && BH_EV(h->park_ev)->signaled != 0)))) {
            RDCU_U32 nb = 0;

            h->wake = 0;
            h->work_last = BhWorkCall(h, &nb);
            if (h->work_last == RDCU_WORK_PASS_DONE || h->work_last == RDCU_WORK_PARKED) {
                h->not_before = nb;
                owed = 1;
            } else if (h->work_last == RDCU_WORK_IDLE) {
                h->not_before = RdcuSvcClockMs() + h->started.WorkPeriodMs;
            }
        }
    }
    if (RdcuMsBhBind.tick != 0) RdcuMsBhBind.tick();
    /* the class's service issues commands of its own (a pending rescan's
       READ CAPACITY among them) through a unit's storage instance, which a
       presentation parked inside the class binding may be using: none while
       one runs */
    if (RdcuMsBhBind.service != 0 && RdcuMsBhPresenter == RDCU_NULL) {
        RdcuMsBhBind.service();
    }
    return owed;
}
