/*
 * rdcumsbq.c - the pure decisions of RDCUMSBV.VXD's host and of its -Own
 * build (design record 0049, section 13), declared by rdcumsbq.h: which
 * controllers are ours, the PCI configuration mechanism's address and the
 * read-only FAT diagnostic walk. No
 * system header, no call: the host test (tests/host/rdcumsbq.c) builds
 * this file alone.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcumsbq.h"

/* An ASCII letter, folded to lower case. */
static int RdcuMsBqLower(unsigned int C)
{
    if (C >= 'A' && C <= 'Z') {
        return (int)(C + ('a' - 'A'));
    }
    return (int)C;
}

/* 1 when the bytes from Name to End are the string, without regard to
   case; 0 otherwise. */
static int RdcuMsBqIs(const char *Name, const char *End, const char *Wanted)
{
    while (Name != End && *Wanted != '\0') {
        if (RdcuMsBqLower((unsigned int)(unsigned char)*Name) !=
            RdcuMsBqLower((unsigned int)(unsigned char)*Wanted)) {
            return 0;
        }
        Name++;
        Wanted++;
    }
    return Name == End && *Wanted == '\0';
}

int RdcuMsBqOwn(const char *Value, unsigned long Len)
{
    const char *Name, *End, *Base;
    unsigned long N;

    if (Value == 0 || Len == 0) {
        return 0;               /* unreadable: not ours */
    }
    /* the base name: after the last path separator, and at most Len bytes */
    Base = Value;
    for (N = 0; N < Len && Value[N] != '\0'; N++) {
        if (Value[N] == '\\' || Value[N] == '/') {
            Base = Value + N + 1;
        }
    }
    End = Value + N;
    Name = Base;
    /* a trailing ".sys" is not part of the name */
    if (End - Name > 4 && RdcuMsBqIs(End - 4, End, RDCUMS_BQ_SYS)) {
        End -= 4;
    }
    return RdcuMsBqIs(Name, End, RDCUMS_BQ_XHCI) ||
           RdcuMsBqIs(Name, End, RDCUMS_BQ_EHCI);
}

unsigned long RdcuMsBqPciAddr(unsigned long Bus, unsigned long Dev,
                              unsigned long Fn, unsigned long Off)
{
    return 0x80000000UL |
           ((Bus & 0xFFUL) << 16) |
           ((Dev & 0x1FUL) << 11) |
           ((Fn & 0x7UL) << 8) |
           (Off & 0xFCUL);
}

static int BqHex(int C)
{
    C = RdcuMsBqLower((unsigned int)C);
    return C >= '0' && C <= '9' ? C - '0' :
           C >= 'a' && C <= 'f' ? C - 'a' + 10 : -1;
}

int RdcuMsBqLocation(const char *Instance, unsigned long Bdf, const char *Native)
{
    static const char pattern[] = "BUS_##&DEV_##&FUNC_##";
    unsigned long v[3], i, n = 0, field = 0;
    if (Instance == 0 || Bdf > 0xFFFFUL) return 0;
    while (Instance[n] != '\0') n++;
    if (n == sizeof(pattern) - 1) {
        v[0] = v[1] = v[2] = 0;
        for (i = 0; i < n; i++) {
            if (pattern[i] == '#') {
                int h = BqHex((unsigned char)Instance[i]);
                if (h < 0) return 0;
                v[field] = v[field] * 16 + (unsigned int)h;
                if (i + 1 == n || pattern[i + 1] != '#') field++;
            } else if (RdcuMsBqLower((unsigned char)Instance[i]) !=
                       RdcuMsBqLower((unsigned char)pattern[i])) return 0;
        }
        return v[0] == (Bdf >> 8) && v[1] == ((Bdf >> 3) & 31) && v[2] == (Bdf & 7);
    }
    if (Native == 0 || n < 4 || (n & 1) != 0) return 0;
    for (i = 0; i < n; i++) {
        if (BqHex((unsigned char)Instance[i]) < 0 || Native[i] == '\0' ||
            RdcuMsBqLower((unsigned char)Instance[i]) != RdcuMsBqLower((unsigned char)Native[i])) return 0;
    }
    return Native[n] == '\0';
}

int RdcuMsBqClassKey(const char *Driver, unsigned long Len, char *Out, unsigned long Room)
{
    static const char prefix[] = "System\\CurrentControlSet\\Services\\Class\\";
    unsigned long n, i, k = sizeof(prefix) - 1;
    if (Driver == 0 || Out == 0 || Len == 0) return 0;
    for (n = 0; n < Len && Driver[n] != '\0'; n++) {
        unsigned int c = (unsigned char)Driver[n];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '\\')) return 0;
        if (c == '\\' && (n == 0 || Driver[n - 1] == '\\')) return 0;
    }
    if (n == 0 || n == Len || Driver[n - 1] == '\\' || Room <= k + n) return 0;
    for (i = 0; i < k; i++) Out[i] = prefix[i];
    for (i = 0; i <= n; i++) Out[k + i] = Driver[i];
    return 1;
}

static unsigned long BqLe(const unsigned char *P, unsigned int Bytes)
{
    unsigned long v = 0;
    while (Bytes != 0) v = (v << 8) | P[--Bytes];
    return v;
}

static int BqBpb(const unsigned char *B, unsigned long Bs)
{
    unsigned long spc = B[13], total = BqLe(B + 19, 2), fat = BqLe(B + 22, 2);
    if (!total) total = BqLe(B + 32, 4);
    if (!fat) fat = BqLe(B + 36, 4);
    /* FAT specification, BPB fields and boot sector signature. These are
       diagnostic candidates; no volume is mounted on their strength. */
    return B[510] == 0x55 && B[511] == 0xAA && BqLe(B + 11, 2) == Bs &&
           spc != 0 && spc <= 128 && (spc & (spc - 1)) == 0 &&
           BqLe(B + 14, 2) != 0 && B[16] >= 1 && B[16] <= 2 && total > fat && fat != 0;
}

static int BqContainer(unsigned int Type)
{
    return Type == 5 || Type == 15 || Type == 0x85;
}

int RdcuMsBqFat(RDCUMS_BQ_READ Read, RDCUMS_BQ_BPB Report, void *Context,
                 unsigned char *Block, unsigned long BlockSize, unsigned long LastLba)
{
    unsigned long starts[4], sizes[4], types[4], i, cur = 0, ext = 0, guard;
    if (Read == 0 || Report == 0 || Block == 0 || BlockSize < 512 || BlockSize > 4096 ||
        !Read(Context, 0, Block)) return 0;
    if (BqBpb(Block, BlockSize)) { Report(Context, 0, Block); return 1; }
    if (Block[510] != 0x55 || Block[511] != 0xAA) return 0;
    for (i = 0; i < 4; i++) if (Block[450 + i * 16] == 0xEE) {
        unsigned long entries, count, size, n, cached = 0xFFFFFFFFUL;
        if (!Read(Context, 1, Block)) return 0;
        if (Block[0] != 'E' || Block[1] != 'F' || Block[2] != 'I' || Block[3] != ' ' ||
            Block[4] != 'P' || Block[5] != 'A' || Block[6] != 'R' || Block[7] != 'T' ||
            BqLe(Block + 76, 4) != 0) return 0;
        entries = BqLe(Block + 72, 4); count = BqLe(Block + 80, 4); size = BqLe(Block + 84, 4);
        if (count > 4096 || size < 128 || size > BlockSize || BlockSize % size != 0 ||
            entries > LastLba || count == 0 || (count - 1) / (BlockSize / size) > LastLba - entries) return 0;
        for (n = 0; n < count; n++) {
            unsigned long lba = entries + n / (BlockSize / size), off = (n % (BlockSize / size)) * size;
            unsigned long first, high, used = 0;
            if (cached != lba) { if (!Read(Context, lba, Block)) return 0; cached = lba; }
            for (i = 0; i < 16; i++) used |= Block[off + i];
            if (!used) continue;
            first = BqLe(Block + off + 32, 4); high = BqLe(Block + off + 36, 4);
            if (high != 0 || first == 0 || first > LastLba) return 0;
            if (!Read(Context, first, Block)) return 0;
            cached = 0xFFFFFFFFUL;
            if (BqBpb(Block, BlockSize)) Report(Context, first, Block);
        }
        return 1;
    }
    for (guard = 0; guard < 128; guard++) {
        unsigned long next = 0;
        if (cur != 0 && (!Read(Context, cur, Block) || Block[510] != 0x55 || Block[511] != 0xAA)) return 0;
        /* Save all entries before the first boot-sector read reuses Block. */
        for (i = 0; i < 4; i++) {
            types[i] = Block[450 + 16 * i]; starts[i] = BqLe(Block + 454 + 16 * i, 4);
            sizes[i] = BqLe(Block + 458 + 16 * i, 4);
        }
        for (i = 0; i < 4; i++) {
            unsigned long base = BqContainer((unsigned int)types[i]) ? ext : cur, first;
            if (!types[i]) continue;
            if (starts[i] == 0 || starts[i] > LastLba - base) return 0;
            first = base + starts[i];
            if (sizes[i] == 0 || sizes[i] - 1 > LastLba - first) return 0;
            if (BqContainer((unsigned int)types[i])) { if (!ext) ext = first; if (!next) next = first; }
            else {
                if (!Read(Context, first, Block)) return 0;
                if (BqBpb(Block, BlockSize)) Report(Context, first, Block);
            }
        }
        if (!next) return 1;
        if (next == cur) return 0;
        cur = next;
    }
    return 0;
}

static int BqDmaArgs(unsigned long Size, unsigned long Align,
                       unsigned long Boundary)
{
    return Size != 0 && Size <= 0x40000000UL &&
           Align <= 0x40000000UL &&
           (Align == 0 || (Align & (Align - 1)) == 0) &&
           (Boundary == 0 || ((Boundary & (Boundary - 1)) == 0 &&
                              Size <= Boundary));
}

int RdcuMsBqDmaPlan(unsigned long Size, unsigned long Align,
                     unsigned long Boundary, unsigned long *Pages,
                     unsigned long *AlignMask, unsigned long *MaxPhysPage)
{
    unsigned long a = Align < 4096 ? 4096 : Align, s = 1, maxpg = 0x100000UL;

    if (!BqDmaArgs(Size, Align, Boundary)) return 0;
    if (Boundary >= 0x400000UL && a < Boundary && Size <= Boundary / 2) {
        maxpg = Boundary / 4096;
        if (maxpg > 0x100000UL) maxpg = 0x100000UL;
    } else if (Boundary != 0) {
        while (s < Size) s <<= 1;
        if (s > a) a = s;
    }
    *Pages = (Size + 4095) / 4096;
    *AlignMask = a > 4096 ? a / 4096 - 1 : 0;
    *MaxPhysPage = maxpg;
    return 1;
}

/* Any context; caller serializes the clock. No lock taken or wait. */
void RdcuMsBqClockInit(RDCUMS_BQ_CLOCK *C, unsigned long SysNow)
{
    C->Ms = 0;
    C->MsHigh = 0;
    C->Frac = 0;
    C->Sys0 = SysNow & 0xFFFFFFFFUL;
    C->Sys = 0;
}

/* Any context; caller serializes the clock. No lock taken or wait. */
unsigned long RdcuMsBqClockTick(RDCUMS_BQ_CLOCK *C, unsigned long Clocks, unsigned long SysNow)
{
    unsigned long previous = C->Ms;
    unsigned long s;

    /* the PIT's part, in whole milliseconds, its remainder kept; split so
       that no product passes 32 bits */
    C->Ms = (C->Ms + (Clocks / RDCUMS_BQ_PIT_HZ) * 1000UL) & 0xFFFFFFFFUL;
    C->Frac += (Clocks % RDCUMS_BQ_PIT_HZ) * 1000UL;
    C->Ms = (C->Ms + C->Frac / RDCUMS_BQ_PIT_HZ) & 0xFFFFFFFFUL;
    C->Frac %= RDCUMS_BQ_PIT_HZ;
    /* the system time's part, where it is ahead (compared as a difference,
       so the wrap of either count does not matter) */
    s = (SysNow - C->Sys0) & 0xFFFFFFFFUL;
    C->Sys = s;
    if (((s - C->Ms) & 0xFFFFFFFFUL) != 0 && ((s - C->Ms) & 0x80000000UL) == 0) {
        C->Ms = s;
        C->Frac = 0;
    }
    if (C->Ms < previous) {
        C->MsHigh++;
    }
    return C->Ms;
}

/* Any context; caller excludes clock updates. No lock taken or wait. */
unsigned long RdcuMsBqClockUnits(const RDCUMS_BQ_CLOCK *C)
{
    unsigned long whole = ((C->MsHigh << 12) | (C->Ms >> 20)) * 10000UL;
    unsigned long rest = ((C->Ms & 0xFFFFFUL) * 625UL) >> 16;

    /* 10000 intervals of 100 ns per millisecond. Reduce the remainder's
       multiply and shift by 16 to keep the calculation in 32 bits. */
    return (whole + rest) & 0xFFFFFFFFUL;
}

int RdcuMsBqAdmit(unsigned long Now, unsigned long Deadline)
{
    return Deadline == 0 || ((Now - Deadline) & 0x80000000UL) != 0;
}

int RdcuMsBqDrainMore(unsigned long Parked, int Presenting, unsigned long Now, unsigned long DrainEnd)
{
    return (Parked != 0 || Presenting) && ((Now - DrainEnd) & 0x80000000UL) != 0;
}

void RdcuMsBqLockEnter(RDCUMS_BQ_LOCK *L, unsigned long Eflags)
{
    if (L->Depth == 0) {
        L->SavedIf = (Eflags & 0x200UL) != 0 ? 1UL : 0UL;
    }
    L->Depth++;
}

int RdcuMsBqLockLeave(RDCUMS_BQ_LOCK *L)
{
    if (L->Depth == 0) {
        return 0;
    }
    L->Depth--;
    return L->Depth == 0 && L->SavedIf != 0;
}

void RdcuMsBqStepInit(RDCUMS_BQ_STEP *S)
{
    S->Any = 0;
    S->Last = 0;
    S->Step = 0;
}

void RdcuMsBqStepNote(RDCUMS_BQ_STEP *S, unsigned long SysNow)
{
    unsigned long d;

    SysNow &= 0xFFFFFFFFUL;
    if (S->Any) {
        d = (SysNow - S->Last) & 0xFFFFFFFFUL;
        if (d != 0 && (d & 0x80000000UL) == 0 && (S->Step == 0 || d < S->Step)) {
            S->Step = d;
        }
    }
    S->Any = 1;
    S->Last = SysNow;
}

unsigned long RdcuMsBqStepResolution(const RDCUMS_BQ_STEP *S)
{
    if (S->Step == 0 || S->Step > 16UL) {
        return 0;
    }
    return S->Step;
}

int RdcuMsBqDmaOk(unsigned long Phys, unsigned long Size,
                   unsigned long Align, unsigned long Boundary)
{
    unsigned long a = Align < 4096 ? 4096 : Align, last;

    if (!BqDmaArgs(Size, Align, Boundary) || Phys == 0 ||
        Size - 1 > 0xFFFFFFFFUL - Phys || (Phys & (a - 1)) != 0) return 0;
    last = Phys + Size - 1;
    return Boundary == 0 ||
           (Phys & ~(Boundary - 1)) == (last & ~(Boundary - 1));
}
