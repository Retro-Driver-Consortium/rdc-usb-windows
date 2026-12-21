/*
 * rdcu_perf.h - the bandwidth figures of GUID_USB_WMI_DEVICE_PERF_INFO, the
 * WMI data block Windows Vista's and 7's usbui.dll reads for each device to
 * fill the controller's Advanced tab (design record 0014, sections 2.3 and
 * 2.5). Pure: no kernel call, so the host suite tests/host/test_perf.c
 * compiles it as it stands; rdcu_hcd_door.c builds the block with it.
 *
 * The layout is WDK 7.1 inc\api\usbioctl.h's USB_DEVICE_PERFORMANCE_INFO
 * (ULONGs and a WCHAR array, so the same on x86 and x64), written by offset
 * because the Windows 2000 DDK the x86 build uses does not declare it.
 *
 * The arithmetic follows Windows 7 SP1's usbport.sys
 * (USBPORTBUSIF_GetDevicePerformanceInfo, USBPORT_CalculateUsbBandwidth),
 * read statically: bits per 32 ms, full and low speed by frames, high speed
 * by microframes. Where this differs from it, record 0014 section 2.5 says
 * why: the high-speed figure per transaction is usbport's own formula with
 * the larger overhead of each pair, a period is the endpoint's own (scaled
 * exactly, filed under exponent 5 at most), and the sum is held to the
 * total.
 */

#ifndef RDCU_PERF_H
#define RDCU_PERF_H

/* USB_DEVICE_PERFORMANCE_INFO, usbioctl.h. */
#define RDCU_PERF_BYTES             0xE4UL
#define RDCU_PERF_OFF_INTERRUPT     0x20UL  /* AllocedInterrupt[6]         */
#define RDCU_PERF_OFF_ISO           0x38UL  /* AllocedIso                  */
#define RDCU_PERF_OFF_TOTAL         0x3CUL  /* Total32secBandwidth         */
#define RDCU_PERF_OFF_TT            0x40UL  /* TotalTtBandwidth            */
#define RDCU_PERF_OFF_DESCRIPTION   0x44UL  /* WCHAR DeviceDescription[60] */
#define RDCU_PERF_OFF_SPEED         0xBCUL  /* DeviceSpeed                 */
#define RDCU_PERF_PERIODS           6UL

/* usbui.dll reads at least this much (7 SP1, UsbItem::GetPerformanceInfo). */
#define RDCU_PERF_MIN_READ          0x40UL

/* USB_DEVICE_SPEED, usb200.h. */
#define RDCU_PERF_SPEED_LOW         0UL
#define RDCU_PERF_SPEED_FULL        1UL
#define RDCU_PERF_SPEED_HIGH        2UL

/* The speeds this header takes: the core's XHCI_SPEED_* values. */
#define RDCU_PERF_BUS_LOW           1UL
#define RDCU_PERF_BUS_FULL          2UL
#define RDCU_PERF_BUS_HIGH          3UL
#define RDCU_PERF_BUS_SUPER         4UL

/* The transfer types: the core's XHCI_PIPE_XFER_* values. */
#define RDCU_PERF_XFER_ISOCH        1UL
#define RDCU_PERF_XFER_INTERRUPT    3UL

/* The controller's bus bandwidth per frame (the EHCI miniport's 400,000,
 * record 0014 section 2.3) and a TT's (USB 1.1's 12,000 bits), each times
 * the 32 frames the block counts in. */
#define RDCU_PERF_TOTAL             (400000UL * 32UL)
#define RDCU_PERF_TT_TOTAL          (12000UL * 32UL)

/* usbport's overheads: full and low speed in bits' formula, high speed in
 * bytes, the larger of each direction's pair. */
#define RDCU_PERF_FS_OVH_ISOCH      9UL
#define RDCU_PERF_FS_OVH_INTERRUPT  13UL
#define RDCU_PERF_HS_OVH_ISOCH      138UL
#define RDCU_PERF_HS_OVH_INTERRUPT  145UL

typedef struct _RDCU_PERF_BW {
    ULONG Interrupt[RDCU_PERF_PERIODS];
    ULONG Iso;
} RDCU_PERF_BW;

/* Win9x EX connection speed (XhciHubExSpeed): 3 and 4 are SuperSpeed
 * and SuperSpeedPlus and use the same estimate. IRQL: any. No lock. */
static ULONG RdcuPerfWin9xBusSpeed(ULONG speed)
{
    if (speed <= RDCU_PERF_SPEED_HIGH) {
        return speed + 1UL;
    }
    if (speed == 3UL || speed == 4UL) {
        return RDCU_PERF_BUS_SUPER;
    }
    return 0UL;
}

/* a + b, held at 0xFFFFFFFF. IRQL: any. No lock. */
static ULONG RdcuPerfAdd(ULONG a, ULONG b)
{
    return (a > 0xFFFFFFFFUL - b) ? 0xFFFFFFFFUL : a + b;
}

/* The exponent of the largest power of two not above v (v 0 read as 1).
 * IRQL: any. No lock. */
static ULONG RdcuPerfLog2(ULONG v)
{
    ULONG n;

    n = 0;
    while (v > 1UL) {
        v >>= 1;
        n++;
    }
    return n;
}

/* A full- or low-speed periodic endpoint's bits per frame:
 * (wMaxPacketSize + overhead) * 56 / 6, times 8 at low speed. 0 for any
 * other type. IRQL: any. No lock. */
static ULONG RdcuPerfFsBits(ULONG type, ULONG mps, ULONG low)
{
    ULONG ovh;
    ULONG bits;

    if (type == RDCU_PERF_XFER_ISOCH) {
        ovh = RDCU_PERF_FS_OVH_ISOCH;
    } else if (type == RDCU_PERF_XFER_INTERRUPT) {
        ovh = RDCU_PERF_FS_OVH_INTERRUPT;
    } else {
        return 0;
    }
    bits = ((mps & 0x7FFUL) + ovh) * 56UL / 6UL;
    return low ? bits * 8UL : bits;
}

/* A high-speed or SuperSpeed periodic endpoint's bits per service
 * interval: per transaction wMaxPacketSize + wMaxPacketSize / 16 +
 * overhead bytes, times the transactions, times 8. 0 for any other type.
 * IRQL: any. No lock. */
static ULONG RdcuPerfHsBits(ULONG type, ULONG mps, ULONG transactions, ULONG limit)
{
    ULONG ovh;

    if (type == RDCU_PERF_XFER_ISOCH) {
        ovh = RDCU_PERF_HS_OVH_ISOCH;
    } else if (type == RDCU_PERF_XFER_INTERRUPT) {
        ovh = RDCU_PERF_HS_OVH_INTERRUPT;
    } else {
        return 0;
    }
    mps &= 0x7FFUL;
    if (transactions == 0) {
        transactions = 1;
    }
    if (transactions > limit) {
        transactions = limit;
    }
    return (mps + mps / 16UL + ovh) * transactions * 8UL;
}

/*
 * One open pipe added to *bw. `speed` the core's speed class, `type` the
 * transfer type, `mps` wMaxPacketSize 10:0, `extra` the high-speed
 * additional transactions (wMaxPacketSize 12:11), `esit` a SuperSpeed
 * endpoint's Max ESIT Payload (0 when not known), `sspIso` the live SSP
 * isochronous companion flag, `bInterval` the
 * descriptor's. Full and low speed: an interrupt endpoint's bits times 32
 * frames over its period, bInterval rounded down to a power of two; an
 * isochronous one's every frame, as usbport counts it. High speed and
 * SuperSpeed: the bits times 256 microframes over 2^(bInterval-1). A figure
 * that is not 0 is at least 1. IRQL: any. No lock.
 */
static VOID RdcuPerfAddPipe(RDCU_PERF_BW *bw, ULONG speed, ULONG type,
                            ULONG mps, ULONG extra, ULONG esit,
                            ULONG bInterval, ULONG sspIso)
{
    ULONG bits;
    ULONG per32;
    ULONG n;
    ULONG t;
    ULONG limit;

    if (type != RDCU_PERF_XFER_ISOCH && type != RDCU_PERF_XFER_INTERRUPT) {
        return;
    }
    if (speed == RDCU_PERF_BUS_LOW || speed == RDCU_PERF_BUS_FULL) {
        bits = RdcuPerfFsBits(type, mps, speed == RDCU_PERF_BUS_LOW);
        if (type == RDCU_PERF_XFER_ISOCH) {
            bw->Iso = RdcuPerfAdd(bw->Iso, bits * 32UL);
            return;
        }
        n = RdcuPerfLog2(bInterval);    /* frames, up to 2^7 */
        per32 = bits * 32UL >> n;
    } else if (speed == RDCU_PERF_BUS_HIGH || speed == RDCU_PERF_BUS_SUPER) {
        limit = 48UL;
        mps &= 0x7FFUL;
        if (speed == RDCU_PERF_BUS_SUPER && esit != 0 && mps != 0) {
            /* The quotient and remainder avoid overflowing esit + mps. */
            t = esit / mps + (esit % mps != 0);
            if (sspIso && type == RDCU_PERF_XFER_ISOCH) {
                limit = 512UL;
            }
        } else {
            t = 1UL + (extra & 3UL);
        }
        /* Even a masked MPS of 2047 and 512 packets fit in ULONG
         * through the 256-microframe scaling below. */
        bits = RdcuPerfHsBits(type, mps, t, limit);
        if (bInterval < 1UL) {
            bInterval = 1UL;
        }
        if (bInterval > 16UL) {
            bInterval = 16UL;
        }
        n = bInterval - 1UL;            /* microframes, up to 2^15 */
        per32 = (n <= 8UL) ? bits * (256UL >> n) : bits >> (n - 8UL);
    } else {
        return;
    }
    if (per32 == 0 && bits != 0) {
        per32 = 1;
    }
    if (n >= RDCU_PERF_PERIODS) {
        n = RDCU_PERF_PERIODS - 1UL;
    }
    if (type == RDCU_PERF_XFER_ISOCH) {
        bw->Iso = RdcuPerfAdd(bw->Iso, per32);
    } else {
        bw->Interrupt[n] = RdcuPerfAdd(bw->Interrupt[n], per32);
    }
}

/* The fields held to `total` in their order (Interrupt[0] to [5], then
 * Iso), so their sum is at most `total`. IRQL: any. No lock. */
static VOID RdcuPerfCap(RDCU_PERF_BW *bw, ULONG total)
{
    ULONG left;
    ULONG i;

    left = total;
    for (i = 0; i < RDCU_PERF_PERIODS; i++) {
        if (bw->Interrupt[i] > left) {
            bw->Interrupt[i] = left;
        }
        left -= bw->Interrupt[i];
    }
    if (bw->Iso > left) {
        bw->Iso = left;
    }
}

/* TotalTtBandwidth: a full- or low-speed device's TT, else 0. IRQL: any.
 * No lock. */
static ULONG RdcuPerfTt(ULONG speed)
{
    return (speed == RDCU_PERF_BUS_LOW || speed == RDCU_PERF_BUS_FULL)
               ? RDCU_PERF_TT_TOTAL : 0UL;
}

#ifndef RDCU_PERF_BANDWIDTH_ONLY
/* USB_DEVICE_SPEED for the core's speed class: SuperSpeed reads high, as
 * the _EX connection answer reports it on NT. IRQL: any. No lock. */
static ULONG RdcuPerfSpeed(ULONG speed)
{
    if (speed == RDCU_PERF_BUS_LOW) {
        return RDCU_PERF_SPEED_LOW;
    }
    if (speed == RDCU_PERF_BUS_FULL) {
        return RDCU_PERF_SPEED_FULL;
    }
    return RDCU_PERF_SPEED_HIGH;
}

/*
 * The WMI requests a device PDO answers for the block (rdcu_hcd_door.c,
 * HcdDoorDeviceWmi), by IRP_MJ_SYSTEM_CONTROL minor function (wdm.h): the
 * route each takes, and the size each answer needs.
 */
#define RDCU_PERF_MN_QUERY_ALL_DATA         0x00UL
#define RDCU_PERF_MN_QUERY_SINGLE_INSTANCE  0x01UL
#define RDCU_PERF_MN_CHANGE_SINGLE_INSTANCE 0x02UL
#define RDCU_PERF_MN_CHANGE_SINGLE_ITEM     0x03UL
#define RDCU_PERF_MN_REGINFO                0x08UL
#define RDCU_PERF_MN_REGINFO_EX             0x0BUL

#define RDCU_PERF_ROUTE_INVALID     0UL     /* STATUS_INVALID_DEVICE_REQUEST */
#define RDCU_PERF_ROUTE_REGINFO     1UL
#define RDCU_PERF_ROUTE_QUERY       2UL
#define RDCU_PERF_ROUTE_READ_ONLY   3UL     /* STATUS_WMI_READ_ONLY          */

/* The route of minor function `minor`: the block is read-only, so a change
 * of an instance or an item is refused as such. IRQL: any. No lock. */
static ULONG RdcuPerfWmiRoute(ULONG minor)
{
    switch (minor) {
    case RDCU_PERF_MN_REGINFO:
    case RDCU_PERF_MN_REGINFO_EX:
        return RDCU_PERF_ROUTE_REGINFO;
    case RDCU_PERF_MN_QUERY_ALL_DATA:
    case RDCU_PERF_MN_QUERY_SINGLE_INSTANCE:
        return RDCU_PERF_ROUTE_QUERY;
    case RDCU_PERF_MN_CHANGE_SINGLE_INSTANCE:
    case RDCU_PERF_MN_CHANGE_SINGLE_ITEM:
        return RDCU_PERF_ROUTE_READ_ONLY;
    default:
        return RDCU_PERF_ROUTE_INVALID;
    }
}

/* The size of a QUERY_ALL_DATA answer: the WNODE_ALL_DATA of
 * `headerBytes` rounded up to 8, then the one fixed-size instance. IRQL:
 * any. No lock. */
static ULONG RdcuPerfAllDataNeed(ULONG headerBytes)
{
    return ((headerBytes + 7UL) & ~7UL) + RDCU_PERF_BYTES;
}

/* The size of a QUERY_SINGLE_INSTANCE answer whose data WMI placed at
 * `dataOffset`. IRQL: any. No lock. */
static ULONG RdcuPerfSingleNeed(ULONG dataOffset)
{
    return dataOffset + RDCU_PERF_BYTES;
}

/* The size of the REGINFO answer: the WMIREGINFOW and its one WMIREGGUIDW
 * ending at `pathOffset`, then the registry path's counted string of
 * `pathBytes`. IRQL: any. No lock. */
static ULONG RdcuPerfRegInfoNeed(ULONG pathOffset, ULONG pathBytes)
{
    return pathOffset + 2UL + pathBytes;
}

#endif /* RDCU_PERF_BANDWIDTH_ONLY */
#endif /* RDCU_PERF_H */
