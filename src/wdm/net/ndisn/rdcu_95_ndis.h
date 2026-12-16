/* Windows 95 NDIS.VXD's NDIS.SYS interface for PE miniports (record 0267).
 * Based on rdc-winwdm src/ndis/wkn95.h and src/ndis/wkndisabi.h, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_95_NDIS_H
#define RDCU_95_NDIS_H

#if defined(_MSC_VER)
#define RDCU95_API __stdcall
#define RDCU95_CDECL __cdecl
#else
#if defined(__GNUC__) && defined(__i386__)
#define RDCU95_API __attribute__((stdcall))
#else
#define RDCU95_API
#endif
#define RDCU95_CDECL
#endif

/* The cmnet table starts with the DDK's x86 INTERFACE layout. Keep the
 * PE edge independent of the WDM kit while preserving that calling ABI. */
typedef struct _INTERFACE {
    unsigned short Size;
    unsigned short Version;
    void *Context;
    void (RDCU95_API *InterfaceReference)(void *context);
    void (RDCU95_API *InterfaceDereference)(void *context);
} INTERFACE;

typedef unsigned long RDCU95_STATUS;
typedef void *RDCU95_HANDLE;
typedef unsigned char RDCU95_BOOL;

#define RDCU95_ADAPTER_NOT_FOUND 0xC0010006UL
#define RDCU95_UNSUPPORTED_MEDIA 0xC0010019UL
#define RDCU95_MEDIA_CONNECT     0x4001000BUL
#define RDCU95_MEDIA_DISCONNECT  0x4001000CUL
#define RDCU95_ERROR_DRIVER_FAILURE 0xAA000006UL
#define RDCU95_OID_DRIVER_VERSION 0x00010110UL
#define RDCU95_OID_MAC_OPTIONS    0x00010113UL
#define RDCU95_MAC_OPTIONS_31     0x0000000FUL
#define RDCU95_MAC_OPTIONS_OURS   0x00000005UL
#define RDCU95_MEDIUM_802_3       0
#define RDCU95_INTERFACE_INTERNAL 0

typedef struct {
    unsigned short Length, MaximumLength;
    unsigned short *Buffer;
} RDCU95_STRING;

typedef struct {
    int ParameterType;
    union {
        unsigned long IntegerData;
        RDCU95_STRING StringData;
    } ParameterData;
} RDCU95_PARAMETER;
#define RDCU95_PARAMETER_INTEGER 0

/* Opaque x86 timer storage. The NDIS_TIMER is first so NdisSetTimer can
 * arm it; the miniport timer adds four pointer-sized fields. */
typedef struct { unsigned Storage[0x48 / 4]; } RDCU95_TIMER;
typedef struct {
    RDCU95_TIMER Timer;
    unsigned MiniportStorage[4];
} RDCU95_MINIPORT_TIMER;
typedef void (RDCU95_API *RDCU95_TIMER_FN)(void *, void *, void *, void *);

/* Packet private prefix and the first field of each buffer (its Next
 * pointer). NdisQueryBuffer supplies the mapped address and length. */
typedef struct _RDCU95_BUFFER {
    struct _RDCU95_BUFFER *Next;
} RDCU95_BUFFER;
typedef struct {
    unsigned PhysicalCount;
    unsigned TotalLength;
    RDCU95_BUFFER *Head;
} RDCU95_PACKET;

/* The rest of the miniport block stays opaque. The NT 3.5 DDK's
 * NdisMEthIndicateReceive macro uses EthDB at D8h (record 0267 section 2). */
typedef struct {
    unsigned char Prefix[0xD8];
    void *EthDB;
} RDCU95_MINIPORT;

typedef struct {
    unsigned char MajorNdisVersion, MinorNdisVersion;
    unsigned short Filler;
    unsigned Reserved;
    RDCU95_BOOL (RDCU95_API *CheckForHangHandler)(void *);
    void (RDCU95_API *DisableInterruptHandler)(void);
    void (RDCU95_API *EnableInterruptHandler)(void);
    void (RDCU95_API *HaltHandler)(void *);
    void (RDCU95_API *HandleInterruptHandler)(void);
    RDCU95_STATUS (RDCU95_API *InitializeHandler)(RDCU95_STATUS *, unsigned *,
        int *, unsigned, RDCU95_HANDLE, RDCU95_HANDLE);
    void (RDCU95_API *ISRHandler)(void);
    RDCU95_STATUS (RDCU95_API *QueryInformationHandler)(void *, unsigned long,
        void *, unsigned long, unsigned long *, unsigned long *);
    RDCU95_STATUS (RDCU95_API *ReconfigureHandler)(RDCU95_STATUS *, void *,
        RDCU95_HANDLE);
    RDCU95_STATUS (RDCU95_API *ResetHandler)(RDCU95_BOOL *, void *);
    RDCU95_STATUS (RDCU95_API *SendHandler)(void *, RDCU95_PACKET *, unsigned);
    RDCU95_STATUS (RDCU95_API *SetInformationHandler)(void *, unsigned long,
        void *, unsigned long, unsigned long *, unsigned long *);
    RDCU95_STATUS (RDCU95_API *TransferDataHandler)(RDCU95_PACKET *, unsigned *,
        void *, RDCU95_HANDLE, unsigned, unsigned);
} RDCU95_CHARACTERISTICS;
#define RDCU95_CHARACTERISTICS_BYTES 0x3C

/* A 64-bit host test uses native function pointers in the stub. */
#if defined(RDCU95_HOST_TEST)
typedef char Rdcu95CharacteristicsSize[sizeof(void *) != 4 ||
    sizeof(RDCU95_CHARACTERISTICS) == RDCU95_CHARACTERISTICS_BYTES ? 1 : -1];
#else
typedef char Rdcu95CharacteristicsSize[
    sizeof(RDCU95_CHARACTERISTICS) == RDCU95_CHARACTERISTICS_BYTES ? 1 : -1];
#endif

void RDCU95_API EthFilterDprIndicateReceive(void *filter, RDCU95_HANDLE receiveContext,
    char *address, void *header, unsigned headerSize, void *lookahead,
    unsigned lookaheadSize, unsigned packetSize);
void RDCU95_API EthFilterDprIndicateReceiveComplete(void *filter);
RDCU95_STATUS RDCU95_API NdisAllocateMemory(void **address, unsigned length,
    unsigned flags, unsigned long highestLow, long highestHigh);
void RDCU95_API NdisFreeMemory(void *address, unsigned length, unsigned flags);
void RDCU95_API NdisCloseConfiguration(RDCU95_HANDLE configuration);
void RDCU95_API NdisInitializeWrapper(RDCU95_HANDLE *wrapper, void *system1,
    void *system2, void *system3);
void RDCU95_API NdisTerminateWrapper(RDCU95_HANDLE wrapper, void *system);
RDCU95_STATUS RDCU95_API NdisMRegisterMiniport(RDCU95_HANDLE wrapper,
    RDCU95_CHARACTERISTICS *chars, unsigned length);
void RDCU95_API NdisMSetAttributes(RDCU95_HANDLE handle, void *context,
    RDCU95_BOOL busMaster, int adapterType);
void RDCU95_API NdisMInitializeTimer(RDCU95_MINIPORT_TIMER *timer,
    RDCU95_HANDLE handle, RDCU95_TIMER_FN function, void *context);
void RDCU95_API NdisSetTimer(RDCU95_TIMER *timer, unsigned ms);
void RDCU95_API NdisMCancelTimer(RDCU95_MINIPORT_TIMER *timer, RDCU95_BOOL *cancelled);
void RDCU95_API NdisMIndicateStatus(RDCU95_HANDLE handle, RDCU95_STATUS status,
    void *buffer, unsigned length);
void RDCU95_API NdisMIndicateStatusComplete(RDCU95_HANDLE handle);
void RDCU95_API NdisMQueryInformationComplete(RDCU95_HANDLE handle, RDCU95_STATUS status);
void RDCU95_API NdisMSetInformationComplete(RDCU95_HANDLE handle, RDCU95_STATUS status);
void RDCU95_API NdisMResetComplete(RDCU95_HANDLE handle, RDCU95_STATUS status,
    RDCU95_BOOL addressingReset);
void RDCU95_API NdisMSendResourcesAvailable(RDCU95_HANDLE handle);
void RDCU95_API NdisOpenConfiguration(RDCU95_STATUS *status,
    RDCU95_HANDLE *configuration, RDCU95_HANDLE wrapperContext);
void RDCU95_API NdisReadConfiguration(RDCU95_STATUS *status, RDCU95_PARAMETER **value,
    RDCU95_HANDLE configuration, RDCU95_STRING *keyword, int type);
void RDCU95_API NdisQueryBuffer(RDCU95_BUFFER *buffer, void **address, unsigned *length);
/* NDIS.H declares the variadic error log entry point cdecl on x86. */
void RDCU95_CDECL NdisWriteErrorLogEntry(RDCU95_HANDLE handle, unsigned long code,
    unsigned long count, ...);

#endif
