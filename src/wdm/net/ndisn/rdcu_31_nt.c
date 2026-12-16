/* Nonpaged memory, configuration and NDIS packet buffer walks.
 * Adapted from rdc-winwdm src/ndis/wkntrnt.c, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_31_nt.h"

#if defined(XHCI_FLAVOUR_QEMU) && (defined(_X86_) || defined(_M_IX86)) && !defined(RDCU31_HOST_TEST)
int __cdecl _outp(unsigned short port, int value);
#pragma intrinsic(_outp)
#endif

#define NDIS_STRING_CONST(text) \
    { sizeof(L##text) - sizeof(WCHAR), sizeof(L##text), (void *)L##text }

/* <= DISPATCH_LEVEL, caller does not hold lock. */
void Rdcu31AcquireLock(RDCU31_SPIN_LOCK *lock)
{
    KIRQL oldIrql;
    /* A contender must not overwrite the current owner's saved IRQL. */
    KeAcquireSpinLock(&lock->SpinLock, &oldIrql);
    lock->OldIrql = oldIrql;
}

/* DISPATCH_LEVEL, caller holds lock. */
void Rdcu31ReleaseLock(RDCU31_SPIN_LOCK *lock)
{
    KeReleaseSpinLock(&lock->SpinLock, lock->OldIrql);
}

/* PASSIVE_LEVEL, no lock. */
static RDCU31_U32 readNumber(RDCU31_HANDLE configuration, RDCU31_USTRING *name,
    RDCU31_U32 fallback)
{
    RDCU31_CONFIG_PARAMETER *parameter = NULL;
    RDCU31_STATUS status;
    NdisReadConfiguration(&status, &parameter, configuration, name, 0);
    if (status != 0 || !parameter || (parameter->ParameterType != 0 && parameter->ParameterType != 1))
        return fallback;
    return parameter->ParameterData.IntegerData;
}

/* PASSIVE_LEVEL, no lock. */
void Rdcu31ReadSettings(RDCU31_HANDLE wrapperContext, RDCU31_SETTINGS *settings)
{
    RDCU31_USTRING ordinal = NDIS_STRING_CONST("AdapterNumber");
    RDCU31_USTRING wait = NDIS_STRING_CONST("RdcUsbNetWaitSeconds");
    RDCU31_HANDLE configuration;
    RDCU31_STATUS status;
    RDCU31_U32 seconds;

    settings->AdapterNumber = 0;
    settings->WaitSeconds = RDCU31_WAIT_DEFAULT_SECONDS;
    NdisOpenConfiguration(&status, &configuration, wrapperContext);
    if (status != 0) return;
    settings->AdapterNumber = readNumber(configuration, &ordinal, 0);
    seconds = readNumber(configuration, &wait, settings->WaitSeconds);
    settings->WaitSeconds = seconds > 3600 ? 3600 : seconds;
    NdisCloseConfiguration(configuration);
}

/* Any IRQL, no MAC lock required. */
RDCU31_U32 Rdcu31NowMs(void)
{
    LARGE_INTEGER ticks, elapsed;
    KeQueryTickCount(&ticks);
    elapsed = RtlExtendedIntegerMultiply(ticks, KeQueryTimeIncrement());
    elapsed = RtlExtendedLargeIntegerDivide(elapsed, 10000, NULL);
    return (RDCU31_U32)elapsed.QuadPart;
}

/* <= DISPATCH_LEVEL, no MAC lock required. Cancellation does not drain the DPC. */
void Rdcu31CancelTimer(RDCU31_NDIS_TIMER *timer)
{
    KeCancelTimer((PKTIMER)&timer->Timer);
}

/* PASSIVE_LEVEL, neither MAC lock held. */
void Rdcu31Delay10Ms(void)
{
    LARGE_INTEGER interval;
    interval.QuadPart = -100000;
    KeDelayExecutionThread(KernelMode, FALSE, &interval);
}

/* <= DISPATCH_LEVEL, no MAC lock required. */
void *Rdcu31Allocate(unsigned length)
{
    void *p = NULL;
    if (NdisAllocateMemory(&p, length, 0, 0xFFFFFFFFUL, -1) != 0) return NULL;
    return p;
}

/* <= DISPATCH_LEVEL, no MAC lock required. */
void Rdcu31Free(void *p, unsigned length)
{
    NdisFreeMemory(p, length, 0);
}

/* <= DISPATCH_LEVEL, no MAC lock required. NDIS_BUFFER is an NT MDL. */
static RDCU31_BUFFER nextBuffer(RDCU31_BUFFER buffer)
{
    return *(RDCU31_BUFFER *)buffer;
}

/* <= DISPATCH_LEVEL, no MAC lock required. Caller owns the packet data. */
unsigned Rdcu31PacketLength(const RDCU31_PACKET *packet, unsigned limit)
{
    RDCU31_BUFFER buffer;
    unsigned total = 0;
    /* The packet's cached TotalLength need not have been computed by NDIS. */
    for (buffer = packet->Private.Head; buffer; buffer = nextBuffer(buffer)) {
        void *address;
        unsigned length;
        NdisQueryBuffer(buffer, &address, &length);
        if (length > limit - total) return limit + 1;
        total += length;
    }
    return total;
}

/* <= DISPATCH_LEVEL, no MAC lock required. Caller owns the packet data. */
unsigned Rdcu31ReadPacket(const RDCU31_PACKET *packet, unsigned offset,
    RDCU31_U8 *destination, unsigned bytes)
{
    RDCU31_BUFFER buffer;
    unsigned done = 0;
    for (buffer = packet->Private.Head; buffer && done < bytes; buffer = nextBuffer(buffer)) {
        void *address;
        unsigned length, i;
        NdisQueryBuffer(buffer, &address, &length);
        if (offset >= length) {
            offset -= length;
            continue;
        }
        length -= offset;
        if (length > bytes - done) length = bytes - done;
        for (i = 0; i < length; ++i) destination[done + i] = ((const RDCU31_U8 *)address)[offset + i];
        done += length;
        offset = 0;
    }
    return done;
}

/* <= DISPATCH_LEVEL, no MAC lock required. Caller owns the packet data. */
unsigned Rdcu31WritePacket(RDCU31_PACKET *packet, const RDCU31_U8 *source,
    unsigned bytes, int *nullBuffer)
{
    RDCU31_BUFFER buffer;
    unsigned done = 0;
    for (buffer = packet->Private.Head; buffer && done < bytes; buffer = nextBuffer(buffer)) {
        void *address;
        unsigned length, i;
        NdisQueryBuffer(buffer, &address, &length);
        if (length != 0 && address == NULL) {
            *nullBuffer = 1;
#if defined(XHCI_FLAVOUR_QEMU) && (defined(_X86_) || defined(_M_IX86))
            {
                const char *marker = "nt31.td.null\n";

                while (*marker != '\0') {
                    _outp(0xE9, *marker++);
                }
            }
#endif
            /* Only the prefix through the last mapped buffer is valid. */
            break;
        }
        if (length > bytes - done) length = bytes - done;
        for (i = 0; i < length; ++i) ((RDCU31_U8 *)address)[i] = source[done + i];
        done += length;
    }
    return done;
}
