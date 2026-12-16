/* x86 NDIS 3.0 full MAC ABI for NT 3.1 (record 0267, section 6).
 * Adapted from rdc-winwdm src/ndis/wkntrabi.h and src/ndis/wkndisabi.h, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_31_ABI_H
#define RDCU_31_ABI_H

typedef unsigned char RDCU31_U8;
typedef unsigned short RDCU31_U16;
typedef unsigned long RDCU31_U32;
typedef void *RDCU31_PTR;

typedef struct { RDCU31_U16 Length, MaximumLength; RDCU31_PTR Buffer; } RDCU31_USTRING;
typedef struct { RDCU31_PTR Flink, Blink; } RDCU31_LIST;

/* KTIMER (a dispatcher header of 10h bytes, the due time, a list entry, the
 * DPC and the period) and KDPC, as the DDK's ntddk.h has them on x86. */
typedef struct { RDCU31_U8 Header[0x10]; RDCU31_U32 DueLow, DueHigh; RDCU31_LIST TimerListEntry; RDCU31_PTR Dpc; long Period; } RDCU31_KTIMER;
typedef struct { RDCU31_U16 Type; RDCU31_U8 Number, Importance; RDCU31_LIST DpcListEntry; RDCU31_PTR DeferredRoutine, DeferredContext,
    SystemArgument1, SystemArgument2; RDCU31_PTR Lock; } RDCU31_KDPC;

typedef struct { RDCU31_KTIMER Timer; RDCU31_KDPC Dpc; } RDCU31_NDIS_TIMER;

/* NDIS_SPIN_LOCK: a spin lock and the IRQL saved at its acquisition. */
typedef struct { RDCU31_U32 SpinLock; RDCU31_U8 OldIrql; } RDCU31_SPIN_LOCK;

/* Only the NDIS_PACKET_PRIVATE prefix through Head is used. */
typedef struct {
    struct {
        unsigned PhysicalCount, TotalLength;
        RDCU31_PTR Head;
    } Private;
} RDCU31_PACKET;

#define RDCU31_API __stdcall
typedef RDCU31_U32 RDCU31_STATUS;
typedef void *RDCU31_HANDLE;
typedef RDCU31_PTR RDCU31_BUFFER;              /* NDIS_BUFFER: the NT MDL with Next at offset zero */

/* NDIS_CONFIGURATION_PARAMETER: its type and an integer or a string. */
typedef struct {
    int ParameterType;                   /* NdisParameterInteger 0, ...HexInteger 1, ...String 2 */
    union { RDCU31_U32 IntegerData; RDCU31_USTRING StringData; } ParameterData;
} RDCU31_CONFIG_PARAMETER;

/* NDIS_REQUEST: the MAC's reserved area, the type, and the query or set. */
typedef struct {
    RDCU31_U8 MacReserved[16];
    int RequestType;                     /* NdisRequestQueryInformation 0, ...SetInformation 1 */
    RDCU31_U32 Oid;
    RDCU31_PTR InformationBuffer;
    unsigned InformationBufferLength;
    unsigned BytesDone;                  /* BytesWritten or BytesRead */
    unsigned BytesNeeded;
} RDCU31_REQUEST;

#define RDCU31_REQUEST_QUERY 0
#define RDCU31_REQUEST_SET   1
#define RDCU31_REQUEST_QUERY_STATISTICS 2

/* NDIS_ADAPTER_INFORMATION as NdisRegisterAdapter reads it, room for one
 * port descriptor: DMA channel, master, 32-bit addresses, the activate
 * callback, adapter type (at 0Ch), map registers (10h), maximum mapping,
 * the number of port descriptors (18h) and the descriptors (1Ch). */
typedef struct {
    unsigned DmaChannel;
    RDCU31_U8 Master, Dma32BitAddresses, Pad[2];
    RDCU31_PTR ActivateCallback;
    int AdapterType;                     /* NdisInterfaceInternal 0 */
    RDCU31_U32 PhysicalMapRegistersNeeded;
    RDCU31_U32 MaximumPhysicalMapping;
    unsigned NumberOfPortDescriptors;
    RDCU31_U32 PortDescriptor[3];
} RDCU31_ADAPTER_INFORMATION;

/* NDIS 3.0 MAC characteristics: a reserved UINT at 4, ten handlers and the
 * name, 38h bytes on x86. */
typedef struct {
    RDCU31_U8 MajorNdisVersion, MinorNdisVersion;
    RDCU31_U16 Filler;
    unsigned Reserved;
    RDCU31_STATUS (RDCU31_API *OpenAdapterHandler)(RDCU31_STATUS *, RDCU31_HANDLE *, unsigned *,
        int *, unsigned, RDCU31_HANDLE, RDCU31_HANDLE, unsigned, void *);
    RDCU31_STATUS (RDCU31_API *CloseAdapterHandler)(RDCU31_HANDLE);
    RDCU31_STATUS (RDCU31_API *SendHandler)(RDCU31_HANDLE, RDCU31_PACKET *);
    RDCU31_STATUS (RDCU31_API *TransferDataHandler)(RDCU31_HANDLE, RDCU31_HANDLE, unsigned,
        unsigned, RDCU31_PACKET *, unsigned *);
    RDCU31_STATUS (RDCU31_API *ResetHandler)(RDCU31_HANDLE);
    RDCU31_STATUS (RDCU31_API *RequestHandler)(RDCU31_HANDLE, RDCU31_REQUEST *);
    RDCU31_STATUS (RDCU31_API *QueryGlobalStatisticsHandler)(RDCU31_HANDLE, RDCU31_REQUEST *);
    void (RDCU31_API *UnloadMacHandler)(RDCU31_HANDLE);
    RDCU31_STATUS (RDCU31_API *AddAdapterHandler)(RDCU31_HANDLE, RDCU31_HANDLE, RDCU31_USTRING *);
    void (RDCU31_API *RemoveAdapterHandler)(RDCU31_HANDLE);
    RDCU31_USTRING Name;
} RDCU31_MAC_CHARS;

typedef char RDCU31_MAC_CHARS_SIZE_CHECK[sizeof(RDCU31_MAC_CHARS) == 0x38 ? 1 : -1];

RDCU31_U32 RDCU31_API NdisAllocateMemory(RDCU31_PTR *address, unsigned length, unsigned flags, RDCU31_U32 highestLow, long highestHigh);
void RDCU31_API NdisFreeMemory(RDCU31_PTR address, unsigned length, unsigned flags);
void RDCU31_API NdisInitializeWrapper(RDCU31_HANDLE *wrapper, RDCU31_PTR system1, RDCU31_PTR system2, RDCU31_PTR system3);
void RDCU31_API NdisTerminateWrapper(RDCU31_HANDLE wrapper, RDCU31_PTR system);
void RDCU31_API NdisOpenConfiguration(RDCU31_STATUS *status, RDCU31_HANDLE *handle, RDCU31_HANDLE wrapperContext);
void RDCU31_API NdisCloseConfiguration(RDCU31_HANDLE handle);
void RDCU31_API NdisReadConfiguration(RDCU31_STATUS *status, RDCU31_CONFIG_PARAMETER **parameter, RDCU31_HANDLE handle,
    RDCU31_USTRING *keyword, int type);
void RDCU31_API NdisQueryBuffer(RDCU31_BUFFER buffer, RDCU31_PTR *address, unsigned *length);
void RDCU31_API NdisSetTimer(RDCU31_NDIS_TIMER *timer, unsigned ms);

void RDCU31_API NdisRegisterMac(RDCU31_STATUS *status, RDCU31_HANDLE *macHandle, RDCU31_HANDLE wrapper, RDCU31_HANDLE macContext,
    RDCU31_MAC_CHARS *chars, unsigned length);
RDCU31_STATUS RDCU31_API NdisRegisterAdapter(RDCU31_HANDLE *adapterHandle, RDCU31_HANDLE macHandle, RDCU31_HANDLE adapterContext,
    RDCU31_HANDLE configuration, RDCU31_USTRING *name, RDCU31_PTR information);
RDCU31_STATUS RDCU31_API NdisDeregisterAdapter(RDCU31_HANDLE adapterHandle);
void RDCU31_API NdisCompleteCloseAdapter(RDCU31_HANDLE bindingContext, RDCU31_STATUS status);
typedef void (RDCU31_API *RDCU31_TIMER_ROUTINE)(void *, void *, void *, void *);
void RDCU31_API NdisInitializeTimer(RDCU31_NDIS_TIMER *timer, RDCU31_TIMER_ROUTINE function,
    RDCU31_PTR context);

typedef RDCU31_STATUS (RDCU31_API *RDCU31_ADDRESS_CHANGE)(unsigned oldCount, char (*oldAddresses)[6], unsigned newCount,
    char (*newAddresses)[6], RDCU31_HANDLE binding, RDCU31_REQUEST *request, RDCU31_U8 set);
typedef RDCU31_STATUS (RDCU31_API *RDCU31_FILTER_CHANGE)(unsigned oldFilters, unsigned newFilters, RDCU31_HANDLE binding,
    RDCU31_REQUEST *request, RDCU31_U8 set);
typedef void (RDCU31_API *RDCU31_DEFERRED_CLOSE)(RDCU31_HANDLE binding);

RDCU31_U8 RDCU31_API EthCreateFilter(unsigned maximumMulticast, RDCU31_ADDRESS_CHANGE addressChange, RDCU31_FILTER_CHANGE filterChange,
    RDCU31_DEFERRED_CLOSE closeAction, RDCU31_U8 *adapterAddress, RDCU31_SPIN_LOCK *lock, RDCU31_PTR *filter);
void RDCU31_API EthDeleteFilter(RDCU31_PTR filter);
RDCU31_U8 RDCU31_API EthNoteFilterOpenAdapter(RDCU31_PTR filter, RDCU31_HANDLE binding, RDCU31_HANDLE bindingContext, RDCU31_HANDLE *filterHandle);
RDCU31_STATUS RDCU31_API EthDeleteFilterOpenAdapter(RDCU31_PTR filter, RDCU31_HANDLE filterHandle, RDCU31_REQUEST *request);
RDCU31_STATUS RDCU31_API EthChangeFilterAddresses(RDCU31_PTR filter, RDCU31_HANDLE filterHandle, RDCU31_REQUEST *request, unsigned count,
    char (*addresses)[6], RDCU31_U8 set);
RDCU31_STATUS RDCU31_API EthFilterAdjust(RDCU31_PTR filter, RDCU31_HANDLE filterHandle, RDCU31_REQUEST *request, unsigned filters, RDCU31_U8 set);
RDCU31_U8 RDCU31_API EthShouldAddressLoopBack(RDCU31_PTR filter, char *address);
void RDCU31_API EthFilterIndicateReceive(RDCU31_PTR filter, RDCU31_HANDLE receiveContext, char *address, RDCU31_PTR header,
    unsigned headerSize, RDCU31_PTR lookahead, unsigned lookaheadSize, unsigned packetSize);
void RDCU31_API EthFilterIndicateReceiveComplete(RDCU31_PTR filter);

#endif
