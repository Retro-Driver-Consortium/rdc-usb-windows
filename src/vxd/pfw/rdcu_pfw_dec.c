/*
 * rdcu_pfw_dec.c - RDCUPFW.VXD's decode pass (design record 0290): at
 * Sys_Critical_Init, before Windows 9x's PCI enumerator reads the
 * functions, a USB controller whose registers the firmware gave an
 * address but left with Memory Space Enable off gets that bit. With the
 * bit off the enumerator drops the firmware's address and takes the
 * lowest one it believes free, which can be another device's (issue
 * 0122). Each address register is written with ones, to read its size,
 * and put back; no address is changed.
 *
 * Pure, as rdcu_pfw_scan.c (whose rules it keeps: no file-scope static,
 * no data, no initialised local array); in a file of its own so that
 * RDCUPFW.SYS, which links rdcu_pfw_scan.c and has no such pass, links
 * none of it.
 */

#include "rdcu_pfw_scan.h"

/* PCI Local Bus 3.0, section 6.2.5.1: a memory BAR's bit 0 is 0, bits 2:1
 * its type, bits 31:4 the address; the bits below the window's size read
 * 0, so an address is always aligned to it. 1 for an address from 16 MB to
 * below 4 GB that is not the interrupt controllers', nor in the last
 * 64 KB: the BIOS is there, and a BAR left at its size probe (FFFFFC00h,
 * FFFFF000h, FFFF0000h) reads as an address there. */
int PfwDecodeBar(PFW_U32 lo, PFW_U32 hi)
{
    PFW_U32 type;

    type = lo & 7UL;
    if (type != 0 && type != 4UL) {
        return 0;                   /* ports, or a type below 1 MB */
    }
    if (type == 4UL && hi != 0) {
        return 0;
    }
    lo &= 0xFFFFFFF0UL;
    if (lo >= 0xFEC00000UL && lo < 0xFEF00000UL) {
        return 0;
    }
    return lo >= PFW_DEC_LOWEST && lo < 0xFFFF0000UL;
}

/* 1 when bridge register `reg` (20h, or 24h of a window below 4 GB) is an
 * open window, its first and last address in *base and *limit
 * (PCI-to-PCI Bridge Architecture Specification 1.2, section 3.2.5.8). */
int PfwDecodeWindow(PFW_U32 reg, PFW_U32 *base, PFW_U32 *limit)
{
    *base = PfwBaseLo(reg);
    *limit = PfwLimitLo(reg);
    return *base <= *limit;
}

/* A bridge's prefetchable window, open below 4 GB: as PfwDecodeWindow,
 * reaching 4 GB where only its upper limit is above it. A 32-bit window
 * (type 0 in bits 3:0) has no upper halves. */
int PfwDecodePref(PFW_U32 b, PFW_U32 df, PFW_U32 *base, PFW_U32 *limit)
{
    PFW_U32 r24;
    int open;

    r24 = PfwCfgRead(b, df, PFW_CFG_PF);
    open = PfwDecodeWindow(r24, base, limit);
    if ((r24 & 0x0FUL) != 1UL) {
        return open;
    }
    if (PfwCfgRead(b, df, PFW_CFG_PFBU) != 0) {
        return 0;
    }
    if (PfwCfgRead(b, df, PFW_CFG_PFLU) != 0) {
        *limit = 0xFFFFFFFFUL;
        return 1;
    }
    return open;
}

/* 1 when bridge b, df forwards the whole of from to to: through its
 * memory window, or through the prefetchable one where pref says that
 * this will do. *base takes that window's first address. */
int PfwDecodeForward(PFW_U32 b, PFW_U32 df, PFW_U32 from, PFW_U32 to,
                     int pref, PFW_U32 *base)
{
    PFW_U32 limit;

    if ((PfwCfgRead(b, df, PFW_CFG_CMD) & PFW_CMD_MEM) == 0) {
        return 0;
    }
    if (PfwDecodeWindow(PfwCfgRead(b, df, PFW_CFG_MEM), base, &limit) &&
        from >= *base && to <= limit) {
        return 1;
    }
    return pref && PfwDecodePref(b, df, base, &limit) && from >= *base &&
           to <= limit;
}

/* Whether an access to from to to gets to bus b: PFW_DEC_REACHED, or
 * PFW_DEC_CLOSED where a bridge on the way does not forward it, or
 * PFW_DEC_ROOT where the way ends on another host bridge's bus. The way
 * up from the bus last asked for is kept, since each step of it is a scan
 * of every bus. */
int PfwDecodeReach(PFW_DEC_SCAN *s, PFW_U32 b, PFW_U32 from, PFW_U32 to)
{
    PFW_U32 bus;
    PFW_U32 df;
    PFW_U32 base;
    PFW_U32 i;

    if (b != s->UpOf) {
        s->UpOf = b;
        s->UpDepth = 0;
        for (bus = b; bus != 0 && s->UpDepth < PFW_DEC_DEPTH; s->UpDepth++) {
            if (!PfwPortOf(bus, &bus, &df)) {
                break;
            }
            s->UpBus[s->UpDepth] = (PFW_U8)bus;
            s->UpDevFn[s->UpDepth] = (PFW_U8)df;
        }
        s->UpRoot = bus != 0;
    }
    for (i = 0; i < s->UpDepth; i++) {
        if (!PfwDecodeForward(s->UpBus[i], s->UpDevFn[i], from, to, 1,
                              &base)) {
            return PFW_DEC_CLOSED;
        }
    }
    return s->UpRoot ? PFW_DEC_ROOT : PFW_DEC_REACHED;
}

/* 1 when bridge b, df is on the way from the controller to bus 0. */
int PfwDecodeOnPath(const PFW_DEC_SCAN *s, PFW_U32 b, PFW_U32 df)
{
    PFW_U32 i;

    for (i = 0; i < s->Depth; i++) {
        if (s->PathBus[i] == b && s->PathDevFn[i] == df) {
            return 1;
        }
    }
    return 0;
}

/* 1 when an access to the range passes over bus b on its way. */
int PfwDecodeOnWay(const PFW_DEC_SCAN *s, PFW_U32 b)
{
    PFW_U32 i;

    for (i = 0; i < s->Depth; i++) {
        if (s->PathBus[i] == b) {
            return 1;
        }
    }
    return b == s->Bus;
}

/* The way up: 1 when every bridge on it decodes and forwards the whole
 * range, a BAR that is not prefetchable through the memory window alone.
 * A bus with no bridge of its own is another host bridge's: what that
 * forwards is not known. */
int PfwDecodePath(PFW_DEC_SCAN *s)
{
    PFW_U32 bus;
    PFW_U32 b;
    PFW_U32 df;
    PFW_U32 base;

    bus = s->Bus;
    while (bus != 0) {
        if (s->Depth >= PFW_DEC_DEPTH || !PfwPortOf(bus, &b, &df) ||
            !PfwDecodeForward(b, df, s->Bar, s->Last, s->Pref, &base)) {
            return 0;
        }
        if (s->Depth == 0) {
            s->PathBase = base;
            s->PathSub = (PfwCfgRead(b, df, PFW_CFG_BUS) >> 16) & 0xFFUL;
        }
        s->PathBus[s->Depth] = (PFW_U8)b;
        s->PathDevFn[s->Depth] = (PFW_U8)df;
        s->Depth++;
        bus = b;
    }
    return 1;
}

/* One register window at v of a function that decodes memory now. Its
 * size is not read, since that would mean writing to a device in use; it
 * cannot pass its own alignment. `size` is log2 of the size where this
 * pass turned the function on, else 0. */
void PfwDecodeStart(PFW_DEC_SCAN *s, PFW_U32 b, PFW_U32 v, PFW_U32 size)
{
    PFW_U32 top;
    int reach;

    if (v > s->Last && v >= s->Low) {
        return;
    }
    reach = PfwDecodeReach(s, b, v, v);
    if (reach == PFW_DEC_REACHED && v < s->Low) {
        s->Low = v;
    }
    if (v > s->Last) {
        return;
    }
    if (v >= s->Bar) {
        s->Hit |= reach != PFW_DEC_CLOSED;
        return;
    }
    if (size != 0) {
        top = v + ((1UL << size) - 1UL);
        if (top >= s->Bar) {
            s->Hit = 1;
        } else if (top > s->Floor) {
            s->Floor = top;
        }
        return;
    }
    top = v | ((v & (0UL - v)) - 1UL);
    if (reach != PFW_DEC_REACHED) {
        /* No access gets to its first address, so what lies between
           shows nothing of its end; one to the range does get to it. */
        if (top >= s->Bar &&
            (reach == PFW_DEC_ROOT || PfwDecodeOnWay(s, b))) {
            s->Far = 1;
        }
        return;
    }
    if (s->Depth != 0 && v < s->PathBase &&
        (b < s->Bus || b > s->PathSub)) {
        return;                     /* outside the controller's bridge:
                                       it ends below that window */
    }
    if (v > s->Near) {
        s->Near = v;
        s->NearTop = top;
    }
}

/* One function that decodes memory now, set against the range. */
void PfwDecodeOther(const PFW_RESULT *r, PFW_DEC_SCAN *s, PFW_U32 b,
                    PFW_U32 df, PFW_U32 type)
{
    PFW_U32 off;
    PFW_U32 end;
    PFW_U32 v;
    PFW_U32 lim;
    PFW_U32 size;
    PFW_U32 i;
    int open;

    size = 0;
    for (i = 0; i < r->NDec; i++) {
        if (r->Dec[i].Bus == b && r->Dec[i].DevFn == df &&
            r->Dec[i].Outcome == PFW_DEC_ON) {
            size = r->Dec[i].Size;
        }
    }
    end = type == 0 ? 0x28UL : 0x18UL;
    for (off = PFW_CFG_BAR0; off < end; off += 4) {
        v = PfwCfgRead(b, df, off);
        if ((v & 1UL) != 0) {
            continue;
        }
        i = off;
        lim = 0;
        if ((v & 6UL) == 4UL) {
            off += 4;               /* the upper half is this BAR's */
            lim = off < end ? PfwCfgRead(b, df, off) : 0;
        }
        v &= 0xFFFFFFF0UL;
        if (lim == 0 && v >= PFW_DEC_LOWEST) {
            PfwDecodeStart(s, b, v, i == PFW_CFG_BAR0 ? size : 0);
        }
    }
    if (type != 1UL) {
        return;
    }
    for (off = PFW_CFG_MEM; off <= PFW_CFG_PF; off += 4) {
        open = off == PFW_CFG_PF ?
                   PfwDecodePref(b, df, &v, &lim) :
                   PfwDecodeWindow(PfwCfgRead(b, df, off), &v, &lim);
        if (!open) {
            continue;
        }
        if (v >= PFW_DEC_LOWEST && v < s->Low &&
            PfwDecodeReach(s, b, v, lim) == PFW_DEC_REACHED) {
            s->Low = v;
        }
        if (PfwDecodeOnPath(s, b, df)) {
            continue;
        }
        if (v <= s->Last && lim >= s->Bar) {
            /* the part in the range: a bridge above that forwards only
               some of it is itself in the way */
            s->Hit |= PfwDecodeReach(s, b, v > s->Bar ? v : s->Bar,
                                     lim < s->Last ? lim : s->Last) !=
                      PFW_DEC_CLOSED;
        } else if (lim < s->Bar && lim > s->Floor &&
                   PfwDecodeReach(s, b, v, lim) == PFW_DEC_REACHED) {
            s->Floor = lim;
        }
    }
}

/* The outcome for the range bar to last before the decode is turned on:
 * PFW_DEC_ON, or why it is left. RAM below 4 GB ends where the PCI windows
 * begin, so a range at or above a window that decodes now is above all
 * RAM, also above RAM Windows was told to leave alone.
 *
 * Only the nearest register window below the range is asked how far it
 * can reach: one further down that came as far would lie over the
 * nearest, or over a bridge's window or a controller this pass turned on
 * (Floor), all of them in use. That holds only for what an access gets
 * to: a window behind a closed bridge stops nothing, nor does it show
 * where RAM ends (PfwDecodeReach). One on another host bridge's bus, or on
 * the controller's way but outside a bridge's window there, is asked
 * itself (Far). */
int PfwDecodeRange(const PFW_RESULT *r, PFW_U32 bus, PFW_U32 devfn,
                   PFW_U32 bar, PFW_U32 last, int pref)
{
    PFW_DEC_SCAN s;
    PFW_U32 b;
    PFW_U32 dev;
    PFW_U32 fn;
    PFW_U32 nfn;
    PFW_U32 df;
    PFW_U32 hdr;
    int path;

    s.Bus = bus;
    s.Bar = bar;
    s.Last = last;
    s.Pref = pref;
    s.UpOf = 0xFFFFFFFFUL;
    s.UpDepth = 0;
    s.UpRoot = 0;
    s.Low = 0xFFFFFFFFUL;
    s.Near = 0;
    s.NearTop = 0;
    s.Floor = 0;
    s.Far = 0;
    s.PathBase = 0;
    s.PathSub = 0;
    s.Depth = 0;
    s.Hit = 0;
    path = PfwDecodePath(&s);
    for (b = 0; b < 256; b++) {
        for (dev = 0; dev < 32; dev++) {
            if ((PfwCfgRead(b, dev << 3, PFW_CFG_ID) & 0xFFFFUL) ==
                0xFFFFUL) {
                continue;
            }
            hdr = PfwCfgRead(b, dev << 3, PFW_CFG_HDR);
            nfn = (hdr & 0x00800000UL) ? 8UL : 1UL;
            for (fn = 0; fn < nfn; fn++) {
                df = (dev << 3) | fn;
                if ((b == bus && df == devfn) ||
                    (PfwCfgRead(b, df, PFW_CFG_ID) & 0xFFFFUL) == 0xFFFFUL ||
                    (PfwCfgRead(b, df, PFW_CFG_CMD) & PFW_CMD_MEM) == 0) {
                    continue;
                }
                hdr = (PfwCfgRead(b, df, PFW_CFG_HDR) >> 16) & 0x7FUL;
                if (hdr <= 1UL) {
                    PfwDecodeOther(r, &s, b, df, hdr);
                }
            }
        }
    }
    if (bar < s.Low) {
        return PFW_DEC_LOW;
    }
    if (!path) {
        return PFW_DEC_BRIDGE;
    }
    if (s.Hit) {
        return PFW_DEC_TAKEN;
    }
    if (s.Far || (s.Near > s.Floor && s.NearTop >= bar)) {
        return PFW_DEC_DOUBT;
    }
    return PFW_DEC_ON;
}

/* The size of the memory BAR at `off` that reads lo (and hi, a 64-bit
 * one's upper half), by PCI Local Bus 3.0 section 6.2.5.1's own way: ones
 * written, what holds read, the old value put back. Only for a function
 * with Memory Space Enable and Bus Master off, so nothing answers at the
 * address of ones; interrupts are off. *mask takes the bits that hold,
 * 0 for a BAR that is not there. 0 when the old value did not read back:
 * it is then written once more and the function is left. */
int PfwDecodeSize(PFW_U32 bus, PFW_U32 devfn, PFW_U32 off, PFW_U32 lo,
                  PFW_U32 hi, PFW_U32 *mask)
{
    PFW_U32 up;
    int wide;
    int n;

    wide = (lo & 6UL) == 4UL;
    up = 0;
    PfwCfgWrite(bus, devfn, off, 0xFFFFFFFFUL);
    if (wide) {
        PfwCfgWrite(bus, devfn, off + 4, 0xFFFFFFFFUL);
        up = PfwCfgRead(bus, devfn, off + 4);
    }
    *mask = PfwCfgRead(bus, devfn, off) & 0xFFFFFFF0UL;
    if (*mask == 0 && up != 0) {
        *mask = 0x10UL;             /* 4 GB or more: no size used here */
    }
    for (n = 0; n < 2; n++) {
        PfwCfgWrite(bus, devfn, off, lo);
        if (wide) {
            PfwCfgWrite(bus, devfn, off + 4, hi);
        }
        if (PfwCfgRead(bus, devfn, off) == lo &&
            (!wide || PfwCfgRead(bus, devfn, off + 4) == hi)) {
            return n == 0;
        }
    }
    return 0;
}

/* Every memory BAR of a function whose decode is off, since the one bit
 * turns them all on. PFW_DEC_ON, or why it is left; *size takes log2 of
 * the first one's size. */
int PfwDecodeBars(const PFW_RESULT *r, PFW_U32 bus, PFW_U32 devfn,
                  PFW_U32 *size)
{
    PFW_U32 off;
    PFW_U32 at;
    PFW_U32 lo;
    PFW_U32 hi;
    PFW_U32 len;
    PFW_U32 last;
    PFW_U32 from[6];
    PFW_U32 to[6];
    PFW_U32 n;
    PFW_U32 i;
    int pref;
    int outcome;

    n = 0;
    for (off = PFW_CFG_BAR0; off < 0x28UL; off += 4) {
        at = off;
        lo = PfwCfgRead(bus, devfn, at);
        if ((lo & 1UL) != 0) {
            continue;
        }
        hi = 0;
        if ((lo & 6UL) == 4UL) {
            off += 4;
            if (off >= 0x28UL) {
                return PFW_DEC_DOUBT;
            }
            hi = PfwCfgRead(bus, devfn, off);
        }
        if (!PfwDecodeSize(bus, devfn, at, lo, hi, &len)) {
            return PFW_DEC_REFUSED;
        }
        if (len == 0 && lo == 0) {
            continue;               /* no BAR there */
        }
        if (!PfwDecodeBar(lo, hi)) {
            return PFW_DEC_NOADDR;
        }
        pref = (lo & 8UL) != 0;
        lo &= 0xFFFFFFF0UL;
        len = 0UL - len;            /* the size, a power of two */
        if (len == 0 || (len & (len - 1UL)) != 0 ||
            (lo & (len - 1UL)) != 0) {
            return PFW_DEC_DOUBT;
        }
        last = lo + (len - 1UL);
        if (last >= 0xFFFF0000UL ||
            (lo < 0xFEC00000UL && last >= 0xFEC00000UL)) {
            return PFW_DEC_NOADDR;
        }
        for (i = 0; i < n; i++) {
            if (lo <= to[i] && last >= from[i]) {
                return PFW_DEC_TAKEN;   /* another BAR of its own */
            }
        }
        from[n] = lo;
        to[n] = last;
        n++;
        outcome = PfwDecodeRange(r, bus, devfn, lo, last, pref);
        if (outcome != PFW_DEC_ON) {
            return outcome;
        }
        if (at == PFW_CFG_BAR0) {
            for (*size = 0; (len >>= 1) != 0; (*size)++) {
                ;
            }
        }
    }
    return PFW_DEC_ON;
}

/* One type 0 function. */
void PfwDecodeOne(PFW_RESULT *r, PFW_U32 bus, PFW_U32 devfn)
{
    PFW_U32 cls;
    PFW_U32 cmd;
    PFW_U32 bar;
    PFW_U32 size;
    PFW_U32 was[6];
    PFW_U32 at;
    PFW_U32 i;
    PFW_DEC_REC *x;
    int outcome;

    cls = PfwCfgRead(bus, devfn, PFW_CFG_CLASS) >> 8;
    if (cls != PFW_CLASS_OHCI && cls != PFW_CLASS_EHCI &&
        cls != PFW_CLASS_XHCI) {
        return;
    }
    cmd = PfwCfgRead(bus, devfn, PFW_CFG_CMD) & 0xFFFFUL;
    if (cmd == 0xFFFFUL || (cmd & PFW_CMD_MEM) != 0) {
        return;
    }
    bar = PfwCfgRead(bus, devfn, PFW_CFG_BAR0);
    size = 0;
    if (!PfwDecodeBar(bar, PfwCfgRead(bus, devfn, PFW_CFG_BAR0 + 4))) {
        outcome = PFW_DEC_NOADDR;
    } else if ((cmd & PFW_CMD_BM) != 0) {
        outcome = PFW_DEC_DOUBT;    /* its size is not asked for */
    } else {
        outcome = PfwDecodeBars(r, bus, devfn, &size);
    }
    if (outcome == PFW_DEC_ON) {
        for (i = 0; i < 6; i++) {
            was[i] = PfwCfgRead(bus, devfn, PFW_CFG_BAR0 + 4 * i);
        }
        /* The upper half, Status, is written 0: its bits clear on a 1. */
        PfwCfgWrite(bus, devfn, PFW_CFG_CMD, cmd | PFW_CMD_MEM);
        for (i = 0; i < 6; i++) {
            if (PfwCfgRead(bus, devfn, PFW_CFG_BAR0 + 4 * i) != was[i]) {
                break;
            }
        }
        if (i == 6 && (PfwCfgRead(bus, devfn, PFW_CFG_CMD) & 0xFFFFUL) ==
                          (cmd | PFW_CMD_MEM)) {
            r->Result |= PFW_RES_DECODE;
        } else {
            /* Off again, then each BAR that moved put back; never one
               of a function that keeps its decode on. */
            PfwCfgWrite(bus, devfn, PFW_CFG_CMD, cmd);
            if ((PfwCfgRead(bus, devfn, PFW_CFG_CMD) & 0xFFFFUL) != cmd) {
                PfwCfgWrite(bus, devfn, PFW_CFG_CMD, cmd);
            }
            outcome = PFW_DEC_REFUSED;
            for (i = 0; i < 12 && (PfwCfgRead(bus, devfn, PFW_CFG_CMD) &
                                   PFW_CMD_MEM) == 0; i++) {
                /* twice over, since a write can fail */
                at = PFW_CFG_BAR0 + 4 * (i % 6);
                if (PfwCfgRead(bus, devfn, at) != was[i % 6]) {
                    PfwCfgWrite(bus, devfn, at, was[i % 6]);
                }
            }
        }
    }
    if (r->NDec >= PFW_MAX_DEC) {
        r->Result |= PFW_RES_FULL;
        return;
    }
    x = &r->Dec[r->NDec];
    x->Bus = (PFW_U8)bus;
    x->DevFn = (PFW_U8)devfn;
    x->Outcome = (PFW_U8)outcome;
    x->Size = (PFW_U8)size;
    x->Bar = bar;
    r->NDec++;
}

/* 1 when RdcUsbPfwDecodeOnly, read into s, is there as a dword of 1:
 * Setup installed the file for the USB controllers alone, and the decode
 * pass is all that runs (design record 0290, section 3). */
int PfwDecodeOnly(const PFW_SWITCH *s)
{
    return s->OpenRc == 0 && s->QueryRc == 0 && s->Type == PFW_TYPE_DWORD &&
           s->Length == 4 && s->Raw == 1;
}

void PfwDecode(PFW_RESULT *r)
{
    PFW_U32 bus;
    PFW_U32 dev;
    PFW_U32 fn;
    PFW_U32 nfn;
    PFW_U32 df;

    for (bus = 0; bus < 256; bus++) {
        for (dev = 0; dev < 32; dev++) {
            if ((PfwCfgRead(bus, dev << 3, PFW_CFG_ID) & 0xFFFFUL) ==
                0xFFFFUL) {
                continue;
            }
            nfn = (PfwCfgRead(bus, dev << 3, PFW_CFG_HDR) & 0x00800000UL)
                      ? 8UL : 1UL;
            for (fn = 0; fn < nfn; fn++) {
                df = (dev << 3) | fn;
                if ((PfwCfgRead(bus, df, PFW_CFG_ID) & 0xFFFFUL) ==
                        0xFFFFUL ||
                    (PfwCfgRead(bus, df, PFW_CFG_HDR) & 0x007F0000UL) != 0) {
                    continue;
                }
                PfwDecodeOne(r, bus, df);
            }
        }
    }
}
