/*
 * test_urbx.c - the rules src/wdm holds URB_FUNCTION_CONTROL_TRANSFER_EX
 * (0x32) to (src/wdm/rdcu_urbx.h; design record 0005, step 1): the header's
 * length exactly the structure's on x86 and x64, the default-pipe flag
 * required whatever else the flags hold, the Timeout read at its offset,
 * and the data stage's direction from the SETUP packet alone, through
 * rdc-usb-core's XhciPipeCheckRawSetup (the 0x08 path the driver gives
 * 0x32), with the SETUP packets the guest readings sent
 * (docs/testing/urb32-control-transfer-ex.md). A test of this repository's
 * own, not one of xHCI98's.
 *
 * C89, built by tests/run-host-tests.ps1 with xhci_pipe.c.
 */

#include <stdio.h>
#include "../include/xhci.h"
#include "../include/xhci_pipe.h"
#include "../wdm/rdcu_urbx.h"
#include "test_harness.h"

static void test_layout(void)
{
    CHECK_EQ(RDCU_URBX_FUNCTION, XHCI_PIPE_URB_CONTROL_TRANSFER_EX, "0x32 is the core's constant");
    CHECK_EQ(RDCU_URBX_SIZE_32, 80, "x86 size, WDK 7.1 usb.h");
    CHECK_EQ(RDCU_URBX_SIZE_64, 136, "x64 size, WDK 7.1 usb.h");
    CHECK_EQ(RDCU_URBX_TIMEOUT_OFF_32, 36, "x86 Timeout offset");
    CHECK_EQ(RDCU_URBX_TIMEOUT_OFF_64, 56, "x64 Timeout offset");
    /* This host build is x86: the selected pair is x86's. */
    CHECK_EQ(RDCU_URBX_SIZE, RDCU_URBX_SIZE_32, "selected size, x86 build");
    CHECK_EQ(RDCU_URBX_TIMEOUT_OFF, RDCU_URBX_TIMEOUT_OFF_32, "selected offset, x86 build");
}

static void test_length(void)
{
    CHECK_EQ(RdcuUrbxLengthOk(80, RDCU_URBX_SIZE_32), 1, "x86 exact");
    CHECK_EQ(RdcuUrbxLengthOk(72, RDCU_URBX_SIZE_32), 0, "x86 8 short (c13)");
    CHECK_EQ(RdcuUrbxLengthOk(96, RDCU_URBX_SIZE_32), 0, "x86 16 long (c14)");
    CHECK_EQ(RdcuUrbxLengthOk(0, RDCU_URBX_SIZE_32), 0, "x86 zero");
    CHECK_EQ(RdcuUrbxLengthOk(136, RDCU_URBX_SIZE_32), 0, "an x64 length on x86");
    CHECK_EQ(RdcuUrbxLengthOk(136, RDCU_URBX_SIZE_64), 1, "x64 exact");
    CHECK_EQ(RdcuUrbxLengthOk(128, RDCU_URBX_SIZE_64), 0, "x64 8 short (c13)");
    CHECK_EQ(RdcuUrbxLengthOk(152, RDCU_URBX_SIZE_64), 0, "x64 16 long (c14)");
    CHECK_EQ(RdcuUrbxLengthOk(80, RDCU_URBX_SIZE_64), 0, "an x86 length on x64");
    CHECK_EQ(RdcuUrbxLengthOk(0xFFFF, RDCU_URBX_SIZE_64), 0, "the largest USHORT");
}

static void test_pipe(void)
{
    CHECK_EQ(RdcuUrbxPipeOk(0x08), 1, "default pipe, OUT (HidUsb's SET_REPORT)");
    CHECK_EQ(RdcuUrbxPipeOk(0x09), 1, "default pipe, IN (USBHUB3's GET_STATUS)");
    CHECK_EQ(RdcuUrbxPipeOk(0x0B), 1, "default pipe, IN, short OK (c01)");
    CHECK_EQ(RdcuUrbxPipeOk(0x0A), 1, "default pipe, short OK, OUT flag (c15)");
    CHECK_EQ(RdcuUrbxPipeOk(0x03), 0, "no default-pipe flag, IN (c11, c12)");
    CHECK_EQ(RdcuUrbxPipeOk(0x00), 0, "no flag at all");
    CHECK_EQ(RdcuUrbxPipeOk(0xFFFFFFF7UL), 0, "every bit but the default-pipe flag");
}

static void put32(UCHAR *b, ULONG off, ULONG v)
{
    b[off] = (UCHAR)v;
    b[off + 1] = (UCHAR)(v >> 8);
    b[off + 2] = (UCHAR)(v >> 16);
    b[off + 3] = (UCHAR)(v >> 24);
}

static void test_timeout(void)
{
    UCHAR urb[136];
    ULONG i;

    for (i = 0; i < sizeof(urb); i++) {
        urb[i] = 0xA5;
    }
    put32(urb, RDCU_URBX_TIMEOUT_OFF_64, 5000);
    CHECK_EQ(RdcuUrbxTimeout(urb, RDCU_URBX_TIMEOUT_OFF_64), 5000, "x64 Timeout 5000");
    put32(urb, RDCU_URBX_TIMEOUT_OFF_32, 0xFFFFFFFFUL);
    CHECK_EQ(RdcuUrbxTimeout(urb, RDCU_URBX_TIMEOUT_OFF_32), 0xFFFFFFFFUL, "x86 Timeout 0xFFFFFFFF (c16)");
    put32(urb, RDCU_URBX_TIMEOUT_OFF_32, 0);
    CHECK_EQ(RdcuUrbxTimeout(urb, RDCU_URBX_TIMEOUT_OFF_32), 0, "Timeout 0, none");
    CHECK_EQ(RdcuUrbxTimeout(urb, RDCU_URBX_TIMEOUT_OFF_64), 5000, "the other offset untouched");
}

static void test_direction(void)
{
    ULONG trt;
    /* GET_DESCRIPTOR(device), 18: IN whatever TransferFlags say (c01; c15
     * sends it with the OUT flag, and the SETUP still decides). */
    trt = 99;
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\x80\x06\x00\x01\x00\x00\x12\x00", &trt),
             XHCI_PIPE_OK, "GET_DESCRIPTOR passes");
    CHECK_EQ(trt, XHCI_PIPE_TRT_IN_DATA, "GET_DESCRIPTOR is IN from its SETUP");
    /* HidUsb's LED report on Windows 10: class SET_REPORT, OUT, 1 byte. */
    trt = 99;
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\x21\x09\x00\x02\x00\x00\x01\x00", &trt),
             XHCI_PIPE_OK, "SET_REPORT passes");
    CHECK_EQ(trt, XHCI_PIPE_TRT_OUT_DATA, "SET_REPORT is OUT from its SETUP");
    /* CLEAR_FEATURE(DEVICE_REMOTE_WAKEUP), no data (c09). */
    trt = 99;
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\x00\x01\x01\x00\x00\x00\x00\x00", &trt),
             XHCI_PIPE_OK, "CLEAR_FEATURE passes");
    CHECK_EQ(trt, XHCI_PIPE_TRT_NO_DATA, "CLEAR_FEATURE has no data stage");
    /* A vendor IN of 8 (c06) and OUT of 8 (c10). */
    trt = 99;
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\xC0\x5A\x00\x00\x00\x00\x08\x00", &trt),
             XHCI_PIPE_OK, "vendor IN passes");
    CHECK_EQ(trt, XHCI_PIPE_TRT_IN_DATA, "vendor IN is IN");
    trt = 99;
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\x40\x5A\x00\x00\x00\x00\x08\x00", &trt),
             XHCI_PIPE_OK, "vendor OUT passes");
    CHECK_EQ(trt, XHCI_PIPE_TRT_OUT_DATA, "vendor OUT is OUT");
    /* The bus's own requests stay refused for 0x32 as for 0x08. */
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\x00\x05\x07\x00\x00\x00\x00\x00", &trt),
             XHCI_PIPE_REFUSED, "SET_ADDRESS refused");
    CHECK_EQ(XhciPipeCheckRawSetup((const UCHAR *)"\x00\x09\x01\x00\x00\x00\x00\x00", &trt),
             XHCI_PIPE_REFUSED, "SET_CONFIGURATION refused");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_layout();
    test_length();
    test_pipe();
    test_timeout();
    test_direction();
    printf("test_urbx: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
