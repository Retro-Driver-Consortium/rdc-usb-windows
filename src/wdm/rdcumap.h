/*
 * rdcumap.h - a controller's register window mapped, and the mapping held to
 * the address asked for (design record 0271, section 3.1). Shared by
 * rdcuxhci.sys, rdcuehci.sys and rdcucm.sys, x86 and amd64; each includes it
 * in the one file that maps its window, after the kit's headers and
 * rdcuplat.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCUMAP_H
#define RDCUMAP_H

/* Maps the `bytes` at `pa`, not cached, into *va; *va is NULL on a failure
 * and nothing stays mapped.
 *
 * An NT kernel's page table entry keeps fewer address bits than a BAR has,
 * how many depends on the version, and MmMapIoSpace does not say that it
 * dropped some: it maps another address. So for a window that reaches past
 * 4 GB the kernel is asked where the first and the last byte lead, before
 * anything is read or written there. A window below 4 GB is mapped as it
 * was, and so is every window under VMM, whose high addresses are its
 * callers' own question.
 *
 * STATUS_INSUFFICIENT_RESOURCES: Windows did not map it.
 * STATUS_DEVICE_CONFIGURATION_ERROR: the range runs past the end of the
 * 64-bit address space, or this kernel cannot map it.
 * IRQL: PASSIVE_LEVEL. Takes no lock; none is needed. */
static NTSTATUS RdcuMapWindow(PHYSICAL_ADDRESS pa, ULONG bytes, PVOID *va)
{
    PHYSICAL_ADDRESS first;
    PHYSICAL_ADDRESS last;
    ULONG span = bytes != 0 ? bytes - 1 : 0;
    ULONG low = pa.LowPart + span;
    ULONG high = (ULONG)pa.HighPart + (low < pa.LowPart ? 1UL : 0UL);
    int nt = !RdcuPlatIsVmm();

    *va = NULL;
    if (nt && high < (ULONG)pa.HighPart) {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    *va = MmMapIoSpace(pa, bytes, MmNonCached);
    if (*va == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    if (!nt || high == 0) {
        return STATUS_SUCCESS;
    }
    first = MmGetPhysicalAddress(*va);
    last = MmGetPhysicalAddress((PUCHAR)*va + span);
    if (first.LowPart == pa.LowPart && first.HighPart == pa.HighPart &&
        last.LowPart == low && (ULONG)last.HighPart == high) {
        return STATUS_SUCCESS;
    }
    MmUnmapIoSpace(*va, bytes);
    *va = NULL;
    return STATUS_DEVICE_CONFIGURATION_ERROR;
}

#endif
