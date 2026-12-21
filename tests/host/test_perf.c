/*
 * test_perf.c - the bandwidth figures of the WMI block
 * GUID_USB_WMI_DEVICE_PERF_INFO (src/wdm/rdcu_perf.h; design record 0014,
 * sections 2.3 and 2.5): the layout's offsets, usbport.sys's full- and
 * low-speed formula (the one Windows 2000's usbui.dll uses as well), the
 * periods and the exponent each is filed under, the high-speed and
 * SuperSpeed arithmetic, the cut to the total, and the record's example. A
 * test of this repository's own, not one of xHCI98's.
 *
 * C89, built by tests/run-host-tests.ps1.
 */

#include <stdio.h>
#include "../include/xhci.h"
#include "../wdm/rdcu_perf.h"
#include "test_harness.h"

static void zero(RDCU_PERF_BW *bw)
{
    ULONG i;

    for (i = 0; i < RDCU_PERF_PERIODS; i++) {
        bw->Interrupt[i] = 0;
    }
    bw->Iso = 0;
}

static ULONG sum(const RDCU_PERF_BW *bw)
{
    ULONG s;
    ULONG i;

    s = bw->Iso;
    for (i = 0; i < RDCU_PERF_PERIODS; i++) {
        s += bw->Interrupt[i];
    }
    return s;
}

/* WDK 7.1 usbioctl.h, USB_DEVICE_PERFORMANCE_INFO: eight ULONG counters,
 * AllocedInterrupt[6], AllocedIso, Total32secBandwidth, TotalTtBandwidth,
 * WCHAR DeviceDescription[60], DeviceSpeed and nine ULONGs after it. */
static void test_layout(void)
{
    CHECK_EQ(RDCU_PERF_OFF_INTERRUPT, 8 * 4, "AllocedInterrupt after 8 counters");
    CHECK_EQ(RDCU_PERF_OFF_ISO, RDCU_PERF_OFF_INTERRUPT + 6 * 4, "AllocedIso after 6 periods");
    CHECK_EQ(RDCU_PERF_OFF_TOTAL, RDCU_PERF_OFF_ISO + 4, "Total32secBandwidth");
    CHECK_EQ(RDCU_PERF_OFF_TT, RDCU_PERF_OFF_TOTAL + 4, "TotalTtBandwidth");
    CHECK_EQ(RDCU_PERF_OFF_DESCRIPTION, RDCU_PERF_OFF_TT + 4, "DeviceDescription");
    CHECK_EQ(RDCU_PERF_OFF_SPEED, RDCU_PERF_OFF_DESCRIPTION + 60 * 2, "DeviceSpeed");
    CHECK_EQ(RDCU_PERF_BYTES, RDCU_PERF_OFF_SPEED + 10 * 4, "0xE4 bytes, usbui copies 0x39 ULONGs");
    CHECK(RDCU_PERF_MIN_READ <= RDCU_PERF_OFF_TT + 4, "usbui's minimum covers the bandwidth fields");
    CHECK_EQ(RDCU_PERF_TOTAL, 12800000UL, "400,000 bits a frame, 32 frames");
    CHECK_EQ(RDCU_PERF_TT_TOTAL, 0x5DC00UL, "usbui's own TT default");
}

static void test_fs_formula(void)
{
    /* (mps + overhead) * 56 / 6, usbport's USBPORT_CalculateUsbBandwidth
     * and Windows 2000's UsbItem::EndpointBandwidth alike. */
    CHECK_EQ(RdcuPerfFsBits(RDCU_PERF_XFER_INTERRUPT, 8, 0), 196, "8-byte interrupt, full speed");
    CHECK_EQ(RdcuPerfFsBits(RDCU_PERF_XFER_INTERRUPT, 8, 1), 1568, "low speed times 8");
    CHECK_EQ(RdcuPerfFsBits(RDCU_PERF_XFER_INTERRUPT, 1, 0), 130, "1-byte interrupt (a hub's)");
    CHECK_EQ(RdcuPerfFsBits(RDCU_PERF_XFER_ISOCH, 192, 0), 1876, "192-byte isochronous");
    CHECK_EQ(RdcuPerfFsBits(RDCU_PERF_XFER_ISOCH, 1023, 0), 9632, "the largest full-speed iso");
    CHECK_EQ(RdcuPerfFsBits(2, 64, 0), 0, "bulk counts nothing");
    CHECK_EQ(RdcuPerfFsBits(0, 64, 0), 0, "control counts nothing");
    CHECK_EQ(RdcuPerfFsBits(RDCU_PERF_XFER_INTERRUPT, 0x1808, 0), 196, "bits 12:11 masked off");
}

static void test_fs_periods(void)
{
    RDCU_PERF_BW bw;

    /* The record's example: a full-speed keyboard, 8 bytes every 10 ms,
     * filed under 8 frames: 196 * 32 / 8. */
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 10, 0);
    CHECK_EQ(bw.Interrupt[3], 784, "keyboard: 784 bits per 32 ms under exponent 3");
    CHECK_EQ(sum(&bw), 784, "nothing else");
    CHECK_EQ(sum(&bw) * 100UL / RDCU_PERF_TOTAL, 0, "below 1 % of the bus: usbui shows 1");

    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 1, 0);
    CHECK_EQ(bw.Interrupt[0], 196 * 32, "every frame: times 32 under exponent 0");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 0, 0);
    CHECK_EQ(bw.Interrupt[0], 196 * 32, "bInterval 0 read as 1");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 32, 0);
    CHECK_EQ(bw.Interrupt[5], 196, "32 frames: once under exponent 5");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 255, 0);
    CHECK_EQ(bw.Interrupt[5], 196 / 4, "255 ms: 128 frames, scaled exactly, filed under 5");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_LOW, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 10, 0);
    CHECK_EQ(bw.Interrupt[3], 1568 * 4, "a low-speed mouse");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, RDCU_PERF_XFER_ISOCH, 192, 0, 0, 4, 0);
    CHECK_EQ(bw.Iso, 1876 * 32, "full-speed iso: every frame whatever bInterval, as usbport");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_FULL, 2, 64, 0, 0, 0, 0);
    CHECK_EQ(sum(&bw), 0, "a bulk pipe adds nothing");
    zero(&bw);
    RdcuPerfAddPipe(&bw, 0, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 1, 0);
    CHECK_EQ(sum(&bw), 0, "an unknown speed adds nothing");
}

static void test_hs(void)
{
    RDCU_PERF_BW bw;

    /* Per transaction mps + mps / 16 + overhead bytes, times 8 bits. */
    CHECK_EQ(RdcuPerfHsBits(RDCU_PERF_XFER_INTERRUPT, 64, 1, 48), (64 + 4 + 145) * 8, "64-byte interrupt");
    CHECK_EQ(RdcuPerfHsBits(RDCU_PERF_XFER_ISOCH, 1024, 3, 48), (1024 + 64 + 138) * 3 * 8, "3 x 1024 iso");
    CHECK_EQ(RdcuPerfHsBits(RDCU_PERF_XFER_ISOCH, 1024, 0, 48), (1024 + 64 + 138) * 8, "0 transactions read as 1");
    CHECK_EQ(RdcuPerfHsBits(RDCU_PERF_XFER_ISOCH, 1024, 100, 48), (1024 + 64 + 138) * 48 * 8, "held at 48");
    CHECK_EQ(RdcuPerfHsBits(2, 512, 1, 48), 0, "bulk counts nothing");

    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_INTERRUPT, 64, 0, 0, 1, 0);
    CHECK_EQ(bw.Interrupt[0], (64 + 4 + 145) * 8 * 256, "every microframe: times 256");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_INTERRUPT, 64, 0, 0, 4, 0);
    CHECK_EQ(bw.Interrupt[3], (64 + 4 + 145) * 8 * 32, "8 microframes: times 32 under 3");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 8, 0);
    CHECK_EQ(bw.Interrupt[5], (8 + 0 + 145) * 8 * 2, "128 microframes: times 2, filed under 5");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 16, 0);
    CHECK_EQ(bw.Interrupt[5], (8 + 145) * 8 >> 7, "2^15 microframes: scaled down");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 40, 0);
    CHECK_EQ(bw.Interrupt[5], (8 + 145) * 8 >> 7, "bInterval above 16 read as 16");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_INTERRUPT, 8, 0, 0, 0, 0);
    CHECK_EQ(bw.Interrupt[0], (8 + 145) * 8 * 256, "bInterval 0 read as 1");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_HIGH, RDCU_PERF_XFER_ISOCH, 1024, 2, 0, 1, 0);
    CHECK_EQ(bw.Iso, (1024 + 64 + 138) * 3 * 8 * 256, "high-bandwidth iso: 1 + 2 transactions");
    CHECK_EQ(sum(&bw) - bw.Iso, 0, "iso goes to AllocedIso alone");

    /* SuperSpeed: transactions from the Max ESIT Payload. */
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_SUPER, RDCU_PERF_XFER_ISOCH, 1024, 0, 3000, 4, 0);
    CHECK_EQ(bw.Iso, (1024 + 64 + 138) * 3 * 8 * 32, "3000 bytes an interval: 3 transactions");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_SUPER, RDCU_PERF_XFER_INTERRUPT, 64, 3, 0, 4, 0);
    CHECK_EQ(bw.Interrupt[3], (64 + 4 + 145) * 4 * 8 * 32, "no ESIT: 1 + bits 12:11");
}

static void test_cap(void)
{
    RDCU_PERF_BW bw;
    ULONG i;

    zero(&bw);
    for (i = 0; i < 40; i++) {
        RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_SUPER, RDCU_PERF_XFER_ISOCH, 1024, 0, 48UL * 1024UL, 1, 0);
    }
    CHECK_EQ(bw.Iso, 0xFFFFFFFFUL, "the sum held at 0xFFFFFFFF");
    bw.Interrupt[0] = 5000000;
    bw.Interrupt[3] = 9000000;
    RdcuPerfCap(&bw, RDCU_PERF_TOTAL);
    CHECK_EQ(bw.Interrupt[0], 5000000, "within the total: kept");
    CHECK_EQ(bw.Interrupt[3], RDCU_PERF_TOTAL - 5000000, "cut to what is left");
    CHECK_EQ(bw.Iso, 0, "nothing left");
    CHECK_EQ(sum(&bw), RDCU_PERF_TOTAL, "the sum is the total: 100 %");
    CHECK(sum(&bw) <= 0xFFFFFFFFUL / 100UL, "usbui's * 100 does not overflow");
}

static void test_speed_tt(void)
{
    CHECK_EQ(RdcuPerfWin9xBusSpeed(0), RDCU_PERF_BUS_LOW, "Win9x low");
    CHECK_EQ(RdcuPerfWin9xBusSpeed(1), RDCU_PERF_BUS_FULL, "Win9x full");
    CHECK_EQ(RdcuPerfWin9xBusSpeed(2), RDCU_PERF_BUS_HIGH, "Win9x high");
    CHECK_EQ(RdcuPerfWin9xBusSpeed(3), RDCU_PERF_BUS_SUPER, "Win9x SuperSpeed");
    CHECK_EQ(RdcuPerfWin9xBusSpeed(4), RDCU_PERF_BUS_SUPER, "Win9x SuperSpeedPlus");
    CHECK_EQ(RdcuPerfWin9xBusSpeed(5), 0, "unknown Win9x speed");

    CHECK_EQ(RdcuPerfSpeed(RDCU_PERF_BUS_LOW), 0, "low");
    CHECK_EQ(RdcuPerfSpeed(RDCU_PERF_BUS_FULL), 1, "full");
    CHECK_EQ(RdcuPerfSpeed(RDCU_PERF_BUS_HIGH), 2, "high");
    CHECK_EQ(RdcuPerfSpeed(RDCU_PERF_BUS_SUPER), 2, "SuperSpeed reads high");
    CHECK_EQ(RdcuPerfTt(RDCU_PERF_BUS_FULL), 384000, "a full-speed device has a TT");
    CHECK_EQ(RdcuPerfTt(RDCU_PERF_BUS_LOW), 384000, "a low-speed device has a TT");
    CHECK_EQ(RdcuPerfTt(RDCU_PERF_BUS_HIGH), 0, "high speed: none");
    CHECK_EQ(RdcuPerfLog2(1), 0, "log2 1");
    CHECK_EQ(RdcuPerfLog2(10), 3, "log2 10 rounds down");
    CHECK_EQ(RdcuPerfLog2(0), 0, "log2 0 read as 1");
}

/* The WMI dispatch's routes and sizes (rdcu_hcd_door.c, HcdDoorDeviceWmi):
 * the minor functions by wdm.h's numbers, the block read-only. */
static void test_dispatch(void)
{
    ULONG m;
    ULONG need;

    CHECK_EQ(RdcuPerfWmiRoute(0x00), RDCU_PERF_ROUTE_QUERY, "QUERY_ALL_DATA answered");
    CHECK_EQ(RdcuPerfWmiRoute(0x01), RDCU_PERF_ROUTE_QUERY, "QUERY_SINGLE_INSTANCE answered");
    CHECK_EQ(RdcuPerfWmiRoute(0x02), RDCU_PERF_ROUTE_READ_ONLY, "CHANGE_SINGLE_INSTANCE: STATUS_WMI_READ_ONLY");
    CHECK_EQ(RdcuPerfWmiRoute(0x03), RDCU_PERF_ROUTE_READ_ONLY, "CHANGE_SINGLE_ITEM: STATUS_WMI_READ_ONLY");
    CHECK_EQ(RdcuPerfWmiRoute(0x08), RDCU_PERF_ROUTE_REGINFO, "REGINFO answered");
    CHECK_EQ(RdcuPerfWmiRoute(0x0B), RDCU_PERF_ROUTE_REGINFO, "REGINFO_EX answered");
    for (m = 0x04; m <= 0x07; m++) {
        CHECK_EQ(RdcuPerfWmiRoute(m), RDCU_PERF_ROUTE_INVALID, "events and collection: invalid request");
    }
    CHECK_EQ(RdcuPerfWmiRoute(0x09), RDCU_PERF_ROUTE_INVALID, "EXECUTE_METHOD: invalid request");
    CHECK_EQ(RdcuPerfWmiRoute(0x0A), RDCU_PERF_ROUTE_INVALID, "0x0A: invalid request");
    CHECK_EQ(RdcuPerfWmiRoute(0xFF), RDCU_PERF_ROUTE_INVALID, "an unknown minor: invalid request");

    /* QUERY_ALL_DATA: x86's WNODE_ALL_DATA is 0x40 bytes, the data at 0x40;
     * a header size not a multiple of 8 is rounded up. */
    need = RdcuPerfAllDataNeed(0x40);
    CHECK_EQ(need, 0x40 + 0xE4, "query-all: header then the block");
    CHECK(0x100UL < need, "a 0x100-byte buffer is too small: WNODE_TOO_SMALL with this size");
    CHECK_EQ(RdcuPerfAllDataNeed(0x3C), 0x40 + 0xE4, "header rounded up to 8");
    /* QUERY_SINGLE_INSTANCE: the data where WMI put it. */
    CHECK_EQ(RdcuPerfSingleNeed(0x78), 0x78 + 0xE4, "single instance at WMI's offset");
    /* REGINFO: the counted path string after the registration. */
    need = RdcuPerfRegInfoNeed(0x30, 2 * 59);
    CHECK_EQ(need, 0x30 + 2 + 118, "reginfo: registration, length word, path");
    CHECK(sizeof(ULONG) < need, "a too-small buffer can take the size needed in its first ULONG");
}

static void test_ssp_esit(void)
{
    static const ULONG bytes[] = {49152, 49153, 65536, 65537, 524288, 0xFFFFFFFFUL};
    static const ULONG packets[] = {48, 49, 64, 65, 512, 512};
    RDCU_PERF_BW bw;
    ULONG i, sum = 0, before;

    zero(&bw);
    for (i = 0; i < sizeof(bytes) / sizeof(bytes[0]); i++) {
        before = bw.Iso;
        RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_SUPER, RDCU_PERF_XFER_ISOCH,
                        1024, 0, bytes[i], 16, 1);
        sum += ((1024UL + 64UL + 138UL) * packets[i] * 8UL) >> 7;
        CHECK_EQ(bw.Iso - before,
                 ((1024UL + 64UL + 138UL) * packets[i] * 8UL) >> 7,
                 "SSP contribution reflects admitted USB packets");
        CHECK_EQ(bw.Iso, sum, "live SSP sum before capping");
    }
    RdcuPerfCap(&bw, 1000);
    CHECK_EQ(bw.Iso, 1000, "SSP sum uses the existing display cap");
    zero(&bw);
    RdcuPerfAddPipe(&bw, RDCU_PERF_BUS_SUPER, RDCU_PERF_XFER_ISOCH,
                    1024, 2, 0, 16, 0);
    CHECK_EQ(bw.Iso, ((1024UL + 64UL + 138UL) * 3UL * 8UL) >> 7,
             "descriptor estimate still uses the zero-ESIT fallback");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_ssp_esit();
    {
    test_layout();
    test_fs_formula();
    test_fs_periods();
    test_hs();
    test_cap();
    test_speed_tt();
    test_dispatch();
    printf("test_perf: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
