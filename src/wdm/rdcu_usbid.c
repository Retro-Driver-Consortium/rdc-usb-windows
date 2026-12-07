/*
 * rdcu_usbid.c - the class triple of a whole CDC device's compatible ids, the
 * pure half (rdcu_usbid.h).
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 */

#include "rdcu_usbid.h"

#define RDCU_USBID_DT_DEVICE    0x01U
#define RDCU_USBID_DT_CONFIG    0x02U
#define RDCU_USBID_DT_INTERFACE 0x04U
#define RDCU_USBID_CLASS_CDC    0x02U

/* IRQL: any (it reads its arguments alone). Takes no lock. */
ULONG RdcuUsbIdCdc(ULONG nt, const UCHAR *device, const UCHAR *config,
                   ULONG length, UCHAR *triple)
{
    ULONG total;
    ULONG at;
    ULONG len;
    ULONG found;
    ULONG seen;
    ULONG alt0;
    ULONG count;

    if (!nt || device == NULL || config == NULL || triple == NULL) {
        return RDCU_USBID_BASE;
    }
    if (device[0] < 18 || device[1] != RDCU_USBID_DT_DEVICE ||
        device[4] != RDCU_USBID_CLASS_CDC || device[17] == 0) {
        return RDCU_USBID_BASE;
    }
    /* The header: 9 bytes or more, type 2, within the bytes read and
     * within wTotalLength, which itself fits the bytes read. */
    if (length < 9 || config[0] < 9 || config[1] != RDCU_USBID_DT_CONFIG) {
        return RDCU_USBID_BASE;
    }
    total = (ULONG)config[2] | ((ULONG)config[3] << 8);
    if (total > length || (ULONG)config[0] > total) {
        return RDCU_USBID_BASE;
    }
    /* The whole chain, ending exactly at wTotalLength, every interface
     * descriptor 9 bytes or more and numbered below 32, as many distinct
     * interface numbers as bNumInterfaces says (alternates not counted), no
     * second alternate-0 descriptor of one interface (as rdc-usb-core's
     * XhciFuncSplit has it); the first interface descriptor, whatever its number or
     * alternate. */
    found = 0;
    seen = 0;
    alt0 = 0;
    count = 0;
    at = (ULONG)config[0];
    while (at < total) {
        if (total - at < 2) {
            return RDCU_USBID_BASE;
        }
        len = (ULONG)config[at];
        if (len < 2 || len > total - at) {
            return RDCU_USBID_BASE;
        }
        if (config[at + 1] == RDCU_USBID_DT_INTERFACE) {
            if (len < 9 || config[at + 2] >= 32) {
                return RDCU_USBID_BASE;
            }
            if (config[at + 3] == 0) {
                if ((alt0 & (1UL << config[at + 2])) != 0) {
                    return RDCU_USBID_BASE;
                }
                alt0 |= 1UL << config[at + 2];
            }
            if ((seen & (1UL << config[at + 2])) == 0) {
                seen |= 1UL << config[at + 2];
                count++;
            }
            if (found == 0) {
                found = at;
            }
        }
        at += len;
    }
    if (found == 0 || count != (ULONG)config[4]) {
        return RDCU_USBID_BASE;
    }
    /* The first interface a communication one (class 02). The active
     * configuration rdcuehci.sys passes is not always index 0: rdc-usb-core
     * runs a later vendor configuration (first interface FF) in place of an
     * ECM or NCM one at index 0 (RdcUsbVendorConfig) and presents it as
     * index 0 to the device's driver; such a device keeps the base ids, as
     * does a configuration whose first descriptor is a data interface. */
    if (config[found + 5] != RDCU_USBID_CLASS_CDC) {
        return RDCU_USBID_BASE;
    }
    triple[0] = config[found + 5];
    triple[1] = config[found + 6];
    triple[2] = config[found + 7];
    return RDCU_USBID_CDC;
}

/* IRQL: any (it reads its arguments alone). Takes no lock. */
ULONG RdcuUsbIdCompositeIds(ULONG nt, ULONG composite, ULONG configurations)
{
    if (!composite) {
        return 0;
    }
    if (nt && configurations != 1) {
        return 0;
    }
    return 1;
}
