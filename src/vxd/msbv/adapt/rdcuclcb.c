/*
 * rdcuclcb.c - the class binding of the contract form (rdcuclcb.h; record
 * 0008, section 19): the rows of the class glues, the walk over a presented
 * device's interfaces that offers each to them as the seam's class table
 * offered it (rdc-usb-core's usbclass.c, BindInterfaces), and the absence,
 * the service and the tick of every row.
 *
 * The rows are registered before the first controller starts and only read
 * after. A presentation and an absence run on the host's work sequence, one
 * at a time on the hosts of the twin (rdcuclch.h), so the device being
 * presented is noted without a lock: an absence of it inside an Attach (a
 * cycle the Attach asked) ends the walk, whose configuration was the core's
 * and is valid no longer (rdcuhost.h, RDCU_DEV_INFO).
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcuclcb.h"
#include "rdcuclut.h"

#define CB_DT_INTERFACE 4       /* USB 2.0 9.4, Table 9-5 */

static const RDCUCL_CB_ROW *CbRows[RDCUCL_CB_ROWS_MAX];
static ULONG CbCount;
static RDCU_DEV *CbPresenting;  /* the device whose presentation runs */
static BOOLEAN CbGone;          /* its absence came inside it */

RDCUCL_STATUS RdcuClCbRegister(const RDCUCL_CB_ROW *row)
{
    ULONG i;

    if (row == NULL || row->Attach == NULL) {
        return RDCUCL_E_PARAM;
    }
    for (i = 0; i < CbCount; i++) {
        if (CbRows[i] == row) {
            return RDCUCL_OK;
        }
    }
    if (CbCount >= RDCUCL_CB_ROWS_MAX) {
        return RDCUCL_E_PARAM;
    }
    CbRows[CbCount++] = row;
    return RDCUCL_OK;
}

/* The row that takes the interface d (an interface descriptor at
   alternate 0), its Attach run; NULL when none takes it. */
static const RDCUCL_CB_ROW *CbOffer(RDCU_HOST *host, RDCU_DEV *dev, const UCHAR *d, const UCHAR *end)
{
    const RDCUCL_CB_ROW *r;
    ULONG i;

    for (i = 0; i < CbCount && !CbGone; i++) {
        r = CbRows[i];
        if (r->Class != (ULONG)d[5] || (r->SubClass != RDCUCL_CB_ANY && r->SubClass != (ULONG)d[6])) {
            continue;
        }
        if (r->Attach(host, dev, d, end) == RDCUCL_OK) {
            return r;
        }
    }
    return NULL;
}

RDCU_STATUS RdcuClCbPresent(RDCU_HOST *host, RDCU_DEV *dev)
{
    RDCU_DEV_INFO di;
    const UCHAR *d;
    const UCHAR *end;
    RDCU_STATUS s;
    ULONG bound = 0;

    s = RdcuDevInfo(dev, &di);
    if (s != RDCU_OK) {
        return s;
    }
    if (di.Config == RDCU_NULL || di.ConfigLength < 9) {
        (void)RdcuSvcLogLine("rdcucl: a device presented with no configuration: no class bound");
        return RDCU_OK;
    }
    d = (const UCHAR *)di.Config;
    end = d + di.ConfigLength;
    CbPresenting = dev;
    CbGone = FALSE;
    /* every descriptor after the configuration's own, while a whole one is
       left before the end; none read once the device has left */
    while ((d = RdcuClUtNextDesc(d, end)) != NULL) {
        if (d[1] == CB_DT_INTERFACE && d[0] >= 9 && d[3] == 0 && CbOffer(host, dev, d, end) != NULL) {
            bound++;
        }
        if (CbGone) {
            break;
        }
    }
    CbPresenting = NULL;
    if (bound == 0 && !CbGone) {
        (void)RdcuSvcLogLine("rdcucl: a device presented that no class registered takes");
    }
    return RDCU_OK;
}

RDCU_U32 RdcuClCbAbsent(RDCU_HOST *host, RDCU_DEV *dev)
{
    RDCU_U32 ticket;
    ULONG i;

    (void)host;
    if (dev == CbPresenting) {
        CbGone = TRUE;
    }
    for (i = 0; i < CbCount; i++) {
        if (CbRows[i]->Leaving != NULL) {
            CbRows[i]->Leaving(dev);
        }
    }
    ticket = (RDCU_U32)RdcuClChAbsent(dev);
    for (i = 0; i < CbCount; i++) {
        if (CbRows[i]->Left != NULL) {
            CbRows[i]->Left(dev);
        }
    }
    return ticket;
}

RDCU_BOOL RdcuClCbAbsentDone(RDCU_HOST *host, RDCU_U32 ticket)
{
    (void)host;
    return RdcuClChAbsentDone((ULONG)ticket) ? RDCU_TRUE : RDCU_FALSE;
}

void RdcuClCbService(void)
{
    ULONG i;

    for (i = 0; i < CbCount; i++) {
        if (CbRows[i]->Service != NULL) {
            CbRows[i]->Service();
        }
    }
}

void RdcuClCbTick(void)
{
    ULONG i;

    for (i = 0; i < CbCount; i++) {
        if (CbRows[i]->Tick != NULL) {
            CbRows[i]->Tick();
        }
    }
}
