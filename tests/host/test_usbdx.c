/*
 * test_usbdx.c - the host suite of rdcu_usbdx.c (src/wdm/rdcu_usbdx.c,
 * rdcu_usbdx.h): Windows 8's client contract served by rdcuxhci.sys, the
 * pure half. It replays the field case xHCI98 recorded of Windows 8's
 * uaspstor carried back to Windows 7 x64 by a third party (xHCI98 design
 * record 13, sections 6.13.11-6.13.12; docs/contributing/runs/run-50.md,
 * "50.25", legs G1, G2, L1 and L2): the drive started with four pipes but
 * no disk, because (a) the driver needs the V1 interface answered at
 * version 0x602 and its streams opened by URB 0x35, and (b) its 1024-byte
 * status reads, posted without USBD_SHORT_TRANSFER_OK, get 16-byte sense
 * IUs that the bus must complete as successes, not 80000900.
 *
 * What it holds: the V1 query answered at 0x602 (the size per pointer
 * width and the checks); the STATIC_STREAMS capability answered with the
 * controller's 15 streams at SuperSpeed; the URB 0x35 open of 15 streams
 * granted exactly; and the short-read rule (XhciUsbdxShortOk) over its
 * full vector and its five named cases, with the notes that record the
 * traced transfer (uas.urb.len=04000010, xfer.short.err=01050201).
 *
 * C89, built by tests/run-host-tests.ps1 with ..\wdm\rdcu_usbdx.c.
 */

#include <stdio.h>
#include "../wdm/rdcu_usbdx.h"
#include "test_harness.h"

static void test_v1_bytes(void)
{
    CHECK_EQ(XhciUsbdxV1Bytes(4), XHCI_USBDX_V1_BYTES_32, "x86 interface size 0x58");
    CHECK_EQ(XhciUsbdxV1Bytes(8), XHCI_USBDX_V1_BYTES_64, "x64 interface size 0x98");
    CHECK_EQ(XhciUsbdxV1Bytes(0), 0, "no width");
    CHECK_EQ(XhciUsbdxV1Bytes(3), 0, "a width of 3 is none");
    CHECK_EQ(XhciUsbdxV1Bytes(0xFFFFFFFFUL), 0, "the largest width is none");
}

static void test_v1_check(void)
{
    /* The query Windows 8's uaspstor sends (record 13 section 6.13.2; run
     * 50.25 leg G1): this build's size, version 0x602, a device object and
     * a pool tag. */
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_32, XHCI_USBDX_CONTRACT_602,
                              4, 1, 1),
             XHCI_USBDX_OK, "0x602, x86, answered");
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_64, XHCI_USBDX_CONTRACT_602,
                              8, 1, 1),
             XHCI_USBDX_OK, "0x602, x64, answered");
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_32, 0x600, 4, 1, 1),
             XHCI_USBDX_NOT_OURS, "0x600 is not this build's contract");
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_64, XHCI_USBDX_CONTRACT_602,
                              4, 1, 1),
             XHCI_USBDX_NOT_OURS, "an x64 size on an x86 build");
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_32, XHCI_USBDX_CONTRACT_602,
                              8, 1, 1),
             XHCI_USBDX_NOT_OURS, "an x86 size on an x64 build");
    CHECK_EQ(XhciUsbdxV1Check(0, XHCI_USBDX_CONTRACT_602, 4, 1, 1),
             XHCI_USBDX_NOT_OURS, "a zero size");
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_32, XHCI_USBDX_CONTRACT_602,
                              4, 0, 1),
             XHCI_USBDX_INVALID, "no device object");
    CHECK_EQ(XhciUsbdxV1Check(XHCI_USBDX_V1_BYTES_32, XHCI_USBDX_CONTRACT_602,
                              4, 1, 0),
             XHCI_USBDX_INVALID, "a zero pool tag");
}

static void test_cap_id(void)
{
    /* The STATIC_STREAMS GUID as it lies in memory (rdcu_usbdx.c's table,
     * read from Windows 8's uaspstor.sys, usbhub3.sys and ucx01000.sys). */
    static const UCHAR staticStreams[16] = {
        0x1f, 0x1e, 0x05, 0x09, 0xc9, 0x0d, 0x6b, 0x4e,
        0x8b, 0x12, 0x96, 0x0c, 0xbd, 0x81, 0xaa, 0x8f
    };
    static const UCHAR zeros[16] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    CHECK_EQ(XhciUsbdxCapabilityId(staticStreams),
             XHCI_USBDX_CAP_STATIC_STREAMS, "STATIC_STREAMS named");
    CHECK_EQ(XhciUsbdxCapabilityId(zeros), XHCI_USBDX_CAP_UNKNOWN,
             "a zero GUID names none");
    CHECK_EQ(XhciUsbdxCapabilityId(NULL), XHCI_USBDX_CAP_UNKNOWN,
             "a NULL GUID names none");
}

static void test_max_streams(void)
{
    /* The controller's Primary Stream Context Array takes 16 entries, so it
     * grants 15 (run 50.25 leg G1: three URB 0x35 opens of 15 streams). */
    CHECK_EQ(XhciUsbdxMaxStreams(16), 15, "16 entries grant 15");
    CHECK_EQ(XhciUsbdxMaxStreams(4), 3, "4 entries grant 3");
    CHECK_EQ(XhciUsbdxMaxStreams(3), 0, "below 4 entries, none");
    CHECK_EQ(XhciUsbdxMaxStreams(0), 0, "none");
    CHECK_EQ(XhciUsbdxMaxStreams(32), XHCI_USBDX_MAX_STREAMS, "capped at 31");
    CHECK_EQ(XhciUsbdxMaxStreams(0xFFFFFFFFUL), XHCI_USBDX_MAX_STREAMS,
             "the largest entry count caps at 31");
}

static void test_capability(void)
{
    ULONG count;
    ULONG resultBytes;

    /* STATIC_STREAMS answered with the controller's count at SuperSpeed
     * (record 13 section 6.13.2; run 50.25 leg G1: 15). */
    count = 0;
    resultBytes = 0;
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_STATIC_STREAMS,
                                 XHCI_SPEED_SUPER, 15, 2, &count,
                                 &resultBytes),
             XHCI_USBDX_OK, "STATIC_STREAMS at SuperSpeed");
    CHECK_EQ(count, 15, "the count is 15");
    CHECK_EQ(resultBytes, 2, "the answer is 2 bytes");

    /* An output length other than 2 is refused. */
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_STATIC_STREAMS,
                                 XHCI_SPEED_SUPER, 15, 0, &count,
                                 &resultBytes),
             XHCI_USBDX_INVALID, "STATIC_STREAMS with no output");
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_STATIC_STREAMS,
                                 XHCI_SPEED_SUPER, 15, 4, &count,
                                 &resultBytes),
             XHCI_USBDX_INVALID, "STATIC_STREAMS with 4 output bytes");

    /* Refused below SuperSpeed and with no streams. */
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_STATIC_STREAMS,
                                 XHCI_SPEED_HIGH, 15, 2, &count,
                                 &resultBytes),
             XHCI_USBDX_NOT_SUPPORTED, "STATIC_STREAMS at High Speed");
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_STATIC_STREAMS,
                                 XHCI_SPEED_SUPER, 0, 2, &count,
                                 &resultBytes),
             XHCI_USBDX_NOT_SUPPORTED, "STATIC_STREAMS with no streams");

    /* The speed capabilities and one without an output. */
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_SUPER_SPEED, XHCI_SPEED_SUPER,
                                 0, 0, &count, &resultBytes),
             XHCI_USBDX_OK, "SUPER_SPEED at SuperSpeed");
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_HIGH_SPEED, XHCI_SPEED_HIGH,
                                 0, 0, &count, &resultBytes),
             XHCI_USBDX_OK, "HIGH_SPEED at High Speed");
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_SUPER_SPEED, XHCI_SPEED_HIGH,
                                 0, 0, &count, &resultBytes),
             XHCI_USBDX_NOT_SUPPORTED, "SUPER_SPEED below SuperSpeed");
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_SELECTIVE_SUSPEND,
                                 XHCI_SPEED_FULL, 0, 0, &count,
                                 &resultBytes),
             XHCI_USBDX_OK, "SELECTIVE_SUSPEND anywhere");
    CHECK_EQ(XhciUsbdxCapability(XHCI_USBDX_CAP_SELECTIVE_SUSPEND,
                                 XHCI_SPEED_FULL, 0, 2, &count,
                                 &resultBytes),
             XHCI_USBDX_INVALID, "an output on a capability without one");
}

static void test_open_check(void)
{
    /* A well-formed URB 0x35 open for 15 streams, as the carried-back
     * uaspstor sends (run 50.25 leg G1): length and structBytes are the
     * caller's sizeof(struct _URB_OPEN_STATIC_STREAMS), and infoSize and
     * infoBytes sizeof(USBD_STREAM_INFORMATION) - 0x20 and 0x10 on x86,
     * 0x30 and 0x18 on x64 (rdcu_hcd_urb.c's usbdx_streams_urb asserts the
     * four, and hcdStaticStreamsUrb passes them). Each width is held to
     * both valid opens and the malformed length, version, size, count and
     * array cases. */
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x10, 15, 1),
             XHCI_USBDX_USBD_SUCCESS, "x86: 15 streams, version 0x100");
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x10, XHCI_USBDX_MAX_STREAMS, 1),
             XHCI_USBDX_USBD_SUCCESS, "x86: 31, the most");
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x10, 32, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER, "x86: 32 is too many");
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x10, 0, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER, "x86: 0 streams");
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x10, 15, 0),
             XHCI_USBDX_USBD_INVALID_PARAMETER, "x86: no Streams array");
    CHECK_EQ(XhciUsbdxOpenCheck(0x1F, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x10, 15, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER,
             "x86: shorter than the struct");
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, 0x200, 0x10, 0x10, 15, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER,
             "x86: a wrong stream-info version");
    CHECK_EQ(XhciUsbdxOpenCheck(0x20, 0x20, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x10, 15, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER,
             "x86: a StreamInfoSize not the struct");

    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x18, 15, 1),
             XHCI_USBDX_USBD_SUCCESS, "x64: 15 streams, version 0x100");
    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x18, XHCI_USBDX_MAX_STREAMS, 1),
             XHCI_USBDX_USBD_SUCCESS, "x64: 31, the most");
    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x18, 32, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER, "x64: 32 is too many");
    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x18, 0, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER, "x64: 0 streams");
    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x18, 15, 0),
             XHCI_USBDX_USBD_INVALID_PARAMETER, "x64: no Streams array");
    CHECK_EQ(XhciUsbdxOpenCheck(0x2F, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x18, 0x18, 15, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER,
             "x64: shorter than the struct");
    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, 0x200, 0x18, 0x18, 15, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER,
             "x64: a wrong stream-info version");
    CHECK_EQ(XhciUsbdxOpenCheck(0x30, 0x30, XHCI_USBDX_STREAM_INFO_VERSION,
                                0x10, 0x18, 15, 1),
             XHCI_USBDX_USBD_INVALID_PARAMETER,
             "x64: a StreamInfoSize not the struct");
}

static void test_short_ok(void)
{
    ULONG flag;
    ULONG in;
    ULONG bulk;
    ULONG contract;

    /* All sixteen combinations of the flag, the direction, bulk or
     * interrupt, and the PDO's mark (record 13 section 6.13.12, "The
     * vectors"). The flag always allows it; without it, only a bulk or
     * interrupt IN of a 0x602 PDO does. */
    for (flag = 0; flag <= 1; flag++) {
        for (in = 0; in <= 1; in++) {
            for (bulk = 0; bulk <= 1; bulk++) {
                for (contract = 0; contract <= 1; contract++) {
                    ULONG want = flag ? 1UL
                                      : ((contract && in && bulk) ? 1UL
                                                                  : 0UL);
                    CHECK_EQ(XhciUsbdxShortOk(flag, in, bulk, contract), want,
                             "the short-read vector");
                }
            }
        }
    }

    /* The traced transfer: uaspstor's 1024-byte status read, flags 01 (IN,
     * no USBD_SHORT_TRANSFER_OK), a 16-byte sense IU, on the 0x602 PDO -
     * completes as a success (record 13 section 6.13.12; run 50.25 legs L1
     * and L2, where every uas.urb.st is 0). */
    CHECK(XhciUsbdxShortOk(0, 1, 1, 1) != 0,
          "the 1024-byte status read, no short-OK flag, is a success");

    /* The five named cases. */
    CHECK(XhciUsbdxShortOk(0, 1, 1, 0) == 0,
          "a legacy PDO's bulk IN without the flag is refused, as before");
    CHECK(XhciUsbdxShortOk(0, 1, 0, 1) == 0,
          "a 0x602 PDO's control IN is unchanged");
    CHECK(XhciUsbdxShortOk(0, 0, 1, 1) == 0,
          "a 0x602 PDO's bulk OUT is unchanged");
    CHECK(XhciUsbdxShortOk(1, 0, 0, 0) != 0, "the flag alone allows it");
}

static void test_notes(void)
{
    /* The notes the traced transfer writes (record 13 sections 6.13.11 and
     * 6.13.12; run 50.25 leg G1). */
    CHECK_EQ(XhciUsbdxNoteLengths(1024, 16), 0x04000010UL,
             "uas.urb.len: requested 1024, actual 16");
    CHECK_EQ(XhciUsbdxNoteXfer(1, 5, 2, 1), 0x01050201UL,
             "xfer.short.err: slot 1, DCI 5, stream 2, one refused");
    CHECK_EQ(XhciUsbdxNoteV1(XHCI_USBDX_V1_ANSWERED, XHCI_USBDX_CONTRACT_602,
                             XHCI_USBDX_V1_BYTES_32),
             0x00060258UL, "usbdx.v1: answered, 0x602, 0x58");
    CHECK_EQ(XhciUsbdxNoteCap(XHCI_USBDX_CAP_STATIC_STREAMS, XHCI_USBDX_OK,
                              15),
             0x0300000FUL, "usbdx.cap: STATIC_STREAMS, ok, 15");
    CHECK_EQ(XhciUsbdxNoteStreams(0x82, XHCI_USBDX_SA_SUCCESS, 15, 15),
             0x82000F0FUL, "usbdx.open: endpoint 0x82, 15 of 15");

    /* Saturation: a field wider than its place saturates, never wraps. */
    CHECK_EQ(XhciUsbdxNoteLengths(0x10000, 16), 0xFFFF0010UL,
             "a requested length past 16 bits saturates");
    CHECK_EQ(XhciUsbdxNoteLengths(1024, 0x10000), 0x0400FFFFUL,
             "an actual length past 16 bits saturates");
    CHECK_EQ(XhciUsbdxNoteXfer(0x1FF, 0x1FF, 0x1FF, 0x1FF), 0xFFFFFFFFUL,
             "every field saturates");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_v1_bytes();
    test_v1_check();
    test_cap_id();
    test_max_streams();
    test_capability();
    test_open_check();
    test_short_ok();
    test_notes();
    printf("test_usbdx: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
