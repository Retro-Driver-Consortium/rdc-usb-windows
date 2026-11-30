/*
 * rdcu_sext.c - the streams extension's pure half (rdcu_sext.h; design
 * record 0011, sections 5.2 and 7).
 *
 * DDK-free. C89. IRQL: any; nothing here takes a lock or calls a service.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_sext.h"

/* IRQL: any. No lock. */
ULONG RdcuSextV1Bytes(ULONG pointerBytes)
{
    if (pointerBytes == 4) {
        return RDCU_SEXT_V1_BYTES_32;
    }
    if (pointerBytes == 8) {
        return RDCU_SEXT_V1_BYTES_64;
    }
    return 0;
}

/* IRQL: any. No lock. */
ULONG RdcuSextStatusEnd(ULONG pointerBytes)
{
    if (pointerBytes == 4) {
        return RDCU_SEXT_STATUS_END_32;
    }
    if (pointerBytes == 8) {
        return RDCU_SEXT_STATUS_END_64;
    }
    return 0;
}

/* IRQL: any. No lock. */
ULONG RdcuSextCheck(ULONG size, ULONG v1Bytes, ULONG signature,
                    ULONG version, ULONG operation)
{
    if (v1Bytes == 0 || size < v1Bytes ||
        signature != RDCU_STREAMS_EXT_SIGNATURE || version == 0) {
        return RDCU_STREAMS_INVALID_REQUEST;
    }
    if (operation != RDCU_STREAMS_OP_QUERY &&
        operation != RDCU_STREAMS_OP_DECLARE &&
        operation != RDCU_STREAMS_OP_READ) {
        return RDCU_STREAMS_INVALID_REQUEST;
    }
    return RDCU_STREAMS_SUCCESS;
}

/* IRQL: any. No lock. */
ULONG RdcuSextVersion(ULONG clientVersion)
{
    return clientVersion < RDCU_STREAMS_EXT_VERSION ? clientVersion
                                                    : RDCU_STREAMS_EXT_VERSION;
}

/* IRQL: any. No lock. */
VOID RdcuSextAnswer(ULONG operation, const RDCU_SEXT_SEEN *seen,
                    PRDCU_SEXT_ANSWER answer)
{
    ULONG flagged;

    answer->Status = RDCU_STREAMS_INVALID_REQUEST;
    answer->BusFlags = 0;
    answer->Streams = 0;
    answer->Record = 0;
    if (seen == NULL) {
        return;
    }
    if (seen->Gone) {
        answer->Status = RDCU_STREAMS_FAILED;
        return;
    }
    flagged = seen->HcFlagged ? RDCU_STREAMS_F_HC_FLAGGED : 0UL;
    switch (operation) {
    case RDCU_STREAMS_OP_QUERY:
        answer->Status = RDCU_STREAMS_SUCCESS;
        answer->Streams = seen->DeviceCount;
        answer->BusFlags = flagged;
        break;
    case RDCU_STREAMS_OP_DECLARE:
        answer->BusFlags = flagged;
        if (!seen->Endpoint) {
            answer->Status = RDCU_STREAMS_INVALID_PIPE;
        } else if (seen->StreamsOpen) {
            answer->Status = RDCU_STREAMS_ALREADY_OPEN;
        } else {
            answer->Status = RDCU_STREAMS_SUCCESS;
            answer->Record = 1;
        }
        break;
    case RDCU_STREAMS_OP_READ:
        if (!seen->Endpoint) {
            answer->Status = RDCU_STREAMS_INVALID_PIPE;
        } else if (!seen->StreamsOpen) {
            answer->Status = RDCU_STREAMS_NOT_OPEN;
        } else {
            answer->Status = RDCU_STREAMS_SUCCESS;
            answer->Streams = seen->StreamsCount;
            answer->BusFlags =
                seen->Contract ? RDCU_STREAMS_F_ACK_CONTRACT : 0UL;
        }
        break;
    default:
        break;
    }
}

/* IRQL: any. No lock. */
ULONG RdcuSextFlagsOut(ULONG flagsIn, ULONG busFlags)
{
    return (flagsIn & RDCU_STREAMS_F_CLIENT_MASK) |
           (busFlags & RDCU_STREAMS_F_ACK_MASK);
}

/* IRQL: any. No lock. */
ULONG RdcuSextKeep(ULONG flagsIn)
{
    return flagsIn & RDCU_STREAMS_F_CLIENT_MASK;
}

/* IRQL: any. No lock. */
ULONG RdcuSextIrp(ULONG status, ULONG gone)
{
    if (status == RDCU_STREAMS_SUCCESS) {
        return RDCU_SEXT_IRP_SUCCESS;
    }
    if (gone) {
        return RDCU_SEXT_IRP_GONE;
    }
    if (status == RDCU_STREAMS_ALREADY_OPEN) {
        return RDCU_SEXT_IRP_BUSY;
    }
    return RDCU_SEXT_IRP_INVALID;
}

/* IRQL: any. No lock. */
ULONG RdcuSextRequestWrite(PRDCU_STREAMS_REQUEST rq, ULONG status, ULONG gone,
                           ULONG flags, ULONG count, PVOID const *handles)
{
    ULONG i;

    rq->Status = status;
    switch (status) {
    case RDCU_STREAMS_SUCCESS:
        if (handles != NULL) {
            rq->Flags = flags;
            rq->StreamsGranted = count;
            rq->StreamPipeHandle[0] = NULL;
            for (i = 1; i <= RDCU_STREAMS_MAX; i++) {
                rq->StreamPipeHandle[i] = i <= count ? handles[i] : NULL;
            }
        }
        return 0x00000000UL; /* STATUS_SUCCESS */
    case RDCU_STREAMS_NO_CONTROLLER:
    case RDCU_STREAMS_NO_ENDPOINT:
        return 0xC00000BBUL; /* STATUS_NOT_SUPPORTED */
    case RDCU_STREAMS_ALREADY_OPEN:
        return 0x80000011UL; /* STATUS_DEVICE_BUSY */
    case RDCU_STREAMS_NO_RESOURCES:
        return 0xC000009AUL; /* STATUS_INSUFFICIENT_RESOURCES */
    case RDCU_STREAMS_FAILED:
        return gone ? 0xC000000EUL : /* STATUS_NO_SUCH_DEVICE */
                      0xC0000001UL;  /* STATUS_UNSUCCESSFUL */
    default:
        return 0xC000000DUL; /* STATUS_INVALID_PARAMETER */
    }
}

/* IRQL: any. No lock. */
ULONG RdcuSextDropMode(ULONG config, ULONG served)
{
    if (!served) {
        return RDCU_SEXT_DROP_RETIRED;
    }
    return config ? RDCU_SEXT_DROP_ALL : RDCU_SEXT_DROP_IFACE;
}

/* IRQL: any. No lock. */
ULONG RdcuSextEntryKept(ULONG mode, ULONG entryIface, ULONG iface,
                        ULONG sameDevice, ULONG stillOpen)
{
    if (!sameDevice || !stillOpen) {
        return 0;
    }
    switch (mode) {
    case RDCU_SEXT_DROP_IFACE:
        return entryIface != iface ? 1UL : 0UL;
    case RDCU_SEXT_DROP_RETIRED:
        return 1;
    default:
        return 0;
    }
}

/* IRQL: any. No lock. */
static ULONG sextByte(ULONG v)
{
    return v > 0xFFUL ? 0xFFUL : v;
}

/* IRQL: any. No lock. */
ULONG RdcuSextNote(ULONG operation, ULONG status, ULONG endpoint,
                   ULONG busFlags)
{
    return (sextByte(operation) << 24) | (sextByte(status) << 16) |
           (sextByte(endpoint) << 8) | sextByte(busFlags >> 16);
}
