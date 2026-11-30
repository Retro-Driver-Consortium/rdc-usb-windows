/*
 * rdcu_sext.h - the streams extension of rdcuxhci.sys, IOCTL_RDCU_STREAMS_EXT
 * (src/include/rdcu_streams.h; design record 0011, sections 5.2 and 9,
 * items 1, 2 and 6), the pure half: the request's checks, the answer to
 * each operation from what the driver half read under the controller lock,
 * the bus's half of Flags, the declaration an endpoint keeps, the IRP
 * status each answer mirrors, and the value of its note. The driver half
 * is hcdStreamsExtIoctl in rdcu_hcd_urb.c; held by
 * tests/host/test_sext.c.
 *
 * DDK-free: no Windows type but those rdc-usb-core's rdcutypes.h gives.
 * C89. IRQL: any; nothing here takes a lock or calls a service.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_SEXT_H
#define RDCU_SEXT_H

#include "rdcutypes.h"
#include "rdcu_streams.h"

/* Version 1's structure: what a request's Size must at least cover, per
 * pointer width (rdcu_streams.h: 0x24 on x86, 0x28 on amd64). */
#define RDCU_SEXT_V1_BYTES_32       0x24UL
#define RDCU_SEXT_V1_BYTES_64       0x28UL

/* Where Status lies in the structure: written only into a request whose
 * Size covers it (record 0011, section 7). */
#define RDCU_SEXT_STATUS_END_32     0x1CUL
#define RDCU_SEXT_STATUS_END_64     0x20UL

/* Version 1's Size for a build whose pointers are `pointerBytes` (4 or 8);
 * 0 for any other. */
ULONG RdcuSextV1Bytes(ULONG pointerBytes);

/* The end of Status for that build; 0 for any other width. */
ULONG RdcuSextStatusEnd(ULONG pointerBytes);

/*
 * The request's header, before anything else is read: `size` at least
 * `v1Bytes`, `signature` RDCU_STREAMS_EXT_SIGNATURE, `version` 1 or above
 * (a client that knows a later version is answered in version 1), and
 * `operation` one of RDCU_STREAMS_OP_*. RDCU_STREAMS_SUCCESS or
 * RDCU_STREAMS_INVALID_REQUEST.
 */
ULONG RdcuSextCheck(ULONG size, ULONG v1Bytes, ULONG signature,
                    ULONG version, ULONG operation);

/* The version the bus answers in: the lower of the client's and the
 * bus's own (RDCU_STREAMS_EXT_VERSION). */
ULONG RdcuSextVersion(ULONG clientVersion);

/*
 * What the driver half read, under the controller lock, for one request
 * that passed RdcuSextCheck.
 *   Endpoint      the handle is an open endpoint pipe of this PDO's (not a
 *                 stream's, not the default pipe); read for DECLARE and
 *                 READ, ignored by QUERY.
 *   StreamsOpen   streams are open on that endpoint.
 *   StreamsCount  how many (READ's Streams).
 *   Contract      the endpoint's open acknowledged it to the contract.
 *   DeviceCount   the device's count as GUID_USB_CAPABILITY_STATIC_STREAMS
 *                 answers it (0 below SuperSpeed or on a controller without
 *                 streams).
 *   HcFlagged     this controller would acknowledge a declaring client.
 *   Gone          the device has left.
 */
typedef struct _RDCU_SEXT_SEEN {
    ULONG Endpoint;
    ULONG StreamsOpen;
    ULONG StreamsCount;
    ULONG Contract;
    ULONG DeviceCount;
    ULONG HcFlagged;
    ULONG Gone;
} RDCU_SEXT_SEEN, *PRDCU_SEXT_SEEN;

/* An answer (RdcuSextAnswer). */
typedef struct _RDCU_SEXT_ANSWER {
    ULONG Status;       /* RDCU_STREAMS_*                                  */
    ULONG BusFlags;     /* the bus's half of Flags, bits 31:16             */
    ULONG Streams;      /* QUERY the device's count; READ those open; 0
                         * otherwise                                       */
    ULONG Record;       /* DECLARE served: 1, the endpoint keeps Keep      */
} RDCU_SEXT_ANSWER, *PRDCU_SEXT_ANSWER;

/*
 * One operation's answer from what was seen (record 0011, section 5.2):
 *   QUERY    success; Streams the device's count; HC_FLAGGED as seen.
 *   DECLARE  not an endpoint: INVALID_PIPE; streams open: ALREADY_OPEN;
 *            else success, recorded; HC_FLAGGED as seen on every answer.
 *   READ     not an endpoint: INVALID_PIPE; none open: NOT_OPEN; else
 *            success, Streams those open, ACK_CONTRACT as the open
 *            decided it. HC_FLAGGED is not READ's (rdcu_streams.h).
 * A device gone answers FAILED, with no flag and nothing recorded. An
 * operation RdcuSextCheck refused answers INVALID_REQUEST.
 */
VOID RdcuSextAnswer(ULONG operation, const RDCU_SEXT_SEEN *seen,
                    PRDCU_SEXT_ANSWER answer);

/* The Flags word written back: the client's half as it was sent, the
 * bus's half replaced by `busFlags` (so a bit the bus did not set never
 * reads as set). */
ULONG RdcuSextFlagsOut(ULONG flagsIn, ULONG busFlags);

/* What an endpoint keeps from a DECLARE: the client's half of Flags, every
 * bit of it (a bit the bus does not know yet is kept and passed to the
 * open, where XhciStreamAckFlags reads only CLIENT_RECOVERS). */
ULONG RdcuSextKeep(ULONG flagsIn);

/* The IRP's status an answer mirrors (rdcu_streams.h). */
#define RDCU_SEXT_IRP_SUCCESS       0UL /* STATUS_SUCCESS               */
#define RDCU_SEXT_IRP_INVALID       1UL /* STATUS_INVALID_PARAMETER     */
#define RDCU_SEXT_IRP_BUSY          2UL /* STATUS_DEVICE_BUSY           */
#define RDCU_SEXT_IRP_GONE          3UL /* STATUS_NO_SUCH_DEVICE        */

/* `status` an RDCU_STREAMS_* answer, `gone` nonzero once the device has
 * left (which wins over every answer but success). */
ULONG RdcuSextIrp(ULONG status, ULONG gone);

/* IRQL: any, no lock. Write the original private OPEN/CLOSE request's
 * result and return its NT status bits. Handles is supplied only for a
 * successful open, at indices 1 through count. */
ULONG RdcuSextRequestWrite(PRDCU_STREAMS_REQUEST rq, ULONG status, ULONG gone,
                           ULONG flags, ULONG count, PVOID const *handles);

/*
 * After a select the PDO's thread served (design record 0011, section 5.2:
 * a declaration holds until its endpoint's pipe closes), which entries go.
 * RdcuSextDropMode: `config` nonzero for a SELECT_CONFIGURATION, `served`
 * nonzero when the select answered success. A served SELECT_CONFIGURATION
 * replaced every pipe: RDCU_SEXT_DROP_ALL; a served SELECT_INTERFACE its
 * interface's: RDCU_SEXT_DROP_IFACE; a refused one of either may have
 * closed pipes before it failed, or none: RDCU_SEXT_DROP_RETIRED, only the
 * entries whose pipe is no longer the one open at its DCI.
 * RdcuSextEntryKept: whether one entry stays, by `mode`, the entry's
 * interface and the select's (`entryIface`, `iface`), and what the driver
 * half read of it under the controller lock: `sameDevice` the entry names
 * the device record the select was served on, `stillOpen` the pipe open at
 * the entry's DCI is the entry's own and is not closed. A served select
 * drops every entry whose pipe it could have replaced. A refused one
 * keeps those whose pipe is still the one open at the DCI: a pipe's
 * handle is its address, so such an entry names the handle the client
 * still holds for that endpoint.
 */
#define RDCU_SEXT_DROP_ALL          0UL
#define RDCU_SEXT_DROP_IFACE        1UL
#define RDCU_SEXT_DROP_RETIRED      2UL

ULONG RdcuSextDropMode(ULONG config, ULONG served);
ULONG RdcuSextEntryKept(ULONG mode, ULONG entryIface, ULONG iface,
                        ULONG sameDevice, ULONG stillOpen);

/* The note "usbdx.ext" (record 0011, section 9, item 6): operation << 24 |
 * status << 16 | endpoint << 8 | the bus's flags >> 16, 8 bits each, a
 * field wider than its place saturated. */
ULONG RdcuSextNote(ULONG operation, ULONG status, ULONG endpoint,
                   ULONG busFlags);

#endif /* RDCU_SEXT_H */
