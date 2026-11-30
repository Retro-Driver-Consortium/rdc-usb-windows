/*
 * rdcumssg.c - the storage core's glue for a host of rdc-usb-core's host
 * contract (design record 0016, section 6, step 6, and section 19; record
 * 0008, section 19; rdcumssn.h): the storage class's entries, MscAttach,
 * MscDetach, MscLeft, MscService and MscTick, which run the unit core's
 * class table RdcuMsClass (rdcumsun.h) through the seam host's twin
 * (rdcuclch.c) and the adapter's contract form (rdcuclad.c), bound by the
 * class binding's row (rdcuclcb.h), with the slot layer's calls around
 * them (rdcumssl.c); and the host's device reset, MscResetDevice.
 *
 * The slot layer's hooks of the queue's
 * lock, its wake and a device's number (RdcuMsSlLock, RdcuMsSlUnlock,
 * RdcuMsSlWake, RdcuMsSlDevice) are the host's on the contract, as on the
 * NT side (rdcumsnp.c): the contract has no lock and no wake that are not
 * one controller's, and no number of a device; the setting is read
 * through the twin.
 *
 * The glue's form for a host of the interim seam (usbnt.h, usbos.h),
 * through the seam host (rdcuclsh.c) and the adapter over the seam
 * (rdcuclac.c), was removed with the seam (rdc-usb-core's record 0056,
 * step 11): this form is the only one, whether or not RDCU_ON_CONTRACT is
 * defined.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcumssc.h"
#include "rdcumssg.h"

BOOLEAN MscBound(RDCU_DEV *Dev)
{
    RDCUCL_HOST *h;

    for (h = RdcuClChNext(&RdcuMsClass, NULL); h != NULL; h = RdcuClChNext(&RdcuMsClass, h)) {
        if (Dev != NULL && RdcuClChDev(h) == Dev) {
            return TRUE;
        }
    }
    return FALSE;
}

RDCUCL_STATUS MscAttach(RDCU_HOST *Host, RDCU_DEV *Dev, const UCHAR *If, const UCHAR *End)
{
    RDCUCL_STATUS s;

    if (MscBound(Dev)) {
        return RDCUCL_E_BUSY;                   /* one storage instance a device, as before */
    }
    RdcuMsSlAttachBegin();
    s = RdcuClChAttach(&RdcuMsClass, 0, Host, Dev, If, End, NULL);
    /* after the core's attach: what its units' arrivals need of commands,
       outside every entry of the instance (rdcumsun.h) */
    RdcuMsSlAttachEnd();
    return s;
}

void MscDetach(RDCU_DEV *Dev)
{
    RdcuClChDetach(&RdcuMsClass, Dev);
    RdcuMsSlDetachEnd();
}

void MscLeft(RDCU_DEV *Dev)
{
    (void)Dev;
    RdcuMsSlDetachEnd();
}

/* The twin's service of the class (the instances' Work, a detach owed),
   the slots a detach owed let go told, then the slot layer's service */
void MscService(void)
{
    RdcuClChService(&RdcuMsClass);
    RdcuMsSlDetachEnd();
    RdcuMsSlService();
}

void MscTick(void)
{
    RdcuClChTick(&RdcuMsClass);
}

RDCUCL_STATUS MscResetDevice(RDCU_DEV *Dev)
{
    RDCUCL_HOST *h;

    for (h = RdcuClChNext(&RdcuMsClass, NULL); h != NULL; h = RdcuClChNext(&RdcuMsClass, h)) {
        if (Dev != NULL && RdcuClChDev(h) == Dev) {
            return RdcuClChReset(h, RDCUCL_RESET_PORT);
        }
    }
    return RDCUCL_E_PARAM;
}

/* The slot layer's setting (RdcUsbStorageMaxDisks) through the host's
   function the twin was given */
ULONG RdcuMsSlConfig(const char *Name, ULONG Default)
{
    return RdcuClChSetting(Name, Default);
}

/* The binding's row (rdcuclcb.h): every mass storage interface (class
   08h, every subclass, as the seam's row USB_CLASS_MSC with USB_CLASS_ANY);
   the unit core answers the subclasses and protocols it does not take */
const RDCUCL_CB_ROW MscRow = {
    "storage", 0x08, RDCUCL_CB_ANY, MscAttach, NULL, MscLeft, MscService, MscTick
};
