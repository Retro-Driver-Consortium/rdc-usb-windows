/*
 * rdcumsbq.c - the host test of RDCUMSBV.VXD's pure decisions (design
 * record 0049, section 13): src/vxd/msbv/rdcumsbq.c, the ownership of
 * a controller decided from its devnode's driver key (question 1141 (a):
 * our two services alone, a value that cannot be read is not ours) and the
 * PCI configuration mechanism's address (section 13.4).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "rdcumsbq.h"

static int checks;
static int failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static int own(const char *v)
{
    return RdcuMsBqOwn(v, (unsigned long)strlen(v));
}

static void testOwn(void)
{
    check(own("rdcuxhci"), "own: the xHCI service");
    check(own("rdcuehci"), "own: the EHCI service");
    check(own("RDCUXHCI") && own("RDCUEHCI"), "own: upper case");
    check(own("rdcuxhci.sys") && own("rdcuehci.SYS"), "own: with .sys, either case");
    check(own("\\rdcuxhci") && own("/rdcuehci") && own("a\\b\\rdcuxhci"),
          "own: a path, cut at its last separator");
    check(own("SYSTEM\\CurrentControlSet\\Services\\rdcuxhci"), "own: a service key's path");
    check(!own("rdcuxhci2") && !own("rdcuehci1"), "own: a name that only begins like ours is not ours");
    check(!own("rdcuxhcix.sys") && !own("rdcuehci0"), "own: a longer name is not ours");
    check(!own("rdcuxhc") && !own("rdcuehc"), "own: a shorter name is not ours");
    check(!own("rdcuxhci.sy") && !own("rdcuehci."), "own: a cut extension is not .sys");
    check(!own("rdcumsc") && !own("usbehci") && !own("ohci") && !own("uhcd") && !own("openhci"),
          "own: another driver, ours or not");
    check(!own("rdcuxhci\\") && !own("rdcuehci/"), "own: a separator after the name is not cut");
    check(!own("") && !own("rdcuxhci.sys.dll") && !own(".sys"), "own: empty, a double extension, .sys alone");
    check(!RdcuMsBqOwn(0, 5) && !RdcuMsBqOwn("rdcuxhci", 0), "own: unreadable (no value or no length) is not ours");
    check(!RdcuMsBqOwn("rdcuxhci", 7) && !RdcuMsBqOwn("rdcuehci.sys", 11),
          "own: a value cut short of the whole name is not ours");
    check(RdcuMsBqOwn("rdcuxhci", 8) && RdcuMsBqOwn("rdcuehci.sys", 12),
          "own: the exact name, with and without .sys");
}

static void testPci(void)
{
    check(RdcuMsBqPciAddr(0, 0, 0, 0) == 0x80000000UL, "pci: bus 0 device 0 function 0 offset 0");
    check(RdcuMsBqPciAddr(1, 2, 3, 4) == 0x80011304UL, "pci: bus 1 device 2 function 3 offset 4");
    check(RdcuMsBqPciAddr(0xFF, 0x1F, 7, 0xFC) == 0x80FFFFFCUL, "pci: the largest");
    check(RdcuMsBqPciAddr(0, 0, 0, 0xFD) == 0x800000FCUL, "pci: offset's low two bits are dropped");
    check(RdcuMsBqPciAddr(0x100, 0x20, 8, 0x100) == 0x80000000UL,
          "pci: out-of-range fields are cut");
}


static void testKeys(void)
{
    char path[128], shortPath[8];
    check(RdcuMsBqLocation("BUS_02&DEV_1f&FUNC_07", 0x2ff, 0), "location: named case and range");
    check(!RdcuMsBqLocation("BUS_02&DEV_1F&FUNC_07", 0x3ff, 0), "location: different bus");
    check(!RdcuMsBqLocation("BUS_00&DEV_20&FUNC_00", 0x100, 0), "location: device overflow");
    check(!RdcuMsBqLocation("BUS_00&DEV_00&FUNC_08", 0, 0), "location: function overflow");
    check(!RdcuMsBqLocation("BUS_gg&DEV_00&FUNC_00", 0, 0), "location: invalid hex");
    check(!RdcuMsBqLocation("BUS_00&DEV_00&FUNC_00x", 0, 0), "location: trailing text");
    check(!RdcuMsBqLocation("BUS_00&DEV_00", 0, 0), "location: missing field");
    check(!RdcuMsBqLocation(0, 0, 0), "location: null");
    check(!RdcuMsBqLocation("", 0, ""), "location: empty");
    check(RdcuMsBqLocation("2800", 0x28, "2800"), "location: native root path");
    check(RdcuMsBqLocation("A00800", 0x1a0, "a00800"), "location: native bridge path case");
    check(!RdcuMsBqLocation("2800", 0x128, 0), "location: no proven bridge path");
    check(!RdcuMsBqLocation("2800", 0x128, "280800"), "location: same devfn different parent");
    check(!RdcuMsBqLocation("2800", 0x128, "280000"), "location: native longer matching prefix");
    check(!RdcuMsBqLocation("280800", 0x28, "2800"), "location: path suffix");
    check(!RdcuMsBqLocation("28", 0x28, "28"), "location: root terminator missing");
    check(!RdcuMsBqLocation("2z00", 0x28, "2z00"), "location: native non-hex");
    check(!RdcuMsBqLocation("280", 0x28, "280"), "location: half byte");
    check(RdcuMsBqClassKey("USB\\0001", 9, path, sizeof(path)) &&
          !strcmp(path, "System\\CurrentControlSet\\Services\\Class\\USB\\0001"), "class: relative class key");
    check(!RdcuMsBqClassKey("USB\\0001", 8, path, sizeof(path)), "class: unterminated");
    check(!RdcuMsBqClassKey("USB\\0001", 9, shortPath, sizeof(shortPath)), "class: short output");
    check(!RdcuMsBqClassKey("..\\USB", 8, path, sizeof(path)), "class: traversal");
    check(!RdcuMsBqClassKey("\\USB", 5, path, sizeof(path)), "class: absolute");
    check(!RdcuMsBqClassKey("USB\\", 5, path, sizeof(path)), "class: trailing separator");
    check(!RdcuMsBqClassKey("USB\\\\0001", 10, path, sizeof(path)), "class: empty component");
    check(!RdcuMsBqClassKey("", 1, path, sizeof(path)), "class: empty");
    check(!RdcuMsBqClassKey(0, 1, path, sizeof(path)), "class: unreadable");
    check(!RdcuMsBqClassKey("USB", 4, 0, 0), "class: null output");
    check(RdcuMsBqOwn("C:\\Windows\\System32\\Drivers\\RDCUXHCI.SYS", 50), "image: installed path");
    check(!RdcuMsBqOwn("rdcuxhci.sys,other.sys", 22), "image: list not one image");
}

static unsigned char disk[32][512];
static unsigned long reported[8], reports, reads, failLba;
static int readBlock(void *Context, unsigned long Lba, unsigned char *B)
{
    (void)Context;
    reads++;
    if (Lba >= 32 || Lba == failLba) return 0;
    memcpy(B, disk[Lba], 512);
    return 1;
}
static void reportBpb(void *Context, unsigned long Lba, const unsigned char *B)
{
    (void)Context;
    if (reports < 8) reported[reports] = Lba;
    reports++;
    check(B[510] == 0x55 && B[511] == 0xaa, "bpb: live signature");
}
static void le(unsigned char *P, unsigned long V)
{
    unsigned int i;
    for (i = 0; i < 4; i++) { P[i] = (unsigned char)V; V >>= 8; }
}
static void signature(unsigned char *B) { B[510] = 0x55; B[511] = 0xaa; }
static void fat(unsigned int Lba)
{
    unsigned char *b = disk[Lba];
    signature(b); b[11] = 0; b[12] = 2; b[13] = 1; b[14] = 1;
    b[16] = 2; b[19] = 10; b[22] = 1;
}
static void entry(unsigned int Lba, unsigned int Index, unsigned int Type, unsigned long First, unsigned long Size)
{
    unsigned char *e = disk[Lba] + 446 + 16 * Index;
    signature(disk[Lba]); e[4] = (unsigned char)Type; le(e + 8, First); le(e + 12, Size);
}
static int walk(void)
{
    unsigned char buffer[512];
    reports = reads = 0;
    return RdcuMsBqFat(readBlock, reportBpb, 0, buffer, 512, 31);
}
static void clearDisk(void) { memset(disk, 0, sizeof(disk)); failLba = 0xffffffffUL; }
static void testFat(void)
{
    clearDisk(); fat(0);
    check(walk() && reports == 1 && reported[0] == 0, "fat: superfloppy");
    disk[0][13] = 3; check(walk() && reports == 0, "fat: cluster not power of two");
    clearDisk(); entry(0, 0, 6, 2, 10); entry(0, 1, 0x0b, 16, 10); fat(2); fat(16);
    check(walk() && reports == 2 && reported[0] == 2 && reported[1] == 16, "fat: both primaries, table saved");
    disk[16][16] = 0; check(walk() && reports == 1, "fat: non-FAT BPB rejected");
    failLba = 2; check(!walk() && reports == 0, "fat: failed boot read");
    clearDisk(); entry(0, 0, 15, 2, 25); entry(2, 0, 6, 1, 8); entry(2, 1, 15, 12, 12);
    entry(14, 0, 0x0c, 1, 8); fat(3); fat(15);
    check(walk() && reports == 2 && reported[1] == 15, "fat: logical chain relative bases");
    entry(14, 1, 15, 12, 12); check(!walk() && reads < 12, "fat: self link bounded");
    clearDisk(); entry(0, 0, 6, 30, 4); check(!walk(), "fat: partition beyond disk");
    clearDisk(); entry(0, 0, 6, 0xffffffffUL, 2); check(!walk(), "fat: wrapped partition");
    clearDisk(); check(!walk(), "fat: no signature");
    clearDisk(); entry(0, 0, 0xee, 1, 31); memcpy(disk[1], "EFI PART", 8);
    le(disk[1] + 72, 2); le(disk[1] + 80, 2); le(disk[1] + 84, 128);
    disk[2][0] = 1; le(disk[2] + 32, 5); disk[2][128] = 1; le(disk[2] + 160, 16); fat(5); fat(16);
    check(walk() && reports == 2 && reported[1] == 16, "fat: GPT reloads entry block after BPB");
    le(disk[2] + 36, 1); check(!walk(), "fat: GPT high LBA refused");
    le(disk[1] + 84, 127); check(!walk(), "fat: GPT invalid entry size");
}


static void testDma(void)
{
    static const unsigned long plans[][7] = {
        /* size, align, boundary, accepted, pages, mask, exclusive limit */
        { 4097, 0, 0, 1, 2, 0, 0x100000 },
        { 4096, 4096, 0, 1, 1, 0, 0x100000 },
        { 4096, 128, 0, 1, 1, 0, 0x100000 },
        { 4096, 8192, 0, 1, 1, 1, 0x100000 },
        { 4096, 0x40000000, 0, 1, 1, 0x3ffff, 0x100000 },
        { 0x40000000, 0, 0, 1, 0x40000, 0, 0x100000 },
        { 4096, 4096, 65536, 1, 1, 0, 0x100000 },
        { 65536, 4096, 65536, 1, 16, 15, 0x100000 },
        { 65537, 4096, 65536, 0, 0, 0, 0 },
        { 4097, 4096, 65536, 1, 2, 1, 0x100000 },
        { 4096, 0x400000, 0x400000, 1, 1, 1023, 0x100000 },
        { 4096, 0x800000, 0x400000, 1, 1, 2047, 0x100000 },
        { 0x400000, 4096, 0x400000, 1, 1024, 1023, 0x100000 },
        { 0x200000, 4096, 0x400000, 1, 512, 0, 0x400 },
        { 0x200001, 4096, 0x400000, 1, 513, 1023, 0x100000 },
        { 4096, 8192, 0x400000, 1, 1, 1, 0x400 },
        { 409600, 4096, 0x80000000UL, 1, 100, 0, 0x80000 },
        { 4096, 0, 0x200000, 1, 1, 0, 0x100000 },
        { 1, 0, 1, 1, 1, 0, 0x100000 },
        { 0, 0, 0, 0, 0, 0, 0 },
        { 0x40000001, 0, 0, 0, 0, 0, 0 },
        { 1, 3, 0, 0, 0, 0, 0 },
        { 1, 4097, 0, 0, 0, 0, 0 },
        { 1, 0x80000000UL, 0, 0, 0, 0, 0 },
        { 1, 0, 3, 0, 0, 0, 0 },
        { 4096, 0, 0x400001, 0, 0, 0, 0 }
    };
    static const unsigned long blocks[][5] = {
        /* physical address, size, align, boundary, accepted */
        { 4096, 4096, 0, 0, 1 },
        { 4096, 4096, 128, 0, 1 },
        { 8192, 4096, 8192, 0, 1 },
        { 4096, 4096, 8192, 0, 0 },
        { 4097, 1, 0, 0, 0 },
        { 0, 4096, 4096, 0, 0 },
        { 0xfffff000UL, 4096, 4096, 0, 1 },
        { 0xfffff000UL, 4097, 4096, 0, 0 },
        { 0xfffff000UL, 8192, 4096, 65536, 0 },
        { 0xf000, 4096, 4096, 65536, 1 },
        { 0xf000, 4097, 4096, 65536, 0 },
        { 0x10000, 65536, 4096, 65536, 1 },
        { 0x11000, 65536, 4096, 65536, 0 },
        { 0x3ff000, 4096, 4096, 0x400000, 1 },
        { 0x3ff000, 4097, 4096, 0x400000, 0 },
        { 0x400000, 0x400000, 0x400000, 0x400000, 1 },
        { 0x7ffff000, 4096, 4096, 0x80000000UL, 1 },
        { 0x7ffff000, 4097, 4096, 0x80000000UL, 0 },
        { 4096, 0, 0, 0, 0 },
        { 4096, 1, 3, 0, 0 },
        { 4096, 1, 0, 3, 0 }
    };
    unsigned int i;
    unsigned long pages, mask, maxpg;
    int accepted;

    for (i = 0; i < sizeof(plans) / sizeof(plans[0]); i++) {
        pages = mask = maxpg = 0;
        accepted = RdcuMsBqDmaPlan(plans[i][0], plans[i][1], plans[i][2],
                                   &pages, &mask, &maxpg);
        if (accepted != (int)plans[i][3] ||
            (accepted && (pages != plans[i][4] || mask != plans[i][5] ||
                          maxpg != plans[i][6]))) {
            printf("dma plan case %u\n", i);
            check(0, "dma: plan");
        } else check(1, "dma: plan");
    }
    for (i = 0; i < sizeof(blocks) / sizeof(blocks[0]); i++) {
        accepted = RdcuMsBqDmaOk(blocks[i][0], blocks[i][1], blocks[i][2], blocks[i][3]);
        if (accepted != (int)blocks[i][4]) {
            printf("dma block case %u\n", i);
            check(0, "dma: physical block");
        } else check(1, "dma: physical block");
    }
}

/* the PIT's clocks for Ms milliseconds, rounded up, Ms below 3000 */
static unsigned long pitMs(unsigned long Ms)
{
    return (Ms * RDCUMS_BQ_PIT_HZ + 999UL) / 1000UL;
}

static void testClock(void)
{
    RDCUMS_BQ_CLOCK c;
    RDCUMS_BQ_STEP s;
    unsigned long i, sys, ms = 0, prev, realMs;

    /* inside a span: the PIT alone counts while the system time stands still
       (interrupts masked), exactly, the remainder carried */
    RdcuMsBqClockInit(&c, 5000);
    for (i = 0; i < 1000; i++) {
        ms = RdcuMsBqClockTick(&c, RDCUMS_BQ_PIT_HZ / 1000UL, 5000);
    }
    check(ms >= 999 && ms <= 1000, "clock: 1000 PIT milliseconds with the system time still");
    RdcuMsBqClockInit(&c, 0);
    for (i = 0; i < 3000; i++) {
        (void)RdcuMsBqClockTick(&c, 397, 0);
    }
    check(c.Ms == (3000UL * 397UL * 1000UL) / RDCUMS_BQ_PIT_HZ, "clock: the remainder carried, no drift");

    /* a gap: the PIT counted only part (its last period), the system time the
       whole; the count takes the system time */
    RdcuMsBqClockInit(&c, 100);
    (void)RdcuMsBqClockTick(&c, pitMs(10), 110);
    ms = RdcuMsBqClockTick(&c, pitMs(13), 100 + 5110);
    check(ms == 5110, "clock: a gap carried by the system time");
    ms = RdcuMsBqClockTick(&c, pitMs(2), 100 + 5110);
    check(ms == 5112, "clock: the PIT goes on from the system time after a gap");

    /* the PIT's remainder dropped when the system time is taken */
    RdcuMsBqClockInit(&c, 0);
    (void)RdcuMsBqClockTick(&c, (RDCUMS_BQ_PIT_HZ * 9UL) / 10000UL, 0);
    (void)RdcuMsBqClockTick(&c, 0, 100);
    ms = RdcuMsBqClockTick(&c, (RDCUMS_BQ_PIT_HZ * 2UL) / 10000UL, 100);
    check(ms == 100, "clock: the remainder starts again from the system time");

    /* the system time behind the PIT: never taken back */
    RdcuMsBqClockInit(&c, 0);
    (void)RdcuMsBqClockTick(&c, pitMs(50), 0);
    ms = RdcuMsBqClockTick(&c, 0, 40);
    check(ms == 50, "clock: a system time behind is not taken");

    /* both advancing together in fine ticks: no overcount that grows (the
       system time in 1 ms steps, ticks of a third of a millisecond) */
    RdcuMsBqClockInit(&c, 0);
    prev = 0;
    for (i = 1; i <= 30000; i++) {
        realMs = i / 3UL;                          /* real time, whole ms */
        ms = RdcuMsBqClockTick(&c, RDCUMS_BQ_PIT_HZ / 3000UL, realMs);
        check(((ms - prev) & 0x80000000UL) == 0, "clock: never back");
        if (ms > realMs + 1UL) break;
        prev = ms;
    }
    check(i > 30000, "clock: fine ticks never more than one step ahead of real time");

    /* a gap with the system time still (masked by other code): the PIT's
       part alone, the count late, never early */
    RdcuMsBqClockInit(&c, 7);
    (void)RdcuMsBqClockTick(&c, pitMs(5), 7);
    ms = RdcuMsBqClockTick(&c, pitMs(13), 7);
    check(ms == 18, "clock: a masked gap counts only the PIT's part");

    /* wrap of the system time and of the count */
    RdcuMsBqClockInit(&c, 0xFFFFFF00UL);
    ms = RdcuMsBqClockTick(&c, 0, 0x00000100UL);
    check(ms == 0x200, "clock: the system time's wrap");
    c.Ms = 0xFFFFFFF0UL; c.Frac = 0; c.Sys0 = 0; c.Sys = 0xFFFFFFF0UL;
    check(RdcuMsBqClockUnits(&c) == 0x270FFFFUL, "retry clock: before Ms wrap");
    ms = RdcuMsBqClockTick(&c, pitMs(32), 0xFFFFFFF0UL);
    check(ms == 0x10, "clock: the count's own wrap");
    check(RdcuMsBqClockUnits(&c) == 0x2710000UL, "retry clock: across PIT wrap");
    ms = RdcuMsBqClockTick(&c, 0, 0x00000020UL);
    check(ms == 0x20, "clock: the system time ahead across the count's wrap");
    c.Ms = 0xFFFFFFF0UL; c.MsHigh = 0; c.Sys = c.Ms;
    (void)RdcuMsBqClockTick(&c, 0, 0x00000410UL);
    check(RdcuMsBqClockUnits(&c) == 0x2710009UL, "retry clock: across VMM wrap");
    RdcuMsBqClockInit(&c, 0);
    (void)RdcuMsBqClockTick(&c, 0, 104);
    check(RdcuMsBqClockUnits(&c) == 0, "retry clock: partial unit floors");
    (void)RdcuMsBqClockTick(&c, 0, 105);
    check(RdcuMsBqClockUnits(&c) == 1, "retry clock: first complete unit");
    c.MsHigh = 0x68UL; c.Ms = 0xDB8BAC71UL;
    check(RdcuMsBqClockUnits(&c) == 0xFFFFFFFFUL, "retry clock: last unit");
    (void)RdcuMsBqClockTick(&c, 0, 0xDB8BAC72UL);
    check(RdcuMsBqClockUnits(&c) == 0, "retry clock: returned units wrap");
    sys = 0xFFFFFFFFUL;
    RdcuMsBqClockInit(&c, sys);
    ms = RdcuMsBqClockTick(&c, 0, sys);
    check(ms == 0, "clock: no time, no count");
    ms = RdcuMsBqClockTick(&c, RDCUMS_BQ_PIT_HZ * 3UL, sys);
    check(ms == 3000, "clock: whole seconds of clocks in one tick");

    RdcuMsBqClockInit(&c, 0);
    (void)RdcuMsBqClockTick(&c, 0, 104);
    check(RdcuMsBqClockUnits(&c) == 0, "retry clock: 104 ms is less than one unit");
    (void)RdcuMsBqClockTick(&c, 0, 105);
    check(RdcuMsBqClockUnits(&c) == 1, "retry clock: fractional time crosses the unit");
    (void)RdcuMsBqClockTick(&c, 0, 65536);
    check(RdcuMsBqClockUnits(&c) == 625, "retry clock: exact large delta");
    c.Ms = 0xFFFFFFF0UL;
    c.MsHigh = 0xFFFFUL;
    c.Sys = c.Ms;
    check(RdcuMsBqClockUnits(&c) == 0xFFFFFFFFUL,
          "retry clock: last unit before both counts wrap");
    (void)RdcuMsBqClockTick(&c, pitMs(32), 0xFFFFFFF0UL);
    check(c.Ms == 0x10 && RdcuMsBqClockUnits(&c) == 0,
          "retry clock: both millisecond and retry counts wrap");

    /* the step */
    RdcuMsBqStepInit(&s);
    check(RdcuMsBqStepResolution(&s) == 0, "step: nothing read refuses");
    RdcuMsBqStepNote(&s, 10); RdcuMsBqStepNote(&s, 10);
    check(RdcuMsBqStepResolution(&s) == 0, "step: a time that never moved refuses");
    RdcuMsBqStepNote(&s, 11); RdcuMsBqStepNote(&s, 14);
    check(RdcuMsBqStepResolution(&s) == 1, "step: the smallest change, 1 ms");
    RdcuMsBqStepInit(&s);
    RdcuMsBqStepNote(&s, 0); RdcuMsBqStepNote(&s, 16); RdcuMsBqStepNote(&s, 32);
    check(RdcuMsBqStepResolution(&s) == 16, "step: 16 ms accepted");
    RdcuMsBqStepInit(&s);
    RdcuMsBqStepNote(&s, 0); RdcuMsBqStepNote(&s, 17); RdcuMsBqStepNote(&s, 55);
    check(RdcuMsBqStepResolution(&s) == 0, "step: above 16 ms refused");
    RdcuMsBqStepInit(&s);
    RdcuMsBqStepNote(&s, 0xFFFFFFFFUL); RdcuMsBqStepNote(&s, 0);
    check(RdcuMsBqStepResolution(&s) == 1, "step: across the wrap");
    RdcuMsBqStepInit(&s);
    RdcuMsBqStepNote(&s, 20); RdcuMsBqStepNote(&s, 19); RdcuMsBqStepNote(&s, 25);
    check(RdcuMsBqStepResolution(&s) == 6, "step: a backward reading is no step");
    RdcuMsBqStepInit(&s);
    RdcuMsBqStepNote(&s, 20); RdcuMsBqStepNote(&s, 19);
    check(s.Step == 0, "step: a backward reading alone gives no step");
}

static void testWindow(void)
{
    check(RdcuMsBqAdmit(5, 0) && RdcuMsBqAdmit(0xFFFFFFF0UL, 0), "window: none set admits always");
    check(RdcuMsBqAdmit(9999, 10000) && !RdcuMsBqAdmit(10000, 10000) && !RdcuMsBqAdmit(10001, 10000),
          "window: admission closes at the deadline");
    check(RdcuMsBqAdmit(0xFFFFFFF0UL, 0x10UL) && !RdcuMsBqAdmit(0x10UL, 0x10UL), "window: across the wrap");
    check(RdcuMsBqDrainMore(1, 0, 100, 3100) && RdcuMsBqDrainMore(0, 1, 100, 3100),
          "drain: a parked entry or a presentation keeps it going");
    check(!RdcuMsBqDrainMore(0, 0, 100, 3100), "drain: nothing parked or presenting ends it");
    check(!RdcuMsBqDrainMore(2, 1, 3100, 3100) && !RdcuMsBqDrainMore(2, 1, 3101, 3100),
          "drain: ends at its budget even with work left");
    check(RdcuMsBqDrainMore(1, 0, 0xFFFFFFFFUL, 5UL), "drain: across the wrap");
}

static void testLock(void)
{
    RDCUMS_BQ_LOCK l;

    l.Depth = 0; l.SavedIf = 0;
    RdcuMsBqLockEnter(&l, 0x202UL);
    check(RdcuMsBqLockLeave(&l) == 1, "lock: entered with IF set, left unmasking");
    RdcuMsBqLockEnter(&l, 0x002UL);
    check(RdcuMsBqLockLeave(&l) == 0, "lock: entered with IF clear, left masked");
    RdcuMsBqLockEnter(&l, 0x202UL);
    RdcuMsBqLockEnter(&l, 0x002UL);          /* nested: the inner one sees IF clear */
    check(RdcuMsBqLockLeave(&l) == 0, "lock: the inner leave never unmasks");
    check(RdcuMsBqLockLeave(&l) == 1, "lock: the outer leave gives back the outer entry's IF");
    RdcuMsBqLockEnter(&l, 0x002UL);
    RdcuMsBqLockEnter(&l, 0x202UL);
    check(RdcuMsBqLockLeave(&l) == 0 && RdcuMsBqLockLeave(&l) == 0, "lock: an IF-clear entry never comes out unmasked");
    check(RdcuMsBqLockLeave(&l) == 0 && l.Depth == 0, "lock: a leave with nothing held does nothing");
}

int main(void)
{
    testOwn();
    testPci();
    testKeys();
    testFat();
    testDma();
    testClock();
    testLock();
    testWindow();
    printf("rdcumsbq: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
