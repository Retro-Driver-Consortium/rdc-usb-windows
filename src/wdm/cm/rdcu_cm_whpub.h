/*
 * rdcu_cm_whpub.h - the publish, withdraw and query requests a tunnel
 * bridge's filter sends to the bridge's host PDO under rdc-winwdm's
 * WDMHOST.SYS on NT 3.1 to 4.0 (design record 0066, section 5.6, W1).
 *
 * Facts copied from rdc-winwdm's header src/include/wkpcipub.h (its
 * design record 0037), which fixes the layout; a change there is followed
 * here. Today's host answers the requests STATUS_INVALID_DEVICE_REQUEST,
 * which the caller takes as no W1 and publishes nothing.
 *
 * Internal device control requests, METHOD_NEITHER: Type3InputBuffer
 * points to one RDCU_WH_PCI_PUB, read and written in place, its
 * InputBufferLength the structure's size. Sent at PASSIVE_LEVEL from the
 * connection manager's domain thread, no lock held. None of the three
 * waits for the host's PnP work: the node's making and its departure run
 * later, and State says where they are, read by the query.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCU_CM_WHPUB_H
#define RDCU_CM_WHPUB_H

/* CTL_CODE(FILE_DEVICE_BUS_EXTENDER (0x2A), 0x8A0 to 0x8A2,
 * METHOD_NEITHER (3), FILE_ANY_ACCESS (0)), spelled out so that no kit
 * header is needed. */
#define RDCU_WH_IOCTL_PUBLISH   0x002A2283UL
#define RDCU_WH_IOCTL_WITHDRAW  0x002A2287UL
#define RDCU_WH_IOCTL_QUERY     0x002A228BUL

/* Private bridge PDO route from record 0037, section 3.6. */
#define RDCU_WH_IOCTL_TUNNEL    0x002A228FUL
#define RDCU_WH_TUNNEL_VERSION  1u
#define RDCU_WH_TUNNEL_ACQUIRE  1u
#define RDCU_WH_TUNNEL_RELEASE  2u
#define RDCU_WH_TUNNEL_READ     3u
#define RDCU_WH_TUNNEL_WRITE    4u

typedef struct _RDCU_WH_PCI_TUNNEL {
    unsigned int Size, Version, Operation, Grant;
    unsigned int Bus, Device, Function, Offset, Length, Moved;
    unsigned char Data[256];
} RDCU_WH_PCI_TUNNEL;

#define RDCU_WH_PUB_VERSION     1UL

/* State, written by the host on every answer. */
#define RDCU_WH_ST_NONE         0UL     /* nothing published there        */
#define RDCU_WH_ST_QUEUED       1UL     /* accepted, node not yet made    */
#define RDCU_WH_ST_PRESENT      2UL     /* its node is there              */
#define RDCU_WH_ST_WITHDRAWING  3UL     /* removal asked or held          */
#define RDCU_WH_ST_GONE         4UL     /* published before, node removed */

typedef struct _RDCU_WH_PCI_PUB {
    unsigned long Size;         /* sizeof(RDCU_WH_PCI_PUB), 32            */
    unsigned long Version;      /* RDCU_WH_PUB_VERSION                    */
    unsigned long Bus;
    unsigned long Device;
    unsigned long Function;
    unsigned long Identity;     /* publish: configuration dword 00h       */
    unsigned long State;        /* out: RDCU_WH_ST_*                      */
    unsigned long Reason;       /* out: the host's reason code, refused   */
} RDCU_WH_PCI_PUB;

#endif
