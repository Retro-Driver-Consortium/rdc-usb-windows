/* Minimal NDIS 5 declarations for the startup worker host test.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_TEST_NDIS_H
#define RDCU_TEST_NDIS_H

#include "ntddk.h"

typedef BOOLEAN *PBOOLEAN;
typedef PVOID NDIS_HANDLE;
typedef ULONG NDIS_STATUS;
typedef KSPIN_LOCK NDIS_SPIN_LOCK;
typedef KTIMER NDIS_MINIPORT_TIMER;
typedef unsigned int UINT;
typedef struct _NDIS_BUFFER {
    PVOID Data;
    UINT Length;
} NDIS_BUFFER, *PNDIS_BUFFER;
typedef struct _NDIS_PACKET {
    struct _NDIS_PACKET *Next;
    NDIS_STATUS Status;
    PNDIS_BUFFER Buffer;
    UINT HeaderSize;
} NDIS_PACKET, *PNDIS_PACKET, **PPNDIS_PACKET;

#define NDIS_STATUS_SUCCESS           0UL
#define NDIS_STATUS_FAILURE           0xC0000001UL
#define NDIS_STATUS_MEDIA_CONNECT     0x4001000BUL
#define NDIS_STATUS_MEDIA_DISCONNECT  0x4001000CUL

#endif
