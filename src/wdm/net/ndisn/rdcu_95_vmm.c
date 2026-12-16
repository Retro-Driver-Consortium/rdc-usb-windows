/* Windows 95 VMM dynamic links for an NDIS-loaded PE image.
 * Based on rdc-winwdm src/ndis/wkn95vmm.asm, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_95_vmm.h"

#ifndef RDCU95_HOST_TEST
#include "rdcu_nc_lookup_95.h"

#define RDCU95_DDB_REFERENCE_DATA 0x2C

/* <= DISPATCH, no lock. Get_VMM_Version returns the version in AH.AL. */
unsigned RDCU95_CDECL Rdcu95VmmVersion(void)
{
    unsigned version;

    __asm {
        int 20h
        _emit 00h
        _emit 00h
        _emit 01h
        _emit 00h
        movzx eax, ax
        mov version, eax
    }
    return version;
}

/* <= DISPATCH, no lock. Win95 DDK INC32/VMM.H VMM_Get_DDB uses EAX=0
 * for name lookup, EDI=name and returns ECX. Caller checks VMM >= 4.0. */
const void *RDCU95_CDECL Rdcu95GetDdb(const char *name)
{
    const unsigned char *ddb;
    const struct _RDCU_MBOX *mailbox;

    __asm {
        xor eax, eax
        mov edi, name
        xor ecx, ecx
        int 20h
        _emit 46h
        _emit 01h
        _emit 01h
        _emit 00h
        mov ddb, ecx
    }
    if (!ddb)
        return 0;
    mailbox = *(const struct _RDCU_MBOX *const *)(ddb + RDCU95_DDB_REFERENCE_DATA);
    return Rdcu95HasResidentCallbacks(mailbox) ? ddb : 0;
}

/* Any IRQL. One processor: preserve the incoming interrupt state. */
unsigned long RDCU95_CDECL Rdcu95Lock(void)
{
    unsigned long flags;

    __asm {
        pushfd
        pop eax
        cli
        mov flags, eax
    }
    return flags;
}

/* Any IRQL, interrupts masked by the matching Rdcu95Lock. */
void RDCU95_CDECL Rdcu95Unlock(unsigned long flags)
{
    __asm {
        test flags, 200h
        jz done
        sti
    done:
    }
}

/* Any IRQL on the uniprocessor 95 image. Preserve the incoming mask. */
unsigned long RDCU95_CDECL Rdcu95Cas(volatile unsigned long *word,
                                     unsigned long expected, unsigned long value)
{
    unsigned long flags = Rdcu95Lock();
    unsigned long prior = *word;

    /* A masked read via compare-exchange must leave the word untouched. */
    if (prior == expected && value != expected)
        *word = value;
    Rdcu95Unlock(flags);
    return prior;
}

/* PASSIVE, no lock. Keep allocation at the NDIS boundary. */
void *RDCU95_CDECL Rdcu95Alloc(unsigned bytes)
{
    void *p;

    if (NdisAllocateMemory(&p, bytes, 0, ~0UL, -1) != 0)
        return 0;
    return p;
}

/* <= DISPATCH, no lock. */
void RDCU95_CDECL Rdcu95Free(void *p, unsigned bytes)
{
    NdisFreeMemory(p, bytes, 0);
}

/* Any IRQL. Windows 95 DDK INC32/VMM.H line 1314, Get_System_Time:
 * service 0001003Fh, EAX is the system clock in milliseconds. */
unsigned long RDCU95_CDECL Rdcu95NowMs(void)
{
    unsigned long ms;

    __asm {
        int 20h
        _emit 3Fh
        _emit 00h
        _emit 01h
        _emit 00h
        mov ms, eax
    }
    return ms;
}

/* PASSIVE, interrupts enabled, no lock. Time_Slice_Sleep is service
 * 00010161h in the Win95 DDK VMM.INC table, with milliseconds in EAX. */
void RDCU95_CDECL Rdcu95Wait(void)
{
    __asm {
        pushad
        mov eax, 1
        int 20h
        _emit 61h
        _emit 01h
        _emit 01h
        _emit 00h
        popad
    }
}
#endif
