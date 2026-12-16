/* Instance and internal interfaces for the Windows 95 NDIS edge.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
/* The Windows 98 FE fallback can also use this native NDIS 3 image. */
#ifndef RDCU_95_H
#define RDCU_95_H

#include "rdcu_95_ndis.h"
#include "rdcu_nc.h"

#include "rdcu_nc_lookup.h"

typedef struct {
    RDCU95_HANDLE Handle;
    RDCU95_MINIPORT_TIMER Timer;
    RDCU_NC_HOST Host;
    RDCU_NC *Nc;
    RDCU_LK *Lk;
    unsigned long LockFlags;
    unsigned long ReceiveId;
    const RDCU_U8 *ReceiveFrame;
    RDCU_U32 ReceiveLength;
    void *ReceiveFilter;
    RDCU_U32 LogValue;
    unsigned char LogPending;
    unsigned char Kicked; /* Diagnostic latch; the polling period drives work. */
    volatile unsigned char Halted;
    volatile unsigned char InTimer;
    unsigned char Attaching;
    unsigned char Attached;
    unsigned char MacMismatch;
    RDCU_U8 Station[6];
    unsigned char Detaching;
} RDCU95_ADAPTER;

RDCU95_STATUS RDCU95_API DriverEntry(void *driver, void *registryPath);
void Rdcu95InitHost(RDCU95_ADAPTER *a);
void Rdcu95FlushLog(RDCU95_ADAPTER *a);
RDCU95_STATUS RDCU95_API Rdcu95Send(void *context, RDCU95_PACKET *packet, unsigned flags);
RDCU95_STATUS RDCU95_API Rdcu95Transfer(RDCU95_PACKET *packet, unsigned *transferred,
    void *context, RDCU95_HANDLE receiveContext, unsigned offset, unsigned bytes);
RDCU95_STATUS RDCU95_API Rdcu95Query(void *context, unsigned long oid, void *buffer,
    unsigned long length, unsigned long *written, unsigned long *needed);
RDCU95_STATUS RDCU95_API Rdcu95Set(void *context, unsigned long oid, void *buffer,
    unsigned long length, unsigned long *read, unsigned long *needed);

#endif
