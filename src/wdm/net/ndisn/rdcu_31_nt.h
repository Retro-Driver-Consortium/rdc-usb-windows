/* NT 3.1 HAL and packet helpers for the NDIS 3.0 full MAC.
 * Adapted from rdc-winwdm src/ndis/wkntrnt.h and src/kernel/nt_legacy.h, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_31_NT_H
#define RDCU_31_NT_H

#include "rdcu_31_abi.h"

#ifdef RDCU31_HOST_TEST
#include <stddef.h>
#include "xhci_types.h"
typedef long NTSTATUS;
typedef void *PDRIVER_OBJECT;
typedef void *PUNICODE_STRING;
typedef unsigned char KIRQL, *PKIRQL;
typedef unsigned long KSPIN_LOCK, *PKSPIN_LOCK;
typedef struct {
    __int64 QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;
typedef struct {
    USHORT Size, Version;
    PVOID Context;
    void (NTAPI *InterfaceReference)(PVOID);
    void (NTAPI *InterfaceDereference)(PVOID);
} INTERFACE;
typedef RDCU31_KTIMER *PKTIMER;
#define KernelMode 0
#define DISPATCH_LEVEL 2
#define NTHALAPI
#define NTKERNELAPI
#define NT_SUCCESS(s) ((s) >= 0)
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001UL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
void NTAPI KeInitializeSpinLock(PKSPIN_LOCK lock);
BOOLEAN NTAPI KeCancelTimer(PKTIMER timer);
NTSTATUS NTAPI KeDelayExecutionThread(char mode, BOOLEAN alertable, PLARGE_INTEGER interval);
ULONG NTAPI KeQueryTimeIncrement(void);
LARGE_INTEGER NTAPI RtlExtendedIntegerMultiply(LARGE_INTEGER value, LONG factor);
LARGE_INTEGER NTAPI RtlExtendedLargeIntegerDivide(LARGE_INTEGER value, ULONG divisor, PULONG remainder);
ULONG __cdecl DbgPrint(const char *format, ...);
#else
#include <ntddk.h>
#undef IoCallDriver
#undef IoCompleteRequest
NTKERNELAPI NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT device, PIRP irp);
NTKERNELAPI VOID NTAPI IoCompleteRequest(PIRP irp, CCHAR boost);
#endif

/* NT 3.1 exports the original stdcall entries, before the DDK's macros. */
#undef KeAcquireSpinLock
#undef KeReleaseSpinLock
#undef KeRaiseIrql
#undef KeLowerIrql
#undef ObDereferenceObject
#undef KeQueryTickCount
NTKERNELAPI void NTAPI KeQueryTickCount(PLARGE_INTEGER ticks);
NTHALAPI void NTAPI KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL oldIrql);
NTHALAPI void NTAPI KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL oldIrql);
NTHALAPI void NTAPI KeRaiseIrql(KIRQL newIrql, PKIRQL oldIrql);
NTHALAPI void NTAPI KeLowerIrql(KIRQL oldIrql);
NTKERNELAPI void NTAPI ObDereferenceObject(void *object);

#include "rdcu_nc_lookup.h"

/* PASSIVE_LEVEL, no driver lock at entry. The queue applies to every poll. */
RDCU_U32 RdcuNtLookupOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds,
                          BOOLEAN critical, RDCU_LK **out);

/* <= DISPATCH_LEVEL, no driver lock at entry. The core has detached. */
void RdcuNtLookupDetached(RDCU_LK *lk);

/* Windows 2000 DDK netevent.h and record 0267, section 6.1. */
#define RDCU31_ERROR_DRIVER_FAILURE 0xC000138DUL
#define RDCU31_RX_NULL_BUFFER       0x52440002UL

void __cdecl NdisWriteErrorLogEntry(RDCU31_HANDLE adapter, RDCU31_U32 code,
                                  RDCU31_U32 valueCount, ...);

#define RDCU31_WAIT_DEFAULT_SECONDS 10U

typedef struct {
    RDCU31_U32 AdapterNumber;
    RDCU31_U32 WaitSeconds;
} RDCU31_SETTINGS;

void Rdcu31AcquireLock(RDCU31_SPIN_LOCK *lock);
void Rdcu31ReleaseLock(RDCU31_SPIN_LOCK *lock);
void Rdcu31ReadSettings(RDCU31_HANDLE wrapperContext, RDCU31_SETTINGS *settings);
RDCU31_U32 Rdcu31NowMs(void);
void Rdcu31CancelTimer(RDCU31_NDIS_TIMER *timer);
void Rdcu31Delay10Ms(void);
void *Rdcu31Allocate(unsigned length);
void Rdcu31Free(void *p, unsigned length);
unsigned Rdcu31PacketLength(const RDCU31_PACKET *packet, unsigned limit);
unsigned Rdcu31ReadPacket(const RDCU31_PACKET *packet, unsigned offset,
    RDCU31_U8 *destination, unsigned bytes);
unsigned Rdcu31WritePacket(RDCU31_PACKET *packet, const RDCU31_U8 *source,
    unsigned bytes, int *nullBuffer);

#endif
