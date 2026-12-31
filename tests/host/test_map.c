/*
 * test_map.c - the host test of rdcumap.h, a register window mapped and the
 * mapping held to its address (design record 0271, section 3.1; issue 0139).
 * The kernel here keeps only some of an address's bits, page by page, and
 * says nothing, as MmMapIoSpace does. The connection manager's own lines
 * around the call are taken from its source (cm_map_route.h,
 * stage_ehci_routes.py). Built for x86 and amd64.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_nodialog.h"

#include <stdio.h>
#include <string.h>

typedef void VOID, *PVOID;
typedef unsigned char UCHAR, *PUCHAR;
typedef unsigned long ULONG;
typedef long NTSTATUS;
typedef struct { ULONG LowPart; long HighPart; } PHYSICAL_ADDRESS;
#define NT_SUCCESS(s) ((s) >= 0)
#define STATUS_SUCCESS 0L
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
#define STATUS_DEVICE_CONFIGURATION_ERROR ((NTSTATUS)0xC0000182UL)
#define MmNonCached 0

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

/* ---- the kernel ---------------------------------------------------------- */

static int vmm;                 /* the platform answer */
static int refuses;             /* MmMapIoSpace gives NULL */
static ULONG keeps;             /* the address bits above 4 GB it keeps */
static int firstWrong;          /* the first page alone leads elsewhere */
static UCHAR space[0x20000];    /* where a window is mapped */
static PHYSICAL_ADDRESS asked;
static ULONG askedBytes;
static int maps, unmaps, looks;

static int RdcuPlatIsVmm(void) { return vmm; }

static PVOID MmMapIoSpace(PHYSICAL_ADDRESS pa, ULONG bytes, int cache)
{
    (void)cache;
    maps++;
    if (refuses) {
        return NULL;
    }
    asked = pa;
    askedBytes = bytes;
    return space + (pa.LowPart & 0xFFFUL);
}

static void MmUnmapIoSpace(PVOID va, ULONG bytes)
{
    unmaps++;
    check(va == (PVOID)(space + (asked.LowPart & 0xFFFUL)) && bytes == askedBytes,
          "unmapped as it was mapped");
}

static PHYSICAL_ADDRESS MmGetPhysicalAddress(PVOID va)
{
    PHYSICAL_ADDRESS pa;
    ULONG off = (ULONG)((PUCHAR)va - (space + (asked.LowPart & 0xFFFUL)));

    looks++;
    pa.LowPart = asked.LowPart + off;
    pa.HighPart = (long)(((ULONG)asked.HighPart +
                          (pa.LowPart < asked.LowPart ? 1UL : 0UL)) & keeps);
    if (firstWrong && off < 0x1000UL) {
        pa.LowPart ^= 0x100000UL;
    }
    return pa;
}

#include "rdcumap.h"

static void kernel(int isVmm, ULONG kept)
{
    vmm = isVmm;
    keeps = kept;
    refuses = firstWrong = 0;
    maps = unmaps = looks = 0;
}

static NTSTATUS window(ULONG high, ULONG low, ULONG bytes, PVOID *va)
{
    PHYSICAL_ADDRESS pa;

    pa.LowPart = low;
    pa.HighPart = (long)high;
    *va = &failures;
    return RdcuMapWindow(pa, bytes, va);
}

static void good(ULONG high, ULONG low, ULONG bytes, int asks, const char *what)
{
    PVOID va;

    check(window(high, low, bytes, &va) == STATUS_SUCCESS &&
          va == (PVOID)(space + (low & 0xFFFUL)) && maps == 1 && unmaps == 0 &&
          looks == asks && (ULONG)asked.HighPart == high && asked.LowPart == low &&
          askedBytes == bytes, what);
    maps = looks = 0;
}

/* `mapped`: 1 when the kernel was let map it, and then it is given back. */
static void bad(ULONG high, ULONG low, ULONG bytes, int mapped, const char *what)
{
    PVOID va;

    check(window(high, low, bytes, &va) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          va == NULL && maps == mapped && unmaps == mapped, what);
    maps = unmaps = looks = 0;
}

static void testKernel(ULONG kept)
{
    PVOID va;

    kernel(0, kept);
    good(0, 0xF7F00000UL, 0x10000UL, 0, "below 4 GB, mapped and not asked about");
    good(0, 0xFFFF0000UL, 0x10000UL, 0, "the last window below 4 GB");
    good(0, 0xF7F00000UL, 1, 0, "one byte below 4 GB");
    good(1, 0, 0x10000UL, 2, "exactly at 4 GB");
    good(0, 0xFFFFF000UL, 0x2000UL, 2, "across 4 GB");
    good(kept, 0xFFFF0000UL, 0x10000UL, 2, "the last window the kernel holds");
    good(kept, 0xFFFFF400UL, 0x800UL, 2, "an address inside its page");
    bad(kept + 1, 0, 0x10000UL, 1, "the first address above the kernel's reach");
    bad(kept + 2, 0x01100000UL, 0x10000UL, 1, "above it");
    bad(0x80000000UL | kept, 0x01100000UL, 0x10000UL, 1, "only the top bit cut");
    bad(kept, 0xFFFFF000UL, 0x2000UL, 1, "the first byte right, the last wrong");
    firstWrong = 1;
    bad(kept, 0x01100000UL, 0x2000UL, 1, "the last byte right, the first wrong");
    firstWrong = 0;
    bad(0xFFFFFFFFUL, 0xFFFFF000UL, 0x2000UL, 0, "past the end of 64 bits, not mapped");
    bad(0xFFFFFFFFUL, 0xFFFFF000UL, 0x1000UL, 1, "up to the end of 64 bits");
    refuses = 1;
    check(window(0, 0xF7F00000UL, 0x1000UL, &va) == STATUS_INSUFFICIENT_RESOURCES &&
          va == NULL && unmaps == 0 && looks == 0, "a window Windows does not map");
    check(window(2, 0, 0x1000UL, &va) == STATUS_INSUFFICIENT_RESOURCES &&
          va == NULL && unmaps == 0 && looks == 0, "the same above 4 GB");
}

/* ---- the connection manager's lines --------------------------------------- */

typedef struct {
    PHYSICAL_ADDRESS BarPhys;
    ULONG BarLength;
    PUCHAR BarVa;
    NTSTATUS StartStatus;
} CM_NHI, *PCM_NHI;

static ULONG noteLow, noteHigh;
static int notes;

static void CmLogNote(PCM_NHI nhi, const char *name, ULONG value)
{
    (void)nhi;
    notes++;
    if (strcmp(name, "cm.bar.unmapped.low") == 0) noteLow = value;
    if (strcmp(name, "cm.bar.unmapped.high") == 0) noteHigh = value;
}

#include "cm_map_route.h"

static void testCm(void)
{
    CM_NHI nhi;

    memset(&nhi, 0, sizeof(nhi));
    nhi.BarPhys.LowPart = 0x01100000UL;
    nhi.BarPhys.HighPart = 0x60;
    nhi.BarLength = 0x10000UL;
    kernel(0, 0xFUL);
    notes = 0;
    check(cmMapRoute(&nhi) == 0 && nhi.BarVa == NULL && maps == 1 && unmaps == 1 &&
          nhi.StartStatus == STATUS_DEVICE_CONFIGURATION_ERROR,
          "the connection manager ends its start, nothing mapped");
    check(notes == 3 && noteLow == 0x01100000UL && noteHigh == 0x60UL,
          "and its log names the address");
    kernel(0, 0xFFUL);
    notes = 0;
    check(cmMapRoute(&nhi) == 1 && nhi.BarVa == space && unmaps == 0 && notes == 0 &&
          nhi.StartStatus == STATUS_SUCCESS, "an address the kernel holds goes on");
    kernel(0, 0xFFUL);
    refuses = 1;
    check(cmMapRoute(&nhi) == 0 && nhi.BarVa == NULL && unmaps == 0 &&
          nhi.StartStatus == STATUS_INSUFFICIENT_RESOURCES, "a failed mapping as before");
}

int main(void)
{
    RdcuHostNoDialogs();
    testKernel(0xFUL);          /* 64 GB: 36 bits */
    testKernel(0x1FUL);         /* 128 GB: 37 bits */
    testKernel(0xFFUL);         /* 1 TB: 40 bits */

    /* The address the XP SP3 guest was asked for (issue 0139). */
    kernel(0, 0x3FUL);
    bad(0x60UL, 0x01100000UL, 0x10000UL, 1, "6001100000h opened at 2001100000h");
    /* No PAE: every high bit is lost. */
    kernel(0, 0);
    good(0, 0xF7F00000UL, 0x10000UL, 0, "no PAE, below 4 GB");
    bad(1, 0, 0x10000UL, 1, "no PAE, at 4 GB");

    /* Under VMM nothing is asked, whatever the address. */
    kernel(1, 0);
    good(0, 0xF7F00000UL, 0x10000UL, 0, "VMM, below 4 GB");
    good(2, 0, 0x10000UL, 0, "VMM, above 4 GB, as before");
    good(0xFFFFFFFFUL, 0xFFFFF000UL, 0x2000UL, 0, "VMM, a range that wraps, as before");
    testCm();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
